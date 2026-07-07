#include "ble_server.h"
#include "config.h"
#include "storage.h"
#include "relay.h"
#include "buzzer.h"
#include "display.h"
#include "logger.h"
#include <WiFi.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <mbedtls/md.h>

static BLEServer*         _pServer         = nullptr;
static BLECharacteristic* _pWriteChar      = nullptr;
static BLECharacteristic* _pNotifyChar     = nullptr;
static bool               _deviceConnected = false;
static bool               _bleStopping     = false;

// Forward declarations (defined in main.cpp)
extern bool checkGlobalLockout();
extern void incrementGlobalFail();
extern void resetGlobalFail();
extern bool getBLEConnected();

// Cooldown tracking for auto-unlock prevention (per device ID)
struct DeviceCooldown {
    char deviceId[16];
    unsigned long lastUnlockTime; // millis()
};

#define MAX_COOLDOWNS 128
static DeviceCooldown _deviceCooldowns[MAX_COOLDOWNS];
static int _deviceCooldownCount = 0;

static bool isDeviceInCooldown(const String& deviceId) {
    unsigned long now = millis();
    for (int i = 0; i < _deviceCooldownCount; i++) {
        if (deviceId == _deviceCooldowns[i].deviceId) {
            // Check if 60 seconds (60000 ms) have elapsed
            if (now - _deviceCooldowns[i].lastUnlockTime < 60000) {
                return true;
            }
            return false;
        }
    }
    return false;
}

static void updateDeviceCooldown(const String& deviceId) {
    unsigned long now = millis();
    for (int i = 0; i < _deviceCooldownCount; i++) {
        if (deviceId == _deviceCooldowns[i].deviceId) {
            _deviceCooldowns[i].lastUnlockTime = now;
            return;
        }
    }
    if (_deviceCooldownCount < MAX_COOLDOWNS) {
        snprintf(_deviceCooldowns[_deviceCooldownCount].deviceId, sizeof(_deviceCooldowns[_deviceCooldownCount].deviceId), "%s", deviceId.c_str());
        _deviceCooldowns[_deviceCooldownCount].lastUnlockTime = now;
        _deviceCooldownCount++;
    }
}

// ============================================================
// HMAC-SHA256
// ============================================================

String computeHMAC(const String& key, const String& message) {
    uint8_t hmacResult[32];
    mbedtls_md_context_t ctx;
    mbedtls_md_init(&ctx);
    mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 1);
    mbedtls_md_hmac_starts(&ctx, (const unsigned char*)key.c_str(), key.length());
    mbedtls_md_hmac_update(&ctx, (const unsigned char*)message.c_str(), message.length());
    mbedtls_md_hmac_finish(&ctx, hmacResult);
    mbedtls_md_free(&ctx);

    String hex = "";
    for (int i = 0; i < 32; i++) {
        char buf[3];
        snprintf(buf, sizeof(buf), "%02x", hmacResult[i]);
        hex += buf;
    }
    return hex;
}

// ============================================================
// BLE Callbacks
// ============================================================

class ServerCallbacks : public BLEServerCallbacks {
    void onConnect(BLEServer* pServer) override {
        _deviceConnected = true;
        // Restart advertising so other clients can still connect
        pServer->startAdvertising();
    }

    void onDisconnect(BLEServer* pServer) override {
        uint32_t activeConnections = pServer->getConnectedCount();
        if (activeConnections > 1) {
            return;
        }
        _deviceConnected = false;
        if (!_bleStopping) {
            if (pServer) {
                pServer->startAdvertising();
            }
        }
    }
};

class WriteCallbacks : public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic* pCharacteristic) override {
        String value = pCharacteristic->getValue().c_str();
        if (value.length() == 0) return;

        Serial.printf("[BLE] Received: %s\n", value.c_str());

        if (value.startsWith("VERIFY:")) {
            handleVerify(value);
            return;
        }

        handleUnlock(value);
    }

    void handleVerify(const String& value) {
        int p1 = value.indexOf(':', 7);
        if (p1 < 0) {
            bleNotify("VERIFY_FAIL:INVALID_FORMAT");
            return;
        }

        String room = value.substring(7, p1);
        String code = value.substring(p1 + 1);

        Serial.printf("[BLE] Verify — Room: %s, Code: %s\n", room.c_str(), code.c_str());

        if (!storageRoomExists(room)) {
            bleNotify("VERIFY_FAIL:ROOM_NOT_FOUND");
            return;
        }

        if (!storageVerifyJoinCode(room, code)) {
            bleNotify("VERIFY_FAIL:INVALID_CODE");
            return;
        }

        bleNotify("VERIFY_OK");
        Serial.printf("[BLE] Verify success for room %s\n", room.c_str());
    }

    void handleUnlock(const String& value) {
        // Format: room:timestamp:deviceId:source:hmac
        int p1 = value.indexOf(':');
        if (p1 < 0) { bleNotify("UNLOCK_FAIL:INVALID_FORMAT"); return; }
        int p2 = value.indexOf(':', p1 + 1);
        if (p2 < 0) { bleNotify("UNLOCK_FAIL:INVALID_FORMAT"); return; }
        int p3 = value.indexOf(':', p2 + 1);
        if (p3 < 0) { bleNotify("UNLOCK_FAIL:INVALID_FORMAT"); return; }
        int p4 = value.indexOf(':', p3 + 1);
        if (p4 < 0) { bleNotify("UNLOCK_FAIL:INVALID_FORMAT"); return; }

        String room         = value.substring(0, p1);
        String timestamp    = value.substring(p1 + 1, p2);
        String deviceId     = value.substring(p2 + 1, p3);
        String source       = value.substring(p3 + 1, p4);
        String receivedHmac = value.substring(p4 + 1);

        Serial.printf("[BLE] Unlock — Room: %s, DeviceId: %s, Source: %s, TS: %s\n", room.c_str(), deviceId.c_str(), source.c_str(), timestamp.c_str());

        // Sync time on EVERY unlock request
        unsigned long clientTime = strtoul(timestamp.c_str(), nullptr, 10);
        if (clientTime > 1700000000) {
            loggerSetTimeOffset(clientTime);
        }

        // --- Global Lockout Check ---
        if (checkGlobalLockout()) {
            unsigned long lockoutDur = storageGetLockoutDuration();
            bleNotify("UNLOCK_FAIL:LOCKOUT:" + String(lockoutDur / 1000));
            return;
        }

        // --- Room check ---
        if (!storageRoomExists(room)) {
            bleNotify("UNLOCK_FAIL:ROOM_NOT_FOUND");
            incrementGlobalFail();
            displayDenied();
            buzzerPlay(TONE_DENIED);
            loggerAddEntry(room, LOG_METHOD_BLE, LOG_RESULT_DENIED, "BLE:ROOM_NOT_FOUND");
            delay(2000);
            displayIdle(true);
            return;
        }

        // --- Cooldown check (60 seconds per device, PASSIVE auto-unlocks only) ---
        if (source == "PASSIVE" && isDeviceInCooldown(deviceId)) {
            bleNotify("UNLOCK_FAIL:COOLDOWN");
            Serial.printf("[BLE] ACCESS DENIED: Passive unlock request from device %s is rejected due to active 60s cooldown.\n", deviceId.c_str());
            return;
        }

        // --- HMAC verification ---
        String secret = storageGetSecret();
        String message = room + ":" + timestamp + ":" + deviceId + ":" + source;
        String expectedHmac = computeHMAC(secret, message);

        if (receivedHmac != expectedHmac) {
            bleNotify("UNLOCK_FAIL:INVALID_HMAC");
            incrementGlobalFail();
            displayDenied();
            buzzerPlay(TONE_DENIED);
            loggerAddEntry(room, LOG_METHOD_BLE, LOG_RESULT_DENIED, "BLE:BAD_HMAC");
            Serial.printf("[BLE] ACCESS DENIED: HMAC verification failed for device %s.\n", deviceId.c_str());
            delay(2000);
            displayIdle(true);
            return;
        }

        // --- Replay attack check (configurable window) ---
        unsigned long replayWindow = storageGetReplayWindow();
        unsigned long currentTime = loggerGetCurrentTime();
        long timeDiff = (long)currentTime - (long)clientTime;
        if (timeDiff < 0) timeDiff = -timeDiff;

        if (timeDiff > (long)(replayWindow / 1000)) {
            bleNotify("UNLOCK_FAIL:REPLAY");
            incrementGlobalFail();
            displayDenied();
            buzzerPlay(TONE_DENIED);
            loggerAddEntry(room, LOG_METHOD_BLE, LOG_RESULT_DENIED, "BLE:REPLAY");
            Serial.printf("[BLE] ACCESS DENIED: Replay check failed for device %s. Time difference %lds exceeds window.\n", deviceId.c_str(), timeDiff);
            delay(2000);
            displayIdle(true);
            return;
        }

        // --- ACCESS GRANTED ---
        if (source == "PASSIVE") {
            updateDeviceCooldown(deviceId);
        }
        unsigned long unlockMs = storageGetUnlockDuration();
        unlockTemporary(unlockMs);
        bleNotify("UNLOCK_OK");

        if (source == "PASSIVE") {
            loggerAddEntry(room, LOG_METHOD_PASSIVE, LOG_RESULT_GRANTED, "PASSIVE");
            Serial.printf("[BLE] ACCESS GRANTED: Unlocked automatically via passive proximity range for Room %s (Device ID: %s)\n", room.c_str(), deviceId.c_str());
        } else {
            loggerAddEntry(room, LOG_METHOD_BLE, LOG_RESULT_GRANTED, "ACTIVE");
            Serial.printf("[BLE] ACCESS GRANTED: Unlocked manually via app button for Room %s (Device ID: %s)\n", room.c_str(), deviceId.c_str());
        }
        resetGlobalFail();

        // Non-blocking wait — keeps buzzer ticking so unlock tone plays fully
        unsigned long _grantWait = millis();
        while (millis() - _grantWait < 3000) {
            buzzerLoop();
            delay(5);
        }
        displayIdle(true);
    }
};

// ============================================================
// Public API
// ============================================================

void bleInit() {
    BLEDevice::init(BLE_DEVICE_NAME);
    _pServer = BLEDevice::createServer();
    _pServer->setCallbacks(new ServerCallbacks());

    BLEService* pService = _pServer->createService(BLE_SERVICE_UUID);

    _pWriteChar = pService->createCharacteristic(
        BLE_CHAR_WRITE_UUID,
        BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR
    );
    _pWriteChar->setCallbacks(new WriteCallbacks());

    _pNotifyChar = pService->createCharacteristic(
        BLE_CHAR_NOTIFY_UUID,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY
    );
    _pNotifyChar->addDescriptor(new BLE2902());

    pService->start();

    BLEAdvertising* pAdvertising = BLEDevice::getAdvertising();
    
    // Explicitly structure advertisement payload to place Service UUID in primary packet
    BLEAdvertisementData advData;
    advData.setFlags(0x06); // BR_EDR_NOT_SUPPORTED | LE_GENERAL_DISCOVERABLE
    advData.setCompleteServices(BLEUUID(BLE_SERVICE_UUID));
    pAdvertising->setAdvertisementData(advData);

    // Place device name in scan response to stay within size limits
    BLEAdvertisementData scanResponseData;
    scanResponseData.setName(BLE_DEVICE_NAME);
    pAdvertising->setScanResponseData(scanResponseData);

    pAdvertising->setScanResponse(true);
    pAdvertising->setMinPreferred(0x06);
    pAdvertising->setMinPreferred(0x12);
    BLEDevice::startAdvertising();

    Serial.println("[BLE] Server started. Advertising as: " BLE_DEVICE_NAME);
}

void bleStop() {
    _bleStopping = true;
    BLEDevice::deinit(true);
    delay(100);
    Serial.println("[BLE] Stopped (full deinit).");
    _bleStopping = false;
}

bool bleIsConnected() {
    return _deviceConnected;
}

void bleNotify(const String& message) {
    if (_pNotifyChar && _deviceConnected) {
        _pNotifyChar->setValue(message.c_str());
        _pNotifyChar->notify();
        Serial.printf("[BLE] Notify: %s\n", message.c_str());
    }
}
