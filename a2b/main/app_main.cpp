// Composition root: creates the modules and wires them together.
//
//   serial console  -.
//   Wi-Fi monitor   -+-> TextInbox -> main loop -> BrailleOutput -> views
//   PC server (WS)  -'                                (console, OLED, LEDs)
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <iterator>
#include <atomic>
#include "esp_log.h"
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "encoding/UTF8.hpp"
#include "GpioLedDisplay.hpp"
#include "OledDisplay.hpp"
#include "ServoCellDisplay.hpp"
#include "pipeline/TextToBraillePipeline.hpp"
#include "serialization/JSONSerializer.hpp"
#include "translation/BasicBrailleTranslator.hpp"
#include "BrailleOutput.hpp"
#include "BraillePresenter.hpp"
#include "ConsoleLineReader.hpp"
#include "ConsoleOutput.hpp"
#include "ConsoleView.hpp"
#include "LedView.hpp"
#include "Network.hpp"
#include "PcLink.hpp"
#include "RemoteConsole.hpp"
#include "ServerDiscovery.hpp"
#include "TextInbox.hpp"
#include "ota_handler.hpp"

namespace {
constexpr char kLogTag[] = "a2b";
static_assert(BrailleOutput::kMaxTextBytes >= TextInbox::kMaxMessageBytes, "BrailleOutput must fit any queued text");
std::atomic<bool> s_otaInProgress{false};

void otaTask(void* arg) {
    auto* firmwareUrl = static_cast<char*>(arg);
    if (firmwareUrl == nullptr) {
        OtaHandler::checkForUpdate();
    } else {
        OtaHandler::update(firmwareUrl);
        std::free(firmwareUrl);
    }
    s_otaInProgress.store(false);
    vTaskDelete(nullptr);
}

bool startOtaTask(const char* firmwareUrl) {
    bool expected = false;
    if (!s_otaInProgress.compare_exchange_strong(expected, true)) {
        ESP_LOGW(kLogTag, "Ya hay una comprobacion/actualizacion OTA en curso");
        return false;
    }

    char* firmwareUrlCopy = nullptr;
    if (firmwareUrl != nullptr) {
        const std::size_t urlLength = std::strlen(firmwareUrl);
        firmwareUrlCopy = static_cast<char*>(std::malloc(urlLength + 1));
        if (firmwareUrlCopy == nullptr) {
            s_otaInProgress.store(false);
            ESP_LOGE(kLogTag, "No hay memoria para iniciar la actualizacion OTA");
            return false;
        }
        std::memcpy(firmwareUrlCopy, firmwareUrl, urlLength + 1);
    }

    if (xTaskCreate(otaTask, "a2b_ota", 8192, firmwareUrlCopy, 5, nullptr) != pdPASS) {
        std::free(firmwareUrlCopy);
        s_otaInProgress.store(false);
        ESP_LOGE(kLogTag, "No se pudo crear la tarea OTA");
        return false;
    }
    return true;
}

bool handleOtaCommand(const char* line, std::size_t length) {
    if (length < 3 || std::memcmp(line, "ota", 3) != 0 || (length > 3 && line[3] != ' '))
        return false;

    std::size_t urlStart = 3;
    while (urlStart < length && line[urlStart] == ' ')
        ++urlStart;
    if (urlStart == length) {
        ESP_LOGI(kLogTag, "Consultando si hay una version nueva en GitHub...");
        startOtaTask(nullptr);
        return true;
    }

    if (length - urlStart == 5 && std::memcmp(line + urlStart, "check", 5) == 0) {
        ESP_LOGI(kLogTag, "Consultando si hay una version nueva en GitHub...");
        startOtaTask(nullptr);
    } else {
        startOtaTask(line + urlStart);
    }
    return true;
}

void handleInputLine(TextInbox::Source source, const char* line, std::size_t length) {
    if (!handleOtaCommand(line, length))
        TextInbox::submit(source, line, length, pdMS_TO_TICKS(100));
}

// Each display is optional: if one fails to start, the others keep working.
a2b::GpioLedDisplay& initLeds() {
    static a2b::GpioLedDisplay leds({
        static_cast<gpio_num_t>(CONFIG_A2B_LED_DOT1_GPIO),
        static_cast<gpio_num_t>(CONFIG_A2B_LED_DOT2_GPIO),
        static_cast<gpio_num_t>(CONFIG_A2B_LED_DOT3_GPIO),
        static_cast<gpio_num_t>(CONFIG_A2B_LED_DOT4_GPIO),
        static_cast<gpio_num_t>(CONFIG_A2B_LED_DOT5_GPIO),
        static_cast<gpio_num_t>(CONFIG_A2B_LED_DOT6_GPIO),
    });
    if (leds.init() != a2b::DisplayStatus::Success)
        ESP_LOGE(kLogTag, "LED display initialization failed; continuing without the LEDs");
    return leds;
}

// One servo per column; pins and pulse range from menuconfig.
a2b::ServoCellDisplay& initServos() {
    static a2b::ServoCellDisplay servos({
        .leftGpio = static_cast<gpio_num_t>(CONFIG_A2B_SERVO_LEFT_GPIO),
        .rightGpio = static_cast<gpio_num_t>(CONFIG_A2B_SERVO_RIGHT_GPIO),
        .minPulseUs = CONFIG_A2B_SERVO_MIN_PULSE_US,
        .maxPulseUs = CONFIG_A2B_SERVO_MAX_PULSE_US,
    });
    if (servos.init() != a2b::DisplayStatus::Success)
        ESP_LOGE(kLogTag, "Servo initialization failed; continuing without the servos");
    return servos;
}

// Pins and panel size come from menuconfig: SSD1306 Configuration.
a2b::OledDisplay& initOled() {
    static a2b::OledDisplay oled({
        .sdaGpio = CONFIG_SDA_GPIO,
        .sclGpio = CONFIG_SCL_GPIO,
        .resetGpio = CONFIG_RESET_GPIO,
        .width = 128,
#if CONFIG_SSD1306_128x32
        .height = 32,
#else
        .height = 64,
#endif
#if CONFIG_FLIP
        .flip = true,
#else
        .flip = false,
#endif
    });
    if (!oled.init())
        ESP_LOGE(kLogTag, "OLED initialization failed; continuing without the screen");
    return oled;
}

// Serial console input: runs in its own task because readLine() blocks.
void consoleTask(void* arg) {
    auto* console = static_cast<ConsoleLineReader*>(arg);
    static char line[TextInbox::kMaxLineBytes + 1];
    while (true) {
        consolePrintf("\na2b> ");
        std::size_t length = 0;
        if (!console->readLine(line, sizeof(line), length)) {
            ESP_LOGE(kLogTag, "Input line exceeds %u UTF-8 bytes", static_cast<unsigned>(TextInbox::kMaxLineBytes));
            continue;
        }
        handleInputLine(TextInbox::Source::Console, line, length);
    }
}

void onRemoteLine(const char* line, std::size_t length) {
    handleInputLine(TextInbox::Source::RemoteConsole, line, length);
}

// Called from the WebSocket task: never block it.
void onPcText(const char* text, std::size_t length) {
    TextInbox::submit(TextInbox::Source::PcServer, text, length, 0);
}

// OLED idle screen: where to open the web page from the phone.
void showServerOnOled(a2b::OledDisplay& oled, const char* serverAddress) {
    if (serverAddress[0] == '\0') {
        oled.setIdleLines("Buscando PC...", "Escribe texto", "por consola");
    } else {
        // "192.168.1.37:8000" does not fit in 16 characters: IP and port apart.
        char ip[32];
        std::snprintf(ip, sizeof(ip), "%s", serverAddress);
        char* colon = std::strrchr(ip, ':');
        char portLine[17] = "";
        if (colon != nullptr) {
            *colon = '\0';
            std::snprintf(portLine, sizeof(portLine), "puerto %s", colon + 1);
        }
        oled.setIdleLines("Movil: http://", ip, portLine);
    }
    oled.clear();
}
} // namespace

extern "C" void app_main(void) {
    // First of all, so the Wi-Fi monitor can replay the boot logs.
    RemoteConsole::init();
    if (!Network::connectOrConfigure()) {
        ESP_LOGW(kLogTag, "Sin WiFi: configura la red desde el portal del Access Point. "
                          "La consola a2b se activara cuando el ESP32 se conecte a una red.");
        return;
    }
    if (!TextInbox::init()) {
        ESP_LOGE(kLogTag, "No hay memoria para la cola de textos");
        return;
    }

    static ConsoleLineReader console;
    if (!console.init())
        return;

    static ConsoleView consoleView;
    static LedView ledView(initLeds());
    static LedView servoView(initServos(), "servos");
    static a2b::OledDisplay& oled = initOled();
    static a2b::CharacterView* const views[] = {&consoleView, &oled, &ledView, &servoView};

    static const a2b::UTF8 decoder{};
    // OCR text may contain symbols without a Braille pattern: skip them.
    static const a2b::BasicBrailleTranslator translator(true);
    static const a2b::JSONSerializer serializer{};
    static const a2b::TextToBraillePipeline pipeline(decoder, translator);
    static BraillePresenter presenter(views, std::size(views), CONFIG_A2B_CELL_INTERVAL_MS);
    static BrailleOutput output(pipeline, serializer, presenter);

    ServerDiscovery::init();
    RemoteConsole::start(CONFIG_A2B_REMOTE_CONSOLE_PORT, onRemoteLine);
    PcLink::start(onPcText, TextInbox::kMaxMessageBytes);
    xTaskCreate(consoleTask, "a2b_console", 4096, &console, 5, nullptr);
    ESP_LOGI(kLogTag, "Comprobando actualizaciones OTA en GitHub...");
    startOtaTask(nullptr);

    static TextInbox::Message message;
    unsigned shownServerVersion = ~0u;
    while (true) {
        // Only this task uses the views, so the OLED idle screen is drawn here.
        char serverAddress[32];
        const unsigned serverVersion = PcLink::serverAddress(serverAddress, sizeof(serverAddress));
        if (serverVersion != shownServerVersion) {
            shownServerVersion = serverVersion;
            showServerOnOled(oled, serverAddress);
        }
        if (!TextInbox::receive(message, pdMS_TO_TICKS(500)))
            continue;

        // Typed input is ignored while the text is shown. (Not
        // console.discardPending(): it would block on the UART lock held by
        // the console task while it waits for input.)
        TextInbox::setBusy(true);
        console.setMuted(true);
        PcLink::sendStatus("BUSY");
        output.show(message.text, message.length);
        console.setMuted(false);
        TextInbox::setBusy(false);
        PcLink::sendStatus("READY");
        consolePrintf("\na2b> ");
    }
}
