#ifndef BLE_SERVER_H
#define BLE_SERVER_H

#include <Arduino.h>

void bleInit();
void bleStop();
bool bleIsConnected();
void bleNotify(const String& message);
String computeHMAC(const String& key, const String& message);

#endif // BLE_SERVER_H
