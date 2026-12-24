// Local HTTP server.
//   GET  /api/v1/status          Device status. No login needed.
//   POST /api/v1/ota             Signed firmware image. Needs "Authorization: Bearer <token>".
// Only while the setup network is on:
//   GET  /                       Setup page. Other addresses redirect here.
//   GET  /api/v1/setup/networks  Nearby Wi-Fi networks.
//   POST /api/v1/setup/join      {"ssid": "...", "password": "..."}
//   GET  /api/v1/setup/status    Progress of the join.
#pragma once

#include "esp_err.h"

namespace web_server {

esp_err_t start();

}  // namespace web_server
