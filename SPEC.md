# Project: Wi-Fi Smart Night-Light
## Complete Product Requirements, Technical Architecture and Implementation Prompt

## 1. Your role and objective

Act as a senior embedded-systems engineer, IoT architect and full-stack firmware developer.

Design and implement a complete, maintainable V1 of a permanently powered, Wi-Fi-connected smart night-light using an ESP32-S3 as its primary processor.

This is intended to be a working appliance, not a proof of concept. Implement the complete V1 system, including firmware, networking, provisioning, local web interface, sensor and LED management, configuration persistence, OTA update infrastructure, diagnostics, tests and documentation.

Do not stop at a high-level design or produce pseudocode. Build the actual project.

Before implementation:

1. Inspect the available development environment, repository and installed ESP-IDF version.
2. Verify the actual ESP32-S3 board target and available peripherals where that information is available.
3. Verify the current FastLED ESP-IDF integration method and its compatibility with the installed ESP-IDF version.
4. Identify any hardware-specific details that cannot be established from the project information.
5. Establish a buildable project structure and implement the system in coherent stages.

Do not invent hardware specifications, library APIs, cloud endpoints, credentials or service integrations. Where information is unavailable, use configurable parameters, document the assumption and isolate it so it can be changed without restructuring the application.

The finished result should be a reproducible ESP-IDF project with clear build, flash, provisioning, operation and testing instructions.

---

# 2. Product definition

The device is a small, permanently powered, Wi-Fi-connected night-light with motion detection and two independently controlled addressable LED strips.

Its primary purpose is to provide automatic illumination when motion is detected, with configurable lighting behaviour and an accessible local browser-based interface.

It should behave like a consumer appliance:

- No mandatory mobile application.
- No mandatory cloud account.
- No dependence on an internet connection for normal operation.
- Simple first-time Wi-Fi configuration.
- Automatic recovery after power loss or network interruption.
- Local configuration and monitoring through a browser.
- Secure firmware and configuration management.
- Expandable architecture for future sensors, wireless devices and remote monitoring.

The initial product is intentionally small. The software architecture should be modular enough to support a broader home-care and assistive-technology ecosystem in future releases.

## 2.1 V1 functional scope

V1 includes:

- ESP32-S3 primary processor.
- Wi-Fi connectivity.
- First-time Wi-Fi provisioning through a temporary SoftAP.
- Local web interface hosted by the device.
- One digital PIR motion sensor.
- Two independently controlled WS2812-compatible LED strips.
- Configurable lighting duration and brightness.
- LED status indication.
- Persistent configuration.
- Local diagnostics and device status.
- OTA firmware update infrastructure.
- Security-conscious firmware architecture.
- A defined but inactive interface for a future ESP32-H2 processor.
- Architecture boundaries for future cloud connectivity and additional sensor modules.

V1 does not implement Thread, Matter, mmWave presence detection, emergency-button functionality or a cloud management service. Those are future extensions described later in this document.

---

# 3. Hardware specification

## 3.1 Primary processor

Use an ESP32-S3 development board as the sole required processor in V1.

The ESP32-S3 is responsible for:

- Application logic.
- Wi-Fi connectivity.
- SoftAP provisioning.
- HTTP server and local web interface.
- PIR sensor monitoring.
- LED control.
- Persistent storage.
- OTA updates.
- Device diagnostics.
- Future communication with an ESP32-H2.

The application must boot and operate normally without an ESP32-H2 being installed or connected.

Do not make the H2 a dependency of the V1 boot sequence.

## 3.2 Secondary processor: ESP32-H2

An ESP32-H2 is reserved for future IEEE 802.15.4 and Thread functionality.

The H2 is not required for V1.

Create a clearly defined architectural boundary for communication between the S3 and a future H2.

Consider UART or SPI as the physical transport. Select the preferred approach based on the supported ESP-IDF architecture and the intended hardware arrangement. Document the decision.

For V1:

- Implement an interface or abstraction for the future secondary processor.
- The interface must not prevent normal operation when the H2 is absent.
- Do not implement Thread or Matter functionality.
- Do not introduce unnecessary H2 dependencies into the S3 application.
- Document the intended responsibilities of each processor in a future dual-processor configuration.

The S3 remains the primary application processor and Wi-Fi gateway.

## 3.3 Motion sensor

V1 uses a conventional digital PIR motion sensor.

Requirements:

- Motion detected / no motion detected.
- Digital output connected to an ESP32-S3 GPIO.
- Configurable sensor GPIO.
- Configurable active-high or active-low interpretation.
- Configurable debounce or signal-stability handling where appropriate.
- Sensor state available to the application and web interface.
- Motion events reset the lighting timeout.
- Sensor can be enabled or disabled through configuration.
- Sensor disconnection or invalid readings must not crash the application.

Important hardware consideration:

A conventional PIR module is powered through its VCC and GND connections. Its digital output is a signal, not a power source. Do not assume that the sensor is powered through its data pin.

The exact PIR module has not yet been established. Make the sensor supply voltage and GPIO configuration explicit in the hardware documentation. Verify the module's actual requirements before final wiring.

The 5V supply rail may power the PIR if the selected module supports it. Some smaller PIR modules operate at 3.3V instead.

Do not assume that all PIR modules have identical output voltage or polarity. Confirm that the selected module's output is safe for the ESP32-S3 GPIO.

## 3.4 LED strips

V1 uses two independent addressable LED strips.

Target type: WS2812-compatible addressable LEDs.

The exact revision of the existing strips is unknown. They may be older WS2812B variants, or potentially WS2811-based products. Do not assume that all products sold under these names have identical electrical or protocol characteristics.

Each strip contains approximately 3–5 addressable pixels.

Expected configuration:

- Strip A: 3–5 pixels.
- Strip B: 3–5 pixels.
- Total: approximately 6–10 pixels.

The two strips must be independently controllable.

Each strip must have:

- Its own configurable GPIO data output.
- Its own pixel count.
- Its own enable/disable setting.
- Its own brightness setting.
- Its own colour configuration.
- Its own animation/effect configuration.
- Independent pixel addressing.
- Independent state reporting.

The strips share the same 5V supply rail and common ground.

Do not implement them as one logical strip with a single shared brightness, colour or animation state. They are two independent lighting zones.

### LED software requirements

Use FastLED for LED control.

The developer has substantial existing experience with FastLED and intends to reuse palettes, animations, effects and established code patterns.

FastLED is therefore a preferred dependency, not an optional suggestion.

Use the native ESP-IDF FastLED integration where supported by the installed versions of FastLED and ESP-IDF.

Do not convert the entire application to Arduino simply to use FastLED.

If native integration is genuinely unavailable or unusable:

1. Document the specific compatibility issue.
2. Investigate Arduino as an ESP-IDF component as a fallback.
3. Preserve ESP-IDF as the application and system framework.
4. Do not silently replace the architecture with a conventional Arduino project.

Verify the current FastLED component integration instructions and APIs rather than relying on outdated examples.

Implement a dedicated LED manager that provides a clean application-level interface. Other application modules should not manipulate FastLED objects directly.

The LED manager should support:

- Initialisation of both strips.
- Independent pixel counts and GPIO assignments.
- Per-strip enable/disable.
- Per-strip brightness.
- Per-strip colour.
- Per-strip effect or animation selection.
- Pixel-level control.
- Global brightness or current limits.
- A safe startup state.
- A defined behaviour when a strip is disabled.
- Status indication without disrupting normal lighting state.

Avoid startup flashes or unintended full-brightness output during boot.

Implement a conservative configurable brightness ceiling and a basic current budget. The application must not assume that the power supply can safely support unrestricted full-white output under all circumstances.

## 3.5 Power supply and electrical design

Use a regulated 5V DC wall adapter.

Preferred supply capacity: **5V at 3A**.

A 5V, 2.5A supply may be sufficient for the initial hardware, but 3A provides additional headroom for Wi-Fi peaks and future additions.

The 5V rail supplies:

- The LED strips directly.
- The ESP32-S3 development board through its supported 5V input.
- The PIR module, if its specifications permit 5V operation.

The ESP32-S3 development board uses its onboard regulator to produce 3.3V for the processor and logic.

Do not add a separate step-down converter for the LED strips. They operate from the shared 5V rail.

Do not route LED current through the ESP32 development board's onboard regulator or small PCB power traces. Run the 5V supply rail directly to the LED strips.

All components must share a common ground.

### LED data signalling

Initially use direct 3.3V GPIO data signalling from the ESP32-S3 to the LED strips.

This has worked in previous projects and is the preferred initial arrangement.

However, the exact WS2812 revision is unknown. Older WS2812-family products can have different logic-high thresholds, and not every variant guarantees reliable operation from a 3.3V signal when powered at 5V.

Therefore:

- Implement direct 3.3V signalling as the initial design.
- Include a small series resistor on each LED data line.
- Use approximately 220–470Ω as the initial design range.
- Keep data wiring reasonably short.
- Ensure common ground.
- Document the need to test the actual strips.

Do not treat the series resistor as a voltage-level converter. It is for signal integrity and input protection.

If the selected strips do not operate reliably with direct 3.3V signalling, provide for an optional 5V logic buffer such as a 74AHCT125 or equivalent suitable AHCT device.

Do not use a generic bidirectional MOSFET level-shifter module for WS2812 data signalling.

The level shifter should be an optional hardware remedy, not a mandatory V1 component unless testing demonstrates that it is required.

### Power conditioning

Provide a bulk capacitor across 5V and GND close to the power input of each LED strip.

The exact capacitance should be selected based on the actual strip, wiring and supply arrangement. Document the recommended value and voltage rating rather than hard-coding an unsupported assumption.

Provide suitable local decoupling for the controller and sensor as required by their hardware specifications.

### Power budget

Use approximately 60mA per pixel as a conservative planning allowance for conventional WS2812-family pixels at full white.

At 10 pixels, this represents approximately 600mA for the LEDs alone.

The ESP32-S3 must also be allowed for Wi-Fi current peaks. Include the PIR and reasonable operating margin.

The 3A supply is intended to provide sufficient headroom, not to imply that the application should routinely run the LEDs at unrestricted full white.

Implement software brightness and current limits.

Document the estimated power budget and make clear which values are measured, manufacturer-specified or conservative engineering assumptions.

---

# 4. Firmware architecture

Use ESP-IDF as the primary development framework.

Prefer C++ for application-level modularity where it makes sense, while remaining compatible with ESP-IDF conventions and component APIs.

Do not introduce unnecessary frameworks or abstractions. The application should be straightforward to maintain and extend.

Use FreeRTOS tasks and event-driven communication appropriately.

Avoid uncontrolled shared mutable state between tasks.

Use a central application state/configuration model and explicit interfaces between subsystems.

## 4.1 Required software modules

Organise the application into logical modules with clear responsibilities.

Suggested structure:

```text
nightlight/
├── CMakeLists.txt
├── sdkconfig.defaults
├── partitions.csv
├── main/
│   ├── CMakeLists.txt
│   ├── app_main.cpp
│   ├── app_state/
│   ├── device_manager/
│   ├── sensor_manager/
│   ├── led_manager/
│   ├── network_manager/
│   ├── provisioning/
│   ├── web_server/
│   ├── storage/
│   ├── mdns/
│   ├── ota/
│   ├── cloud/
│   ├── security/
│   └── diagnostics/
├── components/
│   └── future_thread_interface/
├── web/
│   ├── index.html
│   ├── styles.css
│   └── app.js
├── test/
└── docs/
```

This is a suggested logical structure, not an instruction to create empty directories or unnecessary wrappers. Implement actual functionality in appropriately scoped modules.

### app_state

Owns the application state model and shared configuration.

### device_manager

Coordinates system startup, shutdown, subsystem initialisation and device lifecycle.

### sensor_manager

Owns PIR initialisation, signal handling, motion events and sensor status.

### led_manager

Owns FastLED, both LED strips, effects, brightness, colour and output state.

### network_manager

Owns Wi-Fi station connectivity, connection monitoring and reconnection.

### provisioning

Owns first-time SoftAP provisioning and Wi-Fi credential submission.

### web_server

Owns the local HTTP server, REST API and embedded web assets.

### storage

Owns NVS access, configuration persistence, versioning and migrations.

### mdns

Owns local hostname registration and service discovery.

### ota

Owns firmware update handling, validation, installation and rollback behaviour.

### cloud

Defines a future remote-monitoring interface. Implement only the infrastructure that can be completed without inventing a service endpoint.

### security

Owns authentication, security-related configuration and security abstractions.

### diagnostics

Owns logging, uptime, health status, error reporting and diagnostic information.

---

# 5. Application state and behaviour

Implement an explicit event-driven application state machine.

Suggested states:

- BOOTING
- UNPROVISIONED
- PROVISIONING
- CONNECTING
- CONNECTED
- NORMAL_OPERATION
- NETWORK_DISCONNECTED
- OTA_UPDATING
- ERROR

The state model must distinguish between provisioning, connection attempts, normal operation and network failure.

Do not block the main application while performing Wi-Fi connection attempts, web requests or OTA operations.

Subsystems should communicate through events, queues or well-defined interfaces.

## 5.1 Startup sequence

On power-up:

1. Initialise logging and diagnostics.
2. Load persistent configuration from NVS.
3. Validate and migrate configuration if necessary.
4. Initialise the LED manager in a safe, non-flashing state.
5. Initialise the PIR sensor.
6. Initialise the network subsystem.
7. Determine whether valid Wi-Fi credentials exist.
8. If credentials are absent, start provisioning mode.
9. If credentials exist, attempt to connect to the configured Wi-Fi network.
10. Start normal operation when the system is ready.

The device must not become unusable because a Wi-Fi network is temporarily unavailable.

The night-light's core sensor and lighting functionality should remain available wherever practical, even when network connectivity is lost.

## 5.2 Motion-triggered lighting

When motion is detected:

- Turn on the configured lighting zones.
- Apply each zone's configured colour, brightness and effect.
- Start or reset the lighting timeout.

When motion is detected again while the light is already on:

- Reset the timeout.
- Do not unnecessarily restart the lighting effect or cause visible flicker.

When the timeout expires without further motion:

- Turn off the configured lighting zones or transition them according to the selected behaviour.

The timeout must be configurable through the web interface and persist across reboots.

Use a non-blocking timer or equivalent event-driven mechanism.

## 5.3 LED status indication

The LEDs may also communicate device state.

Define a consistent, documented set of status indications for:

- Booting.
- Wi-Fi provisioning.
- Wi-Fi connection attempt.
- Wi-Fi connected.
- Wi-Fi disconnected.
- OTA update in progress.
- OTA success.
- OTA failure.
- Critical error.

Status indication must not permanently overwrite the user's configured lighting state.

Where appropriate, use temporary overlays or a priority-based status indication mechanism.

Ensure that status effects can be disabled or adjusted if they conflict with normal lighting behaviour.

---

# 6. Wi-Fi provisioning

First-time setup must not require a dedicated application or Bluetooth.

When no valid Wi-Fi credentials are stored, the device must create its own temporary Wi-Fi access point.

Example SSID:

`Nightlight-Setup-A83F`

Use a unique suffix derived from a device identifier, MAC address or another stable device-specific value.

## 6.1 Provisioning access point

Requirements:

- Start a SoftAP when the device is unprovisioned.
- Use a unique SSID.
- Use an appropriate setup password or another documented protection strategy.
- Provide a local setup page.
- Provide captive portal behaviour where practical.
- Also provide an explicit local IP address for cases where captive portal detection does not work.
- Display available nearby Wi-Fi networks.
- Show SSID and signal strength.
- Allow the user to select a network and enter its password.

The provisioning interface should be mobile-first.

## 6.2 Credential submission

When the user submits Wi-Fi credentials:

1. Validate the input.
2. Attempt to connect to the selected network.
3. Report connection progress.
4. Confirm successful connectivity.
5. Persist the credentials only after a successful connection.
6. Transition to normal operation.

If the connection fails:

- Report the failure clearly.
- Preserve the ability to retry.
- Do not overwrite previously valid credentials with failed credentials.
- Do not expose the submitted password in logs or API responses.

Credentials must be stored securely using appropriate ESP-IDF facilities.

## 6.3 Re-provisioning

The user must be able to reconfigure Wi-Fi from the local web interface.

Provide a controlled process to:

- Enter network reconfiguration mode.
- Select another Wi-Fi network.
- Enter new credentials.
- Attempt connection.
- Save new credentials after success.

Also provide a physical or documented recovery mechanism for factory reset and re-provisioning. If the exact development board has no dedicated user button suitable for this purpose, make the GPIO assignment configurable and document the alternative recovery method.

---

# 7. Wi-Fi operation and local networking

After successful provisioning, the device should:

- Connect to the configured home Wi-Fi network.
- Reconnect automatically after router outages.
- Recover after temporary signal loss.
- Continue local lighting operation while disconnected.
- Avoid repeatedly rebooting due to network failures.
- Report connection status and signal strength.

Internet access must not be required for core operation.

## 7.1 mDNS

Register a local hostname such as:

`nightlight.local`

The hostname should be configurable and unique.

Document that mDNS name resolution depends on client operating system, network configuration and router behaviour. Do not promise that every phone or network will resolve `.local` names.

Display the device's current IP address in the web interface so that the user always has a direct alternative.

---

# 8. Local web interface

Host the web interface directly on the ESP32-S3.

The interface must be usable from a mobile browser and a desktop browser.

No external application, cloud service or internet connection should be required to use the local interface.

Use lightweight HTML, CSS and JavaScript embedded into the firmware.

A conventional REST API is preferred.

Avoid large frontend frameworks or unnecessary runtime dependencies.

## 8.1 Interface structure

Provide the following sections.

### Dashboard

Display:

- Device name.
- Current operating state.
- Wi-Fi connection status.
- Wi-Fi signal strength.
- Current IP address.
- mDNS hostname.
- Uptime.
- Firmware version.
- PIR motion state.
- Lighting state for both strips.
- Any active error or warning.

### Lighting controls

Provide independent controls for Strip A and Strip B.

Each strip should support:

- Enable/disable.
- Brightness.
- Colour.
- Effect/animation selection.
- Pixel-level control where practical.
- Current operating state.

Provide sensible default effects and colours.

Do not require users to understand FastLED internals.

### Sensor controls

Provide:

- Sensor enabled/disabled.
- Current motion state.
- Lighting timeout.
- Any relevant sensor diagnostics.

### Network settings

Provide:

- Current SSID.
- Current connection state.
- Signal strength.
- Current IP address.
- Hostname.
- Reconfigure Wi-Fi action.

Never display the stored Wi-Fi password.

### System settings

Provide:

- Device name.
- Firmware version.
- Uptime.
- Restart device.
- Factory reset.
- OTA update interface.
- Basic diagnostic information.

Use confirmation for destructive operations such as factory reset.

### OTA interface

Provide:

- Current firmware version.
- Update status.
- Update progress where supported.
- Success or failure result.
- Recovery guidance.

Do not present an update as successful until the device has confirmed that the new firmware booted correctly.

## 8.2 Web interface implementation

Keep the frontend separate from the firmware application logic.

Serve static assets efficiently from the device.

Implement a documented REST API with clear request and response structures.

Use consistent HTTP status codes and structured error responses.

Validate all input on the device. Do not rely on browser-side validation for security or correctness.

The interface should handle temporary network failures gracefully and refresh device state without requiring a full page reload.

---

# 9. Configuration and persistent storage

Use ESP-IDF NVS for persistent configuration.

Store configuration in a structured, versioned format.

Configuration should include at least:

- Device name.
- Hostname.
- Wi-Fi credentials.
- PIR enabled/disabled.
- PIR GPIO and polarity.
- Lighting timeout.
- Strip A GPIO.
- Strip A pixel count.
- Strip A enabled state.
- Strip A brightness.
- Strip A colour.
- Strip A effect.
- Strip B GPIO.
- Strip B pixel count.
- Strip B enabled state.
- Strip B brightness.
- Strip B colour.
- Strip B effect.
- Global brightness/current limit.
- Relevant network and OTA settings.

Use safe defaults.

Implement configuration validation before applying stored settings.

Implement versioning and migration support so future firmware releases can evolve the configuration structure without losing user settings.

Do not write to NVS unnecessarily or on every animation frame.

Provide a factory-reset mechanism that restores default configuration and removes stored Wi-Fi credentials.

---

# 10. OTA firmware updates

Implement a robust OTA architecture using ESP-IDF facilities.

Requirements:

- Use an appropriate partition table with OTA support.
- Download firmware from a configurable HTTPS endpoint.
- Use an inactive OTA partition.
- Validate the firmware image before installation.
- Verify integrity.
- Support signed firmware where supported by the selected ESP-IDF security configuration.
- Report update progress and status.
- Reboot into the new firmware after successful installation.
- Confirm successful boot before marking the new image valid.
- Roll back to the previous working image if the new firmware fails its boot validation.

Do not invent an update server, URL, API key or account.

If no update endpoint has been supplied, implement the OTA subsystem so that the endpoint can be configured later. Document the expected server interface and firmware publication requirements.

Do not create a fake OTA endpoint or report that remote updating is operational when it is not.

OTA must not interrupt normal operation unless an update is actually being installed.

---

# 11. Security requirements

Security must be designed into the system rather than added as a final step.

Implement and document the following:

- Secure credential storage.
- No hardcoded production credentials.
- No Wi-Fi password exposure through the API.
- No credentials in logs.
- Input validation on all web API endpoints.
- Appropriate authentication for administrative actions.
- Protection against unauthorised configuration changes.
- HTTPS for remote communications.
- Certificate validation for outbound TLS connections.
- Firmware integrity validation.
- Signed OTA support where available.
- Secure Boot architecture.
- Flash Encryption architecture.
- Encrypted NVS where appropriate.
- Safe factory reset.
- Sensible recovery behaviour after interrupted updates.

The local web interface should not be exposed to the public internet.

Design the local administrative interface with a realistic threat model. Do not assume that a home Wi-Fi network is automatically a trusted environment.

Do not irreversibly burn eFuses or enable irreversible production security settings during ordinary development.

Document the production provisioning process for Secure Boot, Flash Encryption and other eFuse-dependent features.

Clearly distinguish development configuration from production configuration.

Do not make security claims that have not been implemented or tested.

---

# 12. Diagnostics and observability

Provide useful diagnostics for development and ongoing device operation.

At minimum, record or expose:

- Firmware version.
- Device identifier.
- Uptime.
- Current application state.
- Wi-Fi connection state.
- Wi-Fi RSSI.
- IP address.
- Last connection failure, where available.
- PIR state.
- LED state.
- OTA state.
- Critical errors.
- Restart reason.

Use structured logging with appropriate log levels.

Avoid excessive logging in time-sensitive tasks.

Do not log credentials, private network secrets or sensitive user data.

Provide a diagnostic endpoint or status API for the local web interface.

---

# 13. Remote monitoring architecture

Remote monitoring is a future capability, but the V1 architecture should not make it difficult to add.

Define a cloud communication interface that is independent of the local device functionality.

Potential future transport:

- HTTPS.
- MQTT over TLS.

Do not implement an invented service or pretend that cloud monitoring is operational without a real endpoint and protocol specification.

Where no service endpoint is available:

- Implement the appropriate interfaces and configuration structures.
- Define the device identity and telemetry model.
- Document the expected communication contract.
- Keep the implementation inactive.
- Ensure the absence of cloud connectivity has no effect on local operation.

The future remote service should be able to support:

- Device registration.
- Device identity.
- Online/offline status.
- Wi-Fi and signal status.
- Firmware version.
- Sensor events.
- Health telemetry.
- Configuration changes.
- Firmware update notifications.
- Device diagnostics.
- Event history.
- Alerts.

Remote commands and configuration changes must be authenticated and validated.

---

# 14. Future expansion architecture

The following capabilities are not V1 implementation requirements. They must be treated as future modules, not reasons to overcomplicate the initial release.

Define clear interfaces and extension points so they can be added without rewriting the core application.

## 14.1 Thread and Matter ecosystem — high priority

The longer-term objective is to evolve the device into a Wi-Fi and Thread-capable smart-home gateway.

The intended future hardware architecture uses:

- ESP32-S3 for application logic, Wi-Fi, web interface and gateway responsibilities.
- ESP32-H2 for IEEE 802.15.4 and Thread networking.

Future capabilities may include:

- Thread network operation.
- Matter-over-Thread device commissioning.
- Discovery of third-party Matter devices.
- Control and monitoring of third-party Matter devices.
- Integration of the device's own sensors into the Matter ecosystem.
- Routing and communication between Wi-Fi and Thread devices.
- Local gateway functionality.

Important architectural distinction:

A Thread Border Router and a Matter Controller are different roles.

A Thread Border Router connects a Thread network to an IP network. A Matter Controller performs Matter commissioning and device control. The future product may need both capabilities, and they must be evaluated separately.

Investigate the Espressif ESP-IDF and ESP-Matter ecosystem when implementing this future functionality.

Do not implement Thread or Matter in V1.

The V1 architecture must simply preserve a clean boundary between the S3 application and future H2 communication.

## 14.2 mmWave presence detection — medium priority

Future versions may add a mmWave presence sensor.

The sensor should be a separate module with an interface such as UART, I2C or SPI, selected according to the actual sensor.

Do not couple the core application to one vendor's protocol.

Create a normalized presence-event abstraction that can eventually support:

- Motion detected.
- Presence detected.
- Presence maintained.
- Presence lost.
- Distance or zone information, where available.
- Sensor health and connection status.

The core lighting application should consume normalized events rather than vendor-specific sensor messages.

Do not implement mmWave support in V1.

## 14.3 Wireless emergency button — high priority

A future module may provide a battery-powered wireless emergency button intended for seniors.

Potential functionality:

- Large tactile wall-mounted button.
- Wireless event transmission.
- Battery monitoring.
- Low-battery warnings.
- Device identity.
- Event acknowledgement.
- Communication with the gateway.
- Optional notification to a remote service.
- Monitoring of connectivity and device health.

Thread or Matter may be appropriate for the future wireless architecture, but this must be evaluated against reliability, battery life and event-delivery requirements.

Emergency events require particular care:

- Define behaviour when the gateway is offline.
- Define behaviour when the wireless network is unavailable.
- Provide acknowledgement and delivery-state semantics.
- Avoid silently dropping events.
- Consider local retry and event persistence.
- Make battery and connectivity failures visible.

Do not represent this system as a certified medical alert device or guaranteed emergency response service without the required engineering, testing, certification and operational infrastructure.

Do not implement this functionality in V1.

## 14.4 Additional sensor modules

Future sensors may include:

- Temperature.
- Humidity.
- Ambient light.
- Door/window contact.
- Water leak detection.
- Additional PIR sensors.
- mmWave presence sensors.

Sensor modules should have independent drivers and normalized application-level interfaces.

Do not introduce unnecessary sensor abstractions into V1, but avoid designing the PIR implementation in a way that makes additional sensors difficult to add.

## 14.5 Fleet and remote device management

A future service may manage multiple devices across homes or facilities.

Potential capabilities:

- Device registry.
- Device identity and ownership.
- Online/offline monitoring.
- Telemetry.
- Firmware distribution.
- Configuration management.
- Alerting.
- Event history.
- Device health.
- Remote diagnostics.
- Device grouping and location assignment.

The local device must remain functional if the remote service is unavailable.

---

# 15. Reliability and failure handling

The system must be designed for continuous operation.

Handle at least the following conditions:

- No Wi-Fi credentials.
- Wi-Fi connection failure.
- Wi-Fi router outage.
- Wi-Fi signal loss.
- Invalid stored configuration.
- NVS read/write failure.
- PIR disconnection or invalid signal.
- LED strip failure or unexpected output.
- OTA download failure.
- OTA validation failure.
- Interrupted OTA installation.
- Web interface client disconnection.
- Missing ESP32-H2.
- Unexpected subsystem failure.

Avoid reboot loops caused by recoverable network or sensor errors.

Use the ESP32 watchdog appropriately.

Keep sensor monitoring and lighting control responsive even when the web server or network subsystem is busy.

Use sensible timeouts and bounded retries.

Critical failures should be visible through diagnostics and, where possible, LED status indication.

---

# 16. Testing requirements

Implement tests for application logic wherever practical.

At minimum, test:

### Configuration

- Default configuration.
- Valid configuration loading.
- Invalid configuration handling.
- Configuration persistence.
- Configuration version migration.
- Factory reset.

### Motion and lighting

- Motion activates lighting.
- Repeated motion resets the timeout.
- Timeout turns lighting off.
- Disabled sensor does not trigger lighting.
- Independent strip configuration.
- Independent brightness and colour.
- Safe startup state.
- Brightness/current limit behaviour.

### Networking

- Unprovisioned startup.
- Provisioning success.
- Provisioning failure.
- Reconnection after network loss.
- Normal operation without internet access.

### Web API

- Valid requests.
- Invalid requests.
- Authentication requirements.
- Configuration updates.
- Device status reporting.
- Error responses.

### OTA

- Valid firmware image.
- Invalid image.
- Download failure.
- Integrity validation failure.
- Successful update.
- Failed boot and rollback behaviour, where testable.

Clearly separate:

1. Unit tests.
2. Host-side integration tests.
3. ESP-IDF build validation.
4. Hardware-in-the-loop tests.

Do not claim that hardware behaviour has been validated merely because the firmware compiles.

Document all hardware tests that still require the physical board, sensor and LED strips.

---

# 17. Implementation standards

Follow these standards throughout the project:

- Use the native ESP-IDF build system.
- Use CMake appropriately.
- Use the ESP-IDF component model.
- Use FastLED through its verified ESP-IDF integration.
- Keep modules independently understandable.
- Use explicit interfaces and well-defined ownership.
- Avoid unnecessary global state.
- Avoid blocking operations in time-sensitive tasks.
- Use non-blocking timers and event-driven behaviour.
- Validate all external input.
- Use clear error handling.
- Use descriptive naming.
- Document hardware-specific configuration.
- Avoid unnecessary dependencies.
- Do not use pseudocode for core functionality.
- Do not leave TODO placeholders for required V1 features.
- Do not silently omit requirements that prove difficult.

Where a requirement cannot be completed because of missing hardware, unavailable credentials, missing service infrastructure or an incompatible dependency, implement the feasible portion and document the exact limitation.

Do not fabricate successful test results.

---

# 18. Deliverables

Produce a complete project containing:

1. ESP-IDF application source.
2. FastLED integration.
3. LED manager supporting two independent strips.
4. PIR sensor manager.
5. Wi-Fi station management.
6. SoftAP provisioning.
7. Local HTTP server.
8. Embedded mobile-first web interface.
9. REST API.
10. NVS configuration persistence.
11. mDNS support.
12. OTA update infrastructure.
13. Security architecture and configuration.
14. Diagnostics.
15. Future H2 interface boundary.
16. Automated tests where practical.
17. Partition table.
18. ESP-IDF configuration defaults.
19. Build and flash instructions.
20. Hardware wiring documentation.
21. Configuration and API documentation.
22. Architecture documentation.
23. Testing and validation documentation.
24. Future expansion notes.

Include a README with a clear explanation of:

- What the device does.
- Hardware requirements.
- Required development environment.
- ESP-IDF version.
- FastLED version and integration method.
- Build instructions.
- Flash instructions.
- First-time provisioning.
- Local web interface access.
- Configuration.
- OTA architecture.
- Troubleshooting.
- Known limitations.

---

# 19. Definition of done

V1 is complete when all of the following are true:

### Build and firmware

- The project builds successfully for the selected ESP32-S3 target.
- FastLED is integrated and used for LED control.
- The application is based on ESP-IDF.
- The project has a reproducible build configuration.
- No core V1 feature is represented by pseudocode or an unimplemented placeholder.

### Hardware functionality

- Two independent WS2812-compatible strips can be controlled.
- Each strip has its own GPIO data output.
- Each strip has independent brightness, colour, effect and enable state.
- The PIR sensor can trigger the lighting.
- The timeout resets on subsequent motion.
- The lighting turns off after the configured period.
- The power architecture supports the shared 5V supply arrangement.
- Hardware assumptions and any unverified electrical requirements are documented.

### Networking and interface

- The device starts a provisioning access point when unprovisioned.
- A user can configure Wi-Fi from a mobile browser.
- Credentials are stored only after a successful connection.
- The device reconnects after network interruptions.
- The local web interface is available on the home network.
- The dashboard reports meaningful device status.
- Lighting and sensor settings can be changed through the interface.
- mDNS is supported, with IP address access as a fallback.

### Persistence and updates

- Configuration survives reboot.
- Configuration validation and versioning are implemented.
- Factory reset works.
- OTA infrastructure uses an appropriate partition arrangement.
- Firmware validation and rollback mechanisms are implemented to the extent supported by the selected configuration.
- Missing cloud infrastructure does not prevent local operation.

### Reliability and security

- Recoverable failures do not cause unnecessary reboot loops.
- Credentials are not exposed in logs or API responses.
- Administrative operations have appropriate protection.
- Development and production security configurations are distinguished.
- Irreversible security provisioning is not performed automatically.

### Documentation

- A developer can build and flash the firmware from the documentation.
- A user can provision and operate the device from the documentation.
- Hardware wiring and power requirements are documented.
- Unverified hardware assumptions and remaining physical tests are explicitly identified.

---

# 20. Instructions for the coding agent

Implement the project, not merely a plan for implementing it.

Work systematically:

1. Inspect the repository and toolchain.
2. Confirm the ESP-IDF and FastLED integration approach.
3. Establish the project structure and build configuration.
4. Implement the application state and configuration model.
5. Implement the sensor and LED managers.
6. Implement Wi-Fi provisioning and connection management.
7. Implement the local web server and browser interface.
8. Implement persistent storage and mDNS.
9. Implement OTA infrastructure.
10. Implement diagnostics, security boundaries and recovery behaviour.
11. Add tests and documentation.
12. Build the complete project and resolve compilation errors.
13. Report what has actually been tested and what still requires physical hardware.

Do not stop after producing an architecture document.

Do not ask for confirmation of every implementation decision. Make sensible, reversible engineering decisions and document them.

If a genuinely blocking hardware detail is missing, isolate it behind configuration and continue with the rest of the project. Do not invent a board pin assignment and present it as verified.

At completion, provide:

- A concise implementation report.
- The final project structure.
- Build and flash commands.
- Any required hardware configuration values.
- Test results.
- Known limitations.
- A clear list of physical tests still required.

The priority is a reliable, maintainable and fully functional V1, with a clean architecture for future expansion. Avoid implementing future capabilities prematurely.