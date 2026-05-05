#include "AuthManager.h"

// ============================================================
// AuthManager – Implementierung
// ============================================================

AuthManager::AuthManager()
    : _mode(AuthMode::MULTI_PHASE)
    , _currentLevel(0)
    , _seqPos(0)
    , _lastButton(Button::NONE)
    , _lastButtonTime(0)
    , _pinPos(0)
    , _pinConfirmed(false)
    , _encoderLastCLK(HIGH)
    , _encoderBtnLast(false)
    , _encoderBtnTime(0)
    , _potiTargetIdx(0)
    , _potiConfirmed(false)
{
    // Versuche initialisieren
    for (uint8_t i = 0; i < 3; i++) {
        _attemptsLeft[i] = AUTH_MAX_ATTEMPTS;
        _lockedOut[i]    = false;
        _lockoutStart[i] = 0;
    }

    // Standard-Codes
    // Level 1: Rot-Grün-Gelb-Rot
    _correctSequence[0] = Button::RED;
    _correctSequence[1] = Button::GREEN;
    _correctSequence[2] = Button::YELLOW;
    _correctSequence[3] = Button::RED;

    // Level 2: PIN 1234
    _correctPIN[0] = 1;
    _correctPIN[1] = 2;
    _correctPIN[2] = 3;
    _correctPIN[3] = 4;

    // Level 3: Poti-Zielwerte (8-Bit: 0-255)
    _potiTargets[0] = 50;
    _potiTargets[1] = 150;
    _potiTargets[2] = 200;

    // Input-Arrays initialisieren
    memset(_inputSequence, 0, sizeof(_inputSequence));
    memset(_inputPIN, 0, sizeof(_inputPIN));
}

void AuthManager::begin() {
    // Analog-Pin für Buttons
    analogReadResolution(8);  // 8-Bit (0-255)
    pinMode(PIN_BUTTONS_A, INPUT);

    // KY-040 Drehencoder
    pinMode(PIN_KY040_CLK, INPUT_PULLUP);
    pinMode(PIN_KY040_DT, INPUT_PULLUP);
    pinMode(PIN_KY040_SW, INPUT_PULLUP);
    _encoderLastCLK = digitalRead(PIN_KY040_CLK);

    // Potentiometer
    pinMode(PIN_POTI, INPUT);

    Serial.println(F("[AuthManager] Initialisiert"));
}

void AuthManager::update() {
    // Lockout-Timer prüfen
    _updateLockouts();
}

// --- Modus ---

void AuthManager::setMode(AuthMode mode) {
    _mode = mode;
    Serial.print(F("[AuthManager] Modus: "));
    Serial.println(mode == AuthMode::MULTI_PHASE ? "Multi-Phase" : "Single-Phase");
}

AuthMode AuthManager::getMode() const {
    return _mode;
}

// --- Level-Steuerung ---

void AuthManager::startLevel(uint8_t level) {
    _currentLevel = level;

    switch (level) {
        case 1:
            _seqPos = 0;
            memset(_inputSequence, 0, sizeof(_inputSequence));
            _lastButton = Button::NONE;
            Serial.println(F("[AuthManager] Level 1 gestartet: Knopf-Sequenz"));
            break;

        case 2:
            _pinPos = 0;
            _pinConfirmed = false;
            memset(_inputPIN, 0, sizeof(_inputPIN));
            Serial.println(F("[AuthManager] Level 2 gestartet: PIN-Eingabe"));
            break;

        case 3:
            _potiTargetIdx = 0;
            _potiConfirmed = false;
            Serial.println(F("[AuthManager] Level 3 gestartet: Poti-Schloss"));
            break;

        default:
            _currentLevel = 0;
            break;
    }
}

AuthResult AuthManager::checkInput() {
    if (_currentLevel == 0) return AuthResult::PENDING;

    // Lockout prüfen
    uint8_t idx = _currentLevel - 1;
    if (_lockedOut[idx]) return AuthResult::LOCKED_OUT;

    switch (_currentLevel) {
        case 1: return _checkLevel1();
        case 2: return _checkLevel2();
        case 3: return _checkLevel3();
        default: return AuthResult::PENDING;
    }
}

uint8_t AuthManager::getCurrentLevel() const {
    return _currentLevel;
}

// --- Versuche & Lockout ---

uint8_t AuthManager::getAttemptsLeft(uint8_t level) const {
    if (level < 1 || level > 3) return 0;
    return _attemptsLeft[level - 1];
}

bool AuthManager::registerFailedAttempt(uint8_t level) {
    if (level < 1 || level > 3) return false;

    uint8_t idx = level - 1;
    if (_attemptsLeft[idx] > 0) {
        _attemptsLeft[idx]--;
    }

    Serial.print(F("[AuthManager] Fehlversuch Level "));
    Serial.print(level);
    Serial.print(F(" - noch "));
    Serial.println(_attemptsLeft[idx]);

    // Lockout wenn keine Versuche mehr
    if (_attemptsLeft[idx] == 0) {
        _lockedOut[idx]    = true;
        _lockoutStart[idx] = millis();
        Serial.println(F("[AuthManager] LOCKOUT aktiviert!"));
        return true;
    }

    return false;
}

bool AuthManager::isLockedOut(uint8_t level) const {
    if (level < 1 || level > 3) return false;
    return _lockedOut[level - 1];
}

unsigned long AuthManager::getLockoutRemaining(uint8_t level) const {
    if (level < 1 || level > 3) return 0;

    uint8_t idx = level - 1;
    if (!_lockedOut[idx]) return 0;

    unsigned long elapsed = millis() - _lockoutStart[idx];
    if (elapsed >= AUTH_LOCKOUT_MS) return 0;
    return AUTH_LOCKOUT_MS - elapsed;
}

void AuthManager::resetAllAttempts() {
    for (uint8_t i = 0; i < 3; i++) {
        _attemptsLeft[i] = AUTH_MAX_ATTEMPTS;
        _lockedOut[i]    = false;
        _lockoutStart[i] = 0;
    }
    Serial.println(F("[AuthManager] Alle Versuche zurueckgesetzt"));
}

// --- Level 1: Knopf-Sequenz ---

uint8_t AuthManager::getSequencePos() const {
    return _seqPos;
}

Button AuthManager::readButton() {
    return _readAnalogButton();
}

// --- Level 2: PIN-Code ---

const uint8_t* AuthManager::getPINDigits() const {
    return _inputPIN;
}

uint8_t AuthManager::getPINPos() const {
    return _pinPos;
}

int8_t AuthManager::readEncoder() {
    int currentCLK = digitalRead(PIN_KY040_CLK);

    if (currentCLK != _encoderLastCLK && currentCLK == LOW) {
        int dtValue = digitalRead(PIN_KY040_DT);
        _encoderLastCLK = currentCLK;

        if (dtValue != currentCLK) {
            return +1;  // Im Uhrzeigersinn
        } else {
            return -1;  // Gegen Uhrzeigersinn
        }
    }

    _encoderLastCLK = currentCLK;
    return 0;
}

bool AuthManager::readEncoderButton() {
    bool pressed = (digitalRead(PIN_KY040_SW) == LOW);
    unsigned long now = millis();

    // Entprellen
    if (pressed && !_encoderBtnLast && (now - _encoderBtnTime >= DEBOUNCE_MS)) {
        _encoderBtnLast = true;
        _encoderBtnTime = now;
        return true;
    }

    if (!pressed) {
        _encoderBtnLast = false;
    }

    return false;
}

// --- Level 3: Poti-Zahlenschloss ---

uint8_t AuthManager::readPotiValue() {
    return analogRead(PIN_POTI);
}

uint8_t AuthManager::getPotiTargetIndex() const {
    return _potiTargetIdx;
}

uint8_t AuthManager::getPotiTargetValue() const {
    if (_potiTargetIdx < AUTH_POTI_TARGETS) {
        return _potiTargets[_potiTargetIdx];
    }
    return 0;
}

bool AuthManager::isPotiOnTarget() {
    uint8_t current = readPotiValue();
    uint8_t target  = getPotiTargetValue();

    int diff = abs((int)current - (int)target);
    return diff <= AUTH_POTI_TOLERANCE;
}

// --- Codes setzen ---

void AuthManager::setButtonSequence(const Button seq[], uint8_t length) {
    for (uint8_t i = 0; i < AUTH_SEQ_LENGTH && i < length; i++) {
        _correctSequence[i] = seq[i];
    }
}

void AuthManager::setPINCode(const uint8_t pin[], uint8_t length) {
    for (uint8_t i = 0; i < AUTH_PIN_LENGTH && i < length; i++) {
        _correctPIN[i] = pin[i];
    }
}

void AuthManager::setPotiTargets(const uint8_t targets[], uint8_t count) {
    for (uint8_t i = 0; i < AUTH_POTI_TARGETS && i < count; i++) {
        _potiTargets[i] = targets[i];
    }
}

// --- Interne Funktionen ---

Button AuthManager::_readAnalogButton() {
    unsigned long now = millis();

    // Entprellen
    if (now - _lastButtonTime < DEBOUNCE_MS) {
        return Button::NONE;
    }

    int val = analogRead(PIN_BUTTONS_A);

    Button btn = Button::NONE;
    if (val >= BTN_RED_LO && val <= BTN_RED_HI) {
        btn = Button::RED;
    } else if (val >= BTN_YELLOW_LO && val <= BTN_YELLOW_HI) {
        btn = Button::YELLOW;
    } else if (val >= BTN_GREEN_LO && val <= BTN_GREEN_HI) {
        btn = Button::GREEN;
    }

    // Nur neue Tastendrücke melden (Flanke)
    if (btn != Button::NONE && _lastButton == Button::NONE) {
        _lastButton     = btn;
        _lastButtonTime = now;
        return btn;
    }

    // Button losgelassen
    if (val < BTN_NONE_THRESHOLD) {
        _lastButton = Button::NONE;
    }

    return Button::NONE;
}

void AuthManager::_updateLockouts() {
    for (uint8_t i = 0; i < 3; i++) {
        if (_lockedOut[i]) {
            unsigned long elapsed = millis() - _lockoutStart[i];
            if (elapsed >= AUTH_LOCKOUT_MS) {
                // Lockout aufheben, Versuche zurücksetzen
                _lockedOut[i]    = false;
                _attemptsLeft[i] = AUTH_MAX_ATTEMPTS;
                Serial.print(F("[AuthManager] Lockout Level "));
                Serial.print(i + 1);
                Serial.println(F(" aufgehoben"));
            }
        }
    }
}

AuthResult AuthManager::_checkLevel1() {
    // Knopf-Sequenz: Benutzer muss 4 Buttons in richtiger Reihenfolge drücken
    Button btn = _readAnalogButton();

    if (btn == Button::NONE) return AuthResult::PENDING;

    _inputSequence[_seqPos] = btn;

    // Sofort prüfen ob aktueller Button korrekt ist
    if (btn != _correctSequence[_seqPos]) {
        // Falsch – gesamte Sequenz zurücksetzen
        _seqPos = 0;
        memset(_inputSequence, 0, sizeof(_inputSequence));
        return AuthResult::WRONG;
    }

    _seqPos++;

    // Alle Schritte korrekt?
    if (_seqPos >= AUTH_SEQ_LENGTH) {
        _seqPos = 0;
        return AuthResult::CORRECT;
    }

    // Noch nicht fertig, aber bisher korrekt
    return AuthResult::PENDING;
}

AuthResult AuthManager::_checkLevel2() {
    // PIN-Code: Encoder dreht Ziffer, Encoder-Button bestätigt

    // Encoder drehen → Ziffer ändern
    int8_t enc = readEncoder();
    if (enc != 0) {
        int8_t newVal = (int8_t)_inputPIN[_pinPos] + enc;
        // Wrap-around 0-9
        if (newVal < 0)  newVal = 9;
        if (newVal > 9)  newVal = 0;
        _inputPIN[_pinPos] = (uint8_t)newVal;
    }

    // Encoder-Button → nächste Stelle oder bestätigen
    if (readEncoderButton()) {
        _pinPos++;

        // Alle Stellen eingegeben?
        if (_pinPos >= AUTH_PIN_LENGTH) {
            _pinPos = AUTH_PIN_LENGTH - 1;  // Bleibt auf letzter Stelle

            // PIN prüfen
            bool correct = true;
            for (uint8_t i = 0; i < AUTH_PIN_LENGTH; i++) {
                if (_inputPIN[i] != _correctPIN[i]) {
                    correct = false;
                    break;
                }
            }

            // Reset für nächsten Versuch
            _pinPos = 0;
            memset(_inputPIN, 0, sizeof(_inputPIN));

            return correct ? AuthResult::CORRECT : AuthResult::WRONG;
        }
    }

    return AuthResult::PENDING;
}

AuthResult AuthManager::_checkLevel3() {
    // Poti-Zahlenschloss: 3 Zielwerte nacheinander einstellen,
    // dann grüne Taste drücken

    // Prüfe ob alle 3 Zielwerte bereits bestätigt wurden
    if (_potiTargetIdx >= AUTH_POTI_TARGETS) {
        // Alle Zielwerte eingestellt – warte auf grüne Taste
        Button btn = _readAnalogButton();
        if (btn == Button::GREEN) {
            _potiTargetIdx = 0;
            return AuthResult::CORRECT;
        }
        return AuthResult::PENDING;
    }

    // Prüfe ob aktueller Poti-Wert im Zielbereich liegt
    if (isPotiOnTarget()) {
        // Encoder-Button als Bestätigung für aktuellen Wert
        if (readEncoderButton()) {
            Serial.print(F("[AuthManager] Poti Ziel "));
            Serial.print(_potiTargetIdx + 1);
            Serial.println(F(" bestätigt"));
            _potiTargetIdx++;
        }
    }

    return AuthResult::PENDING;
}
