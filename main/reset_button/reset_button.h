// Hold the BOOT button for 10 seconds to forget the Wi-Fi network and start setup again.
#pragma once

#include "esp_err.h"

namespace reset_button {

esp_err_t start();

}  // namespace reset_button
