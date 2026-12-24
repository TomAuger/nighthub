#include "web_server/web_server.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <new>
#include <vector>

#include "cJSON.h"
#include "dev_secrets.h"
#include "esp_app_desc.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "network_manager/network_manager.h"
#include "ota/ota_manager.h"

namespace web_server {
namespace {

constexpr char kTag[] = "web";
constexpr size_t kChunkSize = 4096;
constexpr int kMaxTimeouts = 4;  // each is recv_wait_timeout seconds
constexpr char kBearer[] = "Bearer " DEV_OTA_TOKEN;

static_assert(sizeof(DEV_OTA_TOKEN) - 1 >= 32, "The update token is too short");

esp_err_t send_error(httpd_req_t *req, const char *http_status, const char *code, const char *message)
{
    char body[192];
    snprintf(body, sizeof(body), "{\"error\":{\"code\":\"%s\",\"message\":\"%s\"}}", code, message);
    httpd_resp_set_status(req, http_status);
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, body);
}

using JsonPtr = std::unique_ptr<cJSON, decltype(&cJSON_Delete)>;

esp_err_t send_json(httpd_req_t *req, const cJSON *json)
{
    std::unique_ptr<char, decltype(&cJSON_free)> body(cJSON_PrintUnformatted(json), cJSON_free);
    if (!body) {
        return send_error(req, "500 Internal Server Error", "out_of_memory", "Not enough memory");
    }
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_sendstr(req, body.get());
}

bool is_authorized(httpd_req_t *req)
{
    char header[sizeof(kBearer)] = {};
    if (httpd_req_get_hdr_value_len(req, "Authorization") != sizeof(kBearer) - 1 ||
        httpd_req_get_hdr_value_str(req, "Authorization", header, sizeof(header)) != ESP_OK) {
        return false;
    }
    // Compares every byte, so timing does not reveal how much was correct.
    unsigned char difference = 0;
    for (size_t i = 0; i < sizeof(kBearer) - 1; ++i) {
        difference |= static_cast<unsigned char>(header[i] ^ kBearer[i]);
    }
    return difference == 0;
}

esp_err_t handle_status(httpd_req_t *req)
{
    const esp_app_desc_t *app = esp_app_get_description();
    char build_id[17];
    for (size_t i = 0; i < 8; ++i) {
        snprintf(build_id + i * 2, 3, "%02x", app->app_elf_sha256[i]);
    }
    const network_manager::Status network = network_manager::get_status();

    JsonPtr json(cJSON_CreateObject(), cJSON_Delete);
    cJSON_AddStringToObject(json.get(), "version", app->version);
    cJSON_AddStringToObject(json.get(), "build_id", build_id);
    cJSON_AddBoolToObject(json.get(), "confirmed", !ota_manager::is_awaiting_confirmation());
    cJSON_AddStringToObject(json.get(), "partition", esp_ota_get_running_partition()->label);
    cJSON_AddNumberToObject(json.get(), "uptime_s", static_cast<double>(esp_timer_get_time() / 1000000));
    cJSON_AddNumberToObject(json.get(), "restart_reason", esp_reset_reason());
    cJSON_AddStringToObject(json.get(), "ip", network.ip);
    cJSON_AddStringToObject(json.get(), "hostname", network.hostname);
    cJSON_AddNumberToObject(json.get(), "rssi", network_manager::get_rssi());
    cJSON_AddNumberToObject(json.get(), "free_heap", esp_get_free_heap_size());

    return send_json(req, json.get());
}

// Fills the buffer unless the connection fails. Returns false on failure.
bool receive_exact(httpd_req_t *req, char *buffer, size_t size)
{
    size_t received = 0;
    int timeouts = 0;
    while (received < size) {
        const int result = httpd_req_recv(req, buffer + received, size - received);
        if (result == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts < kMaxTimeouts) {
            continue;
        }
        if (result <= 0) {
            return false;
        }
        received += result;
        timeouts = 0;
    }
    return true;
}

const char *to_string(network_manager::State state)
{
    switch (state) {
        case network_manager::State::Setup:      return "setup";
        case network_manager::State::Joining:    return "joining";
        case network_manager::State::JoinFailed: return "join_failed";
        case network_manager::State::Connecting: return "connecting";
        case network_manager::State::Connected:  return "connected";
    }
    return "";
}

const char *to_string(network_manager::JoinError error)
{
    switch (error) {
        case network_manager::JoinError::None:          return "";
        case network_manager::JoinError::WrongPassword: return "wrong_password";
        case network_manager::JoinError::NotFound:      return "not_found";
        case network_manager::JoinError::NoAddress:     return "no_address";
        case network_manager::JoinError::Other:         return "other";
    }
    return "";
}

esp_err_t send_not_in_setup(httpd_req_t *req)
{
    return send_error(req, "409 Conflict", "not_in_setup", "NightHub is not waiting for a network");
}

esp_err_t handle_root(httpd_req_t *req)
{
    if (!network_manager::get_status().setup_network_on) {
        httpd_resp_set_status(req, "302 Found");
        httpd_resp_set_hdr(req, "Location", "/api/v1/status");  // until the web app exists
        return httpd_resp_send(req, nullptr, 0);
    }
    network_manager::notify_setup_page_opened();
    extern const char page_start[] asm("_binary_setup_html_start");
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_sendstr(req, page_start);
}

// Phones request a known address to test for internet access. Redirecting it opens the setup page.
esp_err_t handle_not_found(httpd_req_t *req, httpd_err_code_t)
{
    if (!network_manager::get_status().setup_network_on || strncmp(req->uri, "/api/", 5) == 0) {
        return send_error(req, "404 Not Found", "not_found", "No such address");
    }
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", "http://192.168.4.1/");
    return httpd_resp_sendstr(req, "NightHub setup");  // iOS needs a body
}

esp_err_t handle_networks(httpd_req_t *req)
{
    std::vector<network_manager::Network> networks;
    const esp_err_t err = network_manager::scan(&networks);
    if (err == ESP_ERR_INVALID_STATE) {
        return send_not_in_setup(req);
    }
    if (err != ESP_OK) {
        return send_error(req, "503 Service Unavailable", "scan_failed", "Could not search for networks");
    }
    JsonPtr json(cJSON_CreateObject(), cJSON_Delete);
    cJSON *list = cJSON_AddArrayToObject(json.get(), "networks");
    for (const auto &network : networks) {
        cJSON *item = cJSON_CreateObject();
        cJSON_AddStringToObject(item, "ssid", network.ssid);
        cJSON_AddNumberToObject(item, "rssi", network.rssi);
        cJSON_AddBoolToObject(item, "secured", network.secured);
        cJSON_AddItemToArray(list, item);
    }
    return send_json(req, json.get());
}

esp_err_t handle_join(httpd_req_t *req)
{
    char body[512] = {};
    if (req->content_len == 0 || req->content_len >= sizeof(body)) {
        send_error(req, "400 Bad Request", "bad_request", "Request size is not valid");
        return ESP_FAIL;
    }
    if (!receive_exact(req, body, req->content_len)) {
        return ESP_FAIL;
    }
    JsonPtr json(cJSON_Parse(body), cJSON_Delete);
    memset(body, 0, sizeof(body));
    const char *ssid = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json.get(), "ssid"));
    const char *password = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json.get(), "password"));
    if (ssid == nullptr || password == nullptr) {
        return send_error(req, "400 Bad Request", "bad_request", "Network name and password are needed");
    }
    storage::WifiCredentials credentials = {};
    const size_t ssid_length = strlen(ssid);
    const size_t password_length = strlen(password);
    if (ssid_length == 0 || ssid_length >= sizeof(credentials.ssid)) {
        return send_error(req, "400 Bad Request", "bad_ssid", "The network name must be 1 to 32 characters");
    }
    if (password_length != 0 && (password_length < 8 || password_length >= sizeof(credentials.password))) {
        return send_error(req, "400 Bad Request", "bad_password", "Wi-Fi passwords have 8 to 63 characters");
    }
    memcpy(credentials.ssid, ssid, ssid_length);
    memcpy(credentials.password, password, password_length);
    const esp_err_t err = network_manager::request_join(credentials);
    if (err == ESP_ERR_INVALID_STATE) {
        return send_not_in_setup(req);
    }
    if (err != ESP_OK) {
        return send_error(req, "503 Service Unavailable", "busy", "NightHub is busy, please try again");
    }
    httpd_resp_set_status(req, "202 Accepted");
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, "{\"state\":\"joining\"}");
}

esp_err_t handle_setup_status(httpd_req_t *req)
{
    const network_manager::Status status = network_manager::get_status();
    if (!status.setup_network_on) {
        return send_not_in_setup(req);
    }
    JsonPtr json(cJSON_CreateObject(), cJSON_Delete);
    cJSON_AddStringToObject(json.get(), "state", to_string(status.state));
    cJSON_AddStringToObject(json.get(), "error", to_string(status.error));
    cJSON_AddStringToObject(json.get(), "ip", status.ip);
    cJSON_AddStringToObject(json.get(), "hostname", status.hostname);
    return send_json(req, json.get());
}

esp_err_t handle_ota(httpd_req_t *req)
{
    if (!is_authorized(req)) {
        return send_error(req, "401 Unauthorized", "unauthorized", "Missing or wrong update token");
    }
    if (ota_manager::is_awaiting_confirmation()) {
        return send_error(req, "409 Conflict", "busy", "The last update is not confirmed yet");
    }
    if (req->content_len < ota_manager::header_size() || req->content_len > ota_manager::max_image_size()) {
        send_error(req, "400 Bad Request", "bad_size", "Firmware size is not valid");
        return ESP_FAIL;  // closes the connection
    }
    std::unique_ptr<char[]> buffer(new (std::nothrow) char[kChunkSize]);
    if (!buffer) {
        return send_error(req, "500 Internal Server Error", "out_of_memory", "Not enough memory");
    }
    if (ota_manager::begin() != ESP_OK) {
        return send_error(req, "500 Internal Server Error", "ota_failed", "Could not start the update");
    }

    size_t remaining = req->content_len;
    while (remaining > 0) {
        const size_t size = std::min(remaining, kChunkSize);
        if (!receive_exact(req, buffer.get(), size)) {
            ESP_LOGW(kTag, "Update upload was interrupted");
            ota_manager::abort();
            return ESP_FAIL;
        }
        remaining -= size;
        const esp_err_t err = ota_manager::write(buffer.get(), size);
        if (err != ESP_OK) {
            ota_manager::abort();
            return send_error(req, "422 Unprocessable Content", "bad_image", esp_err_to_name(err));
        }
    }

    const esp_err_t err = ota_manager::finish();
    if (err != ESP_OK) {
        return send_error(req, "422 Unprocessable Content", "bad_image", esp_err_to_name(err));
    }
    httpd_resp_set_type(req, "application/json");
    httpd_resp_sendstr(req, "{\"result\":\"restarting\"}");
    ota_manager::restart_soon();
    return ESP_OK;
}

}  // namespace

esp_err_t start()
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.stack_size = 8192;
    config.lru_purge_enable = true;

    httpd_handle_t server = nullptr;
    esp_err_t err = httpd_start(&server, &config);
    if (err != ESP_OK) {
        return err;
    }
    const httpd_uri_t handlers[] = {
        {.uri = "/", .method = HTTP_GET, .handler = handle_root, .user_ctx = nullptr},
        {.uri = "/api/v1/status", .method = HTTP_GET, .handler = handle_status, .user_ctx = nullptr},
        {.uri = "/api/v1/ota", .method = HTTP_POST, .handler = handle_ota, .user_ctx = nullptr},
        {.uri = "/api/v1/setup/networks", .method = HTTP_GET, .handler = handle_networks, .user_ctx = nullptr},
        {.uri = "/api/v1/setup/join", .method = HTTP_POST, .handler = handle_join, .user_ctx = nullptr},
        {.uri = "/api/v1/setup/status", .method = HTTP_GET, .handler = handle_setup_status, .user_ctx = nullptr},
    };
    for (const auto &handler : handlers) {
        err = httpd_register_uri_handler(server, &handler);
        if (err != ESP_OK) {
            return err;
        }
    }
    return httpd_register_err_handler(server, HTTPD_404_NOT_FOUND, handle_not_found);
}

}  // namespace web_server
