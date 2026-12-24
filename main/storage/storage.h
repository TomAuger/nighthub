// Saved settings (NVS). Values keep their contents without power.
#pragma once

#include "esp_err.h"

namespace storage {

struct WifiCredentials {
    char ssid[33];
    char password[64];
};

esp_err_t init();

// ESP_ERR_NVS_NOT_FOUND if the device is not paired.
esp_err_t load_wifi(WifiCredentials *out);
esp_err_t save_wifi(const WifiCredentials &credentials);
esp_err_t clear_wifi();

}  // namespace storage
