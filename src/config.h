#ifndef CONFIG_H
#define CONFIG_H

// ============================================================
// Security Lock — Configuration Constants
// Only truly static values here (pins, UUIDs, NVS keys).
// All tuneable parameters are stored in NVS and configurable
// from the admin web dashboard at runtime.
// ============================================================

// --- Pin Definitions ---
#define RELAY_PIN_1       13
#define RELAY_PIN_2       14
#define BUZZER_PIN        18
#define BUTTON_PIN        15   // Quick-release button (other leg to GND)
#define LED_PIN           4    // Green LED indicator
#define OLED_SDA          21
#define OLED_SCL          22
#define ADMIN_TEST_PIN    23   // Short GPIO23 to GND to activate admin panel for testing
// NFC PN532 HSU via Serial2: RX2=GPIO16, TX2=GPIO17

// --- BLE ---
#define BLE_DEVICE_NAME       "SecurityLock"
#define BLE_SERVICE_UUID      "4fafc201-1fb5-459e-8fcc-c5c9c331914b"
#define BLE_CHAR_WRITE_UUID   "beb5483e-36e1-4688-b7f5-ea07361b26a8"
#define BLE_CHAR_NOTIFY_UUID  "beb5483f-36e1-4688-b7f5-ea07361b26a8"

// --- WiFi AP ---
#define ADMIN_SSID              "Master"
#define DEFAULT_ADMIN_PASSWORD  "admin1234"
#define ADMIN_IP_ADDR           "192.168.4.1"

// --- NVS-stored defaults (written on first boot only) ---
#define DEFAULT_SECRET          "f3a9c7e8d1b4f62a9c0e5d7b3f18a6c2e9b7d4a1f6c3e8b2d5a9c1e7f4b8d6a2"
#define DEFAULT_UNLOCK_MS       5000
#define DEFAULT_MAX_ATTEMPTS    3
#define DEFAULT_LOCKOUT_MS      60000
#define DEFAULT_REPLAY_MS       30000
#define DEFAULT_BTN_COOLDOWN_MS 3000
#define DEFAULT_ADMIN_TIMEOUT_MS 300000
#define DEFAULT_ADMIN_GRACE_MS  60000
#define DEFAULT_ENROLL_TIMEOUT_MS 15000

// --- Logging ---
#define MAX_LOG_ENTRIES  200

// --- Version ---
#define FIRMWARE_VERSION  "v2.0"

// --- Preferences Namespace ---
#define PREF_NAMESPACE  "securitylock"

// --- NVS Keys (max 15 chars for ESP32 NVS) ---
#define KEY_CARDS       "c_data"
#define KEY_ROOMS       "r_data"
#define KEY_MASTER      "master"
#define KEY_SECRET      "secret"
#define KEY_UNLOCK_MS   "unlock_ms"
#define KEY_MAX_ATT     "max_att"
#define KEY_LOCKOUT_MS  "lockout_ms"
#define KEY_ADMIN_PW    "admin_pw"
#define KEY_REPLAY_MS   "replay_ms"
#define KEY_BTN_COOL_MS "btn_cool_ms"
#define KEY_ADMIN_TO_MS "admin_to_ms"
#define KEY_ADMIN_GR_MS "admin_gr_ms"
#define KEY_ENROLL_TO   "enroll_to_ms"
#define KEY_LOG_HEAD    "log_head"
#define KEY_LOG_COUNT   "log_count"

// --- Join Code ---
#define JOIN_CODE_LENGTH  6

#endif // CONFIG_H
