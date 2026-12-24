// Owns Wi-Fi: pairing through a setup network, then staying connected.
//
// Not paired: runs the setup network and waits for request_join().
// Paired:     connects, and keeps retrying if the network goes away.
//
// All state changes happen in the ESP-IDF event task. These functions are safe to
// call from any task.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "esp_err.h"
#include "storage/storage.h"

namespace network_manager {

enum class State : uint8_t {
    Setup,       // setup network is on, waiting for a choice
    Joining,     // trying the submitted network
    JoinFailed,  // setup network is still on, the user can try again
    Connecting,  // paired, not connected
    Connected,
};

enum class JoinError : uint8_t { None, WrongPassword, NotFound, NoAddress, Other };

struct Status {
    State state;
    JoinError error;
    bool setup_network_on;
    char ip[16];
    char hostname[65];  // without ".local"; may have a number added, such as nighthub-2
};

struct Network {
    char ssid[33];
    int8_t rssi;
    bool secured;
};

esp_err_t start();
Status get_status();
int get_rssi();

// Blocks for a few seconds. Only possible while waiting for a choice.
esp_err_t scan(std::vector<Network> *out);

// Starts connecting. The credentials are saved only if it works.
esp_err_t request_join(const storage::WifiCredentials &credentials);

// Lets the LED show that the user has reached the setup page.
void notify_setup_page_opened();

// Waits until the device can be reached: connected, or running its setup network.
bool wait_until_reachable(uint32_t timeout_ms);

}  // namespace network_manager
