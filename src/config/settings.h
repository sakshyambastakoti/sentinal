/**
 * @file settings.h
 * @brief Centralized Firmware Operational Settings and Tunable Parameters.
 */

#pragma once

#include <Arduino.h>

namespace Config {
namespace Settings {

    // =========================================================================
    // System Information
    // =========================================================================
    constexpr const char* FIRMWARE_NAME    = "Sentinal";
    constexpr const char* FIRMWARE_VERSION = "1.0.0";
    constexpr uint32_t    SERIAL_BAUD_RATE = 115200;

    // =========================================================================
    // Operating Modes
    // =========================================================================
    enum class OperatingMode : uint8_t {
        PRESENTATION = 0, // Mode 1: Presentation Remote (PowerPoint / Keynote / Canva / Slides) - 1 Blink
        AIR_MOUSE    = 1, // Mode 2: 6-Axis Desktop Air Mouse (Desktop PC / Mac) - 2 Blinks
        REEL_SCROLLER= 2, // Mode 3: Mobile Reel / Short Scroller (Instagram / TikTok / YT) - 3 Blinks
        OTA_UPDATE   = 3  // Mode 4: Wireless OTA Web Portal (Firmware Upload) - 4 Blinks / 3s Hold
    };

    // =========================================================================
    // Wireless OTA Web Portal Settings
    // =========================================================================
    constexpr const char* OTA_AP_SSID      = "Sentinal-OTA";
    constexpr const char* OTA_AP_PASS      = ""; // Open network for easy instant access
    constexpr const char* OTA_MDNS_HOST    = "sentinal";
    constexpr uint16_t    OTA_PORT         = 80;

    // =========================================================================
    // BLE HID Settings
    // =========================================================================
    constexpr const char* BLE_DEVICE_NAME              = "Sentinal";
    constexpr const char* BLE_MANUFACTURER             = "Sentinal";
    constexpr uint16_t    BLE_APPEARANCE               = 0x03C0; // Generic HID (Composite Mouse + Keyboard + Consumer)
    constexpr uint8_t     BLE_HID_FLAGS                = 0x03;   // RemoteWake (0x01) | NormallyConnectable (0x02)
    constexpr uint8_t     BLE_BATTERY_LVL              = 100;
    constexpr uint16_t    BLE_PREFERRED_MTU            = 128;
    constexpr int8_t      BLE_TX_POWER_DBM             = 6;      // Middle high-power tier: +6 dBm (range vs. Super Mini LDO stability)

    // Advertising interval in 0.625 ms units (20 ms - 40 ms for fast discovery & reconnect)
    constexpr uint16_t    BLE_ADV_MIN_INTERVAL         = 0x20;
    constexpr uint16_t    BLE_ADV_MAX_INTERVAL         = 0x40;

    // Preferred connection parameters (Apple iOS, macOS, Windows, Android, Linux compliant)
    // Interval in 1.25 ms units (15 ms - 30 ms), supervision timeout in 10 ms units (4.0 s)
    constexpr uint16_t    BLE_CONN_MIN_INTERVAL        = 12;
    constexpr uint16_t    BLE_CONN_MAX_INTERVAL        = 24;
    constexpr uint16_t    BLE_CONN_LATENCY             = 0;
    constexpr uint16_t    BLE_CONN_SUPERVISION_TIMEOUT = 400;

    // Connection state machine & self-healing timings
    constexpr uint32_t    BLE_SECURITY_RETRY_DELAY_MS     = 2500; // Wait for central to finish discovery/pairing first
    constexpr uint32_t    BLE_CONN_PARAMS_DELAY_MS        = 500;  // Wait after encryption before requesting conn params
    constexpr uint32_t    BLE_DISCONNECT_RESTART_DELAY_MS = 250;  // Controller settle time before re-advertising
    constexpr uint32_t    BLE_ADV_WATCHDOG_MS             = 2000; // Periodically verify advertising is active

    // Non-blocking HID report pacing & durations
    constexpr uint32_t    BLE_REPORT_INTERVAL_MS       = 15; // ~66 Hz max mouse reports (smooth, zero mbuf overflow)
    constexpr uint16_t    BLE_CLICK_HOLD_MS            = 35;
    constexpr uint16_t    BLE_SCROLL_HOLD_MS           = 20;
    constexpr uint16_t    BLE_KEY_HOLD_MS              = 50;
    constexpr uint16_t    BLE_KEY_GAP_MS               = 20;
    constexpr uint16_t    BLE_CONSUMER_HOLD_MS         = 25;

    // =========================================================================
    // I2C Bus Settings
    // =========================================================================
    constexpr uint32_t I2C_CLOCK_SPEED_HZ = 100000; // 100 kHz Standard-Mode
    constexpr uint32_t I2C_TIMEOUT_MS     = 100;    // Hardware timeout in ms
    constexpr uint8_t  MPU6050_ADDR_PRIMARY   = 0x68; // AD0 pulled LOW
    constexpr uint8_t  MPU6050_ADDR_SECONDARY = 0x69; // AD0 pulled HIGH (3.3V)

    // =========================================================================
    // IMU Sampling and Hardware Configuration
    // =========================================================================
    constexpr uint32_t IMU_SAMPLE_INTERVAL_MS = 10;   // 100 Hz IMU acquisition loop
    constexpr float    GYRO_SCALE_250DPS      = 131.0f; // LSB / (deg/sec)
    constexpr float    ACCEL_SCALE_2G         = 16384.0f; // LSB / g
    constexpr uint8_t  MPU6050_DLPF_CONFIG    = 0x02; // ~98 Hz DLPF bandwidth

    // =========================================================================
    // IMU Stationary Calibration
    // =========================================================================
    constexpr uint32_t CALIBRATION_DURATION_MS = 2000;
    constexpr uint16_t CALIBRATION_SAMPLE_COUNT = 200;
    constexpr float    CALIBRATION_MAX_MOTION_THRESHOLD_DPS = 4.0f;

    // =========================================================================
    // Motion Processing & Cursor Tuning
    // =========================================================================
    enum GyroAxis : uint8_t {
        AXIS_X = 0,
        AXIS_Y = 1,
        AXIS_Z = 2
    };

    constexpr GyroAxis AXIS_MAP_X   = AXIS_Z;  // Yaw rate drives cursor X
    constexpr bool     INVERT_X     = true;    // Corrected: Inverted to match physical motion (left = left, right = right)
    constexpr GyroAxis AXIS_MAP_Y   = AXIS_X;  // Pitch rate drives cursor Y
    constexpr bool     INVERT_Y     = true;    // Matches physical motion (up = up, down = down)

    constexpr float GYRO_DEADZONE_DPS = 1.25f;
    constexpr float SENSITIVITY_X     = 0.15f;
    constexpr float SENSITIVITY_Y     = 0.15f;
    constexpr float FILTER_ALPHA      = 0.45f;

    constexpr bool  ACCEL_ENABLED     = true;
    constexpr float ACCEL_THRESHOLD   = 22.0f;
    constexpr float ACCEL_GAIN        = 0.018f;
    constexpr float ACCEL_MAX_SCALE   = 3.5f;

    constexpr int8_t HID_REPORT_MIN   = -127;
    constexpr int8_t HID_REPORT_MAX   = 127;

    // =========================================================================
    // Button Timing and Debounce Parameters
    // =========================================================================
    constexpr uint32_t BUTTON_DEBOUNCE_MS     = 25;   // 25 ms debounce filter
    constexpr uint32_t BUTTON_LONG_PRESS_MS   = 700;  // 700 ms to trigger long press (Buttons A & B)
    constexpr uint32_t BUTTON_MODE_HOLD_MS    = 3000; // 3000 ms (3 seconds) to trigger Wireless OTA Web Portal
    constexpr uint32_t BUTTON_SIMULTANEOUS_MS = 50;   // Window to detect chorded press
    constexpr uint32_t BUTTON_STUCK_WARN_MS   = 25000;

    // =========================================================================
    // Diagnostics & Watchdog
    // =========================================================================
    constexpr uint32_t HEARTBEAT_INTERVAL_MS  = 5000;
    constexpr uint32_t MAX_I2C_RECOVERY_TRIES = 5;

} // namespace Settings
} // namespace Config
