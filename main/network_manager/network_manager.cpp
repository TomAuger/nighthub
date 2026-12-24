#include "network_manager/network_manager.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <mutex>

#include "dns_server.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "led_manager/led_manager.h"
#include "mdns.h"
#include "nvs.h"

ESP_EVENT_DEFINE_BASE(NETWORK_EVENT);

namespace network_manager {
namespace {

using LedStatus = led_manager::Status;

constexpr char kTag[] = "network";
constexpr EventBits_t kReachableBit = BIT0;
constexpr uint32_t kFirstRetryMs = 1000;
constexpr uint32_t kMaxRetryMs = 30000;
constexpr uint32_t kJoinTimeoutMs = 25000;
constexpr int kJoinAttempts = 3;
constexpr uint32_t kSetupLingerMs = 30000;  // lets the phone show the result
// Deliberately simple, and the same on every device: the setup network only exists while
// the device is unpaired. WPA3 keeps what phones send private from others who know it.
constexpr char kSetupPassword[] = "nighthub";
constexpr char kHostname[] = "nighthub";
constexpr char kSetupUrl[] = "http://192.168.4.1";
constexpr wifi_mode_t kSetupMode = WIFI_MODE_APSTA;

enum Event : int32_t { kJoinRequested, kJoinTimeout, kRetry, kCloseSetup, kPageOpened };

std::mutex s_mutex;  // guards s_status
Status s_status;
std::mutex s_scan_mutex;

EventGroupHandle_t s_events;
esp_netif_t *s_station;
esp_netif_t *s_access_point;
esp_timer_handle_t s_retry_timer;
esp_timer_handle_t s_join_timer;
esp_timer_handle_t s_close_timer;

// Only used in the event task.
dns_server_handle_t s_dns;
storage::WifiCredentials s_pending;
int s_attempts_left;
uint32_t s_retry_ms = kFirstRetryMs;
bool s_got_link;
int s_phones;
bool s_page_open;

State state()
{
    std::lock_guard lock(s_mutex);
    return s_status.state;
}

void set_state(State state, JoinError error = JoinError::None)
{
    std::lock_guard lock(s_mutex);
    s_status.state = state;
    s_status.error = error;
}

// Shows how far the user has got with pairing.
void update_setup_led()
{
    LedStatus status = LedStatus::SetupWaiting;
    if (state() == State::Joining) {
        status = LedStatus::SetupJoining;
    } else if (s_phones > 0) {
        status = s_page_open ? LedStatus::SetupInput : LedStatus::SetupPhone;
    }
    led_manager::set_network_status(status);
}

bool is_in_setup()
{
    const State current = state();
    return current == State::Setup || current == State::Joining || current == State::JoinFailed;
}

void post(Event event) { esp_event_post(NETWORK_EVENT, event, nullptr, 0, pdMS_TO_TICKS(100)); }

void start_timer(esp_timer_handle_t timer, uint32_t ms)
{
    esp_timer_stop(timer);
    ESP_ERROR_CHECK(esp_timer_start_once(timer, ms * 1000ULL));
}

esp_err_t apply_station_config(const storage::WifiCredentials &credentials)
{
    wifi_config_t config = {};
    memcpy(config.sta.ssid, credentials.ssid, strnlen(credentials.ssid, sizeof(config.sta.ssid)));
    memcpy(config.sta.password, credentials.password, strnlen(credentials.password, sizeof(config.sta.password)));
    config.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;  // picks the strongest access point
    return esp_wifi_set_config(WIFI_IF_STA, &config);
}

JoinError to_join_error(uint8_t reason)
{
    switch (reason) {
        case WIFI_REASON_NO_AP_FOUND:
        case WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY:
        case WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD:
            return JoinError::NotFound;
        case WIFI_REASON_AUTH_EXPIRE:
        case WIFI_REASON_MIC_FAILURE:
        case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
        case WIFI_REASON_AUTH_FAIL:
        case WIFI_REASON_HANDSHAKE_TIMEOUT:
            return JoinError::WrongPassword;
        default:
            return JoinError::Other;
    }
}

void fail_join(JoinError error)
{
    ESP_LOGW(kTag, "Could not join the network (error %d)", static_cast<int>(error));
    esp_timer_stop(s_join_timer);
    s_pending = {};
    set_state(State::JoinFailed, error);
    esp_wifi_disconnect();
    update_setup_led();
    led_manager::flash(led_manager::Flash::Failure);
}

void close_setup_network()
{
    if (s_dns != nullptr) {
        stop_dns_server(s_dns);
        s_dns = nullptr;
    }
    esp_wifi_set_mode(WIFI_MODE_STA);
    std::lock_guard lock(s_mutex);
    s_status.setup_network_on = false;
}

void on_network_event(void *, esp_event_base_t, int32_t id, void *data)
{
    switch (id) {
        case kJoinRequested: {
            const State current = state();
            if (current != State::Setup && current != State::JoinFailed) {
                return;
            }
            s_pending = *static_cast<storage::WifiCredentials *>(data);
            s_attempts_left = kJoinAttempts;
            s_got_link = false;
            set_state(State::Joining);
            update_setup_led();
            if (apply_station_config(s_pending) != ESP_OK || esp_wifi_connect() != ESP_OK) {
                fail_join(JoinError::Other);
                return;
            }
            start_timer(s_join_timer, kJoinTimeoutMs);
            break;
        }
        case kJoinTimeout:
            if (state() == State::Joining) {
                fail_join(s_got_link ? JoinError::NoAddress : JoinError::Other);
            }
            break;
        case kRetry:
            if (state() == State::Connecting) {
                esp_wifi_connect();
            }
            break;
        case kCloseSetup:
            close_setup_network();
            break;
        case kPageOpened:
            s_page_open = true;
            if (is_in_setup()) {
                update_setup_led();
            }
            break;
    }
}

void on_disconnected(uint8_t reason)
{
    switch (state()) {
        case State::Joining:
            if (--s_attempts_left > 0) {
                esp_wifi_connect();
            } else {
                fail_join(to_join_error(reason));
            }
            break;
        case State::Connected:
            xEventGroupClearBits(s_events, kReachableBit);
            set_state(State::Connecting);
            led_manager::set_network_status(LedStatus::Reconnecting);
            [[fallthrough]];
        case State::Connecting:
            ESP_LOGW(kTag, "Disconnected (reason %d), retrying in %lu ms", reason,
                     static_cast<unsigned long>(s_retry_ms));
            start_timer(s_retry_timer, s_retry_ms);
            s_retry_ms = std::min(s_retry_ms * 2, kMaxRetryMs);
            break;
        default:
            break;
    }
}

void on_wifi_event(void *, esp_event_base_t, int32_t id, void *data)
{
    if (id == WIFI_EVENT_STA_START && state() == State::Connecting) {
        led_manager::set_network_status(LedStatus::Reconnecting);
        esp_wifi_connect();
    } else if (id == WIFI_EVENT_STA_CONNECTED) {
        s_got_link = true;
    } else if (id == WIFI_EVENT_STA_DISCONNECTED) {
        on_disconnected(static_cast<wifi_event_sta_disconnected_t *>(data)->reason);
    } else if (id == WIFI_EVENT_AP_STACONNECTED || id == WIFI_EVENT_AP_STADISCONNECTED) {
        s_phones = std::max(0, s_phones + (id == WIFI_EVENT_AP_STACONNECTED ? 1 : -1));
        if (s_phones == 0) {
            s_page_open = false;
        }
        if (is_in_setup()) {
            update_setup_led();
        }
    } else if (id == WIFI_EVENT_AP_WRONG_PASSWORD && is_in_setup()) {
        led_manager::flash(led_manager::Flash::WrongPassword);
    }
}

void on_got_ip(void *, esp_event_base_t, int32_t, void *data)
{
    const auto &ip = static_cast<ip_event_got_ip_t *>(data)->ip_info.ip;
    const State previous = state();
    if (previous != State::Joining && previous != State::Connecting) {
        return;
    }
    if (previous == State::Joining) {
        esp_timer_stop(s_join_timer);
        const esp_err_t err = storage::save_wifi(s_pending);
        s_pending = {};
        if (err != ESP_OK) {
            ESP_LOGE(kTag, "Could not save the network: %s", esp_err_to_name(err));
            fail_join(JoinError::Other);
            return;
        }
        led_manager::flash(led_manager::Flash::Success);
        start_timer(s_close_timer, kSetupLingerMs);
    }
    {
        std::lock_guard lock(s_mutex);
        snprintf(s_status.ip, sizeof(s_status.ip), IPSTR, IP2STR(&ip));
        s_status.state = State::Connected;
        s_status.error = JoinError::None;
    }
    s_retry_ms = kFirstRetryMs;
    ESP_LOGI(kTag, "Connected, IP address " IPSTR, IP2STR(&ip));
    led_manager::set_network_status(LedStatus::Online);
    xEventGroupSetBits(s_events, kReachableBit);
}

// Tells phones where the setup page is, so they open it by themselves.
void advertise_setup_page()
{
    esp_netif_dhcps_stop(s_access_point);
    const esp_err_t err = esp_netif_dhcps_option(s_access_point, ESP_NETIF_OP_SET, ESP_NETIF_CAPTIVEPORTAL_URI,
                                                 const_cast<char *>(kSetupUrl), strlen(kSetupUrl));
    if (err != ESP_OK) {
        ESP_LOGW(kTag, "Could not advertise the setup page: %s", esp_err_to_name(err));
    }
    ESP_ERROR_CHECK(esp_netif_dhcps_start(s_access_point));
}

esp_err_t start_setup_network(const char *suffix)
{
    wifi_config_t config = {};
    const int length = snprintf(reinterpret_cast<char *>(config.ap.ssid), sizeof(config.ap.ssid),
                                "NightHub-Setup-%s", suffix);
    config.ap.ssid_len = static_cast<uint8_t>(length);
    strlcpy(reinterpret_cast<char *>(config.ap.password), kSetupPassword, sizeof(config.ap.password));
    config.ap.authmode = WIFI_AUTH_WPA2_WPA3_PSK;
    config.ap.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
    config.ap.pmf_cfg.capable = true;
    config.ap.max_connection = 4;
    config.ap.channel = 1;

    s_status.setup_network_on = true;
    ESP_ERROR_CHECK(esp_wifi_set_mode(kSetupMode));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &config));
    advertise_setup_page();
    const esp_err_t err = esp_wifi_start();
    if (err != ESP_OK) {
        return err;
    }
    dns_server_config_t dns = {};
    dns.num_of_entries = 1;
    dns.item[0].name = "*";  // every name leads to the setup page
    dns.item[0].if_key = "WIFI_AP_DEF";
    s_dns = start_dns_server(&dns);
    led_manager::set_network_status(LedStatus::SetupWaiting);
    ESP_LOGI(kTag, "Setup network: %s  password: %s  page: %s", reinterpret_cast<char *>(config.ap.ssid),
             kSetupPassword, kSetupUrl);
    xEventGroupSetBits(s_events, kReachableBit);
    return ESP_OK;
}

esp_timer_handle_t create_timer(const char *name, esp_timer_cb_t callback)
{
    const esp_timer_create_args_t args = {
        .callback = callback,
        .arg = nullptr,
        .dispatch_method = ESP_TIMER_TASK,
        .name = name,
        .skip_unhandled_events = true,
    };
    esp_timer_handle_t timer;
    ESP_ERROR_CHECK(esp_timer_create(&args, &timer));
    return timer;
}

}  // namespace

esp_err_t start()
{
    s_events = xEventGroupCreate();
    if (s_events == nullptr) {
        return ESP_ERR_NO_MEM;
    }
    storage::WifiCredentials saved = {};
    const esp_err_t err = storage::load_wifi(&saved);
    const bool is_paired = err == ESP_OK;
    if (!is_paired && err != ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGE(kTag, "Could not read the saved network: %s", esp_err_to_name(err));
    }

    uint8_t mac[6];
    ESP_ERROR_CHECK(esp_read_mac(mac, ESP_MAC_WIFI_STA));
    char suffix[5];
    snprintf(suffix, sizeof(suffix), "%02X%02X", mac[4], mac[5]);
    s_status.state = is_paired ? State::Connecting : State::Setup;

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    s_station = esp_netif_create_default_wifi_sta();
    s_access_point = esp_netif_create_default_wifi_ap();
    ESP_ERROR_CHECK(esp_netif_set_hostname(s_station, kHostname));

    s_retry_timer = create_timer("wifi_retry", [](void *) { post(kRetry); });
    s_join_timer = create_timer("wifi_join", [](void *) { post(kJoinTimeout); });
    s_close_timer = create_timer("close_setup", [](void *) { post(kCloseSetup); });

    const wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));  // mains powered: faster replies matter more
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));  // storage module saves credentials
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_wifi_event, nullptr));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_got_ip, nullptr));
    ESP_ERROR_CHECK(esp_event_handler_register(NETWORK_EVENT, ESP_EVENT_ANY_ID, on_network_event, nullptr));

    ESP_ERROR_CHECK(mdns_init());
    ESP_ERROR_CHECK(mdns_hostname_set(kHostname));
    ESP_ERROR_CHECK(mdns_instance_name_set("NightHub"));
    ESP_ERROR_CHECK(mdns_service_add(nullptr, "_http", "_tcp", 80, nullptr, 0));

    if (!is_paired) {
        return start_setup_network(suffix);
    }
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(apply_station_config(saved));
    return esp_wifi_start();
}

Status get_status()
{
    Status status;
    {
        std::lock_guard lock(s_mutex);
        status = s_status;
    }
    // Ask each time: the name changes if another device already uses it.
    static_assert(sizeof(status.hostname) >= MDNS_NAME_BUF_LEN);
    if (mdns_hostname_get(status.hostname) != ESP_OK) {
        strlcpy(status.hostname, kHostname, sizeof(status.hostname));
    }
    return status;
}

int get_rssi()
{
    int rssi = 0;
    return esp_wifi_sta_get_rssi(&rssi) == ESP_OK ? rssi : 0;
}

esp_err_t scan(std::vector<Network> *out)
{
    std::lock_guard lock(s_scan_mutex);
    const State current = state();
    if (current != State::Setup && current != State::JoinFailed) {
        return ESP_ERR_INVALID_STATE;
    }
    esp_err_t err = esp_wifi_scan_start(nullptr, true);
    if (err != ESP_OK) {
        return err;
    }
    uint16_t count = 0;
    esp_wifi_scan_get_ap_num(&count);
    std::vector<wifi_ap_record_t> records(std::min<uint16_t>(count, 40));
    count = records.size();
    err = esp_wifi_scan_get_ap_records(&count, records.data());
    if (err != ESP_OK) {
        return err;
    }

    out->clear();
    for (uint16_t i = 0; i < count; ++i) {  // strongest first
        const auto &record = records[i];
        const char *ssid = reinterpret_cast<const char *>(record.ssid);
        const bool is_known = std::any_of(out->begin(), out->end(),
                                          [&](const Network &n) { return strcmp(n.ssid, ssid) == 0; });
        if (ssid[0] == '\0' || is_known) {
            continue;
        }
        Network network = {};
        strlcpy(network.ssid, ssid, sizeof(network.ssid));
        network.rssi = record.rssi;
        network.secured = record.authmode != WIFI_AUTH_OPEN;
        out->push_back(network);
    }
    return ESP_OK;
}

esp_err_t request_join(const storage::WifiCredentials &credentials)
{
    const State current = state();
    if (current != State::Setup && current != State::JoinFailed) {
        return ESP_ERR_INVALID_STATE;
    }
    return esp_event_post(NETWORK_EVENT, kJoinRequested, &credentials, sizeof(credentials), pdMS_TO_TICKS(500));
}

void notify_setup_page_opened() { post(kPageOpened); }

bool wait_until_reachable(uint32_t timeout_ms)
{
    return xEventGroupWaitBits(s_events, kReachableBit, pdFALSE, pdTRUE, pdMS_TO_TICKS(timeout_ms)) & kReachableBit;
}

}  // namespace network_manager
