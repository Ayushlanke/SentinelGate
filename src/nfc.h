#ifndef NFC_H
#define NFC_H

#include <Arduino.h>

void nfcInit();
void nfcLoop();
bool nfcIsInitialized();

// Enrollment
void nfcStartEnrollment();
void nfcCancelEnrollment();
bool nfcIsEnrolling();
String nfcGetLastEnrolledUID();
String nfcGetLastScannedUID();
bool nfcIsDisplayBusy();

#endif // NFC_H
