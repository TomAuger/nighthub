#include "reset_button/reset_button.h"

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ota/ota_manager.h"
#include "storage/storage.h"

namespace reset_button {
namespace {

constexpr char kTag[] = "reset";
constexpr gpio_num_t kPin = GPIO_NUM_0;  // BOOT, low when pressed
constexpr TickType_t kPoll = pdMS_TO_TICKS(50);
constexpr TickType_t kHold = pdMS_TO_TICKS(10000);

void button_task(void *)
{
    TickType_t held = 0;
    while (true) {
        vTaskDelay(kPoll);
        held = gpio_get_level(kPin) == 0 ? held + kPoll : 0;
        if (held >= kHold && !ota_manager::is_active()) {
            ESP_LOGW(kTag, "BOOT held: forgetting the Wi-Fi network");
            const esp_err_t err = storage::clear_wifi();
            if (err != ESP_OK) {
                ESP_LOGE(kTag, "Could not clear Wi-Fi settings: %s", esp_err_to_name(err));
                held = 0;
                continue;
            }
            esp_restart();
        }
    }
}

}  // namespace

esp_err_t start()
{
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << kPin,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    const esp_err_t err = gpio_config(&config);
    if (err != ESP_OK) {
        return err;
    }
    return xTaskCreate(button_task, "reset_button", 3072, nullptr, 2, nullptr) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}

}  // namespace reset_button
