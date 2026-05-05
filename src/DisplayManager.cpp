#include "DisplayManager.h"

// ============================================================
// DisplayManager – Implementierung
// ============================================================

// TM1637 Segment-Daten für Buchstaben
static const uint8_t SEG_OPEN[] = {
    SEG_A | SEG_B | SEG_C | SEG_D | SEG_E | SEG_F,   // O
    SEG_A | SEG_B | SEG_E | SEG_F | SEG_G,             // P
    SEG_A | SEG_D | SEG_E | SEG_F | SEG_G,             // E
    SEG_B | SEG_C | SEG_E | SEG_F | SEG_G              // n (als H-ähnlich)
};

static const uint8_t SEG_LOCK[] = {
    SEG_G, SEG_G, SEG_G, SEG_G   // "----"
};

DisplayManager::DisplayManager()
    : _oled(OLED_WIDTH, OLED_HEIGHT, &Wire, PIN_OLED_RESET)
    , _tm1637(PIN_TM1637_CLK, PIN_TM1637_DIO)
    , _lastOLEDUpdate(0)
    , _lastTM1637Update(0)
    , _needsOLEDRefresh(false)
{
}

bool DisplayManager::begin() {
    // I2C mit benutzerdefinierten Pins starten
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    Wire.setClock(400000);

    // I2C-Scanner
    Serial.println(F("[DisplayManager] I2C Scan..."));
    for (uint8_t addr = 1; addr < 127; addr++) {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() == 0) {
            Serial.print(F("  Geraet gefunden: 0x"));
            Serial.println(addr, HEX);
        }
    }

    // SH1106 OLED initialisieren
    if (!_oled.begin(OLED_I2C_ADDR, true)) {
        Serial.println(F("[DisplayManager] OLED Fehler!"));
        return false;
    }

    _oled.clearDisplay();
    _oled.display();
    delay(100);

    _oled.setTextColor(SH110X_WHITE);
    _oled.setTextSize(1);
    _oled.clearDisplay();
    _oled.display();

    // TM1637 initialisieren
    _tm1637.setBrightness(0x0F);
    _tm1637.clear();

    Serial.println(F("[DisplayManager] Initialisiert"));
    return true;
}

void DisplayManager::update() {
    // Rate-Limiting: OLED nur alle DISPLAY_UPDATE_MS aktualisieren
    // (wird von den show*-Methoden getriggert)
}

// --- OLED Anzeigen ---

void DisplayManager::showIdle(AuthMode mode) {
    _oled.clearDisplay();
    _drawHeader("SMART SAFE");

    _oled.setTextSize(1);
    _oled.setCursor(0, 20);
    _oled.println(F("Bereit"));

    _oled.setCursor(0, 35);
    _oled.print(F("Modus: "));
    if (mode == AuthMode::MULTI_PHASE) {
        _oled.println(F("Multi (3 Stufen)"));
    } else {
        _oled.println(F("Single (PIN)"));
    }

    _oled.setCursor(0, 50);
    _oled.println(F("Taste druecken..."));

    _oled.display();
}

void DisplayManager::showLevel(uint8_t level, uint8_t attemptsLeft,
                                const char* hint) {
    _oled.clearDisplay();

    // Header mit Level-Nummer
    char title[20];
    snprintf(title, sizeof(title), "LEVEL %d/3", level);
    _drawHeader(title);

    // Verbleibende Versuche
    _oled.setTextSize(1);
    _oled.setCursor(0, 20);
    _oled.print(F("Versuche: "));
    _oled.println(attemptsLeft);

    // Fortschrittsbalken für Versuche
    _drawProgressBar(30, AUTH_MAX_ATTEMPTS - attemptsLeft, AUTH_MAX_ATTEMPTS);

    // Hinweis-Text
    if (hint) {
        _oled.setCursor(0, 45);
        _oled.println(hint);
    }

    _oled.display();
}

void DisplayManager::showSuccess() {
    _oled.clearDisplay();
    _drawHeader("ERFOLG!");

    _oled.setTextSize(2);
    _oled.setCursor(10, 25);
    _oled.println(F("OFFEN"));

    _oled.setTextSize(1);
    _oled.setCursor(0, 50);
    _oled.println(F("Safe ist geoeffnet"));

    _oled.display();
}

void DisplayManager::showFailed(uint8_t attemptsLeft) {
    _oled.clearDisplay();
    _drawHeader("FEHLER!");

    _oled.setTextSize(1);
    _oled.setCursor(0, 25);
    _oled.println(F("Falscher Code!"));

    _oled.setCursor(0, 40);
    _oled.print(F("Noch "));
    _oled.print(attemptsLeft);
    _oled.println(F(" Versuch(e)"));

    _oled.display();
}

void DisplayManager::showLockout(unsigned long remainingMs) {
    uint8_t seconds = remainingMs / 1000;

    _oled.clearDisplay();
    _drawHeader("GESPERRT!");

    _oled.setTextSize(2);
    _oled.setCursor(30, 20);
    _oled.print(seconds);
    _oled.println(F("s"));

    _oled.setTextSize(1);
    _oled.setCursor(0, 45);
    _oled.println(F("Zu viele Versuche"));
    _oled.setCursor(0, 55);
    _oled.println(F("Bitte warten..."));

    _oled.display();
}

void DisplayManager::showOpen(unsigned long remainingMs) {
    uint8_t seconds = remainingMs / 1000;

    _oled.clearDisplay();
    _drawHeader("SAFE OFFEN");

    _oled.setTextSize(2);
    _oled.setCursor(10, 25);
    _oled.print(seconds);
    _oled.println(F("s"));

    _oled.setTextSize(1);
    _oled.setCursor(0, 50);
    _oled.println(F("Schliesst autom."));

    _oled.display();
}

void DisplayManager::showMessage(const char* line1, const char* line2) {
    _oled.clearDisplay();

    _oled.setTextSize(1);
    _oled.setCursor(0, 10);
    if (line1) _oled.println(line1);

    if (line2) {
        _oled.setCursor(0, 30);
        _oled.println(line2);
    }

    _oled.display();
}

void DisplayManager::showModeInfo(AuthMode mode) {
    _oled.clearDisplay();
    _drawHeader("MODUS");

    _oled.setTextSize(1);
    _oled.setCursor(0, 20);

    if (mode == AuthMode::MULTI_PHASE) {
        _oled.println(F("Multi-Phase aktiv"));
        _oled.setCursor(0, 35);
        _oled.println(F("L1: Knopf-Sequenz"));
        _oled.println(F("L2: PIN-Code"));
        _oled.println(F("L3: Poti-Schloss"));
    } else {
        _oled.println(F("Single-Phase aktiv"));
        _oled.setCursor(0, 35);
        _oled.println(F("Nur PIN-Code"));
    }

    _oled.display();
}

// --- TM1637 Anzeigen ---

void DisplayManager::tm1637ShowNumber(int number) {
    _tm1637.showNumberDec(number, true);
}

void DisplayManager::tm1637ShowPIN(const uint8_t digits[], uint8_t length,
                                    uint8_t activePos, bool showCursor) {
    uint8_t segments[4] = {0, 0, 0, 0};

    for (uint8_t i = 0; i < length && i < 4; i++) {
        if (i == activePos && showCursor) {
            // Aktive Position: Unterstrich (Segment D)
            segments[i] = SEG_D;
        } else if (i < activePos || (i == activePos && !showCursor)) {
            // Bereits eingegebene oder aktuelle Ziffer anzeigen
            segments[i] = _tm1637.encodeDigit(digits[i]);
        } else {
            // Noch nicht erreichte Position: leer
            segments[i] = 0;
        }
    }

    _tm1637.setSegments(segments);
}

void DisplayManager::tm1637ShowPotiValue(uint8_t value) {
    // Zeigt Poti-Wert rechtsbündig an
    _tm1637.showNumberDec(value, false);
}

void DisplayManager::tm1637ShowCountdown(uint8_t seconds) {
    _tm1637.showNumberDec(seconds, false);
}

void DisplayManager::tm1637ShowOpen() {
    _tm1637.setSegments(SEG_OPEN);
}

void DisplayManager::tm1637ShowLocked() {
    _tm1637.setSegments(SEG_LOCK);
}

void DisplayManager::tm1637Clear() {
    _tm1637.clear();
}

void DisplayManager::tm1637SetBrightness(uint8_t level) {
    _tm1637.setBrightness(level & 0x07);
}

// --- OLED Hilfsfunktionen ---

void DisplayManager::_drawHeader(const char* title) {
    _oled.setTextSize(1);
    _oled.setCursor(0, 0);
    _oled.println(title);

    // Trennlinie
    _oled.drawLine(0, 10, OLED_WIDTH - 1, 10, SH110X_WHITE);
}

void DisplayManager::_drawProgressBar(uint8_t y, uint8_t current, uint8_t max) {
    uint8_t barWidth = OLED_WIDTH - 4;
    uint8_t barHeight = 8;

    // Rahmen
    _oled.drawRect(2, y, barWidth, barHeight, SH110X_WHITE);

    // Füllung (invertiert: weniger Versuche = mehr gefüllt)
    if (max > 0) {
        uint8_t fillWidth = (uint16_t)(max - current) * (barWidth - 2) / max;
        _oled.fillRect(3, y + 1, fillWidth, barHeight - 2, SH110X_WHITE);
    }
}
