#include "led_manager/led_manager.h"

#include "FastLED.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

namespace led_manager {
namespace {

constexpr int kOnboardPin = 48;
constexpr uint8_t kBright = 48;   // of 255
constexpr uint8_t kDim = 12;
constexpr uint8_t kNightDim = 3;  // steady light: must not disturb anyone at night
constexpr TickType_t kFrame = pdMS_TO_TICKS(20);
constexpr TickType_t kFlashPeriod = pdMS_TO_TICKS(400);
constexpr BaseType_t kCore = 1;  // Wi-Fi runs on core 0

enum class Kind : uint8_t { Network, Override, Flash };

struct Command {
    Kind kind;
    Status status;
    Flash flash;
};

QueueHandle_t s_commands;
CRGB s_onboard[1];

bool blink(uint8_t per_minute) { return beat8(per_minute) < 128; }

CRGB status_color(Status status)
{
    switch (status) {
        case Status::Off:           return CRGB::Black;
        case Status::SetupWaiting:  return blink(30) ? CRGB(0, 0, kBright) : CRGB(CRGB::Black);
        case Status::SetupPhone:    return blink(150) ? CRGB(0, 0, kBright) : CRGB(CRGB::Black);
        case Status::SetupInput:    return CRGB(0, 0, beatsin8(24, 4, kBright));
        case Status::SetupJoining:  return blink(200) ? CRGB(0, 0, kBright) : CRGB(kDim, kDim, kDim);
        case Status::Reconnecting:  return CRGB(0, 0, beatsin8(12, 0, kDim));
        case Status::Online:        return CRGB(0, kNightDim, 0);
        case Status::Updating:      return CHSV(HUE_PURPLE, 255, beatsin8(40, 8, kBright));
        case Status::CriticalError: return blink(60) ? CRGB(kBright, 0, 0) : CRGB(CRGB::Black);
    }
    return CRGB::Black;
}

CRGB flash_color(Flash flash)
{
    switch (flash) {
        case Flash::Success:       return CRGB(0, kBright, 0);
        case Flash::Failure:       return CRGB(kBright, 0, 0);
        case Flash::WrongPassword: return CRGB(kBright, kBright / 4, 0);
    }
    return CRGB::Black;
}

uint32_t flash_count(Flash flash) { return flash == Flash::WrongPassword ? 2 : 3; }

void led_task(void *)
{
    // Set up here, so that all FastLED work happens on one core.
    FastLED.addLeds<WS2812B, kOnboardPin, GRB>(s_onboard, 1);
    FastLED.setBrightness(255);  // the colours above are already scaled
    FastLED.setDither(DISABLE_DITHER);  // it would make the very dim light flicker

    Status network = Status::Off;
    Status override_status = Status::Off;
    Flash flash = Flash::Success;
    bool is_flashing = false;
    TickType_t flash_start = 0;

    TickType_t last_wake = xTaskGetTickCount();
    while (true) {
        Command command;
        while (xQueueReceive(s_commands, &command, 0) == pdTRUE) {
            switch (command.kind) {
                case Kind::Network:
                    network = command.status;
                    break;
                case Kind::Override:
                    override_status = command.status;
                    break;
                case Kind::Flash:
                    flash = command.flash;
                    flash_start = xTaskGetTickCount();
                    is_flashing = true;
                    break;
            }
        }

        const TickType_t elapsed = xTaskGetTickCount() - flash_start;
        is_flashing = is_flashing && elapsed < flash_count(flash) * kFlashPeriod;

        if (override_status != Status::Off) {
            s_onboard[0] = status_color(override_status);
        } else if (is_flashing) {
            const bool is_lit = elapsed % kFlashPeriod < kFlashPeriod / 2;
            s_onboard[0] = is_lit ? flash_color(flash) : CRGB(CRGB::Black);
        } else {
            s_onboard[0] = status_color(network);
        }
        FastLED.show();
        vTaskDelayUntil(&last_wake, kFrame);
    }
}

void send(const Command &command)
{
    if (s_commands != nullptr) {
        xQueueSend(s_commands, &command, pdMS_TO_TICKS(100));
    }
}

}  // namespace

esp_err_t start()
{
    s_commands = xQueueCreate(8, sizeof(Command));
    if (s_commands == nullptr) {
        return ESP_ERR_NO_MEM;
    }
    if (xTaskCreatePinnedToCore(led_task, "led", 6144, nullptr, 5, nullptr, kCore) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

void set_network_status(Status status) { send({Kind::Network, status, {}}); }

void set_override(Status status) { send({Kind::Override, status, {}}); }

void flash(Flash flash) { send({Kind::Flash, {}, flash}); }

}  // namespace led_manager
