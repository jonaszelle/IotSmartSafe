// Blynk Defines MÜSSEN vor dem Include stehen
#define BLYNK_TEMPLATE_ID   "TMPL4c39cc_bv"
#define BLYNK_TEMPLATE_NAME "SmartSafe"
#define BLYNK_AUTH_TOKEN    "W1WYw13dCxXFH9H7paGli5cuTaLftiMi"
#define BLYNK_PRINT Serial

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include "BlynkManager.h"

// ============================================================
// BlynkManager – Implementierung
// ============================================================

// Globale Instanz für BLYNK_WRITE Callbacks
BlynkManager* _blynkInstance = nullptr;

// Blynk Callback: Modus-Umschaltung über Dashboard (V0)
BLYNK_WRITE(V0) {
    if (_blynkInstance) {
        int value = param.asInt();
        _blynkInstance->_handleModeSwitch(value);
    }
}

// Blynk Callback: Verbindung hergestellt
BLYNK_CONNECTED() {
    // Alle Werte vom Server synchronisieren
    Blynk.syncVirtual(V0);
    Serial.println(F("[BlynkManager] Verbunden & synchronisiert"));
}

BlynkManager::BlynkManager()
    : _connected(false)
    , _modeCallback(nullptr)
    , _totalSuccess(0)
    , _totalFail(0)
{
}

void BlynkManager::begin() {
    _blynkInstance = this;

    Serial.println(F("[BlynkManager] Verbinde WiFi..."));

    // Non-blocking Blynk-Verbindung
    Blynk.config(BLYNK_AUTH_TOKEN);
    WiFi.begin(WIFI_SSID, WIFI_PASS);

    // Warte max 10s auf WiFi
    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 10000) {
        delay(100);  // Einziges delay – nur beim Start
    }

    if (WiFi.status() == WL_CONNECTED) {
        Serial.print(F("[BlynkManager] WiFi verbunden: "));
        Serial.println(WiFi.localIP());
        Blynk.connect();
        _connected = true;
    } else {
        Serial.println(F("[BlynkManager] WiFi fehlgeschlagen – Offline-Modus"));
        _connected = false;
    }

    Serial.println(F("[BlynkManager] Initialisiert"));
}

void BlynkManager::update() {
    if (WiFi.status() == WL_CONNECTED) {
        Blynk.run();
        _connected = Blynk.connected();
    } else {
        _connected = false;
    }
}

bool BlynkManager::isConnected() const {
    return _connected;
}

// --- Logging ---

void BlynkManager::log(const char* message) {
    if (!_connected) return;

    char timestamp[16];
    _getTimestamp(timestamp, sizeof(timestamp));

    // An Terminal-Widget senden
    Blynk.virtualWrite(VPIN_LOG, timestamp, " ", message, "\n");

    Serial.print(F("[Blynk Log] "));
    Serial.print(timestamp);
    Serial.print(F(" "));
    Serial.println(message);
}

void BlynkManager::logf(const char* format, ...) {
    char buffer[128];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    log(buffer);
}

// --- Benachrichtigungen ---

void BlynkManager::notify(const char* message) {
    if (!_connected) return;

    Blynk.logEvent("safe_event", message);

    Serial.print(F("[Blynk Notify] "));
    Serial.println(message);
}

// --- Datastreams ---

void BlynkManager::updateState(SafeState state) {
    if (!_connected) return;
    Blynk.virtualWrite(VPIN_CURRENT_STATE, _stateToString(state));
}

void BlynkManager::updateAttempts(uint8_t level, uint8_t remaining) {
    if (!_connected) return;

    switch (level) {
        case 1: Blynk.virtualWrite(VPIN_ATTEMPTS_L1, remaining); break;
        case 2: Blynk.virtualWrite(VPIN_ATTEMPTS_L2, remaining); break;
        case 3: Blynk.virtualWrite(VPIN_ATTEMPTS_L3, remaining); break;
    }
}

void BlynkManager::updateLockoutTime(uint8_t seconds) {
    if (!_connected) return;
    Blynk.virtualWrite(VPIN_LOCKOUT_TIME, seconds);
}

void BlynkManager::updateTotalSuccess(uint32_t count) {
    if (!_connected) return;
    _totalSuccess = count;
    Blynk.virtualWrite(VPIN_TOTAL_SUCCESS, count);
}

void BlynkManager::updateTotalFail(uint32_t count) {
    if (!_connected) return;
    _totalFail = count;
    Blynk.virtualWrite(VPIN_TOTAL_FAIL, count);
}

void BlynkManager::updateLastEvent(const char* event) {
    if (!_connected) return;
    Blynk.virtualWrite(VPIN_LAST_EVENT, event);
}

void BlynkManager::updateSafeStatus(bool isOpen) {
    if (!_connected) return;
    // LED-Widget: 255 = an (grün), 0 = aus (rot)
    Blynk.virtualWrite(VPIN_SAFE_STATUS, isOpen ? 255 : 0);
}

// --- Modus-Wechsel ---

void BlynkManager::onModeChange(ModeChangeCallback callback) {
    _modeCallback = callback;
}

void BlynkManager::_handleModeSwitch(int value) {
    AuthMode newMode = (value == 1) ? AuthMode::SINGLE_PHASE
                                     : AuthMode::MULTI_PHASE;

    Serial.print(F("[BlynkManager] Modus-Wechsel: "));
    Serial.println(value == 1 ? "Single-Phase" : "Multi-Phase");

    if (_modeCallback) {
        _modeCallback(newMode);
    }

    log(value == 1 ? "Modus -> Single-Phase" : "Modus -> Multi-Phase");
}

// --- Hilfsfunktionen ---

const char* BlynkManager::_stateToString(SafeState state) {
    switch (state) {
        case SafeState::IDLE:    return "BEREIT";
        case SafeState::LEVEL_1: return "LEVEL 1";
        case SafeState::LEVEL_2: return "LEVEL 2";
        case SafeState::LEVEL_3: return "LEVEL 3";
        case SafeState::OPEN:    return "OFFEN";
        case SafeState::FAILED:  return "FEHLER";
        case SafeState::LOCKED:  return "GESPERRT";
        default:                 return "UNBEKANNT";
    }
}

void BlynkManager::_getTimestamp(char* buffer, size_t len) {
    // Uptime als Zeitstempel (HH:MM:SS)
    unsigned long sec = millis() / 1000;
    unsigned long min = sec / 60;
    unsigned long hr  = min / 60;

    snprintf(buffer, len, "%02lu:%02lu:%02lu",
             hr % 100, min % 60, sec % 60);
}
