/**
 * @file ble_mouse.cpp
 * @brief Production-grade, self-healing BLE HID Composite (Mouse + Keyboard + Consumer)
 *        using NimBLE-Arduino 1.4.x on ESP32-S3.
 */

#include "ble_mouse.h"
#include <esp_bt.h>
#include <cstring>

namespace Connectivity {

BLEMouse* BLEMouse::s_instance = nullptr;

static const uint8_t hidReportMap[] = {
    // -------------------------------------------------------------------------
    // Report ID 1: Mouse (3 Buttons + Relative X/Y + Wheel)
    // -------------------------------------------------------------------------
    0x05, 0x01,                    // USAGE_PAGE (Generic Desktop)
    0x09, 0x02,                    // USAGE (Mouse)
    0xa1, 0x01,                    // COLLECTION (Application)
    0x85, 0x01,                    //   REPORT_ID (1)
    0x09, 0x01,                    //   USAGE (Pointer)
    0xa1, 0x00,                    //   COLLECTION (Physical)
    0x05, 0x09,                    //     USAGE_PAGE (Button)
    0x19, 0x01,                    //     USAGE_MINIMUM (Button 1)
    0x29, 0x03,                    //     USAGE_MAXIMUM (Button 3)
    0x15, 0x00,                    //     LOGICAL_MINIMUM (0)
    0x25, 0x01,                    //     LOGICAL_MAXIMUM (1)
    0x75, 0x01,                    //     REPORT_SIZE (1)
    0x95, 0x03,                    //     REPORT_COUNT (3)
    0x81, 0x02,                    //     INPUT (Data,Var,Abs)
    0x75, 0x05,                    //     REPORT_SIZE (5)
    0x95, 0x01,                    //     REPORT_COUNT (1)
    0x81, 0x03,                    //     INPUT (Cnst,Var,Abs) - Padding
    0x05, 0x01,                    //     USAGE_PAGE (Generic Desktop)
    0x09, 0x30,                    //     USAGE (X)
    0x09, 0x31,                    //     USAGE (Y)
    0x09, 0x38,                    //     USAGE (Wheel)
    0x15, 0x81,                    //     LOGICAL_MINIMUM (-127)
    0x25, 0x7f,                    //     LOGICAL_MAXIMUM (127)
    0x75, 0x08,                    //     REPORT_SIZE (8)
    0x95, 0x03,                    //     REPORT_COUNT (3)
    0x81, 0x06,                    //     INPUT (Data,Var,Rel)
    0xc0,                          //   END_COLLECTION
    0xc0,                          // END_COLLECTION

    // -------------------------------------------------------------------------
    // Report ID 2: Keyboard (Standard 6-Key Rollover + Modifiers + Output LEDs)
    // -------------------------------------------------------------------------
    0x05, 0x01,                    // USAGE_PAGE (Generic Desktop)
    0x09, 0x06,                    // USAGE (Keyboard)
    0xa1, 0x01,                    // COLLECTION (Application)
    0x85, 0x02,                    //   REPORT_ID (2)
    0x05, 0x07,                    //   USAGE_PAGE (Keyboard/Keypad)
    0x19, 0xe0,                    //   USAGE_MINIMUM (Keyboard Left Control)
    0x29, 0xe7,                    //   USAGE_MAXIMUM (Keyboard Right GUI)
    0x15, 0x00,                    //   LOGICAL_MINIMUM (0)
    0x25, 0x01,                    //   LOGICAL_MAXIMUM (1)
    0x75, 0x01,                    //   REPORT_SIZE (1)
    0x95, 0x08,                    //   REPORT_COUNT (8)
    0x81, 0x02,                    //   INPUT (Data,Var,Abs) - Modifier Byte
    0x95, 0x01,                    //   REPORT_COUNT (1)
    0x75, 0x08,                    //   REPORT_SIZE (8)
    0x81, 0x01,                    //   INPUT (Cnst,Ary,Abs) - Reserved Byte
    0x95, 0x05,                    //   REPORT_COUNT (5)
    0x75, 0x01,                    //   REPORT_SIZE (1)
    0x05, 0x08,                    //   USAGE_PAGE (LEDs)
    0x19, 0x01,                    //   USAGE_MINIMUM (Num Lock)
    0x29, 0x05,                    //   USAGE_MAXIMUM (Kana)
    0x91, 0x02,                    //   OUTPUT (Data,Var,Abs) - LED Output Report
    0x95, 0x01,                    //   REPORT_COUNT (1)
    0x75, 0x03,                    //   REPORT_SIZE (3)
    0x91, 0x01,                    //   OUTPUT (Cnst,Ary,Abs) - LED Padding
    0x95, 0x06,                    //   REPORT_COUNT (6)
    0x75, 0x08,                    //   REPORT_SIZE (8)
    0x15, 0x00,                    //   LOGICAL_MINIMUM (0)
    0x25, 0x65,                    //   LOGICAL_MAXIMUM (101 keys)
    0x05, 0x07,                    //   USAGE_PAGE (Keyboard/Keypad)
    0x19, 0x00,                    //   USAGE_MINIMUM (0)
    0x29, 0x65,                    //   USAGE_MAXIMUM (101)
    0x81, 0x00,                    //   INPUT (Data,Ary,Abs) - 6 Key Array
    0xc0,                          // END_COLLECTION

    // -------------------------------------------------------------------------
    // Report ID 3: Consumer Devices (Media / Volume / Play / Pause)
    // -------------------------------------------------------------------------
    0x05, 0x0c,                    // USAGE_PAGE (Consumer Devices)
    0x09, 0x01,                    // USAGE (Consumer Control)
    0xa1, 0x01,                    // COLLECTION (Application)
    0x85, 0x03,                    //   REPORT_ID (3)
    0x15, 0x00,                    //   LOGICAL_MINIMUM (0)
    0x26, 0xff, 0x03,              //   LOGICAL_MAXIMUM (1023)
    0x19, 0x00,                    //   USAGE_MINIMUM (0)
    0x2a, 0xff, 0x03,              //   USAGE_MAXIMUM (1023)
    0x75, 0x10,                    //   REPORT_SIZE (16)
    0x95, 0x01,                    //   REPORT_COUNT (1)
    0x81, 0x00,                    //   INPUT (Data,Ary,Abs)
    0xc0                           // END_COLLECTION
};

const char* BLEMouse::disconnectReasonToString(int reason) {
    // NimBLE wraps HCI disconnect errors with BLE_HS_ERR_HCI_BASE (0x200)
    switch (reason) {
        case 0x00:  return "NONE";
        case 0x205: return "AUTH_FAILURE (stale bond or pairing rejected)";
        case 0x206: return "PIN_OR_KEY_MISSING (stale bond mismatch)";
        case 0x208: return "CONNECTION_TIMEOUT (supervision timeout / RF drop)";
        case 0x213: return "REMOTE_USER_TERMINATED (host disconnected)";
        case 0x214: return "REMOTE_LOW_RESOURCES";
        case 0x215: return "REMOTE_POWER_OFF";
        case 0x216: return "LOCAL_HOST_TERMINATED (ESP32 terminated)";
        case 0x21A: return "UNSUPPORTED_REMOTE_FEATURE";
        case 0x222: return "LL_RESPONSE_TIMEOUT (link parameter/encryption timeout)";
        case 0x228: return "INSTANT_PASSED";
        case 0x229: return "PAIRING_WITH_UNIT_KEY_NOT_SUPPORTED";
        case 0x23B: return "UNACCEPTABLE_CONN_PARAMS";
        case 0x23D: return "MIC_FAILURE (stale encryption key)";
        case 0x23E: return "CONN_FAILED_TO_ESTABLISH";
        default:    return "OTHER_BLE_ERROR";
    }
}

bool BLEMouse::sameAddr(const ble_addr_t& a, const ble_addr_t& b) {
    return (a.type == b.type && memcmp(a.val, b.val, sizeof(a.val)) == 0);
}

BLEMouse::BLEMouse()
    : _mux(portMUX_INITIALIZER_UNLOCKED),
      _pending{},
      _pServer(nullptr),
      _pHid(nullptr),
      _pInputReport(nullptr),
      _pInputReportKeyboard(nullptr),
      _pOutputReportKeyboard(nullptr),
      _pInputReportConsumer(nullptr),
      _initialized(false),
      _suspended(false),
      _isConnected(false),
      _isEncrypted(false),
      _isAuthenticated(false),
      _isBonded(false),
      _securityRequested(false),
      _connParamsRequested(false),
      _connHandle(BLE_HS_CONN_HANDLE_NONE),
      _currentMTU(23),
      _currentButtons(0),
      _lastReportedButtons(0),
      _lastDisconnectReason(0),
      _peerIdAddr{},
      _hasPeerAddr(false),
      _connectedAtMs(0),
      _encryptedAtMs(0),
      _advRestartAtMs(0),
      _lastAdvCheckMs(0),
      _lastBondResetMs(0),
      _lastBondResetAddr{},
      _hasLastBondResetAddr(false),
      _lastMotionTxMs(0),
      _pendingDx(0),
      _pendingDy(0),
      _pendingWheel(0),
      _queue{},
      _qHead(0),
      _qTail(0),
      _actionPhase(ActionPhase::IDLE),
      _activeAction{},
      _actionPhaseUntilMs(0),
      _connectionCallback(nullptr) {}

int BLEMouse::customGapEventHandler(struct ble_gap_event* event, void* arg) {
    (void)arg;
    BLEMouse* self = s_instance;
    if (self == nullptr || event == nullptr) {
        return 0;
    }

    switch (event->type) {
        case BLE_GAP_EVENT_DISCONNECT:
            portENTER_CRITICAL(&self->_mux);
            self->_pending.disconnectReason = event->disconnect.reason;
            self->_pending.discPeerAddr     = event->disconnect.conn.peer_id_addr;
            self->_pending.hasDisconnect    = true;
            portEXIT_CRITICAL(&self->_mux);
            break;

        case BLE_GAP_EVENT_ENC_CHANGE:
            portENTER_CRITICAL(&self->_mux);
            self->_pending.encStatus    = event->enc_change.status;
            self->_pending.hasEncStatus = true;
            portEXIT_CRITICAL(&self->_mux);
            break;

        case BLE_GAP_EVENT_CONN_UPDATE:
            portENTER_CRITICAL(&self->_mux);
            self->_pending.connUpdateStatus    = event->conn_update.status;
            self->_pending.hasConnUpdateStatus = true;
            portEXIT_CRITICAL(&self->_mux);
            break;

        default:
            break;
    }

    return 0;
}

// =============================================================================
// NimBLEServerCallbacks (RUN ON CORE 0 - NO Serial, NO delay, NO notify!)
// =============================================================================
void BLEMouse::onConnect(NimBLEServer* pServer, ble_gap_conn_desc* desc) {
    (void)pServer;
    portENTER_CRITICAL(&_mux);
    _pending.connHandle    = desc->conn_handle;
    _pending.encrypted     = (desc->sec_state.encrypted != 0);
    _pending.authenticated = (desc->sec_state.authenticated != 0);
    _pending.bonded        = (desc->sec_state.bonded != 0);
    _pending.peerIdAddr    = desc->peer_id_addr;
    _pending.hasConnect    = true;
    portEXIT_CRITICAL(&_mux);
}

void BLEMouse::onDisconnect(NimBLEServer* pServer, ble_gap_conn_desc* desc) {
    (void)pServer;
    portENTER_CRITICAL(&_mux);
    if (desc != nullptr) {
        _pending.discPeerAddr = desc->peer_id_addr;
    }
    _pending.hasDisconnect = true;
    portEXIT_CRITICAL(&_mux);
}

void BLEMouse::onAuthenticationComplete(ble_gap_conn_desc* desc) {
    portENTER_CRITICAL(&_mux);
    _pending.connHandle      = desc->conn_handle;
    _pending.encrypted       = (desc->sec_state.encrypted != 0);
    _pending.authenticated   = (desc->sec_state.authenticated != 0);
    _pending.bonded          = (desc->sec_state.bonded != 0);
    _pending.peerIdAddr      = desc->peer_id_addr;
    _pending.hasAuthComplete = true;
    portEXIT_CRITICAL(&_mux);
}

void BLEMouse::onMTUChange(uint16_t mtu, ble_gap_conn_desc* desc) {
    (void)desc;
    portENTER_CRITICAL(&_mux);
    _pending.mtu          = mtu;
    _pending.hasMtuChange = true;
    portEXIT_CRITICAL(&_mux);
}

// =============================================================================
// Lifecycle
// =============================================================================
static esp_power_level_t dbmToEspPowerLevel(int8_t dbm) {
    if (dbm >= 9)  return ESP_PWR_LVL_P9;
    if (dbm >= 6)  return ESP_PWR_LVL_P6;
    if (dbm >= 3)  return ESP_PWR_LVL_P3;
    if (dbm >= 0)  return ESP_PWR_LVL_N0;
    if (dbm >= -3) return ESP_PWR_LVL_N3;
    if (dbm >= -6) return ESP_PWR_LVL_N6;
    if (dbm >= -9) return ESP_PWR_LVL_N9;
    return ESP_PWR_LVL_N12;
}

void BLEMouse::begin(const char* deviceName, const char* manufacturer) {
    s_instance = this;

    NimBLEDevice::init(deviceName);

    // Configured TX power (+6 dBm default): strong room-wide range with clean Super Mini LDO headroom
    const esp_power_level_t txLevel = dbmToEspPowerLevel(Config::Settings::BLE_TX_POWER_DBM);
    NimBLEDevice::setPower(txLevel, ESP_BLE_PWR_TYPE_DEFAULT);
    NimBLEDevice::setPower(txLevel, ESP_BLE_PWR_TYPE_ADV);

    // Modest MTU avoids fragmentation issues on older host controllers while keeping reports fast
    NimBLEDevice::setMTU(Config::Settings::BLE_PREFERRED_MTU);

    // Universal BLE HID Security: Just Works + Bonding + Secure Connections
    NimBLEDevice::setSecurityAuth(true, false, true);
    NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
    NimBLEDevice::setSecurityInitKey(BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID);
    NimBLEDevice::setSecurityRespKey(BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID);

    // Observe raw GAP events (disconnect reason, enc_change status, conn_update status)
    NimBLEDevice::setCustomGapHandler(BLEMouse::customGapEventHandler);

    _pServer = NimBLEDevice::createServer();
    _pServer->setCallbacks(this, false); // BLEMouse is statically owned; do not delete
    // Manage advertising restart on Core 1 with a settle delay (and honor OTA suspend)
    _pServer->advertiseOnDisconnect(false);

    _pHid = new NimBLEHIDDevice(_pServer);
    _pHid->reportMap(const_cast<uint8_t*>(hidReportMap), sizeof(hidReportMap));
    _pHid->manufacturer(manufacturer);
    _pHid->pnp(0x02, 0xe502, 0xa111, 0x0210);
    _pHid->hidInfo(0x00, Config::Settings::BLE_HID_FLAGS);
    _pHid->setBatteryLevel(Config::Settings::BLE_BATTERY_LVL);

    _pInputReport          = _pHid->inputReport(1);
    _pInputReportKeyboard  = _pHid->inputReport(2);
    _pOutputReportKeyboard = _pHid->outputReport(2);
    _pInputReportConsumer  = _pHid->inputReport(3);

    _pHid->startServices();

    // Advertising payload math (max 31 bytes):
    // Flags (3) + Appearance (4) + 2x 16-bit UUIDs (6) + "Sentinal" (10) + Slave Itvl (6) = 29 bytes
    NimBLEAdvertising* pAdvertising = NimBLEDevice::getAdvertising();
    pAdvertising->reset();
    pAdvertising->setAppearance(Config::Settings::BLE_APPEARANCE);
    pAdvertising->addServiceUUID(_pHid->hidService()->getUUID()); // 0x1812 (HID Service)
    pAdvertising->addServiceUUID(NimBLEUUID((uint16_t)0x180F));   // 0x180F (Battery Service)
    pAdvertising->setMinInterval(Config::Settings::BLE_ADV_MIN_INTERVAL);
    pAdvertising->setMaxInterval(Config::Settings::BLE_ADV_MAX_INTERVAL);
    pAdvertising->setMinPreferred(Config::Settings::BLE_CONN_MIN_INTERVAL);
    pAdvertising->setMaxPreferred(Config::Settings::BLE_CONN_MAX_INTERVAL);
    pAdvertising->setScanResponse(true);

    _initialized = true;
    _suspended = false;
    _advRestartAtMs = 0;
    _lastAdvCheckMs = millis();

    startAdvertisingNow();
    Serial.printf("[BLE] Ready: name='%s' TX=+%d dBm MTU=%u Bonds=%d\n",
                  deviceName,
                  Config::Settings::BLE_TX_POWER_DBM,
                  Config::Settings::BLE_PREFERRED_MTU,
                  getBondedCount());
}

void BLEMouse::end() {
    if (!_initialized) return;

    clearActionQueue();
    stopAdvertisingNow();

    if (_pServer != nullptr) {
        if (_isConnected && _connHandle != BLE_HS_CONN_HANDLE_NONE) {
            _pServer->disconnect(_connHandle, BLE_ERR_REM_USER_CONN_TERM);
        }
        NimBLEDevice::deinit(true);
    }

    _pServer = nullptr;
    _pHid = nullptr;
    _pInputReport = nullptr;
    _pInputReportKeyboard = nullptr;
    _pOutputReportKeyboard = nullptr;
    _pInputReportConsumer = nullptr;
    _initialized = false;
    _isConnected = false;
    _isEncrypted = false;
    _isAuthenticated = false;
    _isBonded = false;
    _connHandle = BLE_HS_CONN_HANDLE_NONE;
    s_instance = nullptr;
}

void BLEMouse::startAdvertisingNow() {
    if (!_initialized || _suspended || _isConnected) return;

    NimBLEAdvertising* pAdv = NimBLEDevice::getAdvertising();
    if (pAdv != nullptr && !pAdv->isAdvertising()) {
        bool ok = pAdv->start();
        if (!ok) {
            Serial.println("[BLE_WARN] Failed to start advertising; watchdog will retry.");
        }
    }
}

void BLEMouse::stopAdvertisingNow() {
    if (!_initialized) return;

    NimBLEAdvertising* pAdv = NimBLEDevice::getAdvertising();
    if (pAdv != nullptr && pAdv->isAdvertising()) {
        pAdv->stop();
    }
}

void BLEMouse::suspend() {
    if (!_initialized || _suspended) return;

    _suspended = true;
    clearActionQueue();
    _pendingDx = 0;
    _pendingDy = 0;
    _pendingWheel = 0;

    Serial.println("[BLE] Suspending BLE for Wi-Fi OTA mode...");
    stopAdvertisingNow();
    if (_pServer != nullptr && _isConnected && _connHandle != BLE_HS_CONN_HANDLE_NONE) {
        _pServer->disconnect(_connHandle, BLE_ERR_REM_USER_CONN_TERM);
    }
}

void BLEMouse::resume() {
    if (!_initialized || !_suspended) return;

    _suspended = false;
    _advRestartAtMs = millis() + Config::Settings::BLE_DISCONNECT_RESTART_DELAY_MS;
    Serial.println("[BLE] Resuming BLE advertising after Wi-Fi OTA mode...");
}

void BLEMouse::clearAllBonds() {
    if (!_initialized) return;

    Serial.printf("[BLE] Clearing all %d bonded peer(s) from NVS...\n", getBondedCount());
    NimBLEDevice::deleteAllBonds();
    _hasLastBondResetAddr = false;

    if (_pServer != nullptr && _isConnected && _connHandle != BLE_HS_CONN_HANDLE_NONE) {
        _pServer->disconnect(_connHandle, BLE_ERR_REM_USER_CONN_TERM);
    } else if (!_suspended) {
        _advRestartAtMs = millis() + Config::Settings::BLE_DISCONNECT_RESTART_DELAY_MS;
    }
    Serial.println("[BLE] All bonds cleared. Remove/Forget 'Sentinal' on your phone/PC and re-pair.");
}

bool BLEMouse::isAdvertising() const {
    if (!_initialized) return false;
    NimBLEAdvertising* pAdv = NimBLEDevice::getAdvertising();
    return (pAdv != nullptr && pAdv->isAdvertising());
}

int BLEMouse::getBondedCount() const {
    if (!_initialized) return 0;
    return NimBLEDevice::getNumBonds();
}

void BLEMouse::printStatus() const {
    Serial.println("\n---------------- BLE STATUS ----------------");
    Serial.printf("Device Name:       %s | TX Power: %+d dBm\n",
                  Config::Settings::BLE_DEVICE_NAME,
                  Config::Settings::BLE_TX_POWER_DBM);
    Serial.printf("State:             %s\n",
                  _suspended ? "SUSPENDED (OTA)" :
                  (_isConnected ? (_isEncrypted ? "CONNECTED & ENCRYPTED" : "CONNECTED (PAIRING/UNENCRYPTED)") :
                   (isAdvertising() ? "ADVERTISING" : "IDLE")));
    Serial.printf("Conn Handle:       0x%04X | MTU: %u\n", _connHandle, _currentMTU);
    Serial.printf("Security:          enc=%d auth=%d bonded=%d | Saved Bonds: %d\n",
                  _isEncrypted ? 1 : 0,
                  _isAuthenticated ? 1 : 0,
                  _isBonded ? 1 : 0,
                  getBondedCount());
    Serial.printf("Subscriptions:     Mouse=%u | Keyboard=%u | Consumer=%u\n",
                  _pInputReport ? static_cast<unsigned>(_pInputReport->getSubscribedCount()) : 0U,
                  _pInputReportKeyboard ? static_cast<unsigned>(_pInputReportKeyboard->getSubscribedCount()) : 0U,
                  _pInputReportConsumer ? static_cast<unsigned>(_pInputReportConsumer->getSubscribedCount()) : 0U);
    if (_hasPeerAddr) {
        NimBLEAddress addr(_peerIdAddr);
        Serial.printf("Peer Address:      %s (type=%u)\n", addr.toString().c_str(), _peerIdAddr.type);
    }
    if (_lastDisconnectReason != 0) {
        Serial.printf("Last Disconnect:   0x%03X (%s)\n",
                      _lastDisconnectReason,
                      disconnectReasonToString(_lastDisconnectReason));
    }
    Serial.println("--------------------------------------------\n");
}

bool BLEMouse::maybeClearStaleBond(const ble_addr_t& addr, int reason, uint32_t nowMs) {
    // Only auto-delete on genuine encryption/key mismatch errors
    bool isKeyFailure = (reason == 0x205 || // AUTH_FAILURE
                         reason == 0x206 || // PIN_OR_KEY_MISSING
                         reason == 0x23D);  // MIC_FAILURE
    if (!isKeyFailure) {
        return false;
    }

    NimBLEAddress peerAddr(addr);
    if (!NimBLEDevice::isBonded(peerAddr)) {
        return false;
    }

    // Rate-limit NVS bond erasure per peer to protect flash longevity
    if (_hasLastBondResetAddr && sameAddr(_lastBondResetAddr, addr) &&
        (nowMs - _lastBondResetMs) < 5000) {
        return false;
    }

    _lastBondResetAddr = addr;
    _lastBondResetMs = nowMs;
    _hasLastBondResetAddr = true;

    bool removed = NimBLEDevice::deleteBond(peerAddr);
    Serial.printf("[BLE_RECOVERY] Deleted stale bond for %s (reason=0x%03X): %s\n",
                  peerAddr.toString().c_str(), reason, removed ? "OK" : "FAILED");
    return removed;
}

// =============================================================================
// Core 1 Executive Pump
// =============================================================================
void BLEMouse::update(uint32_t nowMs) {
    if (!_initialized) return;

    // 1. Atomically snapshot and clear any pending Core 0 GAP events
    PendingEvents evt;
    portENTER_CRITICAL(&_mux);
    evt = _pending;
    _pending = PendingEvents{};
    portEXIT_CRITICAL(&_mux);

    // 2. Process Connect event
    if (evt.hasConnect) {
        _isConnected         = true;
        _isEncrypted         = evt.encrypted;
        _isAuthenticated     = evt.authenticated;
        _isBonded            = evt.bonded;
        _connHandle          = evt.connHandle;
        _peerIdAddr          = evt.peerIdAddr;
        _hasPeerAddr         = true;
        _currentMTU          = (_pServer != nullptr) ? _pServer->getPeerMTU(evt.connHandle) : 23;
        _currentButtons      = 0;
        _lastReportedButtons = 0;
        _pendingDx           = 0;
        _pendingDy           = 0;
        _pendingWheel        = 0;
        _connectedAtMs       = nowMs;
        _encryptedAtMs       = evt.encrypted ? nowMs : 0;
        _securityRequested   = false;
        _connParamsRequested = false;
        _advRestartAtMs      = 0;

        NimBLEAddress addr(evt.peerIdAddr);
        Serial.printf("[BLE] Connected to %s (handle=0x%04X, enc=%d, bonded=%d)\n",
                      addr.toString().c_str(), _connHandle,
                      _isEncrypted ? 1 : 0, _isBonded ? 1 : 0);

        if (_connectionCallback) {
            _connectionCallback(true);
        }
    }

    // 3. Process MTU Update
    if (evt.hasMtuChange && _isConnected) {
        _currentMTU = evt.mtu;
        Serial.printf("[BLE] MTU updated: %u\n", _currentMTU);
    }

    // 4. Process Encryption Status Change
    if (evt.hasEncStatus) {
        if (evt.encStatus != 0) {
            Serial.printf("[BLE_WARN] Encryption change failed: status=0x%03X (%s)\n",
                          evt.encStatus, disconnectReasonToString(evt.encStatus));
            if (_hasPeerAddr) {
                maybeClearStaleBond(_peerIdAddr, evt.encStatus, nowMs);
            }
        }
    }

    // 5. Process Authentication Complete
    if (evt.hasAuthComplete && _isConnected) {
        _isEncrypted     = evt.encrypted;
        _isAuthenticated = evt.authenticated;
        _isBonded        = evt.bonded;
        _peerIdAddr      = evt.peerIdAddr;
        _hasPeerAddr     = true;

        Serial.printf("[BLE] Auth complete: encrypted=%d, authenticated=%d, bonded=%d\n",
                      _isEncrypted ? 1 : 0, _isAuthenticated ? 1 : 0, _isBonded ? 1 : 0);

        if (_isEncrypted) {
            _encryptedAtMs = nowMs;
        } else {
            // Do not forcefully terminate here: some hosts emit an intermediate unencrypted
            // status while retrying pairing. Stale bonds are cleaned up on real key errors
            // (0x205 / 0x206 / 0x23D) reported by ENC_CHANGE / DISCONNECT.
            Serial.println("[BLE_WARN] Auth event reported unencrypted link; awaiting host completion or retry.");
        }
    }

    // 6. Process Connection Parameter Update Result
    if (evt.hasConnUpdateStatus && evt.connUpdateStatus != 0) {
        Serial.printf("[BLE_WARN] Conn param update status=0x%03X\n", evt.connUpdateStatus);
    }

    // 7. Process Disconnect event (always after connect/auth so state ends consistent)
    if (evt.hasDisconnect) {
        int disconnectReason = evt.disconnectReason;
        if (disconnectReason != 0) {
            _lastDisconnectReason = disconnectReason;
        }

        bool wasConnected = _isConnected;
        _isConnected         = false;
        _isEncrypted         = false;
        _isAuthenticated     = false;
        _isBonded            = false;
        _securityRequested   = false;
        _connParamsRequested = false;
        _connHandle          = BLE_HS_CONN_HANDLE_NONE;
        _currentButtons      = 0;
        _lastReportedButtons = 0;
        _pendingDx           = 0;
        _pendingDy           = 0;
        _pendingWheel        = 0;
        clearActionQueue();

        Serial.printf("[BLE] Disconnected! Reason: 0x%03X (%s)\n",
                      disconnectReason,
                      disconnectReasonToString(disconnectReason));

        maybeClearStaleBond(evt.discPeerAddr, disconnectReason, nowMs);

        if (!_suspended) {
            _advRestartAtMs = nowMs + Config::Settings::BLE_DISCONNECT_RESTART_DELAY_MS;
        }

        if (wasConnected && _connectionCallback) {
            _connectionCallback(false);
        }
    }

    // 8. Deferred Security Request (gives central 1s to initiate pairing first)
    if (_isConnected && !_isEncrypted && !_securityRequested &&
        (nowMs - _connectedAtMs) >= Config::Settings::BLE_SECURITY_RETRY_DELAY_MS) {
        _securityRequested = true;
        Serial.println("[BLE] Initiating security/encryption handshake...");
        int rc = NimBLEDevice::startSecurity(_connHandle);
        if (rc != 0) {
            Serial.printf("[BLE_WARN] startSecurity returned rc=%d\n", rc);
        }
    }

    // 9. Deferred Connection Parameter Negotiation (only AFTER encryption + settle!)
    if (_isConnected && _isEncrypted && !_connParamsRequested &&
        _pServer != nullptr && _connHandle != BLE_HS_CONN_HANDLE_NONE &&
        (nowMs - _encryptedAtMs) >= Config::Settings::BLE_CONN_PARAMS_DELAY_MS) {
        _connParamsRequested = true;
        _pServer->updateConnParams(
            _connHandle,
            Config::Settings::BLE_CONN_MIN_INTERVAL,
            Config::Settings::BLE_CONN_MAX_INTERVAL,
            Config::Settings::BLE_CONN_LATENCY,
            Config::Settings::BLE_CONN_SUPERVISION_TIMEOUT
        );
        Serial.printf("[BLE] Requested HID conn params (15-30ms, latency=%u, timeout=%u0ms)\n",
                      Config::Settings::BLE_CONN_LATENCY,
                      Config::Settings::BLE_CONN_SUPERVISION_TIMEOUT);
    }

    // 10. Non-blocking HID action queue & rate-limited mouse movement flush
    if (_isConnected && _isEncrypted) {
        processActionQueue(nowMs);
        flushPendingMotion(nowMs);
    }

    // 11. Self-healing Advertising Restart & Watchdog
    if (!_suspended && !_isConnected) {
        if (_advRestartAtMs != 0 && static_cast<int32_t>(nowMs - _advRestartAtMs) >= 0) {
            _advRestartAtMs = 0;
            _lastAdvCheckMs = nowMs;
            startAdvertisingNow();
        } else if ((nowMs - _lastAdvCheckMs) >= Config::Settings::BLE_ADV_WATCHDOG_MS) {
            _lastAdvCheckMs = nowMs;
            if (!isAdvertising()) {
                Serial.println("[BLE_WATCHDOG] Advertising stopped unexpectedly; restarting...");
                startAdvertisingNow();
            }
        }
    }
}

// =============================================================================
// Low-level HID Report Transmission
// =============================================================================
bool BLEMouse::sendReport(uint8_t buttons, int8_t dx, int8_t dy, int8_t wheel) {
    if (!_isConnected || !_isEncrypted || _pInputReport == nullptr ||
        _pInputReport->getSubscribedCount() == 0) {
        return false;
    }

    // Report suppression: avoid redundant packets
    if (dx == 0 && dy == 0 && wheel == 0 && buttons == _lastReportedButtons) {
        return false;
    }

    uint8_t report[4] = {
        buttons,
        static_cast<uint8_t>(dx),
        static_cast<uint8_t>(dy),
        static_cast<uint8_t>(wheel)
    };

    _pInputReport->setValue(report, sizeof(report));
    _pInputReport->notify();
    _lastReportedButtons = buttons;
    return true;
}

void BLEMouse::sendRawKeyboard(uint8_t keycode, uint8_t modifier) {
    if (!_isConnected || !_isEncrypted || _pInputReportKeyboard == nullptr ||
        _pInputReportKeyboard->getSubscribedCount() == 0) {
        return;
    }
    uint8_t keyReport[8] = {modifier, 0, keycode, 0, 0, 0, 0, 0};
    _pInputReportKeyboard->setValue(keyReport, sizeof(keyReport));
    _pInputReportKeyboard->notify();
}

void BLEMouse::sendRawConsumer(uint16_t usage) {
    if (!_isConnected || !_isEncrypted || _pInputReportConsumer == nullptr ||
        _pInputReportConsumer->getSubscribedCount() == 0) {
        return;
    }
    uint8_t consumerReport[2] = {
        static_cast<uint8_t>(usage & 0xFF),
        static_cast<uint8_t>((usage >> 8) & 0xFF)
    };
    _pInputReportConsumer->setValue(consumerReport, sizeof(consumerReport));
    _pInputReportConsumer->notify();
}

// =============================================================================
// Rate-Limited Relative Mouse Accumulator
// =============================================================================
void BLEMouse::move(int8_t dx, int8_t dy, int8_t wheel) {
    if (!_isConnected || !_isEncrypted) return;

    int32_t nextX = static_cast<int32_t>(_pendingDx) + dx;
    int32_t nextY = static_cast<int32_t>(_pendingDy) + dy;
    int32_t nextW = static_cast<int32_t>(_pendingWheel) + wheel;

    if (nextX > 1000) nextX = 1000;
    if (nextX < -1000) nextX = -1000;
    if (nextY > 1000) nextY = 1000;
    if (nextY < -1000) nextY = -1000;
    if (nextW > 127) nextW = 127;
    if (nextW < -127) nextW = -127;

    _pendingDx    = static_cast<int16_t>(nextX);
    _pendingDy    = static_cast<int16_t>(nextY);
    _pendingWheel = static_cast<int16_t>(nextW);
}

void BLEMouse::flushPendingMotion(uint32_t nowMs) {
    if (_pendingDx == 0 && _pendingDy == 0 && _pendingWheel == 0) {
        return;
    }
    if ((nowMs - _lastMotionTxMs) < Config::Settings::BLE_REPORT_INTERVAL_MS) {
        return;
    }

    int8_t sendX = (_pendingDx > 127) ? 127 : (_pendingDx < -127 ? -127 : static_cast<int8_t>(_pendingDx));
    int8_t sendY = (_pendingDy > 127) ? 127 : (_pendingDy < -127 ? -127 : static_cast<int8_t>(_pendingDy));
    int8_t sendW = static_cast<int8_t>(_pendingWheel);

    if (sendReport(_currentButtons, sendX, sendY, sendW)) {
        _pendingDx    -= sendX;
        _pendingDy    -= sendY;
        _pendingWheel -= sendW;
        _lastMotionTxMs = nowMs;
    }
}

// =============================================================================
// Non-Blocking Fixed-Size Action Queue
// =============================================================================
void BLEMouse::enqueueAction(const ActionItem& item) {
    if (!_isConnected || !_isEncrypted) return;

    uint8_t nextTail = (static_cast<uint8_t>(_qTail + 1)) % ACTION_QUEUE_SIZE;
    if (nextTail == _qHead) {
        Serial.println("[BLE_WARN] HID action queue full; dropping oldest event.");
        _qHead = (static_cast<uint8_t>(_qHead + 1)) % ACTION_QUEUE_SIZE;
    }
    _queue[_qTail] = item;
    _qTail = nextTail;
}

void BLEMouse::clearActionQueue() {
    _qHead = 0;
    _qTail = 0;
    _actionPhase = ActionPhase::IDLE;
    _activeAction = ActionItem{};
}

void BLEMouse::processActionQueue(uint32_t nowMs) {
    if (_actionPhase == ActionPhase::IDLE) {
        if (_qHead == _qTail) {
            return;
        }
        _activeAction = _queue[_qHead];
        _qHead = (static_cast<uint8_t>(_qHead + 1)) % ACTION_QUEUE_SIZE;

        switch (_activeAction.type) {
            case ActionType::CLICK:
                press(_activeAction.a);
                break;
            case ActionType::WHEEL:
                sendReport(_currentButtons, 0, 0, static_cast<int8_t>(_activeAction.a));
                break;
            case ActionType::KEY:
                sendRawKeyboard(_activeAction.a, _activeAction.b);
                break;
            case ActionType::CONSUMER:
                sendRawConsumer(static_cast<uint16_t>(_activeAction.a) |
                                (static_cast<uint16_t>(_activeAction.b) << 8));
                break;
            default:
                return;
        }
        _actionPhase = ActionPhase::HOLDING;
        _actionPhaseUntilMs = nowMs + _activeAction.holdMs;
        return;
    }

    if (static_cast<int32_t>(nowMs - _actionPhaseUntilMs) < 0) {
        return;
    }

    if (_actionPhase == ActionPhase::HOLDING) {
        switch (_activeAction.type) {
            case ActionType::CLICK:
                release(_activeAction.a);
                break;
            case ActionType::WHEEL:
                sendReport(_currentButtons, 0, 0, 0);
                break;
            case ActionType::KEY:
                sendRawKeyboard(0, 0);
                break;
            case ActionType::CONSUMER:
                sendRawConsumer(0);
                break;
            default:
                break;
        }

        if (_activeAction.gapMs > 0) {
            _actionPhase = ActionPhase::GAP;
            _actionPhaseUntilMs = nowMs + _activeAction.gapMs;
        } else {
            _actionPhase = ActionPhase::IDLE;
        }
    } else if (_actionPhase == ActionPhase::GAP) {
        _actionPhase = ActionPhase::IDLE;
    }
}

// =============================================================================
// Public High-Level HID Controls
// =============================================================================
void BLEMouse::press(uint8_t button) {
    _currentButtons |= button;
    sendReport(_currentButtons, 0, 0, 0);
}

void BLEMouse::release(uint8_t button) {
    _currentButtons &= ~button;
    sendReport(_currentButtons, 0, 0, 0);
}

void BLEMouse::click(uint8_t button) {
    if (!isReady()) return;
    enqueueAction({ActionType::CLICK, button, 0, Config::Settings::BLE_CLICK_HOLD_MS, 10});
}

void BLEMouse::scroll(int8_t wheel) {
    if (!isReady() || wheel == 0) return;
    enqueueAction({ActionType::WHEEL, static_cast<uint8_t>(wheel), 0, Config::Settings::BLE_SCROLL_HOLD_MS, 10});
}

void BLEMouse::sendKey(uint8_t keycode, uint8_t modifier) {
    if (!isReady()) {
        Serial.println("[BLE] sendKey ignored: Link not connected/encrypted yet.");
        return;
    }
    if (!isKeyboardSubscribed()) {
        Serial.println("[BLE_WARN] Keyboard report not subscribed by host! Unpair/Forget 'Sentinal' and re-pair.");
        return;
    }
    enqueueAction({ActionType::KEY, keycode, modifier, Config::Settings::BLE_KEY_HOLD_MS, Config::Settings::BLE_KEY_GAP_MS});
}

void BLEMouse::sendConsumer(uint16_t usage) {
    if (!isReady() || !isConsumerSubscribed()) {
        return;
    }
    enqueueAction({
        ActionType::CONSUMER,
        static_cast<uint8_t>(usage & 0xFF),
        static_cast<uint8_t>((usage >> 8) & 0xFF),
        Config::Settings::BLE_CONSUMER_HOLD_MS,
        15
    });
}

void BLEMouse::presentationNext() {
    if (!isReady()) return;
    if (isKeyboardSubscribed()) {
        Serial.println("[ACTION] Presentation -> Next Slide (Keyboard Page Down)");
        sendKey(KeyCode::KEY_PAGE_DOWN);
    } else {
        Serial.println("[ACTION] Presentation -> Next Slide (Mouse Left Click Fallback)");
        click(MOUSE_LEFT);
    }
}

void BLEMouse::presentationPrev() {
    if (!isReady()) return;
    if (isKeyboardSubscribed()) {
        Serial.println("[ACTION] Presentation -> Previous Slide (Keyboard Page Up)");
        sendKey(KeyCode::KEY_PAGE_UP);
    } else {
        Serial.println("[ACTION] Presentation -> Previous Slide (Wheel Up Fallback)");
        scroll(2);
    }
}

void BLEMouse::reelNext() {
    if (!isReady()) return;
    if (isKeyboardSubscribed()) {
        sendKey(KeyCode::KEY_DOWN_ARROW);
    }
    scroll(-5);
}

void BLEMouse::reelPrev() {
    if (!isReady()) return;
    if (isKeyboardSubscribed()) {
        sendKey(KeyCode::KEY_UP_ARROW);
    }
    scroll(5);
}

void BLEMouse::releaseAll() {
    clearActionQueue();
    _pendingDx = 0;
    _pendingDy = 0;
    _pendingWheel = 0;
    _currentButtons = 0;

    if (!_isConnected || !_isEncrypted) {
        _lastReportedButtons = 0;
        return;
    }

    sendReport(0, 0, 0, 0);
    sendRawKeyboard(0, 0);
    sendRawConsumer(0);
}

} // namespace Connectivity
