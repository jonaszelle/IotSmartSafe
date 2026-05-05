#ifndef SAFE_CONTROLLER_H
#define SAFE_CONTROLLER_H

#include <Arduino.h>
#include "config.h"
#include "FeedbackManager.h"
#include "DisplayManager.h"
#include "AuthManager.h"
#include "BlynkManager.h"

// ============================================================
// SafeController
// Haupt-Orchestrator des IoT Smart Safe Systems.
//
// Enthält die State Machine:
//   IDLE → LEVEL_1 → LEVEL_2 → LEVEL_3 → OPEN
//         ↘ FAILED (bei Fehlversuch)
//         ↘ LOCKED (bei 3x Fehlversuch, 60s Sperre)
//
// Im Single-Phase-Modus: IDLE → LEVEL_2 → OPEN
//
// Verbindet alle Manager und koordiniert deren Zusammenspiel.
// ============================================================

class SafeController {
public:
    SafeController();

    // Initialisiert alle Subsysteme
    void begin();

    // Hauptschleife – in loop() aufrufen
    void update();

    // Aktueller State
    SafeState getState() const;

private:
    // Subsysteme
    FeedbackManager _feedback;
    DisplayManager  _display;
    AuthManager     _auth;
    BlynkManager    _blynk;

    // State Machine
    SafeState     _state;
    SafeState     _prevState;
    unsigned long _stateEnteredAt;

    // Statistiken
    uint32_t _totalSuccess;
    uint32_t _totalFail;

    // Timing
    unsigned long _lastDisplayUpdate;
    unsigned long _lastBlynkSync;
    bool          _cursorBlink;
    unsigned long _lastCursorBlink;

    // --- State-Handler ---
    void _handleIdle();
    void _handleLevel1();
    void _handleLevel2();
    void _handleLevel3();
    void _handleOpen();
    void _handleFailed();
    void _handleLocked();

    // --- State-Übergänge ---

    // Wechselt in einen neuen State (mit Logging & Display-Update)
    void _transitionTo(SafeState newState);

    // Geht zum nächsten Level (oder OPEN wenn fertig)
    void _advanceToNextLevel();

    // Geht in FAILED State
    void _failCurrentLevel();

    // --- Blynk Modus-Callback ---
    static void _onModeChanged(AuthMode newMode);

    // Relay-Steuerung
    void _openRelay();
    void _closeRelay();

    // Singleton-Referenz für statischen Callback
    static SafeController* _instance;
};

#endif // SAFE_CONTROLLER_H
