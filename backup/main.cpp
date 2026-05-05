
#include <Arduino.h>
#include <FastLED.h>
#include <TM1637Display.h>

// ── Pins ──────────────────────────────────────────────────────
#define PIN_LEDS        48
#define NUM_LEDS         4
#define PIN_BUTTONS_A    8
#define PIN_RELAY       47
#define PIN_BUZZER       2
#define PIN_RGBLED_R    15
#define PIN_RGBLED_G     7
#define PIN_RGBLED_B     6


#define PIN_TM1637_CLK  45
#define PIN_TM1637_DIO  38

#define PIN_KY040_CLK   12
#define PIN_KY040_DT    10
#define PIN_KY040_SW    16
// ─────────────────────────────────────────────────────────────

CRGB leds[NUM_LEDS];
TM1637Display tm1637(PIN_TM1637_CLK, PIN_TM1637_DIO);
int displayValue = 5000;

// ── Button-Erkennung via Analogwert ──────────────────────────
#define RED_LO     480
#define RED_HI     800
#define YELLOW_LO 1280
#define YELLOW_HI 1600
#define GREEN_LO  2080
#define GREEN_HI  2300

enum Button { NONE, RED_BTN, YELLOW_BTN, GREEN_BTN };

Button readButton() {
  uint16_t v = analogRead(PIN_BUTTONS_A);
  if (v >= RED_LO    && v <= RED_HI)    return RED_BTN;
  if (v >= YELLOW_LO && v <= YELLOW_HI) return YELLOW_BTN;
  if (v >= GREEN_LO  && v <= GREEN_HI)  return GREEN_BTN;
  return NONE;
}
// ─────────────────────────────────────────────────────────────

// ── Buzzer-Steuerung ─────────────────────────────────────────
void updateBuzzer(Button btn) {
  if (btn == YELLOW_BTN) tone(PIN_BUZZER, 10000);
  else                   noTone(PIN_BUZZER);
}
// ─────────────────────────────────────────────────────────────

// ── RGB LED (active LOW, digital) ────────────────────────────
void setRGB(bool r, bool g, bool b) {
  digitalWrite(PIN_RGBLED_R, r ? LOW : HIGH);
  digitalWrite(PIN_RGBLED_G, g ? LOW : HIGH);
  digitalWrite(PIN_RGBLED_B, b ? LOW : HIGH);
}

void updateRGB(Button btn) {
  switch (btn) {
    case RED_BTN:    setRGB(true,  false, false); break; // Rot
    case YELLOW_BTN: setRGB(true,  true,  false); break; // Gelb (R+G)
    case GREEN_BTN:  setRGB(false, true,  false); break; // Grün
    case NONE:       setRGB(false, false, false); break; // Aus
  }
}
// ─────────────────────────────────────────────────────────────

// ── Chase-Effekt WS2812B ──────────────────────────────────────
bool chaseActive = false;
uint8_t chaseIndex = 0;
unsigned long chaseLastStep = 0;
#define CHASE_INTERVAL 150

void updateChaseLED() {
  if (!chaseActive) return;
  if (millis() - chaseLastStep >= CHASE_INTERVAL) {
    fill_solid(leds, NUM_LEDS, CRGB::Black);
    leds[chaseIndex] = CRGB::Red;
    FastLED.show();
    chaseIndex = (chaseIndex + 1) % NUM_LEDS;
    chaseLastStep = millis();
  }
}
// ─────────────────────────────────────────────────────────────

// ── Code-Eingabe via Rotary Encoder ──────────────────────────
#define CODE_SECRET    1234
#define CODE_DOT_BLINK  400  // ms

bool     codeEntryActive = false;
uint8_t  codeDigits[4]   = {0, 0, 0, 0};
uint8_t  codePosition    = 0;
bool     dotVisible      = false;
unsigned long dotBlinkLast = 0;

bool          resultPending = false;
unsigned long resultTime    = 0;

void showCodeDisplay() {
  int num  = codeDigits[0]*1000 + codeDigits[1]*100 + codeDigits[2]*10 + codeDigits[3];
  uint8_t dots = dotVisible ? (0x80 >> codePosition) : 0;
  tm1637.showNumberDecEx(num, dots, true);
}

void startCodeEntry() {
  codeEntryActive = true;
  codePosition    = 0;
  codeDigits[0]   = codeDigits[1] = codeDigits[2] = codeDigits[3] = 0;
  dotVisible      = false;
  dotBlinkLast    = millis();
  tm1637.setBrightness(7, true);
  showCodeDisplay();
}

void updateCodeBlink() {
  if (!codeEntryActive) return;
  if (millis() - dotBlinkLast >= CODE_DOT_BLINK) {
    dotVisible   = !dotVisible;
    dotBlinkLast = millis();
    showCodeDisplay();
  }
}

void updateResultTimer() {
  if (!resultPending) return;
  if (millis() - resultTime >= 2000) {
    resultPending = false;
    tm1637.setBrightness(0, false);  // Display aus
    fill_solid(leds, NUM_LEDS, CRGB::Black);
    FastLED.show();
  }
}
// ─────────────────────────────────────────────────────────────

// ── Rotary Encoder ────────────────────────────────────────────
void updateEncoder() {
  static bool lastCLK = HIGH;
  static bool lastSW  = HIGH;
  static unsigned long lastDebounce = 0;

  bool clk = digitalRead(PIN_KY040_CLK);
  bool sw  = digitalRead(PIN_KY040_SW);

  // Drehrichtung (fallende Flanke an CLK)
  if (clk != lastCLK && clk == LOW) {
    bool cw = (digitalRead(PIN_KY040_DT) == HIGH);
    if (codeEntryActive) {
      if (cw) codeDigits[codePosition] = (codeDigits[codePosition] + 1) % 10;
      else    codeDigits[codePosition] = (codeDigits[codePosition] + 9) % 10;
      showCodeDisplay();
    } else {
      if (cw) displayValue++;
      else    displayValue--;
      tm1637.showNumberDec(displayValue);
    }
  }
  lastCLK = clk;

  // Taster (mit Entprellung)
  if (sw == LOW && lastSW == HIGH && millis() - lastDebounce > 200) {
    lastDebounce = millis();
    if (codeEntryActive) {
      if (codePosition < 3) {
        // Nächste Stelle
        codePosition++;
        dotVisible   = false;
        dotBlinkLast = millis();
        showCodeDisplay();
      } else {
        // Code prüfen
        int entered = codeDigits[0]*1000 + codeDigits[1]*100 + codeDigits[2]*10 + codeDigits[3];
        codeEntryActive = false;
        resultPending   = true;
        resultTime      = millis();
        if (entered == CODE_SECRET) {
          fill_solid(leds, NUM_LEDS, CRGB::Green);
        } else {
          fill_solid(leds, NUM_LEDS, CRGB::Red);
        }
        FastLED.show();
      }
    }
  }
  lastSW = sw;
}
// ─────────────────────────────────────────────────────────────

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("SETUP BEGIN");

  pinMode(PIN_RELAY, OUTPUT);
  digitalWrite(PIN_RELAY, LOW);

  pinMode(PIN_BUZZER, OUTPUT);

  pinMode(PIN_RGBLED_R, OUTPUT);
  pinMode(PIN_RGBLED_G, OUTPUT);
  pinMode(PIN_RGBLED_B, OUTPUT);
  setRGB(false, false, false);

  pinMode(PIN_KY040_CLK, INPUT_PULLUP);
  pinMode(PIN_KY040_DT,  INPUT_PULLUP);
  pinMode(PIN_KY040_SW,  INPUT_PULLUP);

  FastLED.addLeds<WS2812, PIN_LEDS, GRB>(leds, NUM_LEDS);
  FastLED.setBrightness(30);
  fill_solid(leds, NUM_LEDS, CRGB::Black);
  FastLED.show();

  tm1637.setBrightness(0, false); // Display startet aus

  Serial.println("SETUP DONE");
}

void loop() {
  static Button lastButton = NONE;
  static unsigned long greenPressStart    = 0;
  static bool          greenLongTriggered = false;

  Button btn = readButton();

  if (btn != lastButton) {
    switch (btn) {
      case RED_BTN:
        chaseActive = true;
        chaseIndex  = 0;
        chaseLastStep = 0;
        break;
      case YELLOW_BTN:
        chaseActive = false;
        fill_solid(leds, NUM_LEDS, CRGB(255, 200, 0));
        FastLED.show();
        break;
      case GREEN_BTN:
        chaseActive = false;
        fill_solid(leds, NUM_LEDS, CRGB::Green);
        FastLED.show();
        greenPressStart    = millis();
        greenLongTriggered = false;
        break;
      case NONE:
        chaseActive = false;
        if (!codeEntryActive && !resultPending) {
          fill_solid(leds, NUM_LEDS, CRGB::Black);
          FastLED.show();
        }
        break;
    }
    updateBuzzer(btn);
    updateRGB(btn);
    lastButton = btn;
  }

  // Grüner Button: Long-Press nach 1 Sekunde startet Code-Eingabe
  if (btn == GREEN_BTN && !greenLongTriggered && millis() - greenPressStart >= 1000) {
    greenLongTriggered = true;
    fill_solid(leds, NUM_LEDS, CRGB::Black);
    FastLED.show();
    startCodeEntry();
  }

  updateChaseLED();
  updateCodeBlink();
  updateResultTimer();
  updateEncoder();
}
