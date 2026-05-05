#ifndef DISPLAY_MANAGER_H
#define DISPLAY_MANAGER_H

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>
#include <TM1637Display.h>
#include "config.h"

// ============================================================
// DisplayManager
// Steuert zwei Anzeigen:
//   - SSD1306 OLED (128x64): Hauptanzeige für Status, Level,
//     verbleibende Versuche, Lockout-Countdown
//   - TM1637 4-Digit: Sekundäranzeige für Versuchszähler,
//     PIN-Eingabe (Level 2), Poti-Wert (Level 3)
//
// Alle Updates sind non-blocking.
// ============================================================

class DisplayManager {
public:
    DisplayManager();

    // Initialisiert OLED und TM1637
    bool begin();

    // Muss in loop() aufgerufen werden – limitiert Update-Rate
    void update();

    // --- OLED-Anzeigen ---

    // Idle-Screen: Systemname + Modus
    void showIdle(AuthMode mode);

    // Level-Anzeige während Authentifizierung
    void showLevel(uint8_t level, uint8_t attemptsLeft, const char* hint);

    // Erfolg-Screen
    void showSuccess();

    // Fehlschlag-Screen
    void showFailed(uint8_t attemptsLeft);

    // Lockout-Screen mit Countdown
    void showLockout(unsigned long remainingMs);

    // Safe offen
    void showOpen(unsigned long remainingMs);

    // Benutzerdefinierte Nachricht
    void showMessage(const char* line1, const char* line2 = nullptr);

    // Modus-Anzeige (Single vs. Multi)
    void showModeInfo(AuthMode mode);

    // --- TM1637-Anzeigen ---

    // Zeigt eine Zahl (0-9999)
    void tm1637ShowNumber(int number);

    // Zeigt PIN-Eingabe: Ziffern + aktive Position blinkt
    void tm1637ShowPIN(const uint8_t digits[], uint8_t length,
                       uint8_t activePos, bool showCursor);

    // Zeigt Poti-Wert (0-255)
    void tm1637ShowPotiValue(uint8_t value);

    // Zeigt Lockout-Countdown in Sekunden
    void tm1637ShowCountdown(uint8_t seconds);

    // Zeigt "OPEN"
    void tm1637ShowOpen();

    // Zeigt "----" (gesperrt/Fehler)
    void tm1637ShowLocked();

    // Display aus
    void tm1637Clear();

    // Helligkeit setzen (0-7)
    void tm1637SetBrightness(uint8_t level);

private:
    Adafruit_SH1106G _oled;
    TM1637Display    _tm1637;

    // Update-Rate Begrenzung
    unsigned long _lastOLEDUpdate;
    unsigned long _lastTM1637Update;
    bool          _needsOLEDRefresh;

    // OLED Hilfsfunktionen
    void _drawHeader(const char* title);
    void _drawProgressBar(uint8_t y, uint8_t current, uint8_t max);
};

#endif // DISPLAY_MANAGER_H
