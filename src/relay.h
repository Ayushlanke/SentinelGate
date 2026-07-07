#ifndef RELAY_H
#define RELAY_H

#include <Arduino.h>

void relayInit();
void setRelay(bool unlock);
void unlockTemporary(unsigned long durationMs);
void relayLoop();
bool isUnlocked();

#endif // RELAY_H
