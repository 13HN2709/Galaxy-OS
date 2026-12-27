# Performance Manager

Planungsplatzhalter für zentral verwaltete CPU-Leistungsprofile.

Anforderungen: CPU-Takt in den Einstellungen auswählbar; rechenintensive Ansichten wie Waterfall können maximale Leistung anfordern; beim Verlassen wird das vorherige Profil wiederhergestellt. Frequenzwerte und Umsetzung bleiben offen, bis Plattform und Framework geprüft wurden.

## Stabilität: dynamische Mindestleistung für Robo Rocky Waterfall (27.12.2026)

- [x] Ursprüngliches Galaxy OS 1.1 (#230): Standard 80 MHz, 80/160/240 MHz manuell wählbar.
- [x] Anwenderlog: nach RTTY-Ende, sauberer Freigabe und WLAN-Rückkehr im 80-MHz-Live-Waterfall Task-Watchdog mit aktuell laufenden Tasks audio-capture und loopTask. Rund 121 KiB freier SRAM, keine beobachteten Allokationsfehler; keine Brownout-Meldung. Der genaue auslösende Task ist mit dem vorliegenden Ausschnitt nicht sicher bestimmt. Ein Vergleich bei 160 MHz lief ohne Reset; Akkusymbol schwankte beim Verbindungsaufbau. Kein belastbarer Beweis für Dauerstabilität oder Akkuursache.
- [x] Nutzer hat automatische Leistungsanpassung freigegeben. Ausschließlich zentrale CPU-Policy und ihre Aufrufe: wenn der Robo Rocky Waterfall gewählt/aktiv ist und WLAN läuft oder ein Moduswechsel ansteht, wird die gewählte Frequenz auf mindestens 160 MHz angehoben. Die gespeicherten 80/160/240 MHz bleiben unverändert, 240 MHz wird nicht herabgesetzt. WLAN aus: gespeicherte Geschwindigkeit; Layout verlassen: bestehende Profil-/Lease-Policy. Beim Decoder-Rückweg WLAN-Zustand erneut unmittelbar vor der Visualizer-Aktivierung prüfen; keine Änderung an Audio-Capture, DSP, Sampling, Decoder-Lifecycle, WLAN-Protokoll, Speicher, Boot oder Watchdog.
- [x] Regressionstest der echten PerformanceManager-Implementierung mit Host-Stubs und automatischer Dev-CI ergänzt. Kein manueller Build, kein Flash und keine Hardwaretests gestartet.
- [ ] Automatische Dev-CI und alle vier BINs verifizieren; Main und offizieller v1.1-Tag bleiben unverändert.
- [ ] Gerätetest durch Andre: 80 MHz ohne WLAN; WLAN an/Verbindung und RTTY-Rückkehr → 160 MHz; WLAN aus → 80 MHz; manuelle 160/240 MHz und andere Layouts/Profile unverändert. USB-Log bei erneutem Reset sichern. Falls weiterhin Watchdog auftritt, getrennt die exakte Task-Watchdog-Ursache und mögliche Audio-ADC/WLAN-Konkurrenz untersuchen; keine Abschaltung des Watchdogs und keine geschützte Sampling-Änderung ohne Freigabe.
