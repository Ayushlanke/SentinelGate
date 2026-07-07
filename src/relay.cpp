#include "relay.h"
#include "config.h"

static bool          _unlocked    = false;
static bool          _timerActive = false;
static unsigned long _unlockStart = 0;
static unsigned long _unlockDur   = DEFAULT_UNLOCK_MS;

void relayInit() {
    pinMode(RELAY_PIN_1, OUTPUT);
    pinMode(RELAY_PIN_2, OUTPUT);
    pinMode(LED_PIN, OUTPUT);
    setRelay(false);
}

void setRelay(bool unlock) {
    digitalWrite(RELAY_PIN_1, unlock ? HIGH : LOW);
    digitalWrite(RELAY_PIN_2, unlock ? HIGH : LOW);
    digitalWrite(LED_PIN, unlock ? HIGH : LOW);   // Green LED mirrors relay
    _unlocked = unlock;
    if (!unlock) {
        _timerActive = false;
    }
}

void unlockTemporary(unsigned long durationMs) {
    _unlockDur   = durationMs;
    _unlockStart = millis();
    _timerActive = true;
    setRelay(true);
}

void relayLoop() {
    if (_timerActive && _unlocked) {
        if (millis() - _unlockStart >= _unlockDur) {
            setRelay(false);
        }
    }
}

bool isUnlocked() {
    return _unlocked;
}
