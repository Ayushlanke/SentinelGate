#ifndef LOGGER_H
#define LOGGER_H

#include <Arduino.h>

// Log methods
#define LOG_METHOD_BLE   "BLE"
#define LOG_METHOD_RFID  "RFID"
#define LOG_METHOD_NFC   "NFC"
#define LOG_METHOD_PASSIVE "PASSIVE"
#define LOG_METHOD_ADMIN "ADMIN"

// Log results
#define LOG_RESULT_GRANTED   "GRANTED"
#define LOG_RESULT_DENIED    "DENIED"
#define LOG_RESULT_LOCKOUT   "LOCKOUT"
#define LOG_RESULT_ENROLLED  "ENROLLED"
#define LOG_RESULT_DELETED   "DELETED"
#define LOG_RESULT_OVERRIDE  "OVERRIDE"
#define LOG_RESULT_SETTINGS  "SETTINGS"

struct LogEntry {
    unsigned long timestamp;
    String room;
    String method;
    String result;
    String identifier;
};

void loggerInit();
void loggerAddEntry(const String& room, const String& method, const String& result, const String& identifier);
int  loggerGetCount();
bool loggerGetEntry(int index, LogEntry& entry);
void loggerClear();
String loggerExportCSV();
String loggerExportJSON();

// Time calibration — re-syncs on every BLE unlock
void          loggerSetTimeOffset(unsigned long unixTimestamp);
unsigned long loggerGetCurrentTime();
bool          loggerIsTimeCalibrated();

#endif // LOGGER_H
