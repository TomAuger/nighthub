#include "storage/storage.h"

#include "esp_log.h"
#include "nvs_flash.h"
#include "nvs_handle.hpp"

namespace storage {
namespace {

constexpr char kTag[] = "storage";
constexpr char kWifi[] = "wifi";
constexpr char kSsid[] = "ssid";
constexpr char kPassword[] = "password";

}  // namespace

esp_err_t init()
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(kTag, "Settings storage is unreadable, resetting it");
        err = nvs_flash_erase();
        if (err == ESP_OK) {
            err = nvs_flash_init();
        }
    }
    return err;
}

esp_err_t load_wifi(WifiCredentials *out)
{
    esp_err_t err;
    // Read-write, so that a missing namespace is created instead of being an error.
    auto handle = nvs::open_nvs_handle(kWifi, NVS_READWRITE, &err);
    if (err == ESP_OK) {
        err = handle->get_string(kSsid, out->ssid, sizeof(out->ssid));
    }
    if (err == ESP_OK) {
        err = handle->get_string(kPassword, out->password, sizeof(out->password));
    }
    if (err == ESP_OK && out->ssid[0] == '\0') {
        err = ESP_ERR_NVS_NOT_FOUND;
    }
    return err;
}

esp_err_t save_wifi(const WifiCredentials &credentials)
{
    esp_err_t err;
    auto handle = nvs::open_nvs_handle(kWifi, NVS_READWRITE, &err);
    if (err == ESP_OK) {
        err = handle->set_string(kSsid, credentials.ssid);
    }
    if (err == ESP_OK) {
        err = handle->set_string(kPassword, credentials.password);
    }
    return err == ESP_OK ? handle->commit() : err;
}

esp_err_t clear_wifi()
{
    esp_err_t err;
    auto handle = nvs::open_nvs_handle(kWifi, NVS_READWRITE, &err);
    if (err == ESP_OK) {
        err = handle->erase_all();
    }
    return err == ESP_OK ? handle->commit() : err;
}

}  // namespace storage
