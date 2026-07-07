#ifndef STORAGE_H
#define STORAGE_H

#include <Arduino.h>
#include <ArduinoJson.h>

// --- Card Management ---
struct CardEntry {
    String uid;
    String room;
    unsigned long addedTs;
    unsigned long lastUsedTs;
};

int  storageGetCardCount();
bool storageGetCard(int index, CardEntry& card);
bool storageGetCardByUID(const String& uid, CardEntry& card);
bool storageAddCard(const String& uid, const String& room);
bool storageDeleteCard(const String& uid);
bool storageUpdateCardRoom(const String& uid, const String& newRoom);
void storageUpdateCardLastUsed(const String& uid);
String storageGetRoomForUID(const String& uid);

// --- Room Management ---
struct RoomEntry {
    String roomNumber;
    String joinCode;
};

int  storageGetRoomCount();
bool storageGetRoom(int index, RoomEntry& room);
bool storageGetRoomByNumber(const String& roomNum, RoomEntry& room);
bool storageAddRoom(const String& roomNum);
bool storageDeleteRoom(const String& roomNum);
bool storageRegenerateJoinCode(const String& roomNum);
bool storageVerifyJoinCode(const String& roomNum, const String& code);
bool storageRoomExists(const String& roomNum);
String storageGetAllRoomsJSON();
String storageGetAllCardsJSON();

// --- Master Card ---
String storageGetMasterUID();
void   storageSetMasterUID(const String& uid);
bool   storageHasMaster();

// --- All Configurable Settings (stored in NVS) ---
String        storageGetSecret();
void          storageSetSecret(const String& secret);
unsigned long storageGetUnlockDuration();
void          storageSetUnlockDuration(unsigned long ms);
int           storageGetMaxAttempts();
void          storageSetMaxAttempts(int n);
unsigned long storageGetLockoutDuration();
void          storageSetLockoutDuration(unsigned long ms);
String        storageGetAdminPassword();
void          storageSetAdminPassword(const String& pw);
unsigned long storageGetReplayWindow();
void          storageSetReplayWindow(unsigned long ms);
unsigned long storageGetButtonCooldown();
void          storageSetButtonCooldown(unsigned long ms);
unsigned long storageGetAdminTimeout();
void          storageSetAdminTimeout(unsigned long ms);
unsigned long storageGetAdminGrace();
void          storageSetAdminGrace(unsigned long ms);
unsigned long storageGetEnrollTimeout();
void          storageSetEnrollTimeout(unsigned long ms);

// --- Backup / Restore ---
String storageExportBackupJSON();
bool   storageImportBackupJSON(const String& json);

// --- Factory Reset ---
void storageFactoryReset();

// --- Init ---
void storageInit();

// --- Helper ---
String generateJoinCode();

#endif // STORAGE_H
