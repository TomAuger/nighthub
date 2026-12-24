# NightHub V1 build plan

Builds on `SPEC.md` (requirements) and `HARDWARE.md` (board facts). Where this plan adds to the spec, it says so.

## 1. What happens when someone is detected

This is based on the `Arduino2x4Lamp` state machine. It was missing from the spec.

```text
OFF          -- presence ----------------> FADING_UP
FADING_UP    -- fade done ---------------> ON
ON           -- no presence for hold time -> FADING_DOWN
FADING_DOWN  -- presence ----------------> FADING_UP
FADING_DOWN  -- fade done ---------------> OFF
```

| State | Behaviour |
|---|---|
| OFF | Black. Presence picks the program and starts the fade up. |
| FADING_UP | Fades from the *current* brightness to maximum. |
| ON | Runs the program. Every presence event restarts the hold timer. |
| FADING_DOWN | Fades to black. Presence fades back up from the current brightness. |

Fade-up time, hold time and fade-down time are all set in the web app. Defaults come from the lamp: 10 s up, 30 s hold, 20 s down.

### Changes from the lamp

| Lamp | NightHub | Why |
|---|---|---|
| ACTIVE (20 s) then IDLE (10 s) | One ON state with one hold timer | Simpler, and matches the spec: motion resets the timeout |
| Changes pattern on every fade up | Changes pattern only when starting from OFF | Otherwise the pattern jumps when a fade down is interrupted |
| Every fade up takes the full 10 s | Fade time is proportional to the distance left | Going from 90% to 100% should not take 10 s |
| Linear fade with the `Tween` library | FastLED `time_alpha16`, `ease16` and `lerp16by16` | FastLED maths only, and smoother at low brightness |
| State machine reads the pin directly | Receives "presence" and "no presence" events | Testable without hardware, and ready for mmWave later |

The motion sensor is ignored for a configurable warm-up period after power-on, because PIR modules often give false triggers then.

## 2. Programs (patterns)

- A program draws pixels from: time, hue and saturation. It never handles fading or maximum brightness; the LED manager applies those.
- Each program has an ID, a name, and a flag for whether it uses the hue and saturation sliders. The web app builds its menu from this list, and disables sliders that do nothing.
- All animation uses FastLED functions (`beatsin88`, `fill_rainbow`, `inoise8`, `CHSV` and so on). No hand-written equivalents.

| First build | Source | Uses hue/saturation |
|---|---|---|
| Solid | New | Yes |
| Pulse | New: sine wave on brightness only | Yes |
| Rainbow | Lamp `rainbow` | No |
| Star Wars | Lamp `star_wars` | No |
| One Eighty | Lamp `one_eighty` | No |

"Rotate" is also in the menu: like the lamp, it moves to the next program each time the light comes on. We define the final set after the first build runs.

**Two strips.** Each strip has its own settings, plus a **Link strips** setting, on by default. When linked, one set of controls drives both, and each program chooses how to use them:

| Layout | Meaning | Example |
|---|---|---|
| Joined | One longer strip, end to end | A rainbow running from A into B |
| Paired | Each strip does something different, in step | Alternating police-light colours, Star Wars |

When unlinked, each strip runs its own program. Each strip also has a "reverse direction" setting, so joined programs flow correctly however the strips are mounted.

## 3. Live adjustment in the web app

Controls: program menu, hue, saturation, maximum brightness.

1. Moving any control starts **preview**: the LEDs fade up quickly (about 1 s) to maximum brightness and stay on.
2. The browser sends changes while you drag, at most one request at a time and always the newest value. The LEDs glide between values, so it looks continuous.
3. About 15 s after the last change, preview ends. The light then follows the normal rules: stay on if someone is present, otherwise fade down.
4. Settings save automatically about 2 s after the last change, not on every movement, to protect the flash memory.

The hue slider is drawn with FastLED's rainbow colours, so it matches what the LEDs show. We use the REST API from the spec, and would only move to a WebSocket if this feels slow on the real device.

## 4. Status lights

The strips are a night-light first. They show status only while someone is setting the device up.

| Status | Onboard LED | Strips |
|---|---|---|
| Waiting for a phone | Slow blue flash | Same |
| Phone joined the setup network | Quick blue flash | Same |
| Setup page open, waiting for the user | Smooth blue pulse | Same |
| Trying the chosen Wi-Fi network | Fast blue and white | Same |
| Paired | Three green flashes | Same |
| Could not join | Three red flashes, then back to the blue pulse | Same |
| Wrong password for the setup network | Two orange flashes | No change |
| On Wi-Fi | Steady green, very dim | **No change** |
| Wi-Fi lost | Dim, slow blue pulse | **No change** |
| OTA update | Purple pulse, then green or red flashes | **Off** |
| Critical error | Red flash | No change |

During an OTA update the strips fade to off and ignore motion until the restart.

**Later option:** use the onboard LED only at night (for example 8 PM to 8 AM) and allow the strips to show status by day. The device can get the time over the internet, but not when it is offline, so V1 uses the night-time rule at all hours.

## 5. Structure

| Area | Approach |
|---|---|
| LED task | The only code that touches FastLED. Runs on core 1; Wi-Fi runs on core 0. |
| Light controller | The state machine in section 1. Plain C++ with time passed in, so it can be tested on the Mac. |
| Communication | Modules send events and commands through queues. No shared mutable state. |
| Settings | One versioned structure, checked on load and on every change, stored in NVS. |
| Web files | Plain HTML, CSS and JavaScript, compressed and built into the firmware. |
| Future H2, cloud, mmWave | A small interface each, inactive. No empty scaffolding. |

Dependencies: ESP-IDF 6.0.3 and FastLED 3.10.10, plus `espressif/mdns` and `espressif/cjson`, which are no longer bundled with ESP-IDF 6.

Flash (16 MB): two 4 MB app slots for OTA, plus settings, OTA data and crash-dump partitions. The rest stays free.

**Pins:** see `HARDWARE.md`. The strip and PIR pins are configurable.

## 6. Security choices

- **Setup network:** the password is `nighthub` on every device, so it is easy to remember. The network only exists while the device is unpaired. Phones that use WPA3 are protected from others who know the password; a nearby attacker could read what a WPA2-only phone sends, including the home Wi-Fi password. Stage 5 may allow changing it.
- **Web app:** an admin password is chosen during setup. Viewing status is open to the home network; changing anything needs a login.
- **Local traffic is HTTP, not HTTPS**, because browsers show warnings for self-made certificates. Someone already on the home Wi-Fi could intercept it. This will be documented.
- **Secure Boot and flash encryption:** documented only. They permanently change the chip.
- **Factory reset:** in the web app, or hold BOOT for 10 s while running (for now, this only forgets the Wi-Fi network).

## 7. Build stages

Each stage ends with something that runs on the board, and a commit.

| # | Stage | Done when |
|---|---|---|
| 1 | **OTA.** Project skeleton, partitions, wireless update, rollback, onboard LED feedback | A good update installs over Wi-Fi; a bad one is refused or rolls back |
| 2 | **Wi-Fi pairing.** Setup network and page, saved credentials, reconnection, mDNS | A phone can pair it from scratch, and updates still work afterwards |
| 3 | **LED strips.** LED manager, current limit, rainbow test pattern that cycles the hue | Both strips show the rainbow; they turn off during an update |
| 4 | **PIR.** Light controller, fades | Lights fade up and down with real motion, including an interrupted fade down. Hold time is temporarily 5 s. |
| 5 | **Config server.** Web app, REST API, login, live preview, all settings saved | Sliders change the LEDs in near real time; settings survive a power cut |
| 6 | **Programs.** The pattern suite | Agreed programs work, linked and unlinked |
| 7 | **Finish.** Diagnostics, reliability, documentation | The spec's "definition of done" is checked item by item; hold time is back to 30 s |

**Progress:** stages 1 and 2 were built together, so that OTA could be tested over a paired connection. OTA is tested (see the README). Pairing works from an iPhone; the revised LED feedback and page still need a check.

**How updates are sent.** A command on the Mac sends the new firmware to the device over the local network, with an access token. There is no upload page in the web app. The spec's download from an HTTPS server uses the same install code, and its address becomes a setting in stage 5.

**Signed updates.** The device only accepts firmware signed with our private key. ESP-IDF can check this without Secure Boot, so nothing is permanently locked. The key stays out of the repo and must be backed up: without it, updates need a USB cable.

**Settings storage** is NVS, ESP-IDF's key-value store in flash. It keeps its contents without power. Stage 2 uses it for Wi-Fi credentials, and stage 5 adds everything else.

**Tests.** On the Mac: light controller, settings checks and migration, API input checks. On the board: everything involving LEDs, PIR, Wi-Fi and OTA. Results are reported separately.

## 8. Risks

| Risk | Plan |
|---|---|
| Visible steps in slow fades near black, where 8-bit LEDs have few levels | Test in stage 4, with FastLED dithering and a high refresh rate |
| LED flicker while Wi-Fi is busy | Separate cores; test under load in stage 5 |
| Strips misread the 3.3 V signal | Test when wired; 74AHCT125 buffer if needed |
| PIR module unknown (a lamp comment suggests an HC-SR501) | Confirm its supply and output voltage before wiring |
| No update server exists | Updates are sent from the Mac; server download is tested against a local server |

## 9. Decisions

Agreed 2026-12-24:

- Strips are linked by default; programs can treat them as joined or paired.
- Outside setup, status never appears on the strips. They are off during an OTA update.
- No firmware upload page in the web app.
- The device is `nighthub.local`. If the name is taken, a number is added.
- The setup network password is simple and shared.
- Build order: OTA, pairing, strips, PIR, config server, programs.

Open: **licence.** The repo is GPL-3.0. If NightHub may be sold, its terms on sharing source and letting owners install modified firmware affect Secure Boot.
