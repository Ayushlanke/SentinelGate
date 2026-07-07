#include "logger.h"
#include "config.h"
#include <Preferences.h>
#include <freertos/semphr.h>

static Preferences _logPrefs;
static SemaphoreHandle_t _logMutex = NULL;
static int  _head  = 0;
static int  _count = 0;

// Time calibration: offset to convert millis() to unix epoch
// Re-synced on every BLE unlock for drift correction
static unsigned long _timeOffset = 0;
static bool          _calibrated = false;

static inline bool logLock(TickType_t wait = pdMS_TO_TICKS(2000)) {
    if (!_logMutex) return true;
    return xSemaphoreTake(_logMutex, wait) == pdTRUE;
}
static inline void logUnlock() {
    if (_logMutex) xSemaphoreGive(_logMutex);
}

void loggerInit() {
    _logMutex = xSemaphoreCreateMutex();
    logLock();
    _logPrefs.begin(PREF_NAMESPACE, false);
    _head  = _logPrefs.getInt(KEY_LOG_HEAD, 0);
    _count = _logPrefs.getInt(KEY_LOG_COUNT, 0);
    _logPrefs.end();
    logUnlock();
}

void loggerSetTimeOffset(unsigned long unixTimestamp) {
    // Called on every BLE unlock — keeps clock in sync
    _timeOffset = unixTimestamp - (millis() / 1000);
    _calibrated = true;
    Serial.printf("[LOG] Time synced. Current: %lu\n", loggerGetCurrentTime());
}

unsigned long loggerGetCurrentTime() {
    if (_calibrated) {
        return _timeOffset + (millis() / 1000);
    }
    return millis() / 1000;   // Fallback: seconds since boot
}

bool loggerIsTimeCalibrated() {
    return _calibrated;
}

// Format: "timestamp|room|method|result|identifier"
static String encodeEntry(const LogEntry& e) {
    return String(e.timestamp) + "|" + e.room + "|" + e.method + "|" + e.result + "|" + e.identifier;
}

static bool decodeEntry(const String& raw, LogEntry& e) {
    int p1 = raw.indexOf('|');
    if (p1 < 0) return false;
    int p2 = raw.indexOf('|', p1 + 1);
    if (p2 < 0) return false;
    int p3 = raw.indexOf('|', p2 + 1);
    if (p3 < 0) return false;
    int p4 = raw.indexOf('|', p3 + 1);
    if (p4 < 0) return false;

    e.timestamp  = raw.substring(0, p1).toInt();
    e.room       = raw.substring(p1 + 1, p2);
    e.method     = raw.substring(p2 + 1, p3);
    e.result     = raw.substring(p3 + 1, p4);
    e.identifier = raw.substring(p4 + 1);
    return true;
}

void loggerAddEntry(const String& room, const String& method, const String& result, const String& identifier) {
    LogEntry e;
    e.timestamp  = loggerGetCurrentTime();
    e.room       = room;
    e.method     = method;
    e.result     = result;
    e.identifier = identifier;

    String encoded = encodeEntry(e);
    String key = "l_" + String(_head);

    logLock();
    _logPrefs.begin(PREF_NAMESPACE, false);
    _logPrefs.putString(key.c_str(), encoded);

    _head = (_head + 1) % MAX_LOG_ENTRIES;
    if (_count < MAX_LOG_ENTRIES) _count++;

    _logPrefs.putInt(KEY_LOG_HEAD, _head);
    _logPrefs.putInt(KEY_LOG_COUNT, _count);
    _logPrefs.end();
    logUnlock();

    Serial.printf("[LOG] Added: %s\n", encoded.c_str());
}

int loggerGetCount() {
    return _count;
}

bool loggerGetEntry(int index, LogEntry& entry) {
    if (index < 0 || index >= _count) return false;

    int actualIndex = (_head - _count + index + MAX_LOG_ENTRIES) % MAX_LOG_ENTRIES;
    String key = "l_" + String(actualIndex);

    logLock();
    _logPrefs.begin(PREF_NAMESPACE, true);
    String raw = _logPrefs.getString(key.c_str(), "");
    _logPrefs.end();
    logUnlock();

    if (raw.length() == 0) return false;
    return decodeEntry(raw, entry);
}

void loggerClear() {
    logLock();
    _logPrefs.begin(PREF_NAMESPACE, false);
    for (int i = 0; i < MAX_LOG_ENTRIES; i++) {
        String key = "l_" + String(i);
        _logPrefs.remove(key.c_str());
    }
    _head  = 0;
    _count = 0;
    _logPrefs.putInt(KEY_LOG_HEAD, 0);
    _logPrefs.putInt(KEY_LOG_COUNT, 0);
    _logPrefs.end();
    logUnlock();
    Serial.println("[LOG] All logs cleared.");
}

String loggerExportCSV() {
    String csv = "Index,Timestamp,Room,Method,Result,Identifier\n";
    for (int i = 0; i < _count; i++) {
        LogEntry e;
        if (loggerGetEntry(i, e)) {
            csv += String(i) + "," + String(e.timestamp) + "," + e.room + ","
                 + e.method + "," + e.result + "," + e.identifier + "\n";
        }
    }
    return csv;
}

String loggerExportJSON() {
    String json = "[";
    for (int i = 0; i < _count; i++) {
        LogEntry e;
        if (loggerGetEntry(i, e)) {
            if (i > 0) json += ",";
            json += "{\"i\":" + String(i)
                 + ",\"ts\":" + String(e.timestamp)
                 + ",\"room\":\"" + e.room + "\""
                 + ",\"method\":\"" + e.method + "\""
                 + ",\"result\":\"" + e.result + "\""
                 + ",\"id\":\"" + e.identifier + "\"}";
        }
    }
    json += "]";
    return json;
}
