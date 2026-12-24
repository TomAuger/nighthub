// The only module that touches FastLED. Other modules ask it to show a status.
//
// What is shown, highest priority first:
//   1. The override: a firmware update or a critical error
//   2. A flash, for a short time
//   3. The network status
#pragma once

#include <cstdint>

#include "esp_err.h"

namespace led_manager {

enum class Status : uint8_t {
    Off,
    // Blue: not on a network yet
    SetupWaiting,    // slow flash: waiting for a phone
    SetupPhone,      // quick flash: a phone has joined, the page is not open yet
    SetupInput,      // smooth pulse: the page is open, waiting for the user
    SetupJoining,    // fast blue and white: trying the chosen network
    Reconnecting,    // dim slow pulse: paired, but the network is not available
    // Green
    Online,          // steady, very dim
    // Overrides
    Updating,        // purple pulse
    CriticalError,   // red flash
};

enum class Flash : uint8_t {
    Success,        // three green flashes
    Failure,        // three red flashes
    WrongPassword,  // two orange flashes: wrong password for the setup network
};

esp_err_t start();
void set_network_status(Status status);
void set_override(Status status);  // Status::Off removes it
void flash(Flash flash);

}  // namespace led_manager
