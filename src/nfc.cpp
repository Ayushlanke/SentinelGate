#include "nfc.h"
#include "config.h"
#include "storage.h"
#include "relay.h"
#include "buzzer.h"
#include "display.h"
#include "logger.h"
#include "ble_server.h"
#include <PN532_HSU.h>
#include <PN532.h>

// PN532 HSU via Serial2
PN532_HSU pn532hsu(Serial2);
PN532 nfc(pn532hsu);

static bool _initialized = false;

// Enrollment state
static bool          _enrolling       = false;
static unsigned long _enrollStart     = 0;
static String        _lastEnrolledUID = "";
static String        _lastScannedUID  = "";
static unsigned long _displayBusyUntil = 0;

// Post-enrollment cooldown
static unsigned long _enrollDoneTime = 0;
static const unsigned long POST_ENROLL_COOLDOWN_MS = 5000;

// Polling interval
static unsigned long _lastPoll = 0;
static const unsigned long POLL_INTERVAL = 500;

// Forward declarations (defined in main.cpp)
extern bool isAdminMode();
extern void enterAdminMode();
extern void exitAdminMode();
extern bool getBLEConnected();
extern bool checkGlobalLockout();
extern void incrementGlobalFail();
extern void resetGlobalFail();

static String uidToHexString(uint8_t* uid, uint8_t uidLength) {
    String result = "";
    for (uint8_t i = 0; i < uidLength; i++) {
        if (i > 0) result += ":";
        if (uid[i] < 0x10) result += "0";
        result += String(uid[i], HEX);
    }
    result.toUpperCase();
    return result;
}

void nfcInit() {
    Serial2.begin(115200, SERIAL_8N1, 16, 17);
    delay(1000);

    Serial.println("[NFC] Initializing PN532 via HSU...");

    nfc.begin();

    uint32_t versiondata = nfc.getFirmwareVersion();
    if (!versiondata) {
        Serial.println("[NFC] PN532 not found! Check wiring.");
        _initialized = false;
        return;
    }

    Serial.printf("[NFC] PN532 found. Firmware: %d.%d\n",
                  (versiondata >> 16) & 0xFF, (versiondata >> 8) & 0xFF);

    nfc.SAMConfig();
    nfc.setPassiveActivationRetries(1);
    _initialized = true;
    Serial.println("[NFC] Initialized. Accepts all ISO14443A cards.");
}

bool nfcIsInitialized() { return _initialized; }

void nfcStartEnrollment() {
    _enrolling       = true;
    _enrollStart     = millis();
    _lastEnrolledUID = "";
    _lastScannedUID  = "";
    unsigned long enrollTimeout = storageGetEnrollTimeout();
    displayEnrollment(enrollTimeout / 1000);
    Serial.println("[NFC] Enrollment started.");
}

void nfcCancelEnrollment() {
    _enrolling       = false;
    _lastEnrolledUID = "";
    Serial.println("[NFC] Enrollment cancelled.");
}

bool   nfcIsEnrolling()       { return _enrolling; }
String nfcGetLastEnrolledUID(){ return _lastEnrolledUID; }
String nfcGetLastScannedUID() { return _lastScannedUID; }

bool nfcIsDisplayBusy() {
    return _enrolling || millis() < _displayBusyUntil;
}

static bool tryHCEUnlock() {
    // 1. SELECT AID
    uint8_t selectApdu[] = {
        0x00, /* CLA */
        0xA4, /* INS */
        0x04, /* P1  */
        0x00, /* P2  */
        0x07, /* Lc (Length of AID) */
        0xF0, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, /* AID: F0010203040506 */
        0x00  /* Le */
    };
    uint8_t response[32];
    uint8_t responseLength = sizeof(response);
    
    bool selectOk = nfc.inDataExchange(selectApdu, sizeof(selectApdu), response, &responseLength);
    if (!selectOk) {
        // If SELECT AID fails, it's a standard card.
        return false;
    }
    
    // Check if the response contains our app greeting: "MG_HCE" followed by 90 00.
    if (responseLength < 8) {
        return false;
    }
    if (memcmp(response, "MG_HCE", 6) != 0 || response[responseLength - 2] != 0x90 || response[responseLength - 1] != 0x00) {
        return false;
    }
    
    Serial.println("[NFC] Phone detected. Starting HCE challenge-response...");
    
    // 2. Generate Challenge (8 hex characters)
    char challenge[9];
    uint32_t r1 = esp_random();
    snprintf(challenge, sizeof(challenge), "%08X", r1);
    
    // 3. Send custom challenge APDU command: CLA=80, INS=A0, P1=00, P2=00, Lc=08, Data=challenge_ascii
    uint8_t challengeApdu[13] = {
        0x80, 0xA0, 0x00, 0x00, 0x08
    };
    memcpy(challengeApdu + 5, challenge, 8);
    
    uint8_t unlockResponse[128];
    uint8_t responseLen = sizeof(unlockResponse);
    
    bool exchangeOk = nfc.inDataExchange(challengeApdu, sizeof(challengeApdu), unlockResponse, &responseLen);
    if (!exchangeOk) {
        Serial.println("[NFC] HCE Challenge-response exchange failed.");
        return false;
    }
    
    // Check status bytes (last two bytes)
    if (responseLen < 2 || unlockResponse[responseLen - 2] != 0x90 || unlockResponse[responseLen - 1] != 0x00) {
        // Check if status indicates not registered (6985)
        if (responseLen >= 2 && unlockResponse[responseLen - 2] == 0x69 && unlockResponse[responseLen - 1] == 0x85) {
            Serial.println("[NFC] Phone HCE service responded: Not registered.");
            displayDenied();
            buzzerPlay(TONE_DENIED);
            incrementGlobalFail();
            loggerAddEntry("", LOG_METHOD_NFC, LOG_RESULT_DENIED, "HCE:NOT_REGISTERED");
            _displayBusyUntil = millis() + 3000;
            return true;
        }
        Serial.println("[NFC] Phone HCE service responded with error status.");
        return false;
    }
    
    // Parse the payload (excluding 9000 status bytes)
    int payloadLen = responseLen - 2;
    String payload = "";
    for (int i = 0; i < payloadLen; i++) {
        payload += (char)unlockResponse[i];
    }
    
    // Payload format: "roomNumber:hmacHex"
    int colonIdx = payload.indexOf(':');
    if (colonIdx <= 0) {
        Serial.printf("[NFC] Invalid HCE response payload format: %s\n", payload.c_str());
        return false;
    }
    
    String room = payload.substring(0, colonIdx);
    String receivedHmac = payload.substring(colonIdx + 1);
    
    Serial.printf("[NFC] Phone claims room: %s\n", room.c_str());
    
    // Check global lockout
    if (checkGlobalLockout()) {
        return true; // Lockout display handled by checkGlobalLockout
    }
    
    // Verify Room Exists
    if (!storageRoomExists(room)) {
        Serial.printf("[NFC] Room %s does not exist.\n", room.c_str());
        displayDenied();
        buzzerPlay(TONE_DENIED);
        incrementGlobalFail();
        loggerAddEntry(room, LOG_METHOD_NFC, LOG_RESULT_DENIED, "HCE:ROOM_NOT_FOUND");
        _displayBusyUntil = millis() + 3000;
        return true;
    }
    
    // Compute expected HMAC: HMAC(secret, challenge)
    String secret = storageGetSecret();
    String expectedHmac = computeHMAC(secret, String(challenge));
    
    if (receivedHmac != expectedHmac) {
        Serial.println("[NFC] HCE HMAC validation failed.");
        displayDenied();
        buzzerPlay(TONE_DENIED);
        incrementGlobalFail();
        loggerAddEntry(room, LOG_METHOD_NFC, LOG_RESULT_DENIED, "HCE:BAD_HMAC");
        _displayBusyUntil = millis() + 3000;
        return true;
    }
    
    // Success! Unlock
    unsigned long unlockMs = storageGetUnlockDuration();
    unlockTemporary(unlockMs);
    loggerAddEntry(room, LOG_METHOD_NFC, LOG_RESULT_GRANTED, "HCE:" + room);
    buzzerPlay(TONE_UNLOCK);
    displayGranted(room);
    Serial.printf("[NFC] HCE GRANTED — Room %s\n", room.c_str());
    resetGlobalFail();
    _displayBusyUntil = millis() + 4000;
    
    // Non-blocking wait for tone
    unsigned long grantWait = millis();
    while (millis() - grantWait < 3000) {
        buzzerLoop();
        delay(5);
    }
    if (!isAdminMode()) displayIdle(getBLEConnected());
    return true;
}

void nfcLoop() {
    if (!_initialized) return;

    // Restore idle display after busy display timer expires
    static bool displayWasBusy = false;
    if (_displayBusyUntil > 0) {
        if (millis() < _displayBusyUntil) {
            displayWasBusy = true;
        } else if (displayWasBusy) {
            _displayBusyUntil = 0;
            displayWasBusy = false;
            if (!isAdminMode()) displayIdle(getBLEConnected());
        }
    }

    if (millis() - _lastPoll < POLL_INTERVAL) return;
    _lastPoll = millis();

    uint8_t uid[7] = {0};
    uint8_t uidLength = 0;

    bool success = nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLength, 150, true);
    if (!success) {
        if (_enrolling) {
            unsigned long enrollTimeout = storageGetEnrollTimeout();
            unsigned long elapsed = millis() - _enrollStart;
            if (elapsed >= enrollTimeout) {
                _enrolling = false;
                if (!isAdminMode()) displayIdle(getBLEConnected());
                Serial.println("[NFC] Enrollment timed out.");
            } else {
                int secsLeft = (enrollTimeout - elapsed) / 1000;
                displayEnrollment(secsLeft);
            }
        }
        return;
    }

    String uidStr = uidToHexString(uid, uidLength);
    Serial.printf("[NFC] Card detected: %s (%d bytes)\n", uidStr.c_str(), uidLength);
    _lastScannedUID = uidStr;

    // Post-enrollment cooldown — ignore the card we just enrolled
    if (_enrollDoneTime > 0 && millis() - _enrollDoneTime < POST_ENROLL_COOLDOWN_MS) {
        if (uidStr == _lastEnrolledUID) return;
    }

    // --- HCE Phone Tap-to-Unlock Check ---
    if (!_enrolling && uidStr != storageGetMasterUID()) {
        if (tryHCEUnlock()) {
            delay(1000);
            return;
        }
    }

    // --- Enrollment Mode ---
    if (_enrolling) {
        CardEntry existingCard;
        if (storageGetCardByUID(uidStr, existingCard)) {
            displayCardExists();
            buzzerPlay(TONE_DENIED);
            _displayBusyUntil = millis() + 2000;
            delay(1500);
            unsigned long enrollTimeout = storageGetEnrollTimeout();
            displayEnrollment((enrollTimeout - (millis() - _enrollStart)) / 1000);
        } else {
            _lastEnrolledUID = uidStr;
            _enrolling       = false;
            _enrollDoneTime  = millis();
            buzzerPlay(TONE_ENROLL_SUCCESS);
            displayMessage("Card Scanned!", uidStr, "Enter room in panel");
            _displayBusyUntil = millis() + 5000;
            Serial.printf("[NFC] Enrolled: %s awaiting room.\n", uidStr.c_str());
        }
        delay(500);
        return;
    }

    // --- Master Card Registration (first boot) ---
    if (!storageHasMaster()) {
        storageSetMasterUID(uidStr);
        buzzerPlay(TONE_MASTER_SET);
        displayMasterSet();
        delay(2500);
        displayIdle(getBLEConnected());
        return;
    }

    // --- Master Card Tap — single tap toggles admin mode ---
    String masterUID = storageGetMasterUID();
    if (uidStr == masterUID) {
        if (isAdminMode()) {
            exitAdminMode();
        } else {
            enterAdminMode();
        }
        delay(500);
        return;
    }

    // --- Admin Mode Guard ---
    // In admin mode, non-master cards should not trigger normal auth.
    // If enrollment is active, it was already handled above.
    // If enrollment is NOT active, prompt the user to start it from the panel.
    if (isAdminMode()) {
        displayMessage("Use Web Panel", "to enroll this card", uidStr);
        buzzerPlay(TONE_DENIED);
        _displayBusyUntil = millis() + 3000;
        Serial.printf("[NFC] Admin mode — ignored non-master card: %s\n", uidStr.c_str());
        delay(2000);
        return;
    }

    // --- Global Lockout Check ---
    if (checkGlobalLockout()) {
        delay(1000);
        return;
    }

    // --- Normal Auth ---
    String room = storageGetRoomForUID(uidStr);
    if (room.length() > 0) {
        unsigned long unlockMs = storageGetUnlockDuration();
        unlockTemporary(unlockMs);
        storageUpdateCardLastUsed(uidStr);
        loggerAddEntry(room, LOG_METHOD_RFID, LOG_RESULT_GRANTED, uidStr);
        buzzerPlay(TONE_UNLOCK);
        displayGranted(room);
        _displayBusyUntil = millis() + 4000;
        Serial.printf("[NFC] GRANTED — Room %s (UID: %s)\n", room.c_str(), uidStr.c_str());
        resetGlobalFail();
        // Non-blocking wait — keeps buzzer ticking so unlock tone plays fully
        unsigned long _grantWait = millis();
        while (millis() - _grantWait < 3000) {
            buzzerLoop();
            delay(5);
        }
        if (!isAdminMode()) displayIdle(getBLEConnected());
    } else {
        incrementGlobalFail();
        loggerAddEntry("", LOG_METHOD_RFID, LOG_RESULT_DENIED, uidStr);

        // Re-check if lockout just triggered
        if (checkGlobalLockout()) {
            // checkGlobalLockout already shows display + buzzer
        } else {
            displayDenied();
            buzzerPlay(TONE_DENIED);
            _displayBusyUntil = millis() + 3000;
            Serial.printf("[NFC] DENIED — UID: %s\n", uidStr.c_str());
        }
        delay(2000);
        if (!isAdminMode()) displayIdle(getBLEConnected());
    }
}
