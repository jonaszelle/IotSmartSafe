#ifndef CONFIG_H
#define CONFIG_H

// ============================================================
// IoT Smart Safe – Zentrale Konfiguration
// ESP32-S3 DevKit C-1
// ============================================================

// --- Pin-Definitionen ----------------------------------------

// Buzzer (Piezo)
#define PIN_BUZZER          2

// Relais (Schloss)
#define PIN_RELAY           47

// RGB-LED (Common Anode – LOW = an, HIGH = aus)
#define PIN_RGBLED_R        15
#define PIN_RGBLED_G        7
#define PIN_RGBLED_B        6

// WS2812B LED-Strip
#define PIN_WS2812B         48
#define NUM_WS2812B         4

// TM1637 4-Digit Display
#define PIN_TM1637_CLK      45
#define PIN_TM1637_DIO      38

// Potentiometer (Analog)
#define PIN_POTI            5

// Analog-Buttons (Widerstandsleiter auf einem Pin)
#define PIN_BUTTONS_A       8

// PIR-Sensor (nicht genutzt, aber definiert)
#define PIN_PIR             41

// KY-040 Drehencoder
#define PIN_KY040_SW        16
#define PIN_KY040_DT        10
#define PIN_KY040_CLK       12

// I2C (OLED)
#define PIN_I2C_SDA         14
#define PIN_I2C_SCL         13
#define PIN_OLED_RESET      -1

// --- OLED-Konfiguration --------------------------------------
#define OLED_WIDTH          128
#define OLED_HEIGHT         64
#define OLED_I2C_ADDR       0x3C

// --- Analog-Button Schwellwerte (8-Bit ADC, 0-255) -----------
// Anpassen falls Widerstandsleiter sich ändert
#define BTN_RED_LO          20
#define BTN_RED_HI          60
#define BTN_YELLOW_LO       61
#define BTN_YELLOW_HI       120
#define BTN_GREEN_LO        121
#define BTN_GREEN_HI        200
#define BTN_NONE_THRESHOLD  10

// --- Authentifizierungs-Konfiguration ------------------------

// Level 1: Knopf-Sequenz (4 Schritte)
#define AUTH_SEQ_LENGTH     4

// Level 2: PIN-Code (4 Ziffern, 0-9)
#define AUTH_PIN_LENGTH     4

// Level 3: Poti-Zahlenschloss (3 Zielwerte)
#define AUTH_POTI_TARGETS   3
// Toleranz für Poti-Werte (+/- dieser Wert)
#define AUTH_POTI_TOLERANCE 10

// Versuche und Lockout
#define AUTH_MAX_ATTEMPTS   3
#define AUTH_LOCKOUT_MS     60000   // 60 Sekunden

// --- Timing-Konstanten ---------------------------------------
#define DEBOUNCE_MS         200
#define BUTTON_READ_INTERVAL_MS 50
#define ENCODER_READ_INTERVAL_MS 5
#define DISPLAY_UPDATE_MS   250
#define BLINK_INTERVAL_MS   500
#define ANIMATION_STEP_MS   100
#define RELAY_OPEN_DURATION_MS 5000  // Safe bleibt 5s offen

// --- Blynk Virtual Pins --------------------------------------
// Datastreams für Blynk Dashboard
#define VPIN_MODE_SWITCH    V0   // Modus-Umschaltung (0=Multi, 1=Single)
#define VPIN_CURRENT_STATE  V1   // Aktueller State als String
#define VPIN_ATTEMPTS_L1    V2   // Verbleibende Versuche Level 1
#define VPIN_ATTEMPTS_L2    V3   // Verbleibende Versuche Level 2
#define VPIN_ATTEMPTS_L3    V4   // Verbleibende Versuche Level 3
#define VPIN_LOG            V5   // Event-Log (Terminal Widget)
#define VPIN_LOCKOUT_TIME   V6   // Lockout-Countdown in Sekunden
#define VPIN_TOTAL_SUCCESS  V7   // Gesamtzahl erfolgreicher Öffnungen
#define VPIN_TOTAL_FAIL     V8   // Gesamtzahl fehlgeschlagener Versuche
#define VPIN_LAST_EVENT     V9   // Letztes Event als String
#define VPIN_SAFE_STATUS    V10  // LED-Widget: Grün=offen, Rot=gesperrt

// --- Enums ---------------------------------------------------

// Haupt-Zustandsmaschine
enum class SafeState {
    IDLE,           // Bereit, wartet auf Interaktion
    LEVEL_1,        // Knopf-Sequenz aktiv
    LEVEL_2,        // PIN-Eingabe aktiv
    LEVEL_3,        // Poti-Zahlenschloss aktiv
    OPEN,           // Safe geöffnet (Relais aktiv)
    FAILED,         // Authentifizierung fehlgeschlagen
    LOCKED          // Gesperrt nach zu vielen Versuchen
};

// Betriebsmodus
enum class AuthMode {
    MULTI_PHASE,    // Alle 3 Level nacheinander
    SINGLE_PHASE    // Nur Level 2 (PIN) als Vergleich
};

// Feedback-Typen für FeedbackManager
enum class FeedbackType {
    CORRECT,        // Einzelschritt korrekt (kurzer grüner Blink)
    WRONG,          // Eingabe falsch (rotes Blinken)
    SUCCESS,        // Komplette Auth erfolgreich (grüne Animation)
    ALARM,          // Lockout / Alarm (rotes Pulsieren + Buzzer)
    LEVEL_UP,       // Nächstes Level erreicht (blauer Sweep)
    IDLE_PULSE,     // Idle-Animation (sanftes Blau)
    NONE            // Keine Animation
};

// Button-Identifikation
enum class Button {
    NONE,
    RED,
    YELLOW,
    GREEN
};

#endif // CONFIG_H
