#include "FeedbackManager.h"

// ============================================================
// FeedbackManager – Implementierung
// ============================================================

FeedbackManager::FeedbackManager()
    : _currentType(FeedbackType::NONE)
    , _animStartTime(0)
    , _lastStepTime(0)
    , _animStep(0)
    , _animActive(false)
    , _buzzerActive(false)
    , _buzzerStartTime(0)
    , _buzzerDuration(0)
    , _buzzerRepeating(false)
    , _buzzerInterval(0)
    , _buzzerOn(false)
{
}

void FeedbackManager::begin() {
    // RGB-LED Pins (Common Anode: OUTPUT, start HIGH = aus)
    pinMode(PIN_RGBLED_R, OUTPUT);
    pinMode(PIN_RGBLED_G, OUTPUT);
    pinMode(PIN_RGBLED_B, OUTPUT);
    rgbOff();

    // WS2812B initialisieren
    FastLED.addLeds<WS2812B, PIN_WS2812B, GRB>(_leds, NUM_WS2812B);
    FastLED.setBrightness(80);
    ledsOff();

    // Buzzer
    pinMode(PIN_BUZZER, OUTPUT);
    digitalWrite(PIN_BUZZER, LOW);

    Serial.println(F("[FeedbackManager] Initialisiert"));
}

void FeedbackManager::update() {
    // Buzzer non-blocking Update
    _updateBuzzer();

    // Animation fortführen wenn aktiv
    if (!_animActive) return;

    switch (_currentType) {
        case FeedbackType::CORRECT:    _animateCorrect();   break;
        case FeedbackType::WRONG:      _animateWrong();     break;
        case FeedbackType::SUCCESS:    _animateSuccess();    break;
        case FeedbackType::ALARM:      _animateAlarm();      break;
        case FeedbackType::LEVEL_UP:   _animateLevelUp();    break;
        case FeedbackType::IDLE_PULSE: _animateIdlePulse();  break;
        default: _animActive = false; break;
    }
}

// --- Feedback auslösen / stoppen ---

void FeedbackManager::trigger(FeedbackType type) {
    // Altes Feedback beenden
    stop();

    _currentType  = type;
    _animStartTime = millis();
    _lastStepTime  = millis();
    _animStep      = 0;
    _animActive    = true;

    // Sofortiges Audio-Feedback je nach Typ
    switch (type) {
        case FeedbackType::CORRECT:
            _startBuzzer(1200, 100);
            break;
        case FeedbackType::WRONG:
            _startBuzzer(300, 200);
            break;
        case FeedbackType::SUCCESS:
            _startBuzzer(1500, 150);
            break;
        case FeedbackType::ALARM:
            _startBuzzer(800, 300, true, 400);  // Wiederholend
            break;
        case FeedbackType::LEVEL_UP:
            _startBuzzer(1000, 100);
            break;
        default:
            break;
    }
}

void FeedbackManager::stop() {
    _animActive  = false;
    _currentType = FeedbackType::NONE;
    _animStep    = 0;
    rgbOff();
    ledsOff();
    _stopBuzzer();
}

// --- RGB-LED ---

void FeedbackManager::setRGB(bool r, bool g, bool b) {
    // Common Anode: LOW = an, HIGH = aus
    digitalWrite(PIN_RGBLED_R, r ? LOW : HIGH);
    digitalWrite(PIN_RGBLED_G, g ? LOW : HIGH);
    digitalWrite(PIN_RGBLED_B, b ? LOW : HIGH);
}

void FeedbackManager::rgbOff() {
    setRGB(false, false, false);
}

// --- WS2812B ---

void FeedbackManager::setLED(uint8_t index, CRGB color) {
    if (index < NUM_WS2812B) {
        _leds[index] = color;
        FastLED.show();
    }
}

void FeedbackManager::setAllLEDs(CRGB color) {
    fill_solid(_leds, NUM_WS2812B, color);
    FastLED.show();
}

void FeedbackManager::ledsOff() {
    setAllLEDs(CRGB::Black);
}

void FeedbackManager::showProgress(uint8_t completed, uint8_t total) {
    // Zeigt Fortschritt: abgeschlossene Stufen leuchten grün
    for (uint8_t i = 0; i < NUM_WS2812B; i++) {
        if (i < completed) {
            _leds[i] = CRGB::Green;
        } else if (i < total) {
            _leds[i] = CRGB(20, 20, 20);  // Gedimmt = noch offen
        } else {
            _leds[i] = CRGB::Black;
        }
    }
    FastLED.show();
}

// --- Buzzer ---

void FeedbackManager::beepConfirm() {
    _startBuzzer(1200, 100);
}

void FeedbackManager::beepError() {
    _startBuzzer(300, 300);
}

void FeedbackManager::beepAlarm() {
    _startBuzzer(800, 300, true, 400);
}

// --- Interne Animations-Funktionen ---

void FeedbackManager::_animateCorrect() {
    // Kurzer grüner Blitz (500ms Dauer)
    unsigned long elapsed = millis() - _animStartTime;

    if (elapsed < 500) {
        setRGB(false, true, false);  // Grün
        setAllLEDs(CRGB::Green);
    } else {
        stop();
    }
}

void FeedbackManager::_animateWrong() {
    // 3x rotes Blinken
    unsigned long now = millis();

    if (_animStep >= 6) {  // 3 Zyklen à 2 Schritte
        stop();
        return;
    }

    if (now - _lastStepTime >= 150) {
        _lastStepTime = now;
        bool on = (_animStep % 2 == 0);
        setRGB(on, false, false);
        if (on) setAllLEDs(CRGB::Red);
        else    ledsOff();
        _animStep++;
    }
}

void FeedbackManager::_animateSuccess() {
    // Grüne Lauf-Animation, dann alle grün
    unsigned long now = millis();
    unsigned long elapsed = millis() - _animStartTime;

    if (elapsed < 800) {
        // Lauf-Animation: LED für LED wird grün
        if (now - _lastStepTime >= 200) {
            _lastStepTime = now;
            if (_animStep < NUM_WS2812B) {
                _leds[_animStep] = CRGB::Green;
                FastLED.show();
                _animStep++;
            }
        }
        setRGB(false, true, false);
    } else if (elapsed < 2000) {
        // Alle grün halten
        setAllLEDs(CRGB::Green);
        setRGB(false, true, false);
    } else {
        _animActive = false;
        _currentType = FeedbackType::NONE;
        // LEDs bleiben an – SafeController entscheidet wann aus
    }
}

void FeedbackManager::_animateAlarm() {
    // Rotes Pulsieren (dauerhaft bis stop())
    unsigned long now = millis();

    if (now - _lastStepTime >= BLINK_INTERVAL_MS) {
        _lastStepTime = now;
        bool on = (_animStep % 2 == 0);
        setRGB(on, false, false);
        if (on) setAllLEDs(CRGB::Red);
        else    setAllLEDs(CRGB(40, 0, 0));  // Gedimmtes Rot
        _animStep++;
    }
}

void FeedbackManager::_animateLevelUp() {
    // Blauer Sweep von links nach rechts (600ms)
    unsigned long now = millis();
    unsigned long elapsed = millis() - _animStartTime;

    if (elapsed < 600) {
        if (now - _lastStepTime >= 150) {
            _lastStepTime = now;
            ledsOff();
            if (_animStep < NUM_WS2812B) {
                _leds[_animStep] = CRGB::Blue;
                FastLED.show();
                _animStep++;
            }
        }
        setRGB(false, false, true);  // Blau
    } else {
        stop();
    }
}

void FeedbackManager::_animateIdlePulse() {
    // Sanftes blaues Pulsieren
    unsigned long elapsed = millis() - _animStartTime;

    // Sinuswelle für Helligkeit (Periode ~2s)
    float phase = (elapsed % 2000) / 2000.0f * 2.0f * PI;
    uint8_t brightness = (uint8_t)(sin(phase) * 40.0f + 40.0f);

    CRGB color = CRGB(0, 0, brightness);
    fill_solid(_leds, NUM_WS2812B, color);
    FastLED.show();

    // RGB-LED dezentes Blau (statisch)
    setRGB(false, false, true);
}

// --- Buzzer non-blocking ---

void FeedbackManager::_startBuzzer(unsigned int freqHz, unsigned long durationMs,
                                    bool repeat, unsigned long intervalMs) {
    tone(PIN_BUZZER, freqHz);
    _buzzerActive    = true;
    _buzzerStartTime = millis();
    _buzzerDuration  = durationMs;
    _buzzerRepeating = repeat;
    _buzzerInterval  = intervalMs;
    _buzzerOn        = true;
}

void FeedbackManager::_stopBuzzer() {
    noTone(PIN_BUZZER);
    _buzzerActive   = false;
    _buzzerOn       = false;
}

void FeedbackManager::_updateBuzzer() {
    if (!_buzzerActive) return;

    unsigned long now = millis();
    unsigned long elapsed = now - _buzzerStartTime;

    if (_buzzerOn && elapsed >= _buzzerDuration) {
        // Ton beenden
        noTone(PIN_BUZZER);
        _buzzerOn = false;

        if (_buzzerRepeating) {
            // Warte auf nächsten Intervall
            _buzzerStartTime = now;
        } else {
            _buzzerActive = false;
        }
    }

    if (_buzzerRepeating && !_buzzerOn && elapsed >= _buzzerInterval) {
        // Nächster Ton im Intervall
        tone(PIN_BUZZER, 800);
        _buzzerOn = true;
        _buzzerStartTime = now;
    }
}
