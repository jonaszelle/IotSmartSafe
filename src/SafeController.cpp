#include "SafeController.h"

// ============================================================
// SafeController – Implementierung
// ============================================================

// Singleton für statischen Blynk-Callback
SafeController* SafeController::_instance = nullptr;

SafeController::SafeController()
    : _state(SafeState::IDLE)
    , _prevState(SafeState::IDLE)
    , _stateEnteredAt(0)
    , _totalSuccess(0)
    , _totalFail(0)
    , _lastDisplayUpdate(0)
    , _lastBlynkSync(0)
    , _cursorBlink(false)
    , _lastCursorBlink(0)
{
    _instance = this;
}

void SafeController::begin() {
    Serial.begin(115200);
    Serial.println(F("\n=== IoT Smart Safe ==="));
    Serial.println(F("System startet...\n"));

    // Relay-Pin (Safe-Schloss)
    pinMode(PIN_RELAY, OUTPUT);
    _closeRelay();

    // Subsysteme initialisieren
    _feedback.begin();
    _display.begin();
    _auth.begin();
    _blynk.begin();

    // Blynk Modus-Callback registrieren
    _blynk.onModeChange(_onModeChanged);

    // Startanzeige
    _display.showIdle(_auth.getMode());
    _feedback.trigger(FeedbackType::IDLE_PULSE);

    // Blynk Startwerte
    _blynk.updateState(SafeState::IDLE);
    _blynk.updateSafeStatus(false);
    _blynk.updateLockoutTime(0);
    for (uint8_t l = 1; l <= 3; l++) {
        _blynk.updateAttempts(l, _auth.getAttemptsLeft(l));
    }

    _stateEnteredAt = millis();

    Serial.println(F("\n=== System bereit ===\n"));
}

void SafeController::update() {
    // Subsysteme updaten
    _feedback.update();
    _auth.update();
    _blynk.update();

    // State Machine
    switch (_state) {
        case SafeState::IDLE:    _handleIdle();    break;
        case SafeState::LEVEL_1: _handleLevel1();  break;
        case SafeState::LEVEL_2: _handleLevel2();  break;
        case SafeState::LEVEL_3: _handleLevel3();  break;
        case SafeState::OPEN:    _handleOpen();    break;
        case SafeState::FAILED:  _handleFailed();  break;
        case SafeState::LOCKED:  _handleLocked();  break;
    }

    // Periodische Blynk-Synchronisation (alle 2s)
    unsigned long now = millis();
    if (now - _lastBlynkSync >= 2000) {
        _lastBlynkSync = now;
        for (uint8_t l = 1; l <= 3; l++) {
            _blynk.updateAttempts(l, _auth.getAttemptsLeft(l));
        }
    }
}

SafeState SafeController::getState() const {
    return _state;
}

// --- State Handler ---

void SafeController::_handleIdle() {
    // Im Idle: Warte auf beliebigen Button-Druck um zu starten
    Button btn = _auth.readButton();

    if (btn != Button::NONE) {
        _feedback.stop();

        if (_auth.getMode() == AuthMode::MULTI_PHASE) {
            // Multi-Phase: Starte mit Level 1
            _transitionTo(SafeState::LEVEL_1);
        } else {
            // Single-Phase: Springe direkt zu Level 2 (PIN)
            _transitionTo(SafeState::LEVEL_2);
        }
    }
}

void SafeController::_handleLevel1() {
    // Knopf-Sequenz: checkInput() verarbeitet Buttons intern
    AuthResult result = _auth.checkInput();

    // Display periodisch aktualisieren
    unsigned long now = millis();
    if (now - _lastDisplayUpdate >= DISPLAY_UPDATE_MS) {
        _lastDisplayUpdate = now;

        char hint[32];
        snprintf(hint, sizeof(hint), "Schritt %d/%d",
                 _auth.getSequencePos() + 1, AUTH_SEQ_LENGTH);
        _display.showLevel(1, _auth.getAttemptsLeft(1), hint);

        // TM1637: Fortschritt anzeigen
        _display.tm1637ShowNumber(_auth.getSequencePos());

        // WS2812B: Fortschritt
        _feedback.showProgress(_auth.getSequencePos(), AUTH_SEQ_LENGTH);
    }

    switch (result) {
        case AuthResult::CORRECT:
            _feedback.trigger(FeedbackType::CORRECT);
            // Prüfen ob das der letzte Schritt war
            if (_auth.getSequencePos() == 0) {
                // Sequenz komplett korrekt
                _blynk.log("Level 1 bestanden");
                _advanceToNextLevel();
            }
            break;

        case AuthResult::WRONG:
            _failCurrentLevel();
            break;

        case AuthResult::LOCKED_OUT:
            _transitionTo(SafeState::LOCKED);
            break;

        default:
            break;
    }
}

void SafeController::_handleLevel2() {
    // PIN-Eingabe: Encoder dreht, Button bestätigt
    AuthResult result = _auth.checkInput();

    // Display periodisch aktualisieren
    unsigned long now = millis();
    if (now - _lastDisplayUpdate >= DISPLAY_UPDATE_MS) {
        _lastDisplayUpdate = now;

        char hint[32];
        snprintf(hint, sizeof(hint), "Ziffer %d/%d waehlen",
                 _auth.getPINPos() + 1, AUTH_PIN_LENGTH);
        _display.showLevel(2, _auth.getAttemptsLeft(2), hint);

        // Cursor blinken
        if (now - _lastCursorBlink >= BLINK_INTERVAL_MS) {
            _lastCursorBlink = now;
            _cursorBlink = !_cursorBlink;
        }

        // TM1637: PIN-Ziffern anzeigen
        _display.tm1637ShowPIN(_auth.getPINDigits(), AUTH_PIN_LENGTH,
                               _auth.getPINPos(), _cursorBlink);
    }

    switch (result) {
        case AuthResult::CORRECT:
            _blynk.log("Level 2 bestanden");
            _advanceToNextLevel();
            break;

        case AuthResult::WRONG:
            _failCurrentLevel();
            break;

        case AuthResult::LOCKED_OUT:
            _transitionTo(SafeState::LOCKED);
            break;

        default:
            break;
    }
}

void SafeController::_handleLevel3() {
    // Poti-Zahlenschloss: 3 Werte drehen + Grüne Taste
    AuthResult result = _auth.checkInput();

    // Display periodisch aktualisieren
    unsigned long now = millis();
    if (now - _lastDisplayUpdate >= DISPLAY_UPDATE_MS) {
        _lastDisplayUpdate = now;

        uint8_t targetIdx = _auth.getPotiTargetIndex();
        char hint[48];

        if (targetIdx < AUTH_POTI_TARGETS) {
            snprintf(hint, sizeof(hint), "Ziel %d/%d: %d",
                     targetIdx + 1, AUTH_POTI_TARGETS,
                     _auth.getPotiTargetValue());
        } else {
            snprintf(hint, sizeof(hint), "Alle Werte OK! Gruen druecken");
        }

        _display.showLevel(3, _auth.getAttemptsLeft(3), hint);

        // TM1637: Aktueller Poti-Wert
        _display.tm1637ShowPotiValue(_auth.readPotiValue());

        // WS2812B: Fortschritt der bestätigten Zielwerte
        _feedback.showProgress(targetIdx, AUTH_POTI_TARGETS);
    }

    switch (result) {
        case AuthResult::CORRECT:
            _blynk.log("Level 3 bestanden");
            _transitionTo(SafeState::OPEN);
            break;

        case AuthResult::LOCKED_OUT:
            _transitionTo(SafeState::LOCKED);
            break;

        default:
            break;
    }
}

void SafeController::_handleOpen() {
    // Safe ist offen – Relay aktiv, Countdown auf Display
    unsigned long elapsed = millis() - _stateEnteredAt;
    unsigned long remaining = 0;

    if (elapsed < RELAY_OPEN_DURATION_MS) {
        remaining = RELAY_OPEN_DURATION_MS - elapsed;
    }

    // Display aktualisieren
    unsigned long now = millis();
    if (now - _lastDisplayUpdate >= DISPLAY_UPDATE_MS) {
        _lastDisplayUpdate = now;
        _display.showOpen(remaining);
        _display.tm1637ShowOpen();
    }

    // Timeout → Safe wieder schließen
    if (elapsed >= RELAY_OPEN_DURATION_MS) {
        _closeRelay();
        _auth.resetAllAttempts();
        _blynk.log("Safe geschlossen");
        _blynk.updateSafeStatus(false);
        _transitionTo(SafeState::IDLE);
    }
}

void SafeController::_handleFailed() {
    // Fehlschlag-Anzeige für 2 Sekunden, dann zurück
    unsigned long elapsed = millis() - _stateEnteredAt;

    if (elapsed >= 2000) {
        uint8_t level = _auth.getCurrentLevel();

        // Prüfen ob Lockout eingetreten ist
        if (_auth.isLockedOut(level)) {
            _transitionTo(SafeState::LOCKED);
        } else {
            // Gleiches Level nochmal
            _auth.startLevel(level);
            SafeState levelState;
            switch (level) {
                case 1: levelState = SafeState::LEVEL_1; break;
                case 2: levelState = SafeState::LEVEL_2; break;
                case 3: levelState = SafeState::LEVEL_3; break;
                default: levelState = SafeState::IDLE; break;
            }
            _transitionTo(levelState);
        }
    }
}

void SafeController::_handleLocked() {
    // Lockout: 60s Countdown anzeigen
    uint8_t level = _auth.getCurrentLevel();
    if (level == 0) level = 1;

    unsigned long remaining = _auth.getLockoutRemaining(level);

    // Display & Blynk aktualisieren
    unsigned long now = millis();
    if (now - _lastDisplayUpdate >= 500) {  // 2x pro Sekunde
        _lastDisplayUpdate = now;

        uint8_t seconds = remaining / 1000;
        _display.showLockout(remaining);
        _display.tm1637ShowCountdown(seconds);
        _blynk.updateLockoutTime(seconds);
    }

    // Lockout abgelaufen → zurück zu IDLE
    if (remaining == 0) {
        _feedback.stop();
        _blynk.updateLockoutTime(0);
        _blynk.log("Lockout beendet");
        _transitionTo(SafeState::IDLE);
    }
}

// --- State-Übergänge ---

void SafeController::_transitionTo(SafeState newState) {
    _prevState      = _state;
    _state          = newState;
    _stateEnteredAt = millis();

    Serial.print(F("[SafeController] State: "));

    switch (newState) {
        case SafeState::IDLE:
            Serial.println(F("IDLE"));
            _display.showIdle(_auth.getMode());
            _display.tm1637Clear();
            _feedback.trigger(FeedbackType::IDLE_PULSE);
            break;

        case SafeState::LEVEL_1:
            Serial.println(F("LEVEL_1"));
            _auth.startLevel(1);
            _feedback.trigger(FeedbackType::LEVEL_UP);
            _display.showLevel(1, _auth.getAttemptsLeft(1), "Sequenz eingeben");
            break;

        case SafeState::LEVEL_2:
            Serial.println(F("LEVEL_2"));
            _auth.startLevel(2);
            _feedback.trigger(FeedbackType::LEVEL_UP);
            _display.showLevel(2, _auth.getAttemptsLeft(2), "PIN eingeben");
            break;

        case SafeState::LEVEL_3:
            Serial.println(F("LEVEL_3"));
            _auth.startLevel(3);
            _feedback.trigger(FeedbackType::LEVEL_UP);
            _display.showLevel(3, _auth.getAttemptsLeft(3), "Poti drehen");
            break;

        case SafeState::OPEN:
            Serial.println(F("OPEN"));
            _openRelay();
            _totalSuccess++;
            _feedback.trigger(FeedbackType::SUCCESS);
            _display.showSuccess();
            _display.tm1637ShowOpen();
            _blynk.log("Safe geoeffnet!");
            _blynk.notify("Safe wurde geoeffnet");
            _blynk.updateSafeStatus(true);
            _blynk.updateTotalSuccess(_totalSuccess);
            _blynk.updateLastEvent("Erfolgreich geoeffnet");
            break;

        case SafeState::FAILED:
            Serial.println(F("FAILED"));
            _feedback.trigger(FeedbackType::WRONG);
            _display.showFailed(_auth.getAttemptsLeft(_auth.getCurrentLevel()));
            _display.tm1637ShowLocked();
            break;

        case SafeState::LOCKED:
            Serial.println(F("LOCKED"));
            _totalFail++;
            _feedback.trigger(FeedbackType::ALARM);
            _display.showLockout(AUTH_LOCKOUT_MS);
            _display.tm1637ShowLocked();
            _blynk.log("LOCKOUT aktiviert!");
            _blynk.notify("ALARM: Safe gesperrt nach 3 Fehlversuchen!");
            _blynk.updateTotalFail(_totalFail);
            _blynk.updateLastEvent("Lockout");
            break;
    }

    _blynk.updateState(newState);
}

void SafeController::_advanceToNextLevel() {
    uint8_t current = _auth.getCurrentLevel();

    if (_auth.getMode() == AuthMode::SINGLE_PHASE) {
        // Single-Phase: Nach Level 2 direkt öffnen
        _transitionTo(SafeState::OPEN);
        return;
    }

    // Multi-Phase: Nächstes Level
    switch (current) {
        case 1:
            _transitionTo(SafeState::LEVEL_2);
            break;
        case 2:
            _transitionTo(SafeState::LEVEL_3);
            break;
        case 3:
            _transitionTo(SafeState::OPEN);
            break;
        default:
            _transitionTo(SafeState::IDLE);
            break;
    }
}

void SafeController::_failCurrentLevel() {
    uint8_t level = _auth.getCurrentLevel();
    bool lockout = _auth.registerFailedAttempt(level);

    _totalFail++;

    _blynk.logf("Fehlversuch Level %d (noch %d)",
                 level, _auth.getAttemptsLeft(level));
    _blynk.updateTotalFail(_totalFail);

    if (lockout) {
        _transitionTo(SafeState::LOCKED);
    } else {
        _transitionTo(SafeState::FAILED);
    }
}

// --- Blynk Callback (statisch) ---

void SafeController::_onModeChanged(AuthMode newMode) {
    if (!_instance) return;

    _instance->_auth.setMode(newMode);

    // Nur im IDLE-State Display aktualisieren
    if (_instance->_state == SafeState::IDLE) {
        _instance->_display.showIdle(newMode);
        _instance->_display.showModeInfo(newMode);
    }
}

// --- Relay ---

void SafeController::_openRelay() {
    digitalWrite(PIN_RELAY, HIGH);
    Serial.println(F("[SafeController] Relay: OFFEN"));
}

void SafeController::_closeRelay() {
    digitalWrite(PIN_RELAY, LOW);
    Serial.println(F("[SafeController] Relay: GESCHLOSSEN"));
}
