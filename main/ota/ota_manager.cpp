#include "ota/ota_manager.h"

#include <atomic>
#include <cstring>

#include "esp_app_desc.h"
#include "esp_app_format.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "led_manager/led_manager.h"

namespace ota_manager {
namespace {

constexpr char kTag[] = "ota";
constexpr size_t kDescOffset = sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t);

esp_ota_handle_t s_handle;
const esp_partition_t *s_target;
std::atomic<bool> s_active;
bool s_header_checked;

// Refuses firmware that is not a NightHub build, before anything is written.
esp_err_t check_header(const void *data, size_t size)
{
    if (size < header_size()) {
        return ESP_ERR_INVALID_SIZE;
    }
    esp_app_desc_t incoming;
    memcpy(&incoming, static_cast<const uint8_t *>(data) + kDescOffset, sizeof(incoming));
    if (incoming.magic_word != ESP_APP_DESC_MAGIC_WORD ||
        strncmp(incoming.project_name, esp_app_get_description()->project_name, sizeof(incoming.project_name)) != 0) {
        ESP_LOGE(kTag, "Not a NightHub firmware image");
        return ESP_ERR_OTA_VALIDATE_FAILED;
    }
    ESP_LOGI(kTag, "Receiving version %.32s", incoming.version);
    return ESP_OK;
}

}  // namespace

bool is_awaiting_confirmation()
{
    esp_ota_img_states_t state;
    return esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK &&
           state == ESP_OTA_IMG_PENDING_VERIFY;
}

void confirm()
{
    ESP_ERROR_CHECK(esp_ota_mark_app_valid_cancel_rollback());
    ESP_LOGI(kTag, "New firmware confirmed");
}

void roll_back()
{
    ESP_LOGE(kTag, "New firmware failed its health check, going back to the previous version");
    esp_ota_mark_app_invalid_rollback_and_reboot();
    // Only reached if there is nothing to go back to.
    esp_restart();
}

size_t header_size() { return kDescOffset + sizeof(esp_app_desc_t); }

bool is_active() { return s_active; }

size_t max_image_size()
{
    const esp_partition_t *target = esp_ota_get_next_update_partition(nullptr);
    return target != nullptr ? target->size : 0;
}

esp_err_t begin()
{
    if (s_active) {
        return ESP_ERR_INVALID_STATE;
    }
    s_target = esp_ota_get_next_update_partition(nullptr);
    if (s_target == nullptr) {
        return ESP_ERR_NOT_FOUND;
    }
    const esp_err_t err = esp_ota_begin(s_target, OTA_WITH_SEQUENTIAL_WRITES, &s_handle);
    if (err != ESP_OK) {
        return err;
    }
    s_active = true;
    s_header_checked = false;
    led_manager::set_override(led_manager::Status::Updating);
    return ESP_OK;
}

esp_err_t write(const void *data, size_t size)
{
    if (!s_active) {
        return ESP_ERR_INVALID_STATE;
    }
    if (!s_header_checked) {
        const esp_err_t err = check_header(data, size);
        if (err != ESP_OK) {
            return err;
        }
        s_header_checked = true;
    }
    return esp_ota_write(s_handle, data, size);
}

esp_err_t finish()
{
    if (!s_active) {
        return ESP_ERR_INVALID_STATE;
    }
    esp_err_t err = esp_ota_end(s_handle);  // checks integrity and signature, and frees the handle
    s_active = false;
    if (err == ESP_OK) {
        err = esp_ota_set_boot_partition(s_target);
    }
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "Update refused: %s", esp_err_to_name(err));
        led_manager::set_override(led_manager::Status::Off);
        led_manager::flash(led_manager::Flash::Failure);
    }
    return err;
}

void abort()
{
    if (!s_active) {
        return;
    }
    esp_ota_abort(s_handle);
    s_active = false;
    led_manager::set_override(led_manager::Status::Off);
    led_manager::flash(led_manager::Flash::Failure);
}

void restart_soon()
{
    esp_timer_handle_t timer;
    const esp_timer_create_args_t args = {
        .callback = [](void *) { esp_restart(); },
        .arg = nullptr,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "restart",
        .skip_unhandled_events = true,
    };
    ESP_ERROR_CHECK(esp_timer_create(&args, &timer));
    ESP_ERROR_CHECK(esp_timer_start_once(timer, 1500 * 1000));
}

}  // namespace ota_manager
