// ============================================================
// IoT Smart Safe – Hauptprogramm
// ESP32-S3 DevKit C-1
//
// Forschungsfrage:
//   "Wie effektiv ist ein mehrstufiges, hardware-basiertes
//    Zugangskontrollsystem auf ESP32-S3-Basis im Vergleich
//    zu einphasigen Systemen hinsichtlich Sicherheit und
//    Benutzerfreundlichkeit?"
//
// Keine Business-Logik hier – alles wird an den
// SafeController delegiert.
// ============================================================

#include "SafeController.h"

// Der SafeController orchestriert alle Subsysteme
SafeController safeController;

void setup() {
    safeController.begin();
}

void loop() {
    safeController.update();
}
