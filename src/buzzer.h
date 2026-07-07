#ifndef BUZZER_H
#define BUZZER_H

#include <Arduino.h>

enum BuzzerTone {
    TONE_NONE = 0,
    TONE_UNLOCK,          // Two short high beeps
    TONE_DENIED,          // One low long buzz
    TONE_LOCKOUT,         // Three harsh descending buzzes
    TONE_ENROLL_SUCCESS,  // Three ascending beeps
    TONE_ADMIN_ENTER,     // Four note ascending melody
    TONE_ADMIN_EXIT,      // Two descending beeps
    TONE_MASTER_SET,      // Victory melody
};

void buzzerInit();
void buzzerPlay(BuzzerTone tone);
void buzzerLoop();   // Call in loop() — non-blocking state machine
bool buzzerBusy();

#endif // BUZZER_H
