#ifndef BLYNK_MANAGER_H
#define BLYNK_MANAGER_H

#include <Arduino.h>
#include "config.h"

// ============================================================
// BlynkManager
// Verwaltet die gesamte Blynk IoT Kommunikation:
//   - Event-Logging mit Zeitstempel (Terminal Widget)
//   - Push-Benachrichtigungen (Alarm, Erfolg)
//   - Modus-Umschaltung empfangen (V0)
//   - Statistik-Datastreams aktualisieren
//   - Lockout-Countdown senden
//   - Safe-Status LED
//
// Blynk-Credentials werden über Defines gesetzt.
// WiFi-Verbindung wird hier verwaltet.
// ============================================================

// Blynk Credentials – VOR dem Kompilieren anpassen!
// Am besten in eine separate secrets.h auslagern
// Blynk Credentials werden in BlynkManager.cpp definiert
// (müssen vor dem Blynk-Include stehen)

// WiFi Credentials
#ifndef WIFI_SSID
#define WIFI_SSID           "Zellerhoff"
#endif

#ifndef WIFI_PASS
#define WIFI_PASS           "14133569785098487729"
#endif

// Callback-Typ für Modus-Wechsel vom Dashboard
typedef void (*ModeChangeCallback)(AuthMode newMode);

class BlynkManager {
public:
    BlynkManager();

    // Initialisiert WiFi und Blynk-Verbindung
    void begin();

    // Muss in loop() aufgerufen werden – Blynk.run()
    void update();

    // --- Verbindungsstatus ---

    bool isConnected() const;

    // --- Logging ---

    // Schreibt einen Eintrag ins Terminal-Widget mit Zeitstempel
    void log(const char* message);

    // Log mit Formatierung (printf-Style)
    void logf(const char* format, ...);

    // --- Benachrichtigungen ---

    // Push-Notification an Blynk App
    void notify(const char* message);

    // --- Datastreams aktualisieren ---

    // Aktuellen State als String senden
    void updateState(SafeState state);

    // Verbleibende Versuche pro Level
    void updateAttempts(uint8_t level, uint8_t remaining);

    // Lockout-Countdown (0 = kein Lockout)
    void updateLockoutTime(uint8_t seconds);

    // Statistiken
    void updateTotalSuccess(uint32_t count);
    void updateTotalFail(uint32_t count);

    // Letztes Event
    void updateLastEvent(const char* event);

    // Safe-Status LED (true = offen/grün, false = zu/rot)
    void updateSafeStatus(bool isOpen);

    // --- Modus-Wechsel Callback ---

    // Registriert Callback der aufgerufen wird wenn Modus
    // über Dashboard geändert wird
    void onModeChange(ModeChangeCallback callback);

    // Wird intern von BLYNK_WRITE aufgerufen
    void _handleModeSwitch(int value);

private:
    bool _connected;
    ModeChangeCallback _modeCallback;

    // Statistiken lokal tracken
    uint32_t _totalSuccess;
    uint32_t _totalFail;

    // Hilfsfunktion: State-Enum zu String
    const char* _stateToString(SafeState state);

    // Zeitstempel-String generieren (uptime-basiert)
    void _getTimestamp(char* buffer, size_t len);
};

// Globale Instanz nötig für Blynk Callbacks (BLYNK_WRITE)
extern BlynkManager* _blynkInstance;

#endif // BLYNK_MANAGER_H
