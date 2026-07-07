#include <Arduino.h>
#include <WiFi.h>
#include "config.h"
#include "relay.h"
#include "buzzer.h"
#include "display.h"
#include "storage.h"
#include "logger.h"
#include "nfc.h"
#include "ble_server.h"
#include "admin_panel.h"

// ============================================================
// Admin Mode State
// ============================================================

static bool          _adminMode       = false;
static unsigned long _adminStart      = 0;
static unsigned long _lastClientSeen  = 0;
static bool          _hadClient       = false;

// ============================================================
// Global Lockout — any N wrong attempts locks ENTIRE system
// ============================================================

static int           _globalFailCount   = 0;
static unsigned long _globalLockoutStart = 0;
static bool          _globalLockedOut   = false;

bool checkGlobalLockout() {
    if (!_globalLockedOut) return false;

    unsigned long lockoutDur = storageGetLockoutDuration();
    unsigned long elapsed = millis() - _globalLockoutStart;

    if (elapsed >= lockoutDur) {
        // Lockout expired
        _globalLockedOut = false;
        _globalFailCount = 0;
        return false;
    }

    int secsLeft = (lockoutDur - elapsed) / 1000;
    displayLockout(secsLeft);
    buzzerPlay(TONE_LOCKOUT);
    loggerAddEntry("", "SYSTEM", LOG_RESULT_LOCKOUT, "GLOBAL");
    return true;
}

void incrementGlobalFail() {
    _globalFailCount++;
    int maxAttempts = storageGetMaxAttempts();

    if (_globalFailCount >= maxAttempts) {
        _globalLockedOut   = true;
        _globalLockoutStart = millis();
        Serial.printf("[MAIN] GLOBAL LOCKOUT after %d failed attempts.\n", maxAttempts);
    }
}

void resetGlobalFail() {
    _globalFailCount   = 0;
    _globalLockedOut   = false;
}

// ============================================================
// Quick-Release Button — based on best_buttonpress_reader.cpp
// ISR debounce → loop confirmation → release detection → cooldown
// ============================================================

#define ISR_DEBOUNCE_MS     60
#define RELEASE_CONFIRM_MS  50

static volatile bool          _irqFlag   = false;
static volatile unsigned long _lastISR   = 0;

static bool          _buttonPressed    = false;
static unsigned long _pressStartTime   = 0;
static unsigned long _buttonDisplayEnd = 0;
static unsigned long _cooldownStart    = 0;

// ISR — fires on FALLING edge, 60ms debounce filter
void IRAM_ATTR buttonISR() {
    unsigned long now = millis();
    if ((now - _lastISR) < ISR_DEBOUNCE_MS) return;
    _lastISR = now;
    _irqFlag = true;
}

// Check if button is actually released (must stay HIGH for 50ms)
static bool isActuallyReleased() {
    if (digitalRead(BUTTON_PIN) == LOW) return false;

    unsigned long start = millis();
    while ((millis() - start) < RELEASE_CONFIRM_MS) {
        if (digitalRead(BUTTON_PIN) == LOW) return false;
        delay(1);
    }
    return true;
}

// ============================================================
// Extern functions used by NFC and BLE modules
// ============================================================

bool isAdminMode() {
    return _adminMode;
}

bool getBLEConnected() {
    return bleIsConnected();
}

void enterAdminMode() {
    if (_adminMode) return;

    _adminMode  = true;
    _adminStart = millis();
    _hadClient  = false;

    buzzerPlay(TONE_ADMIN_ENTER);
    displayMessage("Admin Mode", "Starting WiFi...");

    // Stop BLE to free radio for WiFi
    bleStop();
    delay(500);

    String pw = storageGetAdminPassword();
    adminPanelStart(pw);
    delay(500);

    unsigned long adminTimeout = storageGetAdminTimeout();
    displayAdminMode(adminTimeout / 1000, ADMIN_IP_ADDR);

    Serial.println("[MAIN] Admin mode entered.");
}

void exitAdminMode() {
    if (!_adminMode) return;

    _adminMode = false;
    buzzerPlay(TONE_ADMIN_EXIT);
    displayMessage("Restarting...", "Please wait");

    adminPanelStop();
    delay(500);

    // Clean reboot to restore BLE properly
    Serial.println("[MAIN] Admin mode exited — rebooting.");
    ESP.restart();
}

// ============================================================
// Admin mode timeout logic
// ============================================================

static void adminModeLoop() {
    if (!_adminMode) return;

    unsigned long adminTimeout = storageGetAdminTimeout();
    unsigned long adminGrace   = storageGetAdminGrace();
    unsigned long elapsed      = millis() - _adminStart;

    int clients = WiFi.softAPgetStationNum();
    if (clients > 0) {
        _hadClient      = true;
        _lastClientSeen = millis();
    }

    bool shouldExit = false;

    if (clients > 0) {
        // Active client — stay alive
    } else if (_hadClient && clients == 0) {
        if (millis() - _lastClientSeen >= adminGrace) {
            shouldExit = true;
        }
    } else if (!_hadClient && elapsed >= adminTimeout) {
        shouldExit = true;
    }

    if (shouldExit) {
        Serial.println("[MAIN] Admin mode timed out.");
        exitAdminMode();
        return;
    }

    // Update display every 2s — skip if NFC is showing something
    static unsigned long lastDisplayUpdate = 0;
    if (millis() - lastDisplayUpdate >= 2000) {
        lastDisplayUpdate = millis();

        if (nfcIsDisplayBusy()) return;

        if (clients > 0) {
            displayAdminMode(-1, ADMIN_IP_ADDR);
        } else if (_hadClient) {
            unsigned long graceElapsed = millis() - _lastClientSeen;
            int secsLeft = (graceElapsed < adminGrace) ? (adminGrace - graceElapsed) / 1000 : 0;
            displayAdminMode(secsLeft, ADMIN_IP_ADDR);
        } else {
            int secsLeft = (elapsed < adminTimeout) ? (adminTimeout - elapsed) / 1000 : 0;
            displayAdminMode(secsLeft, ADMIN_IP_ADDR);
        }
    }
}

// ============================================================
// Setup & Loop
// ============================================================

void setup() {
    Serial.begin(115200);
    delay(100);
    Serial.println("\n========================================");
    Serial.println("   Security Lock " FIRMWARE_VERSION);
    Serial.println("========================================");

    WiFi.mode(WIFI_OFF);

    // Init peripherals
    displayInit();
    displayBootScreen();

    relayInit();
    buzzerInit();
    storageInit();
    loggerInit();
    nfcInit();
    bleInit();

    // Button — INPUT (external pull-up recommended for long wires)
    pinMode(BUTTON_PIN, INPUT);
    attachInterrupt(digitalPinToInterrupt(BUTTON_PIN), buttonISR, FALLING);

    // Admin test pin — INPUT_PULLUP for testing
    pinMode(ADMIN_TEST_PIN, INPUT_PULLUP);

    // First boot check
    if (!storageHasMaster()) {
        Serial.println("[MAIN] First boot — waiting for master card...");
        displayMasterPrompt();
    } else {
        Serial.printf("[MAIN] Master card: %s\n", storageGetMasterUID().c_str());
        displayIdle(false);
    }

    Serial.println("[MAIN] Setup complete.");
}

void loop() {
    unsigned long now = millis();

    // Check admin test pin (short to GND to enter/activate admin mode)
    static unsigned long lastTestPinCheck = 0;
    static int testPinDebounce = 0;
    if (now - lastTestPinCheck >= 50) {
        lastTestPinCheck = now;
        if (digitalRead(ADMIN_TEST_PIN) == LOW) {
            testPinDebounce++;
            if (testPinDebounce >= 10) { // must be LOW for 500ms
                if (!isAdminMode()) {
                    Serial.println("[MAIN] Admin test pin shorted to GND. Activating admin panel...");
                    enterAdminMode();
                }
                testPinDebounce = 0;
            }
        } else {
            testPinDebounce = 0;
        }
    }

    // Non-blocking subsystem ticks
    relayLoop();
    buzzerLoop();
    displayLoop();

    // NFC polling (works in all modes)
    nfcLoop();

    // Admin mode timeout
    adminModeLoop();

    // Return display to idle after button unlock
    if (_buttonDisplayEnd > 0 && now >= _buttonDisplayEnd) {
        _buttonDisplayEnd = 0;
        if (!isAdminMode()) displayIdle(getBLEConnected());
    }

    // ── BUTTON HANDLER ──────────────────────────────────────
    // Based on best_buttonpress_reader.cpp pattern:
    // - ISR sets flag with 60ms debounce
    // - Loop confirms LOW stability
    // - Tracks press/release states
    // - Cooldown starts AFTER release
    // - No input accepted while relay is unlocked

    now = millis();
    unsigned long btnCooldown = storageGetButtonCooldown();

    // Suppress ALL button input while relay is unlocked
    if (isUnlocked()) {
        _irqFlag       = false;
        _buttonPressed = false;
        // Don't reset cooldownStart — let it be set on release
    }

    // Handle new press
    if (_irqFlag && !isUnlocked()) {
        noInterrupts();
        _irqFlag = false;
        interrupts();

        // Already pressed? Ignore
        if (_buttonPressed) goto btn_end;

        // Cooldown active?
        if ((now - _cooldownStart) < btnCooldown) goto btn_end;

        // Confirm pin is actually LOW (5ms stability check)
        delay(5);
        if (digitalRead(BUTTON_PIN) == LOW) {
            _buttonPressed = true;
            _pressStartTime = millis();

            Serial.println("[MAIN] Button pressed (confirmed).");

            // Trigger unlock immediately on press
            if (!checkGlobalLockout()) {
                unlockTemporary(storageGetUnlockDuration());
                buzzerPlay(TONE_UNLOCK);
                displayGranted("Button");
                loggerAddEntry("Button", "BUTTON", LOG_RESULT_GRANTED, "QuickRelease");
                resetGlobalFail();
                _buttonDisplayEnd = millis() + 3000;
            }
        }
    }

    // Handle active press — wait for release
    if (_buttonPressed) {
        if (isActuallyReleased()) {
            unsigned long totalHeld = millis() - _pressStartTime;
            Serial.printf("[MAIN] Button released. Held: %lums\n", totalHeld);

            _buttonPressed = false;
            _cooldownStart = millis();   // Cooldown starts AFTER release
        }
    }

    btn_end:

    // Small yield
    delay(5);
}
