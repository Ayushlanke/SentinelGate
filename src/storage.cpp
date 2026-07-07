#include "storage.h"
#include "config.h"
#include "logger.h"
#include <Preferences.h>
#include <ArduinoJson.h>
#include <freertos/semphr.h>

static Preferences _prefs;
static SemaphoreHandle_t _nvsMutex = NULL;

// Thread-safe NVS lock — web server handlers run on a different task
static inline bool nvsLock(TickType_t wait = pdMS_TO_TICKS(2000)) {
    if (!_nvsMutex) return true;
    return xSemaphoreTake(_nvsMutex, wait) == pdTRUE;
}
static inline void nvsUnlock() {
    if (_nvsMutex) xSemaphoreGive(_nvsMutex);
}

// ============================================================
// Internal helpers — JSON array management
// ============================================================

static String readCardsRaw() {
    nvsLock();
    _prefs.begin(PREF_NAMESPACE, true);
    String data = _prefs.getString(KEY_CARDS, "[]");
    _prefs.end();
    nvsUnlock();
    return data;
}

static void writeCardsRaw(const String& json) {
    nvsLock();
    _prefs.begin(PREF_NAMESPACE, false);
    _prefs.putString(KEY_CARDS, json);
    _prefs.end();
    nvsUnlock();
}

static String readRoomsRaw() {
    nvsLock();
    _prefs.begin(PREF_NAMESPACE, true);
    String data = _prefs.getString(KEY_ROOMS, "[]");
    _prefs.end();
    nvsUnlock();
    return data;
}

static void writeRoomsRaw(const String& json) {
    nvsLock();
    _prefs.begin(PREF_NAMESPACE, false);
    _prefs.putString(KEY_ROOMS, json);
    _prefs.end();
    nvsUnlock();
}

// ============================================================
// Join code generator
// ============================================================

String generateJoinCode() {
    const char charset[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    String code = "";
    for (int i = 0; i < JOIN_CODE_LENGTH; i++) {
        code += charset[random(0, strlen(charset))];
    }
    return code;
}

// ============================================================
// Init — write defaults on first boot
// ============================================================

void storageInit() {
    _nvsMutex = xSemaphoreCreateMutex();
    randomSeed(analogRead(0) ^ (millis() << 8));

    nvsLock();
    _prefs.begin(PREF_NAMESPACE, false);

    if (!_prefs.isKey(KEY_SECRET))      _prefs.putString(KEY_SECRET, DEFAULT_SECRET);
    if (!_prefs.isKey(KEY_UNLOCK_MS))   _prefs.putULong(KEY_UNLOCK_MS, DEFAULT_UNLOCK_MS);
    if (!_prefs.isKey(KEY_MAX_ATT))     _prefs.putInt(KEY_MAX_ATT, DEFAULT_MAX_ATTEMPTS);
    if (!_prefs.isKey(KEY_LOCKOUT_MS))  _prefs.putULong(KEY_LOCKOUT_MS, DEFAULT_LOCKOUT_MS);
    if (!_prefs.isKey(KEY_ADMIN_PW))    _prefs.putString(KEY_ADMIN_PW, DEFAULT_ADMIN_PASSWORD);
    if (!_prefs.isKey(KEY_REPLAY_MS))   _prefs.putULong(KEY_REPLAY_MS, DEFAULT_REPLAY_MS);
    if (!_prefs.isKey(KEY_BTN_COOL_MS)) _prefs.putULong(KEY_BTN_COOL_MS, DEFAULT_BTN_COOLDOWN_MS);
    if (!_prefs.isKey(KEY_ADMIN_TO_MS)) _prefs.putULong(KEY_ADMIN_TO_MS, DEFAULT_ADMIN_TIMEOUT_MS);
    if (!_prefs.isKey(KEY_ADMIN_GR_MS)) _prefs.putULong(KEY_ADMIN_GR_MS, DEFAULT_ADMIN_GRACE_MS);
    if (!_prefs.isKey(KEY_ENROLL_TO))   _prefs.putULong(KEY_ENROLL_TO, DEFAULT_ENROLL_TIMEOUT_MS);
    if (!_prefs.isKey(KEY_CARDS))       _prefs.putString(KEY_CARDS, "[]");
    if (!_prefs.isKey(KEY_ROOMS))       _prefs.putString(KEY_ROOMS, "[]");

    _prefs.end();
    nvsUnlock();

    Serial.println("[STORAGE] Initialized.");
}

// ============================================================
// Card Management
// ============================================================

int storageGetCardCount() {
    String raw = readCardsRaw();
    JsonDocument doc;
    deserializeJson(doc, raw);
    return doc.as<JsonArray>().size();
}

bool storageGetCard(int index, CardEntry& card) {
    String raw = readCardsRaw();
    JsonDocument doc;
    deserializeJson(doc, raw);
    JsonArray arr = doc.as<JsonArray>();
    if (index < 0 || index >= (int)arr.size()) return false;

    JsonObject obj = arr[index];
    card.uid        = obj["uid"].as<String>();
    card.room       = obj["room"].as<String>();
    card.addedTs    = obj["added"].as<unsigned long>();
    card.lastUsedTs = obj["last"].as<unsigned long>();
    return true;
}

bool storageGetCardByUID(const String& uid, CardEntry& card) {
    String raw = readCardsRaw();
    JsonDocument doc;
    deserializeJson(doc, raw);
    JsonArray arr = doc.as<JsonArray>();

    for (JsonObject obj : arr) {
        if (obj["uid"].as<String>() == uid) {
            card.uid        = obj["uid"].as<String>();
            card.room       = obj["room"].as<String>();
            card.addedTs    = obj["added"].as<unsigned long>();
            card.lastUsedTs = obj["last"].as<unsigned long>();
            return true;
        }
    }
    return false;
}

bool storageAddCard(const String& uid, const String& room) {
    String raw = readCardsRaw();
    JsonDocument doc;
    deserializeJson(doc, raw);
    JsonArray arr = doc.as<JsonArray>();

    for (JsonObject obj : arr) {
        if (obj["uid"].as<String>() == uid) return false;
    }

    JsonObject newCard = arr.add<JsonObject>();
    newCard["uid"]   = uid;
    newCard["room"]  = room;
    newCard["added"] = loggerGetCurrentTime();
    newCard["last"]  = 0;

    String output;
    serializeJson(doc, output);
    writeCardsRaw(output);

    Serial.printf("[STORAGE] Card added: %s -> Room %s\n", uid.c_str(), room.c_str());
    return true;
}

bool storageDeleteCard(const String& uid) {
    String raw = readCardsRaw();
    JsonDocument doc;
    deserializeJson(doc, raw);
    JsonArray arr = doc.as<JsonArray>();

    bool found = false;
    JsonDocument newDoc;
    JsonArray newArr = newDoc.to<JsonArray>();

    for (JsonObject obj : arr) {
        if (obj["uid"].as<String>() == uid) {
            found = true;
            continue;
        }
        JsonObject copy = newArr.add<JsonObject>();
        copy["uid"]   = obj["uid"];
        copy["room"]  = obj["room"];
        copy["added"] = obj["added"];
        copy["last"]  = obj["last"];
    }

    if (found) {
        String output;
        serializeJson(newDoc, output);
        writeCardsRaw(output);
        Serial.printf("[STORAGE] Card deleted: %s\n", uid.c_str());
    }
    return found;
}

bool storageUpdateCardRoom(const String& uid, const String& newRoom) {
    String raw = readCardsRaw();
    JsonDocument doc;
    deserializeJson(doc, raw);
    JsonArray arr = doc.as<JsonArray>();

    for (JsonObject obj : arr) {
        if (obj["uid"].as<String>() == uid) {
            obj["room"] = newRoom;
            String output;
            serializeJson(doc, output);
            writeCardsRaw(output);
            return true;
        }
    }
    return false;
}

void storageUpdateCardLastUsed(const String& uid) {
    String raw = readCardsRaw();
    JsonDocument doc;
    deserializeJson(doc, raw);
    JsonArray arr = doc.as<JsonArray>();

    for (JsonObject obj : arr) {
        if (obj["uid"].as<String>() == uid) {
            obj["last"] = loggerGetCurrentTime();
            String output;
            serializeJson(doc, output);
            writeCardsRaw(output);
            return;
        }
    }
}

String storageGetRoomForUID(const String& uid) {
    CardEntry card;
    if (storageGetCardByUID(uid, card)) return card.room;
    return "";
}

// ============================================================
// Room Management
// ============================================================

int storageGetRoomCount() {
    String raw = readRoomsRaw();
    JsonDocument doc;
    deserializeJson(doc, raw);
    return doc.as<JsonArray>().size();
}

bool storageGetRoom(int index, RoomEntry& room) {
    String raw = readRoomsRaw();
    JsonDocument doc;
    deserializeJson(doc, raw);
    JsonArray arr = doc.as<JsonArray>();
    if (index < 0 || index >= (int)arr.size()) return false;

    JsonObject obj = arr[index];
    room.roomNumber = obj["room"].as<String>();
    room.joinCode   = obj["code"].as<String>();
    return true;
}

bool storageGetRoomByNumber(const String& roomNum, RoomEntry& room) {
    String raw = readRoomsRaw();
    JsonDocument doc;
    deserializeJson(doc, raw);
    JsonArray arr = doc.as<JsonArray>();

    for (JsonObject obj : arr) {
        if (obj["room"].as<String>() == roomNum) {
            room.roomNumber = obj["room"].as<String>();
            room.joinCode   = obj["code"].as<String>();
            return true;
        }
    }
    return false;
}

bool storageAddRoom(const String& roomNum) {
    if (storageRoomExists(roomNum)) return false;

    String raw = readRoomsRaw();
    JsonDocument doc;
    deserializeJson(doc, raw);
    JsonArray arr = doc.as<JsonArray>();

    JsonObject newRoom = arr.add<JsonObject>();
    newRoom["room"] = roomNum;
    newRoom["code"] = generateJoinCode();

    String output;
    serializeJson(doc, output);
    writeRoomsRaw(output);

    Serial.printf("[STORAGE] Room added: %s\n", roomNum.c_str());
    return true;
}

bool storageDeleteRoom(const String& roomNum) {
    String raw = readRoomsRaw();
    JsonDocument doc;
    deserializeJson(doc, raw);
    JsonArray arr = doc.as<JsonArray>();

    bool found = false;
    JsonDocument newDoc;
    JsonArray newArr = newDoc.to<JsonArray>();

    for (JsonObject obj : arr) {
        if (obj["room"].as<String>() == roomNum) {
            found = true;
            continue;
        }
        JsonObject copy = newArr.add<JsonObject>();
        copy["room"] = obj["room"];
        copy["code"] = obj["code"];
    }

    if (found) {
        String output;
        serializeJson(newDoc, output);
        writeRoomsRaw(output);

        // Also delete all cards for this room
        String cardRaw = readCardsRaw();
        JsonDocument cardDoc;
        deserializeJson(cardDoc, cardRaw);
        JsonArray cardArr = cardDoc.as<JsonArray>();

        JsonDocument newCardDoc;
        JsonArray newCardArr = newCardDoc.to<JsonArray>();
        for (JsonObject obj : cardArr) {
            if (obj["room"].as<String>() != roomNum) {
                JsonObject copy = newCardArr.add<JsonObject>();
                copy["uid"]   = obj["uid"];
                copy["room"]  = obj["room"];
                copy["added"] = obj["added"];
                copy["last"]  = obj["last"];
            }
        }
        String cardOutput;
        serializeJson(newCardDoc, cardOutput);
        writeCardsRaw(cardOutput);

        Serial.printf("[STORAGE] Room deleted: %s (+ associated cards)\n", roomNum.c_str());
    }
    return found;
}

bool storageRegenerateJoinCode(const String& roomNum) {
    String raw = readRoomsRaw();
    JsonDocument doc;
    deserializeJson(doc, raw);
    JsonArray arr = doc.as<JsonArray>();

    for (JsonObject obj : arr) {
        if (obj["room"].as<String>() == roomNum) {
            obj["code"] = generateJoinCode();
            String output;
            serializeJson(doc, output);
            writeRoomsRaw(output);
            return true;
        }
    }
    return false;
}

bool storageVerifyJoinCode(const String& roomNum, const String& code) {
    RoomEntry room;
    if (!storageGetRoomByNumber(roomNum, room)) return false;
    return room.joinCode == code;
}

bool storageRoomExists(const String& roomNum) {
    RoomEntry room;
    return storageGetRoomByNumber(roomNum, room);
}

String storageGetAllRoomsJSON() { return readRoomsRaw(); }
String storageGetAllCardsJSON() { return readCardsRaw(); }

// ============================================================
// Master Card
// ============================================================

String storageGetMasterUID() {
    nvsLock();
    _prefs.begin(PREF_NAMESPACE, true);
    String uid = _prefs.isKey(KEY_MASTER) ? _prefs.getString(KEY_MASTER, "") : "";
    _prefs.end();
    nvsUnlock();
    return uid;
}

void storageSetMasterUID(const String& uid) {
    nvsLock();
    _prefs.begin(PREF_NAMESPACE, false);
    _prefs.putString(KEY_MASTER, uid);
    _prefs.end();
    nvsUnlock();
    Serial.printf("[STORAGE] Master UID set: %s\n", uid.c_str());
}

bool storageHasMaster() {
    nvsLock();
    _prefs.begin(PREF_NAMESPACE, true);
    bool has = _prefs.isKey(KEY_MASTER);
    _prefs.end();
    nvsUnlock();
    return has;
}

// ============================================================
// All Configurable Settings — NVS get/set pairs
// ============================================================

// Helper macros to reduce boilerplate
#define STORAGE_GET_STRING(key, def) \
    nvsLock(); _prefs.begin(PREF_NAMESPACE, true); \
    String v = _prefs.getString(key, def); \
    _prefs.end(); nvsUnlock(); return v;

#define STORAGE_SET_STRING(key, val) \
    nvsLock(); _prefs.begin(PREF_NAMESPACE, false); \
    _prefs.putString(key, val); _prefs.end(); nvsUnlock();

#define STORAGE_GET_ULONG(key, def) \
    nvsLock(); _prefs.begin(PREF_NAMESPACE, true); \
    unsigned long v = _prefs.getULong(key, def); \
    _prefs.end(); nvsUnlock(); return v;

#define STORAGE_SET_ULONG(key, val) \
    nvsLock(); _prefs.begin(PREF_NAMESPACE, false); \
    _prefs.putULong(key, val); _prefs.end(); nvsUnlock();

#define STORAGE_GET_INT(key, def) \
    nvsLock(); _prefs.begin(PREF_NAMESPACE, true); \
    int v = _prefs.getInt(key, def); \
    _prefs.end(); nvsUnlock(); return v;

#define STORAGE_SET_INT(key, val) \
    nvsLock(); _prefs.begin(PREF_NAMESPACE, false); \
    _prefs.putInt(key, val); _prefs.end(); nvsUnlock();

String storageGetSecret()                       { STORAGE_GET_STRING(KEY_SECRET, DEFAULT_SECRET) }
void   storageSetSecret(const String& s)        { STORAGE_SET_STRING(KEY_SECRET, s) }

unsigned long storageGetUnlockDuration()         { STORAGE_GET_ULONG(KEY_UNLOCK_MS, DEFAULT_UNLOCK_MS) }
void storageSetUnlockDuration(unsigned long ms)  { STORAGE_SET_ULONG(KEY_UNLOCK_MS, ms) }

int  storageGetMaxAttempts()                     { STORAGE_GET_INT(KEY_MAX_ATT, DEFAULT_MAX_ATTEMPTS) }
void storageSetMaxAttempts(int n)                { STORAGE_SET_INT(KEY_MAX_ATT, n) }

unsigned long storageGetLockoutDuration()         { STORAGE_GET_ULONG(KEY_LOCKOUT_MS, DEFAULT_LOCKOUT_MS) }
void storageSetLockoutDuration(unsigned long ms)  { STORAGE_SET_ULONG(KEY_LOCKOUT_MS, ms) }

String storageGetAdminPassword()                 { STORAGE_GET_STRING(KEY_ADMIN_PW, DEFAULT_ADMIN_PASSWORD) }
void   storageSetAdminPassword(const String& pw) { STORAGE_SET_STRING(KEY_ADMIN_PW, pw) }

unsigned long storageGetReplayWindow()            { STORAGE_GET_ULONG(KEY_REPLAY_MS, DEFAULT_REPLAY_MS) }
void storageSetReplayWindow(unsigned long ms)     { STORAGE_SET_ULONG(KEY_REPLAY_MS, ms) }

unsigned long storageGetButtonCooldown()           { STORAGE_GET_ULONG(KEY_BTN_COOL_MS, DEFAULT_BTN_COOLDOWN_MS) }
void storageSetButtonCooldown(unsigned long ms)    { STORAGE_SET_ULONG(KEY_BTN_COOL_MS, ms) }

unsigned long storageGetAdminTimeout()             { STORAGE_GET_ULONG(KEY_ADMIN_TO_MS, DEFAULT_ADMIN_TIMEOUT_MS) }
void storageSetAdminTimeout(unsigned long ms)      { STORAGE_SET_ULONG(KEY_ADMIN_TO_MS, ms) }

unsigned long storageGetAdminGrace()               { STORAGE_GET_ULONG(KEY_ADMIN_GR_MS, DEFAULT_ADMIN_GRACE_MS) }
void storageSetAdminGrace(unsigned long ms)        { STORAGE_SET_ULONG(KEY_ADMIN_GR_MS, ms) }

unsigned long storageGetEnrollTimeout()            { STORAGE_GET_ULONG(KEY_ENROLL_TO, DEFAULT_ENROLL_TIMEOUT_MS) }
void storageSetEnrollTimeout(unsigned long ms)     { STORAGE_SET_ULONG(KEY_ENROLL_TO, ms) }

// ============================================================
// Backup / Restore
// ============================================================

String storageExportBackupJSON() {
    JsonDocument doc;
    doc["version"]       = FIRMWARE_VERSION;
    doc["cards"]         = serialized(readCardsRaw());
    doc["rooms"]         = serialized(readRoomsRaw());
    doc["master"]        = storageGetMasterUID();
    doc["secret"]        = storageGetSecret();
    doc["unlock_ms"]     = storageGetUnlockDuration();
    doc["max_attempts"]  = storageGetMaxAttempts();
    doc["lockout_ms"]    = storageGetLockoutDuration();
    doc["admin_pw"]      = storageGetAdminPassword();
    doc["replay_ms"]     = storageGetReplayWindow();
    doc["btn_cooldown"]  = storageGetButtonCooldown();
    doc["admin_timeout"] = storageGetAdminTimeout();
    doc["admin_grace"]   = storageGetAdminGrace();
    doc["enroll_timeout"]= storageGetEnrollTimeout();

    String output;
    serializeJsonPretty(doc, output);
    return output;
}

bool storageImportBackupJSON(const String& json) {
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, json);
    if (err) {
        Serial.printf("[STORAGE] Backup import failed: %s\n", err.c_str());
        return false;
    }

    if (doc["cards"].is<String>())        writeCardsRaw(doc["cards"].as<String>());
    if (doc["rooms"].is<String>())        writeRoomsRaw(doc["rooms"].as<String>());
    if (doc["master"].is<String>())       storageSetMasterUID(doc["master"].as<String>());
    if (doc["secret"].is<String>())       storageSetSecret(doc["secret"].as<String>());
    if (doc["unlock_ms"].is<unsigned long>())    storageSetUnlockDuration(doc["unlock_ms"].as<unsigned long>());
    if (doc["max_attempts"].is<int>())           storageSetMaxAttempts(doc["max_attempts"].as<int>());
    if (doc["lockout_ms"].is<unsigned long>())   storageSetLockoutDuration(doc["lockout_ms"].as<unsigned long>());
    if (doc["admin_pw"].is<String>())            storageSetAdminPassword(doc["admin_pw"].as<String>());
    if (doc["replay_ms"].is<unsigned long>())    storageSetReplayWindow(doc["replay_ms"].as<unsigned long>());
    if (doc["btn_cooldown"].is<unsigned long>()) storageSetButtonCooldown(doc["btn_cooldown"].as<unsigned long>());
    if (doc["admin_timeout"].is<unsigned long>()) storageSetAdminTimeout(doc["admin_timeout"].as<unsigned long>());
    if (doc["admin_grace"].is<unsigned long>())  storageSetAdminGrace(doc["admin_grace"].as<unsigned long>());
    if (doc["enroll_timeout"].is<unsigned long>()) storageSetEnrollTimeout(doc["enroll_timeout"].as<unsigned long>());

    Serial.println("[STORAGE] Backup restored successfully.");
    return true;
}

// ============================================================
// Factory Reset
// ============================================================

void storageFactoryReset() {
    nvsLock();
    _prefs.begin(PREF_NAMESPACE, false);
    _prefs.clear();
    _prefs.end();
    nvsUnlock();
    Serial.println("[STORAGE] FACTORY RESET — all data erased.");
}
