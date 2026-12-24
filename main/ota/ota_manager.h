// Installs new firmware and rolls back if it does not work.
// ESP-IDF checks the signature in finish(), before the new firmware can be selected.
#pragma once

#include <cstddef>

#include "esp_err.h"

namespace ota_manager {

// True on the first boot of new firmware, until confirm() is called.
bool is_awaiting_confirmation();
void confirm();
[[noreturn]] void roll_back();

bool is_active();
size_t max_image_size();

// Bytes needed in the first write() so the image can be identified.
size_t header_size();

// One update at a time, from one task: begin, write..., then finish or abort.
esp_err_t begin();
esp_err_t write(const void *data, size_t size);
esp_err_t finish();
void abort();
void restart_soon();

}  // namespace ota_manager
