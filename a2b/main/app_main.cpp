#include <cstddef>
#include "esp_app_desc.h"
#include "esp_log.h"
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "encoding/UTF8.hpp"
#include "pipeline/TextToBraillePipeline.hpp"
#include "serialization/JSONSerializer.hpp"
#include "translation/BasicBrailleTranslator.hpp"
#include "BrailleOutput.hpp"
#include "BraillePresenter.hpp"
#include "ConsoleLineReader.hpp"
#include "ConsoleOutput.hpp"
#include "Displays.hpp"
#include "Network.hpp"
#include "PcLink.hpp"
#include "PowerSaver.hpp"
#include "RemoteConsole.hpp"
#include "ServerDiscovery.hpp"
#include "ota_handler.hpp"
#include "TextInbox.hpp"
#include "ThingsBoardLink.hpp"

namespace {
constexpr char kLogTag[] = "a2b";
static_assert(BrailleOutput::kMaxTextBytes >= TextInbox::kMaxMessageBytes, "BrailleOutput must fit any queued text");
static_assert(LineEditor::kMaxBytes <= TextInbox::kMaxMessageBytes, "a typed line must fit in the inbox");

ConsoleLineReader s_console;

void consoleTask(void*) {
    while (true) {
        consolePrintf("\na2b> ");
        const char* line = nullptr;
        std::size_t length = 0;
        s_console.readLine(line, length);
        TextInbox::submit(TextInbox::Source::Console, line, length, pdMS_TO_TICKS(100));
    }
}

void onRemoteLine(const char* line, std::size_t length) {
    TextInbox::submit(TextInbox::Source::RemoteConsole, line, length, pdMS_TO_TICKS(100));
}

void onPcText(const char* text, std::size_t length) {
    TextInbox::submit(TextInbox::Source::PcServer, text, length, 0);
}

void onThingsBoardText(const char* text, std::size_t length) {
    TextInbox::submit(TextInbox::Source::ThingsBoard, text, length, pdMS_TO_TICKS(1000));
}

void onFirmwareUrl(const char* url) {
    PowerSaver::keepAwake(true);
    if (!OtaHandler::update(url))
        ESP_LOGI(kLogTag, "Se sigue con la version %s", esp_app_get_description()->version);
    PowerSaver::keepAwake(false);
}

void setShowing(bool showing) {
    TextInbox::setBusy(showing);
    s_console.setMuted(showing);
    PcLink::sendStatus(showing ? "BUSY" : "READY");
}

bool updatePowerSaving(bool displaysOff) {
    if (!displaysOff && PowerSaver::idleTimeoutElapsed()) {
        Displays::sleep();
        if (PowerSaver::sleep())
            return true;
        Displays::showIdleScreen();
        return false;
    }
    if (displaysOff && !PowerSaver::isAsleep()) {
        Displays::showIdleScreen();
        return false;
    }
    return displaysOff;
}
}

extern "C" void app_main(void) {
    RemoteConsole::init();
    ESP_LOGI(kLogTag, "Anything to Braille, version %s", esp_app_get_description()->version);
    if (!Network::connectOrConfigure()) {
        ESP_LOGW(kLogTag, "Sin WiFi: configura la red desde el portal del Access Point. "
                          "La consola a2b se activara cuando el ESP32 se conecte a una red.");
        return;
    }
    if (!TextInbox::init()) {
        ESP_LOGE(kLogTag, "No hay memoria para la cola de textos");
        return;
    }
    if (!s_console.init())
        return;
    s_console.setOnByte(PowerSaver::activity);
    if (!PowerSaver::init(CONFIG_A2B_SLEEP_TIMEOUT_S * 1000u))
        ESP_LOGW(kLogTag, "Sin ahorro de energia: la placa no dormira");

    Displays::init();
    static const a2b::UTF8 decoder{};
    static const a2b::BasicBrailleTranslator translator(true);
    static const a2b::JSONSerializer serializer{};
    static const a2b::TextToBraillePipeline pipeline(decoder, translator);
    static BraillePresenter presenter(Displays::views(), Displays::viewCount(), CONFIG_A2B_CELL_INTERVAL_MS);
    static BrailleOutput output(pipeline, serializer, presenter);

    ServerDiscovery::init();
    RemoteConsole::start(CONFIG_A2B_REMOTE_CONSOLE_PORT, onRemoteLine);
    PcLink::start(onPcText, TextInbox::kMaxMessageBytes, CONFIG_A2B_WS_URI);
    const ThingsBoardLink::Config thingsBoard = {
        .server = CONFIG_A2B_TB_SERVER,
        .token = CONFIG_A2B_TB_TOKEN,
        .textAttribute = CONFIG_A2B_TB_ATTRIBUTE,
        .firmwareAttribute = CONFIG_A2B_TB_OTA_ATTRIBUTE,
        .maxTextBytes = TextInbox::kMaxMessageBytes,
    };
    ThingsBoardLink::start(thingsBoard, onThingsBoardText, onFirmwareUrl);
    xTaskCreate(consoleTask, "a2b_console", 4096, nullptr, 5, nullptr);

    static TextInbox::Message message;
    unsigned shownServerVersion = ~0u;
    bool displaysOff = false;
    while (true) {
        displaysOff = updatePowerSaving(displaysOff);

        char serverAddress[32];
        const unsigned serverVersion = PcLink::serverAddress(serverAddress, sizeof(serverAddress));
        if (serverVersion != shownServerVersion) {
            shownServerVersion = serverVersion;
            Displays::setServerAddress(serverAddress, !displaysOff);
        }
        if (!TextInbox::receive(message, pdMS_TO_TICKS(500)))
            continue;
        PowerSaver::activity();
        displaysOff = false;

        setShowing(true);
        output.show(message.text, message.length);
        setShowing(false);
        PowerSaver::activity();
        consolePrintf("\na2b> ");
    }
}
