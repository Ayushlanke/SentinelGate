#include "display.h"
#include "config.h"
#include <U8g2lib.h>
#include <Wire.h>

// --- Animation state ---
static bool _isIdleScreen = false;
static bool _blinkOn      = true;
static unsigned long _lastBlink   = 0;
static bool _lastBleState = false;

// SH1106 128×64 I2C — rotated 180°
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R2, U8X8_PIN_NONE, OLED_SCL, OLED_SDA);

void displayInit() {
    u8g2.begin();
    u8g2.setContrast(255);
}

void displayBootScreen() {
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_helvB14_tr);
    const char* title = "Security Lock";
    int tw = u8g2.getStrWidth(title);
    u8g2.drawStr((128 - tw) / 2, 28, title);

    u8g2.setFont(u8g2_font_6x10_tr);
    const char* ver = FIRMWARE_VERSION;
    int vw = u8g2.getStrWidth(ver);
    u8g2.drawStr((128 - vw) / 2, 42, ver);

    // Loading bar
    u8g2.drawFrame(14, 50, 100, 8);
    u8g2.sendBuffer();

    for (int i = 0; i <= 96; i += 4) {
        u8g2.drawBox(16, 52, i, 4);
        u8g2.sendBuffer();
        delay(30);
    }
    delay(400);
}

// --- Idle screen with blink animation ---
static void _drawIdleScreen(bool bleConnected, bool showPrompt) {
    u8g2.clearBuffer();

    // Title
    u8g2.setFont(u8g2_font_helvB12_tr);
    const char* title = "Security Lock";
    int tw = u8g2.getStrWidth(title);
    u8g2.drawStr((128 - tw) / 2, 16, title);

    // Divider
    u8g2.drawHLine(0, 22, 128);

    // Prompt area (blinks)
    if (showPrompt) {
        // Card icon
        u8g2.drawRFrame(8, 30, 18, 14, 2);
        u8g2.drawBox(11, 34, 5, 6);
        u8g2.drawHLine(11, 37, 5);

        u8g2.setFont(u8g2_font_helvR10_tr);
        u8g2.drawStr(32, 42, "Tap the card");
    }

    // Bottom status bar
    u8g2.drawHLine(0, 52, 128);
    u8g2.setFont(u8g2_font_5x7_tr);

    // Secured indicator (left)
    u8g2.drawDisc(6, 60, 2);
    u8g2.drawStr(12, 63, "Secured");

    // BLE indicator (right)
    if (bleConnected) {
        u8g2.drawDisc(100, 60, 2);
        u8g2.drawStr(106, 63, "BLE");
    }

    u8g2.sendBuffer();
}

void displayIdle(bool bleConnected) {
    _isIdleScreen = true;
    _blinkOn      = true;
    _lastBlink    = millis();
    _lastBleState = bleConnected;
    _drawIdleScreen(bleConnected, true);
}

void displayGranted(const String& room) {
    _isIdleScreen = false;
    u8g2.clearBuffer();

    u8g2.setFont(u8g2_font_helvB14_tr);
    const char* msg = "UNLOCKED!";
    int w = u8g2.getStrWidth(msg);
    u8g2.drawStr((128 - w) / 2, 24, msg);

    // Checkmark icon
    u8g2.setFont(u8g2_font_open_iconic_check_2x_t);
    u8g2.drawGlyph(56, 44, 64);

    // Room number
    u8g2.setFont(u8g2_font_helvR10_tr);
    String roomStr = "Room " + room;
    int rw = u8g2.getStrWidth(roomStr.c_str());
    u8g2.drawStr((128 - rw) / 2, 60, roomStr.c_str());

    u8g2.sendBuffer();
}

void displayDenied() {
    _isIdleScreen = false;
    u8g2.clearBuffer();

    u8g2.setFont(u8g2_font_helvB14_tr);
    const char* msg = "DENIED";
    int w = u8g2.getStrWidth(msg);
    u8g2.drawStr((128 - w) / 2, 24, msg);

    u8g2.setFont(u8g2_font_open_iconic_check_2x_t);
    u8g2.drawGlyph(56, 46, 68);   // X mark

    u8g2.setFont(u8g2_font_6x10_tr);
    const char* sub = "Access Refused";
    int sw = u8g2.getStrWidth(sub);
    u8g2.drawStr((128 - sw) / 2, 60, sub);

    u8g2.sendBuffer();
}

void displayLockout(int secondsLeft) {
    _isIdleScreen = false;
    u8g2.clearBuffer();

    u8g2.setFont(u8g2_font_helvB12_tr);
    const char* msg = "LOCKED OUT";
    int w = u8g2.getStrWidth(msg);
    u8g2.drawStr((128 - w) / 2, 22, msg);

    u8g2.setFont(u8g2_font_open_iconic_embedded_2x_t);
    u8g2.drawGlyph(56, 44, 71);   // Warning icon

    u8g2.setFont(u8g2_font_helvR10_tr);
    String countdown = String(secondsLeft) + "s remaining";
    int cw = u8g2.getStrWidth(countdown.c_str());
    u8g2.drawStr((128 - cw) / 2, 60, countdown.c_str());

    u8g2.sendBuffer();
}

void displayAdminMode(int secsLeft, const String& ip) {
    _isIdleScreen = false;
    u8g2.clearBuffer();

    u8g2.setFont(u8g2_font_helvB12_tr);
    const char* msg = "ADMIN MODE";
    int w = u8g2.getStrWidth(msg);
    u8g2.drawStr((128 - w) / 2, 16, msg);

    u8g2.drawHLine(0, 20, 128);

    u8g2.setFont(u8g2_font_helvR10_tr);
    String ipStr = "http://" + ip;
    int iw = u8g2.getStrWidth(ipStr.c_str());
    u8g2.drawStr((128 - iw) / 2, 38, ipStr.c_str());

    u8g2.setFont(u8g2_font_6x10_tr);
    if (secsLeft < 0) {
        const char* connMsg = "Client Connected";
        int cw = u8g2.getStrWidth(connMsg);
        u8g2.drawStr((128 - cw) / 2, 54, connMsg);
    } else {
        int mins = secsLeft / 60;
        int secs = secsLeft % 60;
        char timeBuf[16];
        snprintf(timeBuf, sizeof(timeBuf), "%d:%02d left", mins, secs);
        int tw2 = u8g2.getStrWidth(timeBuf);
        u8g2.drawStr((128 - tw2) / 2, 54, timeBuf);
    }

    // SSID hint at bottom
    u8g2.setFont(u8g2_font_5x7_tr);
    String ssid = "SSID: " + String(ADMIN_SSID);
    u8g2.drawStr(4, 64, ssid.c_str());

    u8g2.sendBuffer();
}

void displayEnrollment(int secondsLeft) {
    _isIdleScreen = false;
    u8g2.clearBuffer();

    u8g2.setFont(u8g2_font_helvB12_tr);
    const char* msg = "ENROLL MODE";
    int w = u8g2.getStrWidth(msg);
    u8g2.drawStr((128 - w) / 2, 16, msg);

    u8g2.setFont(u8g2_font_helvR10_tr);
    u8g2.drawStr(10, 36, "Tap new card...");

    // Progress bar
    int barWidth = map(secondsLeft, 0, 15, 0, 100);
    u8g2.drawFrame(14, 46, 100, 10);
    u8g2.drawBox(16, 48, barWidth > 0 ? barWidth - 2 : 0, 6);

    u8g2.setFont(u8g2_font_6x10_tr);
    String ts = String(secondsLeft) + "s";
    u8g2.drawStr(56, 62, ts.c_str());

    u8g2.sendBuffer();
}

void displayMasterPrompt() {
    _isIdleScreen = false;
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_helvB10_tr);
    u8g2.drawStr(8, 16, "First Boot");
    u8g2.drawHLine(0, 20, 128);
    u8g2.setFont(u8g2_font_helvR10_tr);
    u8g2.drawStr(4, 36, "Tap Master Card");
    u8g2.drawStr(4, 52, "to register...");
    u8g2.sendBuffer();
}

void displayMasterSet() {
    _isIdleScreen = false;
    u8g2.clearBuffer();

    u8g2.setFont(u8g2_font_helvB12_tr);
    const char* msg = "Master Card";
    int w = u8g2.getStrWidth(msg);
    u8g2.drawStr((128 - w) / 2, 22, msg);

    u8g2.setFont(u8g2_font_helvB14_tr);
    const char* msg2 = "SET!";
    int w2 = u8g2.getStrWidth(msg2);
    u8g2.drawStr((128 - w2) / 2, 44, msg2);

    u8g2.setFont(u8g2_font_open_iconic_check_2x_t);
    u8g2.drawGlyph(56, 64, 64);   // Checkmark

    u8g2.sendBuffer();
}

void displayCardExists() {
    _isIdleScreen = false;
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_helvB12_tr);
    u8g2.drawStr(8, 30, "Card Already");
    u8g2.drawStr(8, 50, "Exists!");
    u8g2.sendBuffer();
}

void displayBLEConnected() {
    _isIdleScreen = false;
    u8g2.clearBuffer();

    u8g2.setFont(u8g2_font_helvB10_tr);
    const char* msg = "BLE Connected";
    int w = u8g2.getStrWidth(msg);
    u8g2.drawStr((128 - w) / 2, 30, msg);

    // Phone icon
    u8g2.drawFrame(54, 38, 20, 24);
    u8g2.drawBox(60, 58, 8, 2);

    u8g2.sendBuffer();
}

void displayMessage(const String& line1, const String& line2, const String& line3) {
    _isIdleScreen = false;
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_helvR10_tr);

    if (line1.length() > 0) {
        int w = u8g2.getStrWidth(line1.c_str());
        u8g2.drawStr((128 - w) / 2, 20, line1.c_str());
    }
    if (line2.length() > 0) {
        int w = u8g2.getStrWidth(line2.c_str());
        u8g2.drawStr((128 - w) / 2, 38, line2.c_str());
    }
    if (line3.length() > 0) {
        u8g2.setFont(u8g2_font_6x10_tr);
        int w = u8g2.getStrWidth(line3.c_str());
        u8g2.drawStr((128 - w) / 2, 56, line3.c_str());
    }

    u8g2.sendBuffer();
}

void displayLoop() {
    if (!_isIdleScreen) return;

    if (millis() - _lastBlink >= 800) {
        _lastBlink = millis();
        _blinkOn   = !_blinkOn;
        _drawIdleScreen(_lastBleState, _blinkOn);
    }
}
