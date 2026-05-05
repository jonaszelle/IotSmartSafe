#ifndef FEEDBACK_MANAGER_H
#define FEEDBACK_MANAGER_H

#include <Arduino.h>
#include <FastLED.h>
#include "config.h"

// ============================================================
// FeedbackManager
// Steuert alle visuellen und akustischen Rückmeldungen:
//   - RGB-LED (Common Anode): Statusfarben
//   - WS2812B LED-Strip: Animationen & Fortschritt
//   - Piezo-Buzzer: Bestätigungs- und Alarmtöne
//
// Alle Animationen sind non-blocking (millis()-basiert).
// ============================================================

class FeedbackManager {
public:
    FeedbackManager();

    // Initialisiert alle Feedback-Peripherie
    void begin();

    // Muss in loop() aufgerufen werden – treibt Animationen voran
    void update();

    // --- Feedback auslösen ---

    // Startet eine Feedback-Animation (ersetzt laufende)
    void trigger(FeedbackType type);

    // Stoppt aktuelle Animation, alles aus
    void stop();

    // --- RGB-LED direkt steuern ---

    // Setzt RGB-LED auf eine Farbe (Common Anode: invertiert)
    void setRGB(bool r, bool g, bool b);
    void rgbOff();

    // --- WS2812B direkt steuern ---

    // Setzt einzelne LED auf Farbe
    void setLED(uint8_t index, CRGB color);

    // Alle LEDs auf eine Farbe
    void setAllLEDs(CRGB color);

    // Alle LEDs aus
    void ledsOff();

    // Zeigt Fortschritt an: n von max LEDs leuchten grün
    void showProgress(uint8_t completed, uint8_t total);

    // --- Buzzer direkt steuern ---

    // Kurzer Bestätigungston
    void beepConfirm();

    // Fehler-Ton
    void beepError();

    // Alarm-Ton (wiederholt sich bis stop())
    void beepAlarm();

private:
    CRGB _leds[NUM_WS2812B];

    // Aktueller Feedback-Typ
    FeedbackType _currentType;

    // Timing für Animationen
    unsigned long _animStartTime;
    unsigned long _lastStepTime;
    uint8_t       _animStep;
    bool          _animActive;

    // Buzzer-State für non-blocking Töne
    bool          _buzzerActive;
    unsigned long _buzzerStartTime;
    unsigned long _buzzerDuration;
    bool          _buzzerRepeating;
    unsigned long _buzzerInterval;
    bool          _buzzerOn;

    // Interne Animations-Funktionen
    void _animateCorrect();
    void _animateWrong();
    void _animateSuccess();
    void _animateAlarm();
    void _animateLevelUp();
    void _animateIdlePulse();

    // Buzzer non-blocking update
    void _updateBuzzer();

    // Hilfsfunktion: Buzzer starten
    void _startBuzzer(unsigned int freqHz, unsigned long durationMs,
                      bool repeat = false, unsigned long intervalMs = 0);
    void _stopBuzzer();
};

#endif // FEEDBACK_MANAGER_H
