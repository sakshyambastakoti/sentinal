/**
 * @file ble_mouse.h
 * @brief Production-grade, self-healing BLE HID Composite (Mouse + Keyboard + Consumer)
 *        for ESP32-S3 using NimBLE-Arduino.
 *
 * Key reliability features:
 * - Dual-core thread-safe event handoff (NimBLE host task on Core 0 -> loop() on Core 1)
 * - Deferred security & connection parameter negotiation (Windows/macOS/Linux/iOS/Android)
 * - Automatic stale-bond recovery for PIN/Key Missing, Auth Failure, and MIC Failure loops
 * - Self-healing advertising watchdog & clean disconnect settle delay
 * - Non-blocking fixed-size HID action queue (zero heap allocations, zero loop() stalls)
 * - Rate-limited relative mouse delta accumulator (prevents mbuf exhaustion)
 * - Clean suspend()/resume() for 2.4 GHz Wi-Fi OTA coexistence
 */

#pragma once

#include <Arduino.h>
#include <NimBLEDevice.h>
#include <NimBLEHIDDevice.h>
#include <NimBLEServer.h>
#include "../config/settings.h"

namespace Connectivity {

constexpr uint8_t MOUSE_LEFT   = 0x01;
constexpr uint8_t MOUSE_RIGHT  = 0x02;
constexpr uint8_t MOUSE_MIDDLE = 0x04;

namespace KeyCode {
    constexpr uint8_t KEY_NONE        = 0x00;
    constexpr uint8_t KEY_A           = 0x04;
    constexpr uint8_t KEY_B           = 0x05;
    constexpr uint8_t KEY_ENTER       = 0x28;
    constexpr uint8_t KEY_ESCAPE      = 0x29;
    constexpr uint8_t KEY_SPACE       = 0x2C;
    constexpr uint8_t KEY_F5          = 0x3E;
    constexpr uint8_t KEY_PAGE_UP     = 0x4B;
    constexpr uint8_t KEY_PAGE_DOWN   = 0x4E;
    constexpr uint8_t KEY_RIGHT_ARROW = 0x4F;
    constexpr uint8_t KEY_LEFT_ARROW  = 0x50;
    constexpr uint8_t KEY_DOWN_ARROW  = 0x51;
    constexpr uint8_t KEY_UP_ARROW    = 0x52;
}

namespace ConsumerKey {
    constexpr uint16_t PLAY_PAUSE     = 0x00CD;
    constexpr uint16_t VOLUME_UP      = 0x00E9;
    constexpr uint16_t VOLUME_DOWN    = 0x00EA;
    constexpr uint16_t NEXT_TRACK     = 0x00B5;
    constexpr uint16_t PREV_TRACK     = 0x00B6;
}

typedef void (*ConnectionChangeCallback)(bool connected);

class BLEMouse : public NimBLEServerCallbacks {
public:
    BLEMouse();

    /**
     * @brief Initialize NimBLE stack, security, composite HID service, and start advertising.
     */
    void begin(const char* deviceName = Config::Settings::BLE_DEVICE_NAME,
               const char* manufacturer = Config::Settings::BLE_MANUFACTURER);

    /**
     * @brief Fully stop and deinitialize NimBLE stack.
     */
    void end();

    /**
     * @brief Must be called regularly from Arduino loop() (Core 1).
     *        Processes deferred GAP events, security/conn-param negotiation,
     *        advertising watchdog, delta flushing, and non-blocking HID actions.
     */
    void update(uint32_t nowMs);

    /**
     * @brief Pause advertising and cleanly disconnect (used during Wi-Fi OTA mode
     *        to eliminate 2.4 GHz radio contention).
     */
    void suspend();

    /**
     * @brief Resume BLE advertising after leaving Wi-Fi OTA mode.
     */
    void resume();

    /**
     * @brief Delete all bonded peers from NVS flash and force fresh pairing on next connect.
     */
    void clearAllBonds();

    /**
     * @brief Print comprehensive BLE diagnostic snapshot over USB Serial.
     */
    void printStatus() const;

    bool isConnected() const { return _isConnected; }
    bool isEncrypted() const { return _isConnected && _isEncrypted; }
    bool isReady() const     { return _isConnected && _isEncrypted; }
    bool isSuspended() const { return _suspended; }
    bool isAdvertising() const;
    int  getLastDisconnectReason() const { return _lastDisconnectReason; }
    int  getBondedCount() const;
    uint16_t getCurrentMTU() const { return _currentMTU; }

    bool isMouseSubscribed() const {
        return (_pInputReport != nullptr && _pInputReport->getSubscribedCount() > 0);
    }

    bool isKeyboardSubscribed() const {
        return (_pInputReportKeyboard != nullptr && _pInputReportKeyboard->getSubscribedCount() > 0);
    }

    bool isConsumerSubscribed() const {
        return (_pInputReportConsumer != nullptr && _pInputReportConsumer->getSubscribedCount() > 0);
    }

    /**
     * @brief Send raw HID mouse report immediately if link is ready & subscribed.
     */
    bool sendReport(uint8_t buttons, int8_t dx, int8_t dy, int8_t wheel = 0);

    /**
     * @brief Queue relative cursor movement (rate-limited and delta-accumulated).
     */
    void move(int8_t dx, int8_t dy, int8_t wheel = 0);

    /**
     * @brief Queue a non-blocking wheel scroll pulse.
     */
    void scroll(int8_t wheel);

    /**
     * @brief Press a mouse button immediately.
     */
    void press(uint8_t button);

    /**
     * @brief Release a mouse button immediately.
     */
    void release(uint8_t button);

    /**
     * @brief Queue a non-blocking atomic click.
     */
    void click(uint8_t button);

    /**
     * @brief Queue a non-blocking keyboard key press & release.
     */
    void sendKey(uint8_t keycode, uint8_t modifier = 0);

    /**
     * @brief Slide advance for Presentation Remote (PowerPoint, Canva, Keynote, Google Slides).
     */
    void presentationNext();

    /**
     * @brief Slide back for Presentation Remote (PowerPoint, Canva, Keynote, Google Slides).
     */
    void presentationPrev();

    /**
     * @brief Next reel for Reel Scroller mode (Shorts / Reels / TikTok).
     */
    void reelNext();

    /**
     * @brief Previous reel for Reel Scroller mode (Shorts / Reels / TikTok).
     */
    void reelPrev();

    /**
     * @brief Queue a non-blocking consumer control media key press & release.
     */
    void sendConsumer(uint16_t usage);

    /**
     * @brief Clear pending actions and release all held buttons/keys safely (Core 1 only).
     */
    void releaseAll();

    void setConnectionChangeCallback(ConnectionChangeCallback cb) {
        _connectionCallback = cb;
    }

    static const char* disconnectReasonToString(int reason);

private:
    enum class ActionType : uint8_t {
        NONE = 0,
        CLICK,
        WHEEL,
        KEY,
        CONSUMER
    };

    struct ActionItem {
        ActionType type;
        uint8_t    a;       // button / wheel / keycode / consumer lo
        uint8_t    b;       // modifier / consumer hi
        uint16_t   holdMs;
        uint16_t   gapMs;
    };

    static constexpr uint8_t ACTION_QUEUE_SIZE = 16;

    enum class ActionPhase : uint8_t {
        IDLE = 0,
        HOLDING,
        GAP
    };

    // Thread-safe event mailbox written by Core 0 (NimBLE host task), drained by Core 1 (loop)
    struct PendingEvents {
        bool     hasConnect;
        bool     hasDisconnect;
        bool     hasAuthComplete;
        bool     hasMtuChange;
        bool     hasEncStatus;
        bool     hasConnUpdateStatus;

        uint16_t connHandle;
        bool     encrypted;
        bool     authenticated;
        bool     bonded;
        uint16_t mtu;
        int      disconnectReason;
        int      encStatus;
        int      connUpdateStatus;
        ble_addr_t peerIdAddr;
        ble_addr_t discPeerAddr;
    };

    static BLEMouse* s_instance;
    static int customGapEventHandler(struct ble_gap_event* event, void* arg);

    // Core 0 -> Core 1 synchronization
    portMUX_TYPE  _mux;
    PendingEvents _pending;

    // NimBLE handles
    NimBLEServer*         _pServer;
    NimBLEHIDDevice*      _pHid;
    NimBLECharacteristic* _pInputReport;
    NimBLECharacteristic* _pInputReportKeyboard;
    NimBLECharacteristic* _pOutputReportKeyboard;
    NimBLECharacteristic* _pInputReportConsumer;

    // Core 1 owned state
    bool     _initialized;
    bool     _suspended;
    bool     _isConnected;
    bool     _isEncrypted;
    bool     _isAuthenticated;
    bool     _isBonded;
    bool     _securityRequested;
    bool     _connParamsRequested;
    uint16_t _connHandle;
    uint16_t _currentMTU;
    uint8_t  _currentButtons;
    uint8_t  _lastReportedButtons;
    int      _lastDisconnectReason;
    ble_addr_t _peerIdAddr;
    bool     _hasPeerAddr;

    // Self-healing timers (all rollover-safe)
    uint32_t _connectedAtMs;
    uint32_t _encryptedAtMs;
    uint32_t _advRestartAtMs;
    uint32_t _lastAdvCheckMs;
    uint32_t _lastBondResetMs;
    ble_addr_t _lastBondResetAddr;
    bool     _hasLastBondResetAddr;
    uint32_t _lastMotionTxMs;
    int16_t  _pendingDx;
    int16_t  _pendingDy;
    int16_t  _pendingWheel;

    // Fixed-size non-blocking action queue (Core 1 only)
    ActionItem  _queue[ACTION_QUEUE_SIZE];
    uint8_t     _qHead;
    uint8_t     _qTail;
    ActionPhase _actionPhase;
    ActionItem  _activeAction;
    uint32_t    _actionPhaseUntilMs;

    ConnectionChangeCallback _connectionCallback;

    // Internal helpers (Core 1 only)
    void startAdvertisingNow();
    void stopAdvertisingNow();
    void enqueueAction(const ActionItem& item);
    void clearActionQueue();
    void processActionQueue(uint32_t nowMs);
    void flushPendingMotion(uint32_t nowMs);
    void sendRawKeyboard(uint8_t keycode, uint8_t modifier);
    void sendRawConsumer(uint16_t usage);
    bool maybeClearStaleBond(const ble_addr_t& addr, int reason, uint32_t nowMs);
    static bool sameAddr(const ble_addr_t& a, const ble_addr_t& b);

    // NimBLEServerCallbacks overrides (execute on Core 0 NimBLE host task!)
    void onConnect(NimBLEServer* pServer, ble_gap_conn_desc* desc) override;
    void onDisconnect(NimBLEServer* pServer, ble_gap_conn_desc* desc) override;
    void onAuthenticationComplete(ble_gap_conn_desc* desc) override;
    void onMTUChange(uint16_t mtu, ble_gap_conn_desc* desc) override;
};

} // namespace Connectivity
