#include "PowerSaver.hpp"

#include "driver/uart.h"
#include "esp_log.h"
#include "esp_pm.h"
#include "esp_sleep.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#if !CONFIG_PM_ENABLE || !CONFIG_FREERTOS_USE_TICKLESS_IDLE || !CONFIG_PM_LIGHT_SLEEP_CALLBACKS
#error "PowerSaver needs CONFIG_PM_ENABLE, CONFIG_FREERTOS_USE_TICKLESS_IDLE and CONFIG_PM_LIGHT_SLEEP_CALLBACKS"
#endif

namespace {
constexpr char kLogTag[] = "power";
constexpr uart_port_t kConsolePort = static_cast<uart_port_t>(CONFIG_ESP_CONSOLE_UART_NUM);
// RX edges needed to wake up; a single key press has more than this.
constexpr int kUartWakeupEdges = 3;

// Held while awake: it forbids light sleep.
esp_pm_lock_handle_t s_awakeLock = nullptr;
// Protects the state below and keeps the lock acquire/release paired. Created
// last in init(): while it is null (not started, or init() failed) every
// function does nothing and the board never sleeps.
SemaphoreHandle_t s_mutex = nullptr;
bool s_asleep = false;
bool s_keepAwake = false;
TickType_t s_lastActivity = 0;
TickType_t s_idleTimeout = 0;

// Woken up from the light sleep callback when the UART woke the board up.
TaskHandle_t s_wakeTask = nullptr;
// True once the current UART wake-up has been reported (see below).
bool s_uartWakeReported = false;

// Runs in the IDLE task after every pass of the automatic light sleep, inside
// the power management critical section: it can only notify a task.
//
// It also runs when the board did not really sleep (sleptUs == 0: too little
// idle time) or the sleep was rejected (e.g. by Wi-Fi). In both cases the
// wake-up cause register still holds the cause of the last real wake-up, so
// a UART cause is reported only once, until another cause shows up.
esp_err_t onLightSleepExit(int64_t sleptUs, void*) {
    if (sleptUs <= 0)
        return ESP_OK;
    if (esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_UART) {
        s_uartWakeReported = false;
        return ESP_OK;
    }
    if (s_uartWakeReported || s_wakeTask == nullptr)
        return ESP_OK;
    s_uartWakeReported = true;
    BaseType_t higherPriorityTaskWoken = pdFALSE;
    vTaskNotifyGiveFromISR(s_wakeTask, &higherPriorityTaskWoken);
    return ESP_OK;
}

// Takes the awake lock as soon as possible after a UART wake-up, so the rest
// of what is typed is received (otherwise the board would fall asleep again
// between key presses and lose them).
void wakeTask(void*) {
    while (true) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        PowerSaver::activity();
    }
}

// Call with s_mutex held.
bool idleTimeoutElapsedLocked() {
    return !s_asleep && !s_keepAwake && xTaskGetTickCount() - s_lastActivity >= s_idleTimeout;
}
} // namespace

namespace PowerSaver {

bool init(std::uint32_t idleTimeoutMs) {
    if (s_mutex != nullptr)
        return true;
    // If anything below fails, the awake lock (if created) stays acquired, so
    // light sleep is never allowed.
    esp_err_t result = ESP_OK;
    if (s_awakeLock == nullptr) {
        result = esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP, 0, "a2b_awake", &s_awakeLock);
        if (result == ESP_OK)
            result = esp_pm_lock_acquire(s_awakeLock);
        if (result != ESP_OK) {
            ESP_LOGE(kLogTag, "No se pudo crear el lock de energia (%s)", esp_err_to_name(result));
            return false;
        }
    }

    // Same frequency awake and idle: the console UART is clocked from APB, so
    // a lower frequency would break its baud rate.
    esp_pm_config_t config = {};
    config.max_freq_mhz = CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ;
    config.min_freq_mhz = CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ;
    config.light_sleep_enable = true;
    result = esp_pm_configure(&config);
    if (result != ESP_OK) {
        ESP_LOGE(kLogTag, "No se pudo activar el light sleep (%s)", esp_err_to_name(result));
        return false;
    }

    // 4 KB: activity() logs, and the log is also copied to the Wi-Fi monitor.
    if (s_wakeTask == nullptr && xTaskCreate(wakeTask, "a2b_wake", 4096, nullptr, 10, &s_wakeTask) != pdPASS) {
        ESP_LOGE(kLogTag, "No se pudo crear la tarea de despertar");
        return false;
    }
    esp_pm_sleep_cbs_register_config_t callbacks = {};
    callbacks.exit_cb = onLightSleepExit;
    result = esp_pm_light_sleep_register_cbs(&callbacks);
    if (result == ESP_OK)
        result = uart_set_wakeup_threshold(kConsolePort, kUartWakeupEdges);
    if (result == ESP_OK)
        result = esp_sleep_enable_uart_wakeup(kConsolePort);
    if (result != ESP_OK)
        ESP_LOGW(kLogTag, "El monitor serie no podra despertar la placa (%s)", esp_err_to_name(result));

    SemaphoreHandle_t mutex = xSemaphoreCreateMutex();
    if (mutex == nullptr) {
        ESP_LOGE(kLogTag, "Sin memoria para el ahorro de energia");
        return false;
    }
    s_idleTimeout = pdMS_TO_TICKS(idleTimeoutMs);
    s_lastActivity = xTaskGetTickCount();
    s_mutex = mutex; // enabled from here on

    ESP_LOGI(kLogTag, "Ahorro de energia tras %u s sin actividad", static_cast<unsigned>(idleTimeoutMs / 1000));
    return true;
}

void activity() {
    if (s_mutex == nullptr)
        return;
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    s_lastActivity = xTaskGetTickCount();
    const bool wakeUp = s_asleep;
    if (wakeUp) {
        esp_pm_lock_acquire(s_awakeLock);
        s_asleep = false;
    }
    xSemaphoreGive(s_mutex);
    if (wakeUp)
        ESP_LOGI(kLogTag, "Actividad: la placa se despierta");
}

void keepAwake(bool on) {
    activity(); // wakes up if needed and restarts the idle count
    if (s_mutex == nullptr)
        return;
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    s_keepAwake = on;
    s_lastActivity = xTaskGetTickCount();
    xSemaphoreGive(s_mutex);
}

bool idleTimeoutElapsed() {
    if (s_mutex == nullptr)
        return false;
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    const bool elapsed = idleTimeoutElapsedLocked();
    xSemaphoreGive(s_mutex);
    return elapsed;
}

bool sleep() {
    if (s_mutex == nullptr)
        return false;
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    const bool canSleep = idleTimeoutElapsedLocked();
    if (canSleep) {
        // Logged before releasing the lock so the message gets out in full.
        ESP_LOGI(kLogTag, "Sin actividad: light sleep hasta recibir un texto o una tecla");
        uart_wait_tx_done(kConsolePort, pdMS_TO_TICKS(100));
        s_asleep = true;
        esp_pm_lock_release(s_awakeLock);
    }
    xSemaphoreGive(s_mutex);
    return canSleep;
}

bool isAsleep() {
    if (s_mutex == nullptr)
        return false;
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    const bool asleep = s_asleep;
    xSemaphoreGive(s_mutex);
    return asleep;
}

}
