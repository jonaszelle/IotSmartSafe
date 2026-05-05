# IoT Smart Safe – Technische Dokumentation

## Übersicht

Dieses Projekt implementiert ein mehrstufiges, hardware-basiertes Zugangskontrollsystem
auf einem ESP32-S3 DevKit C-1. Es dient der Beantwortung der Forschungsfrage:

> *"Wie effektiv ist ein mehrstufiges, hardware-basiertes Zugangskontrollsystem auf
> ESP32-S3-Basis im Vergleich zu einphasigen Systemen hinsichtlich Sicherheit und
> Benutzerfreundlichkeit?"*

Das System unterstützt zwei Modi:
- **Multi-Phase**: 3 aufeinanderfolgende Authentifizierungsstufen
- **Single-Phase**: Nur PIN-Eingabe (als Vergleichsbasis)

---

## Architektur-Entscheidungen

### Modularer, klassenbasierter Aufbau

Die Firmware ist in 5 Klassen aufgeteilt, die jeweils eine klar abgegrenzte
Verantwortung haben (Single Responsibility Principle). Dies ermöglicht:

1. **Unabhängiges Testen** einzelner Komponenten
2. **Austauschbarkeit** von Hardware (z.B. anderes Display)
3. **Übersichtlichkeit** für die wissenschaftliche Dokumentation

### Warum diese Reihenfolge?

| Nr. | Klasse | Begründung |
|-----|--------|-----------|
| 1 | `config.h` | Zentrale Konfiguration – alle anderen Dateien hängen davon ab |
| 2 | `FeedbackManager` | Keine Abhängigkeiten zu anderen Managern, rein output-orientiert |
| 3 | `DisplayManager` | Ebenfalls keine Abhängigkeiten, rein output-orientiert |
| 4 | `AuthManager` | Liest Hardware-Eingaben, kennt die Auth-Logik, aber keine Display/Feedback-Logik |
| 5 | `BlynkManager` | IoT-Kommunikation, unabhängig von lokaler Logik |
| 6 | `SafeController` | Orchestrator – verbindet alle Manager, enthält die State Machine |
| 7 | `main.cpp` | Minimaler Einstiegspunkt – nur `setup()` und `loop()` |

---

## Klassen im Detail

### FeedbackManager (`FeedbackManager.h/.cpp`)

**Verantwortung:** Alle visuellen und akustischen Rückmeldungen.

**Komponenten:**
- **RGB-LED** (Common Anode, Pins 15/7/6): Statusfarben (Grün=OK, Rot=Fehler, Blau=Idle)
- **WS2812B LED-Strip** (4 LEDs, Pin 48): Fortschrittsanzeige und Animationen
- **Piezo-Buzzer** (Pin 2): Bestätigungs- und Alarmtöne

**Designentscheidung:** Alle Animationen sind non-blocking implementiert über `millis()`-basiertes
Timing. Ein `FeedbackType`-Enum steuert, welche Animation läuft. Der `trigger()`-Aufruf
startet eine neue Animation und stoppt automatisch die vorherige.

**Feedback-Typen:**
- `CORRECT`: Kurzer grüner Blitz (500ms) + hoher Ton
- `WRONG`: 3x rotes Blinken + tiefer Ton
- `SUCCESS`: Grüne Lauf-Animation über alle LEDs + Melodie
- `ALARM`: Dauerhaftes rotes Pulsieren + wiederkehrender Alarmton
- `LEVEL_UP`: Blauer Sweep + kurzer Ton
- `IDLE_PULSE`: Sanftes blaues Pulsieren (Sinuswelle)

---

### DisplayManager (`DisplayManager.h/.cpp`)

**Verantwortung:** Beide Anzeigen des Systems.

**Komponenten:**
- **SSD1306 OLED** (128x64, I2C auf Pins 14/13): Hauptanzeige
- **TM1637 4-Digit** (Pins 45/38): Sekundäranzeige

**OLED-Screens:**
- Idle: Systemname + aktueller Modus
- Level-Anzeige: Level-Nummer, verbleibende Versuche mit Fortschrittsbalken, Hinweis-Text
- Erfolg/Fehlschlag/Lockout: Jeweils eigener Screen mit Countdown
- Safe offen: Countdown bis automatisches Schließen

**TM1637-Nutzung:**
- Level 1: Sequenz-Fortschritt
- Level 2: PIN-Ziffern mit blinkendem Cursor
- Level 3: Aktueller Potentiometer-Wert
- Lockout: Countdown in Sekunden

**Designentscheidung:** I2C wird mit benutzerdefinierten Pins initialisiert (`Wire.begin(SDA, SCL)`),
da der ESP32-S3 flexibles Pin-Mapping erlaubt.

---

### AuthManager (`AuthManager.h/.cpp`)

**Verantwortung:** Authentifizierungslogik für alle 3 Level.

**Level 1 – Knopf-Sequenz:**
- 3 Analog-Buttons (Rot/Gelb/Grün) über Widerstandsleiter auf Pin 8
- 8-Bit ADC, Schwellwerte in `config.h` definiert
- 4-Schritte-Sequenz (Standard: R-G-Y-R)
- Sofortige Prüfung bei jedem Tastendruck – bei Fehler Reset auf Schritt 1

**Level 2 – PIN-Code:**
- KY-040 Drehencoder (Pins 12/10/16)
- Drehen = Ziffer ändern (0-9 mit Wrap-around)
- Encoder-Button = nächste Stelle / bestätigen
- 4-stelliger PIN (Standard: 1234)

**Level 3 – Potentiometer-Zahlenschloss:**
- Potentiometer auf Pin 5 (8-Bit, 0-255)
- 3 Zielwerte nacheinander einstellen (Standard: 50, 150, 200)
- Encoder-Button bestätigt jeden Wert (Toleranz ±10)
- Nach 3 bestätigten Werten: Grüne Taste drücken = Safe öffnet

**Versuchsmanagement:**
- 3 Versuche pro Level
- Unabhängige Zähler (Level 1 kann gesperrt sein, Level 2 nicht)
- 60 Sekunden Lockout, danach automatischer Reset

**Designentscheidung:** Der AuthManager kennt nur die Eingabe-Logik, nicht die
Anzeige oder das Feedback. Dies geschieht über den SafeController als Vermittler
(Mediator Pattern).

---

### BlynkManager (`BlynkManager.h/.cpp`)

**Verantwortung:** Gesamte IoT-Kommunikation über Blynk.

**Datastreams (Virtual Pins):**

| V-Pin | Typ | Beschreibung |
|-------|-----|-------------|
| V0 | Switch | Modus-Umschaltung (0=Multi, 1=Single) |
| V1 | String | Aktueller State |
| V2-V4 | Integer | Verbleibende Versuche L1/L2/L3 |
| V5 | Terminal | Event-Log mit Zeitstempel |
| V6 | Integer | Lockout-Countdown (Sekunden) |
| V7 | Integer | Gesamtzahl erfolgreicher Öffnungen |
| V8 | Integer | Gesamtzahl Fehlversuche |
| V9 | String | Letztes Event |
| V10 | LED | Safe-Status (Grün=offen) |

**Features:**
- Event-Logging mit Uptime-Zeitstempel
- Push-Notifications bei Erfolg und Alarm
- Modus-Umschaltung vom Dashboard mit Callback-Mechanismus
- Non-blocking WiFi-Verbindung (max 10s Timeout beim Start)
- Offline-fähig: System funktioniert auch ohne WiFi

**Designentscheidung:** `BLYNK_WRITE` Callbacks benötigen globale Funktionen.
Gelöst über eine globale Instanz-Referenz (`_blynkInstance`), die den Callback
an die Klasse weiterleitet.

---

### SafeController (`SafeController.h/.cpp`)

**Verantwortung:** Haupt-Orchestrator und State Machine.

**State Machine:**
```
IDLE → LEVEL_1 → LEVEL_2 → LEVEL_3 → OPEN
  ↑                                      |
  ←──────── (nach Timeout) ──────────────←
       FAILED ← (bei Fehlversuch, 2s anzeigen, dann retry)
       LOCKED ← (bei 3x Fehlversuch, 60s Sperre)
```

**Single-Phase-Modus:**
```
IDLE → LEVEL_2 → OPEN
```

**Besonderheiten:**
- Jeder State-Übergang wird geloggt (Serial + Blynk)
- `_transitionTo()` setzt Display, Feedback und Blynk konsistent
- Relay wird für `RELAY_OPEN_DURATION_MS` (5s) aktiviert, dann automatisch geschlossen
- Versuche werden erst nach erfolgreichem Öffnen komplett zurückgesetzt
- Statistiken (Erfolge/Fehlschläge) werden persistent über Blynk getrackt

**Designentscheidung:** Das Mediator Pattern vermeidet direkte Abhängigkeiten
zwischen den Managern. Der SafeController ist der einzige Ort, der weiß,
wie die Teile zusammenspielen.

---

### main.cpp

**Minimal gehalten:** Nur `setup()` und `loop()`, delegiert alles an `SafeController`.
Enthält keinerlei Business-Logik.

---

## Konfiguration

### WiFi & Blynk Credentials

In `BlynkManager.h` sind Platzhalter definiert. Vor dem Kompilieren anpassen:

```cpp
#define BLYNK_TEMPLATE_ID   "TMPLxxxxxx"
#define BLYNK_TEMPLATE_NAME "SmartSafe"
#define BLYNK_AUTH_TOKEN    "YourAuthToken"
#define WIFI_SSID           "YourWiFiSSID"
#define WIFI_PASS           "YourWiFiPassword"
```

Alternativ kann eine `secrets.h` angelegt und vor `BlynkManager.h` eingebunden werden.

### Auth-Codes ändern

Die Standard-Codes sind im `AuthManager`-Konstruktor definiert:
- **Level 1**: Rot → Grün → Gelb → Rot
- **Level 2**: PIN 1234
- **Level 3**: Poti-Werte 50, 150, 200

Über die Setter-Methoden (`setButtonSequence()`, `setPINCode()`, `setPotiTargets()`)
können sie zur Laufzeit geändert werden.

### Analog-Button Schwellwerte

Falls die Widerstandsleiter verändert wird, müssen die Schwellwerte in `config.h`
angepasst werden (`BTN_RED_LO/HI`, etc.). Am besten mit Serial-Monitor die
Rohwerte auslesen.

---

## Benötigte Libraries

| Library | Version | Zweck |
|---------|---------|-------|
| FastLED | ^3.6.0 | WS2812B LED-Strip |
| TM1637 | (GitHub) | 4-Digit 7-Segment Display |
| Adafruit SSD1306 | ^2.5.7 | OLED Display |
| Adafruit GFX | ^1.11.5 | Grafik-Primitiven für OLED |
| Blynk | ^1.3.2 | IoT Dashboard & Notifications |

---

## Nicht-blockierendes Design

Ein zentrales Designprinzip: **Kein `delay()` im `loop()`-Pfad.**
Alle Timing-abhängigen Operationen nutzen `millis()`:

- Animationen (FeedbackManager): `_animStartTime`, `_lastStepTime`
- Display-Updates (SafeController): `_lastDisplayUpdate`
- Buzzer-Töne: `_buzzerStartTime`, `_buzzerDuration`
- Lockout-Timer (AuthManager): `_lockoutStart`
- Blynk-Synchronisation: `_lastBlynkSync`

Das einzige `delay()` befindet sich in `BlynkManager::begin()` für den
initialen WiFi-Verbindungsaufbau (max 10s, nur beim Start).
