#ifndef AUTH_MANAGER_H
#define AUTH_MANAGER_H

#include <Arduino.h>
#include "config.h"

// ============================================================
// AuthManager
// Verwaltet die 3 Authentifizierungsstufen:
//   Level 1: Knopf-Sequenz (4 Schritte aus R/Y/G)
//   Level 2: 4-stelliger PIN via Drehencoder
//   Level 3: Potentiometer-Zahlenschloss (3 Zielwerte)
//
// Trackt Versuche pro Level, verwaltet Lockout-Logik,
// kennt den aktuellen Modus (Single vs. Multi).
//
// Liest Hardware-Eingaben (Buttons, Encoder, Poti) und
// gibt Ergebnisse zurück. Business-Logik (State-Übergänge)
// liegt im SafeController.
// ============================================================

// Ergebnis einer Eingabe-Prüfung
enum class AuthResult {
    PENDING,    // Eingabe läuft noch
    CORRECT,    // Eingabe korrekt
    WRONG,      // Eingabe falsch
    LOCKED_OUT  // Zu viele Versuche, gesperrt
};

class AuthManager {
public:
    AuthManager();

    // Hardware initialisieren (Analog, Encoder, Poti)
    void begin();

    // In loop() aufrufen – liest Hardware-Eingaben
    void update();

    // --- Modus ---

    void setMode(AuthMode mode);
    AuthMode getMode() const;

    // --- Level-Steuerung ---

    // Startet ein bestimmtes Level (setzt interne State zurück)
    void startLevel(uint8_t level);

    // Prüft ob aktuelle Eingabe im aktiven Level korrekt ist
    // Gibt AuthResult zurück
    AuthResult checkInput();

    // Aktuelles aktives Level (1-3, 0 = keins)
    uint8_t getCurrentLevel() const;

    // --- Versuche & Lockout ---

    // Verbleibende Versuche für ein Level (1-3)
    uint8_t getAttemptsLeft(uint8_t level) const;

    // Registriert Fehlversuch, gibt true zurück wenn Lockout eintritt
    bool registerFailedAttempt(uint8_t level);

    // Prüft ob ein Level gesperrt ist
    bool isLockedOut(uint8_t level) const;

    // Verbleibende Lockout-Zeit in ms
    unsigned long getLockoutRemaining(uint8_t level) const;

    // Alle Versuche zurücksetzen (nach erfolgreichem Öffnen)
    void resetAllAttempts();

    // --- Level 1: Knopf-Sequenz ---

    // Aktuelle Eingabe-Position (0 bis AUTH_SEQ_LENGTH-1)
    uint8_t getSequencePos() const;

    // Welcher Button wurde gerade gedrückt? (NONE wenn keiner)
    Button readButton();

    // --- Level 2: PIN-Code ---

    // Aktuelle PIN-Ziffern (für Display)
    const uint8_t* getPINDigits() const;

    // Aktive Eingabeposition (0 bis AUTH_PIN_LENGTH-1)
    uint8_t getPINPos() const;

    // Encoder-Drehung lesen: +1, -1, oder 0
    int8_t readEncoder();

    // Encoder-Button gedrückt?
    bool readEncoderButton();

    // --- Level 3: Poti-Zahlenschloss ---

    // Aktueller Poti-Wert (0-255)
    uint8_t readPotiValue();

    // Aktueller Zielindex (0 bis AUTH_POTI_TARGETS-1)
    uint8_t getPotiTargetIndex() const;

    // Zielwert für aktuellen Index
    uint8_t getPotiTargetValue() const;

    // Ist der aktuelle Poti-Wert im Toleranzbereich des Ziels?
    bool isPotiOnTarget();

    // --- Codes setzen (für Tests oder Blynk-Konfiguration) ---

    void setButtonSequence(const Button seq[], uint8_t length);
    void setPINCode(const uint8_t pin[], uint8_t length);
    void setPotiTargets(const uint8_t targets[], uint8_t count);

private:
    AuthMode _mode;
    uint8_t  _currentLevel;  // 0 = inaktiv, 1-3

    // Versuche pro Level (Index 0-2 für Level 1-3)
    uint8_t       _attemptsLeft[3];
    bool          _lockedOut[3];
    unsigned long _lockoutStart[3];

    // --- Level 1 State ---
    Button  _correctSequence[AUTH_SEQ_LENGTH];
    Button  _inputSequence[AUTH_SEQ_LENGTH];
    uint8_t _seqPos;
    Button  _lastButton;
    unsigned long _lastButtonTime;

    // --- Level 2 State ---
    uint8_t _correctPIN[AUTH_PIN_LENGTH];
    uint8_t _inputPIN[AUTH_PIN_LENGTH];
    uint8_t _pinPos;
    bool    _pinConfirmed;

    // Encoder State
    int     _encoderLastCLK;
    bool    _encoderBtnLast;
    unsigned long _encoderBtnTime;

    // --- Level 3 State ---
    uint8_t _potiTargets[AUTH_POTI_TARGETS];
    uint8_t _potiTargetIdx;
    bool    _potiConfirmed;

    // Interne Hilfsfunktionen
    Button  _readAnalogButton();
    void    _updateLockouts();
    AuthResult _checkLevel1();
    AuthResult _checkLevel2();
    AuthResult _checkLevel3();
};

#endif // AUTH_MANAGER_H
