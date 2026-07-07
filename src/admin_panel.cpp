#include "admin_panel.h"
#include "config.h"
#include "storage.h"
#include "relay.h"
#include "buzzer.h"
#include "display.h"
#include "logger.h"
#include "nfc.h"
#include "ble_server.h"
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include "web_ui.h"

static AsyncWebServer* _server = nullptr;
static bool _running = false;

static String _pendingEnrollUID = "";

extern bool getBLEConnected();

static void setupRoutes() {
    // --- Last scanned card UID ---
    _server->on("/api/cards/last-scan", HTTP_GET, [](AsyncWebServerRequest* req) {
        String uid = nfcGetLastScannedUID();
        if (uid.length() > 0) {
            req->send(200, "application/json", "{\"uid\":\"" + uid + "\"}");
        } else {
            req->send(200, "application/json", "{\"uid\":null}");
        }
    });

    // --- Status ---
    _server->on("/api/status", HTTP_GET, [](AsyncWebServerRequest* req) {
        JsonDocument doc;
        doc["locked"]          = !isUnlocked();
        doc["ble_connected"]   = bleIsConnected();
        doc["uptime_ms"]       = millis();
        doc["card_count"]      = storageGetCardCount();
        doc["log_count"]       = loggerGetCount();
        doc["room_count"]      = storageGetRoomCount();
        doc["current_time"]    = loggerGetCurrentTime();
        doc["time_calibrated"] = loggerIsTimeCalibrated();
        doc["firmware"]        = FIRMWARE_VERSION;

        int logCount = loggerGetCount();
        for (int i = logCount - 1; i >= 0; i--) {
            LogEntry e;
            if (loggerGetEntry(i, e) && e.result == LOG_RESULT_GRANTED) {
                JsonObject lu = doc["last_unlock"].to<JsonObject>();
                lu["room"]   = e.room;
                lu["method"] = e.method;
                lu["ts"]     = e.timestamp;
                break;
            }
        }

        String out;
        serializeJson(doc, out);
        req->send(200, "application/json", out);
    });

    // --- Cards: List ---
    _server->on("/api/cards", HTTP_GET, [](AsyncWebServerRequest* req) {
        req->send(200, "application/json", storageGetAllCardsJSON());
    });

    // NOTE: Enrollment routes (/api/cards/enroll/*) are handled in onNotFound
    // because the ESP32Async fork's on() router fails to match deeply nested paths.

    // --- Cards: Direct add ---
    _server->on("/api/card/add", HTTP_POST, [](AsyncWebServerRequest* req) {},
        NULL,
        [](AsyncWebServerRequest* req, uint8_t* data, size_t len, size_t idx, size_t total) {
            String body = String((char*)data).substring(0, len);
            JsonDocument doc;
            deserializeJson(doc, body);
            String uid  = doc["uid"].as<String>();
            String room = doc["room"].as<String>();

            if (uid.length() == 0 || room.length() == 0) {
                req->send(400, "application/json", "{\"ok\":false,\"error\":\"Missing uid or room\"}");
                return;
            }

            if (storageAddCard(uid, room)) {
                loggerAddEntry(room, LOG_METHOD_ADMIN, LOG_RESULT_ENROLLED, uid);
                buzzerPlay(TONE_ENROLL_SUCCESS);
                req->send(200, "application/json", "{\"ok\":true}");
            } else {
                req->send(400, "application/json", "{\"ok\":false,\"error\":\"Card already exists\"}");
            }
        }
    );

    // --- Cards: Assign room to enrolled card ---
    _server->on("/api/cards/assign", HTTP_POST, [](AsyncWebServerRequest* req) {},
        NULL,
        [](AsyncWebServerRequest* req, uint8_t* data, size_t len, size_t idx, size_t total) {
            String body = String((char*)data).substring(0, len);
            JsonDocument doc;
            deserializeJson(doc, body);
            String room = doc["room"].as<String>();

            if (_pendingEnrollUID.length() == 0) {
                req->send(400, "application/json", "{\"ok\":false,\"error\":\"No card scanned\"}");
                return;
            }
            if (room.length() == 0) {
                req->send(400, "application/json", "{\"ok\":false,\"error\":\"No room specified\"}");
                return;
            }

            if (storageAddCard(_pendingEnrollUID, room)) {
                loggerAddEntry(room, LOG_METHOD_ADMIN, LOG_RESULT_ENROLLED, _pendingEnrollUID);
                buzzerPlay(TONE_ENROLL_SUCCESS);
                _pendingEnrollUID = "";
                req->send(200, "application/json", "{\"ok\":true}");
            } else {
                req->send(400, "application/json", "{\"ok\":false,\"error\":\"Card already exists\"}");
            }
        }
    );

    // --- Rooms: Add ---
    _server->on("/api/rooms", HTTP_POST, [](AsyncWebServerRequest* req) {},
        NULL,
        [](AsyncWebServerRequest* req, uint8_t* data, size_t len, size_t idx, size_t total) {
            String body = String((char*)data).substring(0, len);
            JsonDocument doc;
            deserializeJson(doc, body);
            String room = doc["room"].as<String>();
            if (room.length() == 0) {
                req->send(400, "application/json", "{\"ok\":false,\"error\":\"Enter a room number\"}");
                return;
            }
            if (storageAddRoom(room)) {
                req->send(200, "application/json", "{\"ok\":true}");
            } else {
                req->send(400, "application/json", "{\"ok\":false,\"error\":\"Room already exists\"}");
            }
        }
    );

    // --- Rooms: List ---
    _server->on("/api/rooms", HTTP_GET, [](AsyncWebServerRequest* req) {
        req->send(200, "application/json", storageGetAllRoomsJSON());
    });

    // --- Logs ---
    _server->on("/api/logs", HTTP_GET, [](AsyncWebServerRequest* req) {
        String method = req->hasParam("method") ? req->getParam("method")->value() : "";
        String result = req->hasParam("result") ? req->getParam("result")->value() : "";
        String room   = req->hasParam("room")   ? req->getParam("room")->value()   : "";

        String json = "[";
        int count = loggerGetCount();
        bool first = true;
        for (int i = 0; i < count; i++) {
            LogEntry e;
            if (!loggerGetEntry(i, e)) continue;
            if (method.length() > 0 && e.method != method) continue;
            if (result.length() > 0 && e.result != result) continue;
            if (room.length() > 0 && e.room != room) continue;

            if (!first) json += ",";
            first = false;
            json += "{\"i\":" + String(i)
                 + ",\"ts\":" + String(e.timestamp)
                 + ",\"room\":\"" + e.room + "\""
                 + ",\"method\":\"" + e.method + "\""
                 + ",\"result\":\"" + e.result + "\""
                 + ",\"id\":\"" + e.identifier + "\"}";
        }
        json += "]";
        req->send(200, "application/json", json);
    });

    _server->on("/api/logs/export", HTTP_GET, [](AsyncWebServerRequest* req) {
        req->send(200, "text/csv", loggerExportCSV());
    });

    _server->on("/api/logs/clear", HTTP_POST, [](AsyncWebServerRequest* req) {
        loggerClear();
        req->send(200, "application/json", "{\"ok\":true}");
    });

    // --- Settings: GET all ---
    _server->on("/api/settings", HTTP_GET, [](AsyncWebServerRequest* req) {
        JsonDocument doc;
        doc["secret"]         = storageGetSecret();
        doc["unlock_ms"]      = storageGetUnlockDuration();
        doc["max_attempts"]   = storageGetMaxAttempts();
        doc["lockout_ms"]     = storageGetLockoutDuration();
        doc["admin_pw"]       = storageGetAdminPassword();
        doc["replay_ms"]      = storageGetReplayWindow();
        doc["btn_cooldown_ms"]= storageGetButtonCooldown();
        doc["admin_timeout_ms"]= storageGetAdminTimeout();
        doc["admin_grace_ms"] = storageGetAdminGrace();
        doc["enroll_timeout_ms"]= storageGetEnrollTimeout();
        String out;
        serializeJson(doc, out);
        req->send(200, "application/json", out);
    });

    // --- Backup ---
    _server->on("/api/backup", HTTP_GET, [](AsyncWebServerRequest* req) {
        req->send(200, "application/json", storageExportBackupJSON());
    });

    // --- Admin override unlock/lock ---
    _server->on("/api/unlock", HTTP_POST, [](AsyncWebServerRequest* req) {
        unsigned long unlockMs = storageGetUnlockDuration();
        unlockTemporary(unlockMs);
        loggerAddEntry("ADMIN", LOG_METHOD_ADMIN, LOG_RESULT_OVERRIDE, "WEB_PANEL");
        buzzerPlay(TONE_UNLOCK);
        req->send(200, "application/json", "{\"ok\":true}");
    });

    _server->on("/api/lock", HTTP_POST, [](AsyncWebServerRequest* req) {
        setRelay(false);
        req->send(200, "application/json", "{\"ok\":true}");
    });

    // --- Restart ---
    _server->on("/api/restart", HTTP_POST, [](AsyncWebServerRequest* req) {
        req->send(200, "application/json", "{\"ok\":true}");
        delay(500);
        ESP.restart();
    });

    // --- Factory Reset ---
    _server->on("/api/factory-reset", HTTP_POST, [](AsyncWebServerRequest* req) {
        storageFactoryReset();
        loggerClear();
        req->send(200, "application/json", "{\"ok\":true}");
        delay(500);
        ESP.restart();
    });

    // --- Dynamic routes (DELETE, PUT, POST with path params) ---
    // Also serves static files as fallback — replaces serveStatic() which
    // can shadow on() handlers in the ESP32Async fork.
    _server->onNotFound([](AsyncWebServerRequest* req) {
        String url = req->url();

        // Debug: log every request that reaches onNotFound
        Serial.printf("[WEB] %s %s\n",
            req->method() == HTTP_GET ? "GET" :
            req->method() == HTTP_POST ? "POST" :
            req->method() == HTTP_PUT ? "PUT" :
            req->method() == HTTP_DELETE ? "DELETE" :
            req->method() == HTTP_OPTIONS ? "OPTIONS" : "?",
            url.c_str());

        if (req->method() == HTTP_OPTIONS) {
            req->send(200);
            return;
        }

        // --- Enrollment: Start ---
        if (url == "/api/enroll/start" && (req->method() == HTTP_GET || req->method() == HTTP_POST)) {
            _pendingEnrollUID = "";
            nfcStartEnrollment();
            Serial.println("[API] Enrollment started");
            req->send(200, "application/json", "{\"ok\":true}");
            return;
        }

        // --- Enrollment: Poll status ---
        if (url == "/api/enroll/status" && req->method() == HTTP_GET) {
            String uid = nfcGetLastEnrolledUID();
            bool enrolling = nfcIsEnrolling();
            Serial.printf("[API] enroll/status — uid='%s' enrolling=%d\n", uid.c_str(), enrolling);
            if (uid.length() > 0) {
                _pendingEnrollUID = uid;
                req->send(200, "application/json", "{\"uid\":\"" + uid + "\"}");
            } else if (!enrolling) {
                req->send(200, "application/json", "{\"expired\":true}");
            } else {
                req->send(200, "application/json", "{\"waiting\":true}");
            }
            return;
        }

        // --- Enrollment: Cancel ---
        if (url == "/api/enroll/cancel" && (req->method() == HTTP_GET || req->method() == HTTP_POST)) {
            nfcCancelEnrollment();
            _pendingEnrollUID = "";
            Serial.println("[API] Enrollment cancelled");
            req->send(200, "application/json", "{\"ok\":true}");
            return;
        }

        // DELETE /api/cards/{uid}
        if (req->method() == HTTP_DELETE && url.startsWith("/api/cards/")) {
            String uid = url.substring(11);
            uid.replace("%3A", ":");
            uid.replace("%3a", ":");
            if (storageDeleteCard(uid)) {
                loggerAddEntry("", LOG_METHOD_ADMIN, LOG_RESULT_DELETED, uid);
                req->send(200, "application/json", "{\"ok\":true}");
            } else {
                req->send(404, "application/json", "{\"ok\":false,\"error\":\"Not found\"}");
            }
            return;
        }

        // DELETE /api/rooms/{room}
        if (req->method() == HTTP_DELETE && url.startsWith("/api/rooms/") && !url.endsWith("/regenerate")) {
            String room = url.substring(11);
            if (storageDeleteRoom(room)) {
                loggerAddEntry(room, LOG_METHOD_ADMIN, LOG_RESULT_DELETED, "ROOM");
                req->send(200, "application/json", "{\"ok\":true}");
            } else {
                req->send(404, "application/json", "{\"ok\":false,\"error\":\"Not found\"}");
            }
            return;
        }

        // POST /api/rooms/{room}/regenerate
        if (req->method() == HTTP_POST && url.endsWith("/regenerate") && url.startsWith("/api/rooms/")) {
            String room = url.substring(11, url.length() - 11);
            if (storageRegenerateJoinCode(room)) {
                req->send(200, "application/json", "{\"ok\":true}");
            } else {
                req->send(404, "application/json", "{\"ok\":false,\"error\":\"Not found\"}");
            }
            return;
        }

        // PUT /api/cards/{uid}
        if (req->method() == HTTP_PUT && url.startsWith("/api/cards/")) {
            req->send(200, "application/json", "{\"ok\":true,\"note\":\"Use body handler\"}");
            return;
        }

        // --- Static file fallback (replaces serveStatic) ---
        if (req->method() == HTTP_GET && !url.startsWith("/api/")) {
            String path = url;
            if (path == "/") path = "/index.html";

            if (path == "/index.html") {
                req->send_P(200, "text/html", INDEX_HTML);
                return;
            } else if (path == "/style.css") {
                req->send_P(200, "text/css", STYLE_CSS);
                return;
            } else if (path == "/app.js") {
                req->send_P(200, "application/javascript", APP_JS);
                return;
            }

            if (LittleFS.exists(path)) {
                String contentType = "text/plain";
                if (path.endsWith(".html"))      contentType = "text/html";
                else if (path.endsWith(".js"))   contentType = "application/javascript";
                else if (path.endsWith(".css"))  contentType = "text/css";
                else if (path.endsWith(".json")) contentType = "application/json";
                else if (path.endsWith(".png"))  contentType = "image/png";
                else if (path.endsWith(".ico"))  contentType = "image/x-icon";
                req->send(LittleFS, path, contentType);
                return;
            }
        }

        req->send(404, "application/json", "{\"error\":\"Not found\"}");
    });

    // --- Body handlers for PUT/POST ---
    _server->onRequestBody([](AsyncWebServerRequest* req, uint8_t* data, size_t len, size_t idx, size_t total) {
        String url = req->url();

        // PUT /api/cards/{uid}
        if (req->method() == HTTP_PUT && url.startsWith("/api/cards/")) {
            String uid = url.substring(11);
            uid.replace("%3A", ":");
            uid.replace("%3a", ":");
            String body = String((char*)data).substring(0, len);
            JsonDocument doc;
            deserializeJson(doc, body);
            String room = doc["room"].as<String>();
            if (storageUpdateCardRoom(uid, room)) {
                req->send(200, "application/json", "{\"ok\":true}");
            } else {
                req->send(404, "application/json", "{\"ok\":false}");
            }
            return;
        }

        // POST /api/settings
        if (req->method() == HTTP_POST && url == "/api/settings") {
            String body = String((char*)data).substring(0, len);
            JsonDocument doc;
            deserializeJson(doc, body);

            if (doc["secret"].is<String>())              storageSetSecret(doc["secret"].as<String>());
            if (doc["unlock_ms"].is<unsigned long>())    storageSetUnlockDuration(doc["unlock_ms"].as<unsigned long>());
            if (doc["max_attempts"].is<int>())           storageSetMaxAttempts(doc["max_attempts"].as<int>());
            if (doc["lockout_ms"].is<unsigned long>())   storageSetLockoutDuration(doc["lockout_ms"].as<unsigned long>());
            if (doc["admin_pw"].is<String>())            storageSetAdminPassword(doc["admin_pw"].as<String>());
            if (doc["replay_ms"].is<unsigned long>())    storageSetReplayWindow(doc["replay_ms"].as<unsigned long>());
            if (doc["btn_cooldown_ms"].is<unsigned long>()) storageSetButtonCooldown(doc["btn_cooldown_ms"].as<unsigned long>());
            if (doc["admin_timeout_ms"].is<unsigned long>()) storageSetAdminTimeout(doc["admin_timeout_ms"].as<unsigned long>());
            if (doc["admin_grace_ms"].is<unsigned long>()) storageSetAdminGrace(doc["admin_grace_ms"].as<unsigned long>());
            if (doc["enroll_timeout_ms"].is<unsigned long>()) storageSetEnrollTimeout(doc["enroll_timeout_ms"].as<unsigned long>());

            loggerAddEntry("", LOG_METHOD_ADMIN, LOG_RESULT_SETTINGS, "SETTINGS_CHANGED");
            req->send(200, "application/json", "{\"ok\":true}");
            return;
        }

        // POST /api/restore
        if (req->method() == HTTP_POST && url == "/api/restore") {
            String body = String((char*)data).substring(0, len);
            if (storageImportBackupJSON(body)) {
                req->send(200, "application/json", "{\"ok\":true}");
                delay(1000);
                ESP.restart();
            } else {
                req->send(400, "application/json", "{\"ok\":false,\"error\":\"Invalid backup\"}");
            }
            return;
        }
    });

    // NOTE: Static file serving is handled in the onNotFound handler above
    // to avoid the ESP32Async serveStatic() shadowing on() API routes.
}

void adminPanelStart(const String& password) {
    if (_running) return;

    // Init LittleFS
    if (!LittleFS.begin(true)) {
        Serial.println("[ADMIN] LittleFS mount failed!");
    }

    WiFi.mode(WIFI_AP);
    delay(100);
    WiFi.softAP(ADMIN_SSID, password.c_str());
    delay(500);

    Serial.printf("[ADMIN] WiFi AP started. SSID: %s, IP: %s\n", ADMIN_SSID, WiFi.softAPIP().toString().c_str());

    _server = new AsyncWebServer(80);
    DefaultHeaders::Instance().addHeader("Access-Control-Allow-Origin", "*");
    DefaultHeaders::Instance().addHeader("Access-Control-Allow-Methods", "GET,POST,PUT,DELETE,OPTIONS");
    DefaultHeaders::Instance().addHeader("Access-Control-Allow-Headers", "Content-Type");

    setupRoutes();
    _server->begin();
    _running = true;

    Serial.println("[ADMIN] Web server started on port 80.");
}

void adminPanelStop() {
    if (!_running) return;

    if (_server) {
        _server->end();
        delete _server;
        _server = nullptr;
    }

    LittleFS.end();
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
    _running = false;

    Serial.println("[ADMIN] WiFi AP and web server stopped.");
}

bool adminPanelIsRunning() {
    return _running;
}
