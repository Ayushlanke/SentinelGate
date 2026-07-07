#ifndef DISPLAY_H
#define DISPLAY_H

#include <Arduino.h>

void displayInit();
void displayBootScreen();
void displayIdle(bool bleConnected);
void displayGranted(const String& room);
void displayDenied();
void displayLockout(int secondsLeft);
void displayAdminMode(int secsLeft, const String& ip);
void displayEnrollment(int secondsLeft);
void displayMasterPrompt();
void displayMasterSet();
void displayCardExists();
void displayBLEConnected();
void displayMessage(const String& line1, const String& line2 = "", const String& line3 = "");
void displayLoop();   // Handles idle blink animation

#endif // DISPLAY_H
