# IoT Smart Safe – Bedienungsanleitung

## Überblick

Der IoT Smart Safe ist ein mehrstufiges Zugangskontrollsystem mit drei
Authentifizierungsstufen. Je nach eingestelltem Modus müssen alle drei
Stufen nacheinander bestanden werden (**Multi-Phase**) oder nur die
PIN-Eingabe (**Single-Phase**).

---

## Systemstart

1. ESP32-S3 mit Strom versorgen
2. Das OLED-Display zeigt **"SMART SAFE – Bereit"** und den aktuellen Modus
3. Die WS2812B-LEDs pulsieren sanft blau (Idle-Animation)
4. Falls WiFi konfiguriert ist, verbindet sich das System mit Blynk

> **Hinweis:** Das System funktioniert auch ohne WiFi-Verbindung.
> Blynk-Features (Logging, Notifications, Modus-Wechsel) sind dann deaktiviert.

---

## Modus wählen

Es gibt zwei Betriebsmodi:

| Modus | Ablauf | Zweck |
|-------|--------|-------|
| **Multi-Phase** | Level 1 → Level 2 → Level 3 → Safe öffnet | Volle Sicherheit |
| **Single-Phase** | Nur Level 2 (PIN) → Safe öffnet | Vergleichsbasis für Forschung |

**Umschalten:** Über das Blynk-Dashboard (V0-Switch). Der Modus kann nur im
Idle-Zustand gewechselt werden.

---

## Authentifizierung starten

**Beliebige Taste drücken** (Rot, Gelb oder Grün), um die Authentifizierung zu starten.

- Im **Multi-Phase-Modus** beginnt Level 1
- Im **Single-Phase-Modus** springt das System direkt zu Level 2

---

## Level 1 – Knopf-Sequenz

### Was wird angezeigt?
- **OLED:** „LEVEL 1/3", verbleibende Versuche, aktueller Schritt
- **TM1637:** Fortschritt (Schrittnummer)
- **WS2812B:** Grüne LEDs zeigen abgeschlossene Schritte

### Was muss ich tun?
1. Drücke die **4 Tasten in der richtigen Reihenfolge**
2. Jeder korrekte Tastendruck wird mit kurzem grünem Blinken bestätigt
3. Bei einem Fehler blinkt alles rot und die Sequenz startet von vorn

### Standard-Code
```
Rot → Grün → Gelb → Rot
```

### Tipps
- Die Tasten reagieren auf Loslassen – kurz und deutlich drücken
- Du siehst auf dem OLED bei welchem Schritt du bist

---

## Level 2 – PIN-Code

### Was wird angezeigt?
- **OLED:** „LEVEL 2/3", verbleibende Versuche, aktive Ziffer
- **TM1637:** Die 4 PIN-Ziffern, aktive Stelle blinkt
- **WS2812B:** Fortschritt (nicht aktiv in diesem Level)

### Was muss ich tun?
1. **Drehencoder drehen** → Ziffer ändern (0–9, springt von 9 auf 0 und umgekehrt)
2. **Drehencoder-Knopf drücken** → Ziffer bestätigen und zur nächsten Stelle wechseln
3. Nach der **4. Ziffer** wird der PIN automatisch geprüft

### Standard-Code
```
1 - 2 - 3 - 4
```

### Tipps
- Die blinkende Stelle auf dem TM1637 zeigt dir, welche Ziffer du gerade einstellst
- Nach einem Fehler wird der PIN zurückgesetzt und du fängst bei Ziffer 1 neu an

---

## Level 3 – Potentiometer-Zahlenschloss

### Was wird angezeigt?
- **OLED:** „LEVEL 3/3", aktueller Zielwert, verbleibende Versuche
- **TM1637:** Aktueller Poti-Wert in Echtzeit (0–255)
- **WS2812B:** Grüne LEDs zeigen bestätigte Zielwerte

### Was muss ich tun?
1. **Potentiometer drehen** bis der angezeigte Wert dem Zielwert auf dem OLED entspricht
   (Toleranz: ±10)
2. **Drehencoder-Knopf drücken** um den Wert zu bestätigen
3. Wiederhole dies für alle **3 Zielwerte**
4. Wenn alle 3 Werte bestätigt sind, zeigt das OLED „Alle Werte OK! Grün drücken"
5. **Grüne Taste drücken** → Safe öffnet sich!

### Standard-Zielwerte
```
Wert 1: 50    Wert 2: 150    Wert 3: 200
```

### Tipps
- Beobachte den TM1637 – dort siehst du den aktuellen Poti-Wert in Echtzeit
- Der Zielwert steht auf dem OLED
- Du musst nicht exakt treffen – ±10 Toleranz reicht

---

## Safe öffnet sich

Wenn alle Level bestanden sind:

1. 🟢 Alle 4 WS2812B-LEDs leuchten grün auf (Lauf-Animation)
2. 🟢 RGB-LED leuchtet grün
3. 🔔 Erfolgs-Ton vom Buzzer
4. 🔓 **Relais schaltet für 5 Sekunden** (Safe-Schloss öffnet)
5. 📱 Blynk: Push-Notification + Log-Eintrag
6. ⏱ OLED zeigt Countdown bis zum automatischen Schließen

Nach 5 Sekunden schließt sich der Safe automatisch und das System kehrt
in den **Idle-Zustand** zurück. Alle Versuchszähler werden zurückgesetzt.

---

## Fehlversuche & Lockout

### Bei einem Fehler
- 🔴 Rotes Blinken (3×) + Fehler-Ton
- OLED zeigt „FEHLER!" und verbleibende Versuche
- Nach 2 Sekunden kannst du es erneut versuchen

### Nach 3 Fehlversuchen (pro Level)
- 🚨 **LOCKOUT** – System ist 60 Sekunden gesperrt
- 🔴 Rotes Pulsieren + Alarm-Ton (wiederholt)
- OLED zeigt Countdown
- TM1637 zeigt verbleibende Sekunden
- 📱 Blynk: Alarm-Notification + Log-Eintrag

> **Wichtig:** Jedes Level hat seinen eigenen Versuchszähler. Wenn du in
> Level 2 gesperrt wirst, betrifft das nicht Level 1 oder 3.

Nach Ablauf der 60 Sekunden werden die Versuche für das gesperrte Level
zurückgesetzt und das System kehrt zum Idle-Zustand zurück.

---

## Blynk Dashboard

Über die Blynk-App oder das Web-Dashboard kannst du:

| Funktion | Widget | Beschreibung |
|----------|--------|-------------|
| **Modus wechseln** | Switch (V0) | Multi-Phase ↔ Single-Phase |
| **Status sehen** | Label (V1) | Aktueller Zustand (BEREIT, LEVEL 1, etc.) |
| **Versuche sehen** | Gauges (V2–V4) | Verbleibende Versuche pro Level |
| **Event-Log lesen** | Terminal (V5) | Alle Events mit Zeitstempel |
| **Lockout-Zeit** | Label (V6) | Countdown in Sekunden (0 = kein Lockout) |
| **Statistiken** | Labels (V7–V8) | Gesamtzahl Erfolge / Fehlschläge |
| **Letztes Event** | Label (V9) | Was zuletzt passiert ist |
| **Safe-Status** | LED (V10) | Grün = offen, Rot/Aus = geschlossen |

---

## Statusanzeigen der LEDs

### RGB-LED (einzelne LED am Gehäuse)

| Farbe | Bedeutung |
|-------|-----------|
| 🔵 Blau | Idle – System bereit |
| 🟢 Grün | Eingabe korrekt / Safe offen |
| 🔴 Rot | Fehler / Lockout |
| 🔵 Blau (kurz) | Level-Wechsel |

### WS2812B Strip (4 LEDs)

| Anzeige | Bedeutung |
|---------|-----------|
| Sanftes blaues Pulsieren | Idle |
| Grüne LEDs (1–4) | Fortschritt im aktuellen Level |
| Alle grün (Lauf-Animation) | Erfolg – Safe öffnet |
| Rotes Blinken | Fehler |
| Rotes Pulsieren | Lockout / Alarm |
| Blauer Sweep | Level-Wechsel |

---

## Fehlerbehebung

| Problem | Lösung |
|---------|--------|
| OLED bleibt schwarz | I2C-Verbindung prüfen (SDA=14, SCL=13). I2C-Adresse 0x3C korrekt? |
| Buttons reagieren nicht | Analog-Werte per Serial Monitor prüfen. Schwellwerte in `config.h` anpassen |
| Encoder springt / doppelt | Debounce-Zeit in `config.h` erhöhen (`DEBOUNCE_MS`) |
| Poti-Wert schwankt | Toleranz in `config.h` erhöhen (`AUTH_POTI_TOLERANCE`) |
| Blynk verbindet nicht | WiFi-Credentials und Auth-Token in `BlynkManager.h` prüfen |
| TM1637 zeigt nichts | CLK/DIO Pins prüfen (45/38). Helligkeit erhöhen |
| Safe öffnet nicht nach Erfolg | Relay-Verdrahtung prüfen (Pin 47, HIGH = aktiv) |
