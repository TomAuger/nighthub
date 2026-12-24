#include "esp_app_desc.h"
#include "esp_log.h"
#include "led_manager/led_manager.h"
#include "network_manager/network_manager.h"
#include "ota/ota_manager.h"
#include "reset_button/reset_button.h"
#include "sdkconfig.h"
#include "storage/storage.h"
#include "web_server/web_server.h"

namespace {

constexpr char kTag[] = "app";
constexpr uint32_t kHealthCheckMs = 60000;

}  // namespace

extern "C" void app_main()
{
    ESP_LOGI(kTag, "NightHub %s", esp_app_get_description()->version);
    const bool is_new_firmware = ota_manager::is_awaiting_confirmation();

    ESP_ERROR_CHECK(storage::init());
    ESP_ERROR_CHECK(led_manager::start());
    if (is_new_firmware) {
        led_manager::set_override(led_manager::Status::Updating);
    }

    ESP_ERROR_CHECK(reset_button::start());

    const esp_err_t network = network_manager::start();
    if (network != ESP_OK) {
        ESP_LOGE(kTag, "Network did not start: %s", esp_err_to_name(network));
    }
    const esp_err_t server = web_server::start();
    if (server != ESP_OK) {
        ESP_LOGE(kTag, "Web server did not start: %s", esp_err_to_name(server));
    }

    if (is_new_firmware) {
        // New firmware must be reachable, or it could never be updated again.
        bool healthy = network == ESP_OK && server == ESP_OK && network_manager::wait_until_reachable(kHealthCheckMs);
#if CONFIG_NIGHTHUB_TEST_FAIL_HEALTH_CHECK
        ESP_LOGW(kTag, "TEST BUILD: failing the health check on purpose");
        healthy = false;
#endif
        if (!healthy) {
            ota_manager::roll_back();
        }
        ota_manager::confirm();
        led_manager::set_override(led_manager::Status::Off);
        led_manager::flash(led_manager::Flash::Success);
    }
}
