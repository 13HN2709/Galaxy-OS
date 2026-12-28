# Galaxy OS App – Remote-Ansicht und Live-Audio-Waterfall

Stand 27.12.2026, 23:06 MEZ. Andre hat nach dem erfolgreichen App-Spektrumtest ausdrücklich eine versteckte, schlichte Firmware-Ansicht beim Verbinden gewünscht: grün umrahmtes CONNECTED, aktive Frequenz, Empfangsdaten. Entwicklungsbranch dev/first-build-preparation, Basis edbb2c0ade03954d2591182a5d17d1a3f9b7ecb8 (#231). Main/v1.1 bleiben unangetastet.

## Paket A: sichere Präsentations-Sitzung (Quellcode implementiert)
- [x] Nur die dedizierte Galaxy OS App öffnet nach bestätigter Geräteverbindung eine lokale Präsentations-Sitzung mit zufälligem 32-stelligem Hex-Token. Kein Start über Browser/alte Logger-Anfragen. Neue Routen POST /app/session (action=start/stop), GET /app/session.json und GET /app/waterfall.json, vorhandener Host-/Origin-/Login-Guard auch für neue Lese-Pfade. Header X-Galaxy-App-Session und X-Galaxy-App-FFT. Ohne neue Sitzung funktionieren bestehende Webfunktionen weiterhin. Kein Token in NVS, URL, Logs oder Upload.
- [x] Ein eigener zeitlich begrenzter Besitzer der Darstellung, keine neue Tuner-Eigentümerschaft. 12 Sekunden ohne berechtigten Request oder bei Wegfall zulässiger Betriebsbedingungen → Ansicht automatisch beenden. Start nicht bei fremder/aktiver Sitzung, Menü, laufendem Decoder, Sweep oder unbereitem Radio. Vorhandene WebReceiver-Gates bleiben maßgeblich; bestehende Befehle und finite Sweeps erneuern beim Poll nur die bereits aktive Sitzung. Keine Wiederöffnung durch Heartbeat. Lokale Encoder-Eingabe gibt Darstellung sofort frei und wird wie bisher verarbeitet.
- [x] Separater DisplayDriver::renderAppView, nicht im Layoutkatalog und nicht als NVS-Layout gespeichert. 320x170, LCD-dunkel, blauer Rahmen, CONNECTED grün umrandet, tatsächliche Frequenz (MHz/kHz inkl. BFO), Modus/Band, Lautstärke/RSSI/SNR, Hinweis bei Busy/FFT. Maximal 2 Bildwechsel/s; vorheriges Layout und Helligkeit bleiben gespeichert und werden nach Ende vollständig neu gezeichnet. Während Sweep zeigt die Firmware den ursprünglichen Empfang/Busy, nicht erfundene Live-Werte. Kein lokaler Logo-Lookup in Remote-Ansicht.
- [x] Radio-Visualisierer: unveränderte unabhängige FmAudioFftService-Implementierung über den vorhandenen Ein-/Austrittspfad; im Remote-View nur bei Anforderung der Decoder-Tab-Audioanzeige aktiv, sonst keine schwere lokale Waterfall-Zeichnung oder FFT. Bereits vorhandene WLAN/160-MHz-Regel bleibt aktiv, keine neue CPU-Policy. Keine Änderung an ADC/AudioCaptureService, DSP-Algorithmen, Decoder-Sessions, WiFi-Suspend-Regeln, Slot-Lifecycle, Tuner oder Lautstärke.
- [x] Live-Audio-FFT: aus bestehendem Robo Rocky Waterfall-History ausschließlich auf dem Haupttask abholen. 256 Bins aus 4 kHz/512 FFT (7,8125 Hz/Bin, Nyquist 2 kHz), bereits relativ kontrastierte 0–255-Werte, keine dBµV/dBFS-Behauptung, keine RF-FFT oder Roh-Audiodaten. Epoch/Frequenz/Modus/Generation, 220ms nach Änderung alte Zeilen verwerfen, ältere als 1s nicht senden, max. 12 tatsächlich erzeugte Zeilen in Reihenfolge als begrenzter Hex-JSON-Text im vorhandenen HTTP-Server; max. eine Datenantwort pro 300ms. Keine neue Aufnahme, zweites FFT, task/callback, zusätzlicher History-Buffer oder künstliche Daten. Bei fehlender gültiger History ready=false, bei fehlender Sitzung 409, zu früher Antwort 429.
- [x] Host-Test für Besitzer/Token/Timeout/Wrapping, lokale Freigabe und FFT-Generation/Retune/Stale/Limit; Entwickler-CI ergänzt. Statisch vorbereitet, keine Testausführung oder Gerätestabilität behauptet.
- [ ] CI aller vier Sprachen und tatsächlicher Gerätetest: ohne App unveränderte lokale Layouts, Connect/Trennen, lokale Encoderübernahme, Hintergrund/WLAN-Verlust (12s), Sweep/Abstimmung, Radio/Decoder-Tab-Wechsel und echte FFT-Daten, keine Watchdog-Resets, Heap/Akku; bestehende Decoder offline wie bisher prüfen.

## Paket B: Decoder-Anbindung (noch offen)
Viele Decoder schalten WLAN ganz bewusst ab (ADC-/Netzwerk-/Ressourcen-Gates); nicht einfach aushebeln. Zuerst sichere separate Session-/Datenübergabe und genau einen Decoder nach expliziter Freigabe, anschließend weitere nach Gerätetests. Keine Änderung an geschützten Decoder-DSP/Sampling/Audio-Capture/Slot-Lifecycle-Bereichen ohne gesonderte Zustimmung. Die App darf keine dekodierten Werte oder Empfangsorte erfinden. Die neue Remote-Ansicht ist kein lokaler Menüpunkt und aktiviert keinen Decoder automatisch.

## CI-Verifikation #232 (27.12., 23:26 MEZ)
- [x] Run 52179568022 vollständig grün, Commit 7c57c206f4b4bf54691eecf7626f9928a56a493d. Pflicht-Hosttests inklusive "App presentation lease and bounded FFT export verified", CPU-Policy, Menü/Locale, Decoder-Kerne und FT8-Gates bestanden. Alle vier Sprach-Images enthalten ESP-App-Deskriptor GALAXY OS 1.1, unter 3,5 MiB (3670016 Byte), CI-SHA256 und Release-Asset-Digest identisch. [Test-Release #232](https://github.com/firetvstick2k2-afk/Galaxy-OS/releases/tag/galaxy-os-build-232).
| Sprache | Bytes | SHA256 |
|---|---:|---|
| DE | 2743872 | 08bec193c13a7b05c87d521de1c8e8aa3829d951043cb30f854b93bcb2374bca |
| EN | 2723168 | d69333608766d1a201affaeab69078e9fb2ed11dd003a3e59bb682315516f782 |
| IT | 2743712 | dd268f158700dd551604ea0f7335b0fabdf40fe00e5adbcda9acce86332d9696 |
| RU | 2766336 | 038bd1c9bd9e4643a7cd7dcbe2eeba216f936adaae3ef0977425b8b4adf278ba |
- [x] DE-BIN und passender geprüfter [App-Preview #7](https://github.com/music4ever2026-collab/Galaxy-OS-App/releases/tag/preview-7) dem Nutzer um 23:27 MEZ gemeinsam geliefert. Nur bestehender DBFM-App-Slot; Main, Recovery, Bootloader und Partitionen unverändert. 
- [ ] Realer Connect/FFT-/Layout-/Watchdog-Gerätetest offen; keine Decoder-Sitzungsänderungen oder Geräteprüfungen behauptet.

- [x] Echter Gerätetest 27.12.2026, 23:34 MEZ: Andre zeigt die versteckte CONNECTED-Ansicht am ATS Mini mit grünem Rahmen, 92.00 MHz, VHF/FM, Vol 3, RSSI 15 dBuV/SNR 7 dB, AUDIO FFT TO APP. Gestaltung am Gerät ausdrücklich „Perfekt“. Damit Remote-Präsentation und Anzeige der FFT-Anforderung bestätigt; tatsächlich empfangene FFT-Daten in der App, Ton, Rückkehr zum vorherigen Layout, Abbruch/Timeout und Watchdog-Langzeittest damit allein nicht bestätigt. Kein Foto/privates Gerätedetail im Repository.


## Paket B1 – FT8 als erster echter Remote-Decoder und größeres Audio-Waterfall-Fenster (27.12., 23:37–23:55 MEZ)

- [x] Andre hat ausdrücklich FT8 Nummer 1 gewünscht, mit vorhandener ATS-Auswertungs-/Bewertungsroutine 1:1, großen Ländern/Flaggen. #8 reale Abstimmung am Mini bestätigt. Screenshot mit 106 echten / 22 fehlenden FFT-Zeilen: steigerte maximalen Audio-FFT-Abruf von 12 auf 24 existierende Zeilen (12288 Hex-Zeichen, weiterhin unter der 16KiB JSON-Grenze). Keine neue FFT, ADC-Rate oder künstliche Zeile. App #9 akzeptiert beide Paketgrößen und stellt zeilenweise dar. Firmware #232 bisher am Gerät mit CONNECTED-Ansicht und FFT-Daten bestätigt.
- [x] FT8 darf nach bestehender Firmware-Routine WLAN behalten (für NTP); FT4 und andere Decoder behalten alle bestehenden Sperren. Neue Routen POST /app/ft8 (start/stop), GET /app/ft8.json und GET /app/ft8-waterfall.json nur mit bestehendem gültigem App-View-Token, lokalem Host/Origin/Authentifizierung. Start ist bewusst explizit, geräteseitig bestätigte aktuelle USB-Frequenz und echte im Firmware-Katalog enthaltene FT8-Vorwahl Voraussetzung. Keine automatische Wiederholung, kein Start beim Reconnect, keine Verdrängung eines lokalen Decoders. Original oder FFT gezielt auswählbar; bestehende Offline/Online-Settings bleiben erhalten. Online ohne bestätigtes UTC (FFT zusätzlich WLAN-Routerverbindung wie bisher) explizit abweisen, kein verzögerter Start im Hintergrund.
- [x] AppFtxSession separater begrenzter Request-/Owner-Zustand, 8s Ressourcen-Wartezeit, Verarbeitung im Hauptloop, nicht aus HTTP-Handler. Erst bestehende unabhängige Visualisierung und Netzwerkworker geordnet freigeben, bestehendes FT8-Preset und dessen Filter/BFO über tuneDecoderPreset, vorhandenen Decoderstart requestFtxDecoderSession(showDecoderUi=false) und bei Ende stopFtxDecoderSession verwenden. Die bisherigen geschützten Decoder-DSP/ADC/Sampling/AudioCapture/Slot-Klassen/Algorithmen und lokale Menüpipeline sind unverändert. Kein Eingriff in deren Zustand außerhalb der vorhandenen Schnittstellen. Remote-FT8 nimmt nur den bestehenden Radio-Eigentümerweg in Anspruch; keine Web-Tune/Scan-/Drittschnittstellen während pending/active. Lokaler Encoder, Stop-Befehl, Trennen oder Lease-Verlust stoppt nur den App-eigenen Decoder und kehrt zum vorherigen Layout zurück, Audio-Output-Restore wie bei lokalem Start. 160/240-MHz bestehende WLAN-Visualisierer-Regel auch bei Remote-FT8, keine globale Umstellung.
- [x] Ergebnisse werden aus exakt vorhandener FtxUiState-Ringhistorie veröffentlicht (max. 8 echte Messages, Rohtext, Slot-ID/echte UTC nur falls gültig, SNR, Audiofrequenz, Score, LDPC, Slot-Offset, Decoderzähler). Kein Re-Decoding oder erfundener Rapport. Länder über existente amberwaveCountryForCall-Funktion und öffentlich gemachten Wrapper derselben findCall-Auswahl der FT8-FFT-Ansicht; keine externe Datenbank/kein neuer Prefix-Algorithmus. Das erste im ATS ermittelte Rufzeichen ist nicht garantiert der Senderstandort; App kennzeichnet prefixbasierte Zuordnung. Kein erfundener Standort. 
- [x] Echter FFT-Decoder-Waterfall über bestehende copyWaterfall-API mit denselben maximal 96x160 Bins/Rows der Amberwave-FtxPresentation, Frequenzbereich 250–1750 Hz Audio, vorhandene Magnituden. Bounded Base64/JSON über lokale HTTP-Schnittstelle, höchstens eine Antwort/900ms, temporäre PSRAM-Puffer (15.360 + 20.481 Bytes), auf jedem Pfad automatisch freigegeben, kein zusätzlicher DSP/ADC-Pfad. Keine neue Ausgabe bei blockiertem Engine-Mutex oder fehlenden Messdaten. 
- [x] Host-Test für Remote-FT8-Request-Zustand, Timeout/Stop/kein Überschreiben aktiver Sitzung und auf 24 erhöhtes FFT-Fenster erweitert. Firmware statisch vorbereitet; keine Testausführung/Gerätefunktion behauptet. Main/Release 1.1 unberührt.
- [ ] Neue Dev-CI alle vier Sprach-BINs, passende App und realer FT8-Empfangstest. Zuerst 7074 kHz USB mit guter Antenne/korrektem UTC, FT8 Original oder FFT explizit starten, echte Ergebnisse/Flaggen und Waterfall mit vorhandenem Decoder vergleichen. App-Stop/Encoder/Trennen/WLAN-Verlust, Hintergrund und Ton-Restore prüfen; Watchdog- und SRAM/PSRAM-Beobachtung. Nicht mehr als den eigenen Decoder stoppen. Kein automatischer Flash. FT4/JS8/CW usw. separat, danach FT8-Querformat-Vollbild.


## B2 – Lautstärke während FT8 (28.12.2026)
- [x] #233 / App #10: Nutzer-Gerätetest FT8 ORIGINAL erfolgreich, echte Nachrichten (u. a. CQ und gerichtete Telegramme), null gemeldete Audio-Lücken. Kein Nachweis für jedes Präfix als tatsächlich sendende Station; UTC im Offline-Test unbestätigt.
- [x] App-Sitzungsinhaber darf ausschließlich bei aktivem Remote-FT8 einen einzelnen 0–63-Lautstärkewert per POST /app/ft8 action=volume anfordern. Request-ID / Completed-ID / Ergebnis im bestehenden Status. Hauptloop nutzt dieselbe vorhandene radio.setVolume-Operation wie das lokale FT8-Menü; keine Änderungen an Audio-Capture, DSP, Slot-Lebenszyklus oder Funkabstimmung. Stopp, Lease-Verlust und Decoderende verwerfen ausstehende Requests. Alle anderen Web-Radiobefehle bleiben während FT8 gesperrt.
- [x] Host-Test für Wertebereich, Single-Queue, Acknowledge, Stopp/Cancel ergänzt.
- [ ] Automatischen Dev-Build prüfen; Geräteprüfung bei aktiver FT8-Dekodierung und Pegeln z. B. 19 durchführen. Nutzer beobachtet besseren Empfang bei 19, Ursache nicht gesichert. Main unverändert.

- [x] #234 CI grün (alle vier Sprach-BINs und DBFM-Slotlimit verifiziert; DE 2.751.264 Bytes). Andre meldete am 28.12.2026 um 01:33 MEZ, dass #234 mit App #12 funktioniert. Das ist der Nutzer-Praxistest; separate Detailmessungen und Langzeittest bleiben offen.


## B3 – App-FT4 und Handy-UTC (28.12.2026)
- [x] Andre gab weitere Decoder-Anbindung frei, FT4 zuerst; seit Entfernen des App-Waterfalls meldet er keine weiteren Resets. Sporadischer lokaler AP-/Audio-Task-Watchdog separat offen. Kein Eingriff in geschützte Capture/DSP/Sampling-/Slot-Routinen.
- [x] POST /app/ft8 action=start optional mode=FT4 mit Original-Engine und gültiger tatsächlicher UTC. Nur App-Tokeninhaber, exakter FT4-Preset/USB, Ressourcenretirement, ein Decoder gleichzeitig. FT4 wird ausschließlich bei ausdrücklich angeforderter App-Sitzung trotz eingeschaltetem WLAN zugelassen; lokaler FT4-WLAN-aus-Guard bleibt Standard. Keine falsche wifiOff-Angabe, keine Änderungen an Slot- oder Capture-Verarbeitung. Bestehende FT8-Voreinstellung bleibt kompatibel. Status Mode/Capability/UTC/Router, vorhandene Ergebnisse und Volume-Queue, Display FT4 TO APP.
- [x] Nutzer wünscht Handy-UTC bei fehlender Uhrzeit. Authentifizierter lokaler App-Owner kann die bisher ungesetzte UTC via action=clock (13-stellige Unix-ms, 2023 bis 2100) nur bei inaktivem Decoder setzen, niemals im laufenden Slot. Millisekunden-Setter für System-UTC; TZ unverändert. Bestehende gültige UTC wird nicht überschrieben; SNTP bleibt unverändert. App prüft automatische Telefonzeit und RTT sowie Antwort, bei unsicherer Zeit kein Start und Hinweis auf Router/NTP. Keine externe Kommunikation hinzugefügt.
- [x] Host-Test für FT4-Queue und Engine-Beschränkung ergänzt. Bestehende FT4-Diagnosevektoren haben bekannte Fehler; erfolgreiche Kompilierung beweist keinen echten FT4-Empfang.
- [ ] CI und echter Gerätetest: AP-only mit zunächst fehlender UTC, bestätigte Zeit vom Handy, FT4 Empfang/Stop/Volume und Audio-Lücken, FT8 Regressionstest. Weitere Decoder geplant; nur nach Prüfung individueller WLAN-/Zeit-/Speichervoraussetzungen schrittweise verbinden. Main unverändert.


## JS8-NORMAL: Fernstart und echtes Chat-Protokoll (Dev-Paket, 28.12.2026)

- [x] JS8 über denselben exklusiven, zeitlich begrenzten App-Owner; ausschließlich bestätigte USB-Presets. Keine zweite Decoderinstanz. App-Auswahl NORMAL zunächst; übrige JS8-Modi lokal unverändert verfügbar.
- [x] Bestehender JS8-Controller/Worker, bestehende Abtastung und Slots. Nur die WLAN-Startbedingung erhält einen expliziten Fernsitzungsparameter; lokale Starts bleiben unverändert WLAN-aus. Remote-Vorbereitung lädt kein Wörterbuch aus dem Internet. Vorhandenes /js8.jsc wird wie bisher genutzt.
- [x] Keine Audio-/FFT-Daten, nur sechs echte Textzeilen mit monotoner Anzeige-ID, Audiofrequenz und Variante; Status von Vorbereitung, Empfang, Dekodierung, Wörterbuch, Fenstern und Lücken. Keine erfundenen FT8-SNR- oder Locatorfelder.
- [x] Stop/Lease-Verlust/lokaler Encoder fordert bestehende asynchrone JS8-Schließung an; Empfänger bleibt gesperrt bis Worker und Radio-Restore fertig sind. Lokaler Lautstärkewert wird wie bisher restauriert.
- [ ] Automatischer CI-Build und echter JS8-Empfang mit Hotspot, WLAN und Uhrzeit/offline, Dekoderwechsel, Abbruch während Vorbereitung, Lease-Verlust sowie WDT und Audio-Lücken prüfen. Keine pauschale WLAN-Freigabe der restlichen 6-kHz-Decoder oder Änderung von Capture/Sampling/DSP/Slot-Lifecycle.
- [ ] Nächste Pakete: Text-/Telemetrie-Decoder CW, RTTY, NAVTEX, PSK, Olivia/Contestia, HF-APRS, WSPR; danach Feld-Hell, SSTV, WEFAX. Einzelne WLAN-Schutzbedingungen und Speicherbedarf vor jeder Freigabe prüfen.


## Watchdog-Pause CW / RTTY / NAVTEX / WEFAX (28.12.2026)

- [x] Andre hat ausdrücklich ausschließlich die Absicherung der bestehenden Watchdog-Pause freigegeben.
- [x] In allen vier 6-kHz-Tasks bleibt die bisherige Ein-Tick-Pause nach einer halben Sekunde Samples bestehen. Zusätzlich erzwingt eine unabhängige monotone Zeitgrenze (500.000 µs seit der letzten Pause) dieselbe Pause, wenn Verspätungen den Sample-Index wiederholt zurücksetzen. Nur bei der tatsächlichen Pause wird die unabhängige Zeitmarke aktualisiert. Der vorhandene Verspätungs-Reset bleibt unverändert.
- [x] Kein Eingriff in Sample-Rate, ADC, DSP, Blockgröße, Decoder, Slot-Lifecycle, Priorität, CPU-Zuordnung, gemeinsame AudioCaptureService-Routine oder Watchdog-Konfiguration. Keine WLAN-Freigabe in diesem isolierten Paket. Normaler Sample-Count-Auslöser bleibt erhalten.
- [ ] Automatischen Dev-Build prüfen; Geräteprüfung unter realer WLAN-Last und Empfang, ohne zusätzliche FFT-Übertragung, insbesondere IDLE0-Watchdog und Text-/Bildqualität. Keine Garantie gegen andere Watchdog-Ursachen.
- [ ] Danach separate Remote-Anbindung der Decoder mit bestehenden Empfangsroutinen. Main unverändert.

## PSK31 / PSK63 / PSK125 (28.12.2026)
- [x] #237 automatischer CI-Build grün, alle vier Sprach-BINs und Prüfsummen verifiziert. Hardware-Watchdog-Test separat offen.
- [x] PSK-Modi über den bestehenden exklusiven App-Owner, nur Original und bestätigte USB-Presets, bestehendes Controller-/Service-Paar und dessen Resource-Retirement. Neue explizite Remote-WLAN-Zulassung nur in diesem Pfad; lokaler Standard bleibt WLAN-aus. Keine Audio-/DSP-/Sampling-/Slot-Änderung. Vorhandener PSK-Ton 1000 Hz, lokaler Decoder unverändert.
- [x] Anzeige des vorhandenen begrenzten Textausschnitts und tatsächlicher Pegel-/Lock-/Audiofrequenz-/Gap-Metadaten. Keine FT8-SNR- oder Telegramm-Simulation, keine FFT-Abfrage. Lautstärke mit bestehendem Restore; Stop/Lease-Verlust/Encoder wartet auf Worker-Retirement.
- [ ] Automatischer Dev-Build und echter PSK-Empfangstest mit passendem USB-Preset, Audio-Lücken, WLAN, Lautstärke/Stop, Rückkehr und Regression FT8/FT4/JS8. Tonwahl aus App als spätere gezielte Erweiterung; derzeit ursprünglicher 1000-Hz-Ton.

## Olivia / Contestia 8/250 remote RX
- [x] Existing mode-specific USB presets verified against confirmed actual Hz and mode; separate owner-only capability `remote_olivia`, no changes to local WLAN-off rule, no ADC/DSP/capture/slot changes.
- [x] Existing OliviaSession and service enter only after independent FFT/network workers retire. Local encoder / stop / lease loss retire both workers before releasing App owner; session-local volume restored. Existing 1500 Hz center unchanged.
- [x] Published cached text tail (384 chars), true quality/lock/error/gaps/overflows, no invented ADC or RF SNR, no spectrum export. Host request-state assertions extended.
- [ ] CI and physical tests: original/remote modes, actual RX, volume, stop, lease loss, PSK/JS8/FT8/FT4 regression and WDT. No hardware/build manually started.
- [ ] Optional remote tone control; pending HF APRS, WSPR, CW, RTTY, NAVTEX, Feld-Hell, SSTV, WEFAX.

## HF APRS 300 Bd and UTC-ready notice (Dev)
- [x] HF APRS remote capability and original three exact USB presets, explicit remote-only admission, existing radio owner/worker retirement, volume restore; no ADC/capture/DSP changes. Published latest CRC-validated packet with genuine sequence, CRC failures, ADC level, tone and gaps. No position inference or FFT. Snapshot polling may miss packets.
- [x] UTC OK popup (HH:MM UTC, 3.5 s, nonblocking) on first valid UTC transition, including App-Connected view; normal radio waits for splash/menu/WLAN/EiBi notice to clear. No assertion of NTP vs phone vs manual source; no change to clock rules or decoder execution.
- [x] Host session assertions for HF APRS exclusivity; no manual build or hardware test started.
- [ ] CI, radio-packet reception, UTC notice on NTP/phone/manual validity, cancel/volume/WiFi stability and FT8/4/JS8/PSK/Olivia regression. User reported correct UTC in Physics with firm WiFi; no FT4 decode confirmed.
- [ ] Remaining WSPR, CW, RTTY, NAVTEX, Feld-Hell, SSTV, WEFAX.

## WSPR remote (Dev)
- [x] Existing ten exact USB presets; explicit remote-only WLAN admission, UTC must be valid before start, local WLAN-off behaviour remains. Existing resource guards, owner lease, stop and session-local volume restore. No slot-lifecycle, sampling or DSP changes.
- [x] Export actual cached stage/countdown/receive progress/outcome/work/gaps/aborted and latest Type-1 result (call/grid/reported transmit dBm/quality/audio Hz/DT/sync/disagreements). No claimed RF SNR, no FFT and no spot uploads. App history deduplicates observed slots.
- [ ] CI and real-device WSPR timing/UTC/abort/lease/volume/regression; under WLAN the original engine may reject slots with audio gaps or UTC changes, never relax these checks. App #20 external Maven 429 remains uncompiled until next package passes.
- [ ] CW, RTTY, NAVTEX, Feld-Hell, SSTV, WEFAX remain open.

## CW and RTTY remote (Dev)
- [x] Actual nine CW and ten RTTY USB presets (45.45/50 baud from existing preset), owner-only WLAN exception, no modified ADC/sampling/DSP or watchdog logic beyond the previous #237 change. Retire independent FFT/network/capture resources before start; no spectrum export. Existing RTTY BFO auto and volume restoration unchanged.
- [x] Main-loop published Morse WPM/ADC/signal or RTTY baud/mark/space/polarity/ADC/signal with real bounded text. These existing services do not measure gap counts: `gaps_available=false`, app displays — instead of fabricated zero. No fake UTC requirement/SNR.
- [x] Extended host request-mode assertions; no manual build or hardware test started.
- [ ] CI, real RX, lease loss/local encoder/stop, BFO/volume restore, WLAN/watchdog and FT8/4/JS8/PSK/Olivia/APRS/WSPR regression.
- [ ] NAVTEX dedicated MF receiver, Feld-Hell, SSTV, WEFAX remain open.

## NAVTEX remote (Dev)
- [x] Add NAVTEX legacy mode 3, explicit remote-only WLAN admission, exact 489/517/4209 kHz USB dial whitelist for existing NAVTEX signal presets. MF uses the isolated NAVTEX tuner path; no widening of ordinary SSB controls. NAVTEX receiver captures pre-session state and restores on stop/lease loss/local encoder, retains owner until retirement. No change to DSP, sample loop, timing/pause or shared ADC.
- [x] Publish only existing 512-character cache and actual SITOR-B signal/sync, inverted polarity, B1/B2/B3B4 and open status after preset application. No FFT, no inferred station location, no fabricated SNR/gaps. Session-local volume and existing recovery path.
- [x] #242 and app #22 CI passed (four image digests, signed APK, permissions); no physical CW/RTTY test yet. Added exact NAVTEX request host assertions, no manual build started.
- [ ] CI, device starts for all three dials, actual messages and header/volume, stop while starting, restoration (including MF to FM/HF), AP-only stability and regression.
- [ ] Remaining Feld-Hell, SSTV and WEFAX image/raster export without FFT.

## Feld-Hell remote (Dev)
- [x] #243 NAVTEX and #23 app CI verified (all 4 image digests, signed APK, existing permissions); hardware tests open.
- [x] Feld-Hell mode 4 uses the 14 exact existing USB presets, verified dial, existing tuning and session controller, remote-only WLAN admission and existing cooperative retirement and session-local volume. No modification of sampling, decoder, gap detection or DSP.
- [x] Export the main-loop published rolling raster (144 columns max, 14 bottom-first ink bytes and one explicit discontinuity byte per column). Bounded hexadecimal chunks, max 4320 characters, no extra FFT/capture/raster allocation. Actual signal, level, center, pause and existing gap counter. Receiver data not text/OCR.
- [x] Host session mode checks; no manual build or hardware test started.
- [ ] CI, live Feld-Hell reception, local encoder/lease loss and stop/volume, expected gaps with WLAN, memory and regression tests.
- [ ] Remaining SSTV Robot36/Martin M1 and WEFAX image export.

## SSTV Robot36 / Martin M1 (Dev #245)
- [x] Exact seven existing presets (four LSB, three USB); remote Robot36 `SSTV`, Martin M1 `SSTV_M1`. Explicit app-owner-only WLAN admission, original dedicated receiver, sample timing/decoder/gap handling unchanged.
- [x] Existing stop/lease/encoder retirement and volume restoration; no FFT. Status exposes actual row count, generation, mode, state, offset and gaps. `GET /app/sstv-row.json?generation=N&row=N`: owner/auth, complete generation only; max four RGB565 rows, bounded row buffer; no extra image allocation, no file access. Generation mismatch/lock failure rejects transfer, not fake pixels.
- [ ] CI and actual reception/transfer/volume/stop/lease-loss tests on Mini. Existing WLAN timing may produce partial images; no claim of hardware success.

## WEFAX (Dev #246)
- [x] All 16 exact existing USB dials including fractional BFO. Existing WEFAX receiver (IOC 576, 120 LPM, 904 gray pixels per row) with explicit app-only WLAN admission, original sampling, DSP, 6-kHz worker and #237 safeguard unchanged. Existing manual image start/end via owner-guarded explicit commands, volume/lease/stop/restore.
- [x] Published actual state, revision, current image start, retained bounds, dropped raster rows, offset and slant. No audio-gap count claimed. Only stopped image snapshot; can contain partial/truncated reception. Eight actual gray rows per read, revision/bounds/current stopped state checked under existing nonblocking lock; no additional whole image or new storage writes at Mini. Avoid stale/mixed rows. App validates and stores PNG locally on request.
- [ ] CI, real device reception, manual/automatic completion, WLAN stability, truncation, download, stop/lease and volume tests. No CI or host tests imply RF acceptance.

### Decoder integration handoff
- [x] Code integration on Dev: FT8 Original/FFT, FT4 Original, JS8 NORMAL, PSK31/63/125, Olivia/Contestia 8/250, HF APRS, WSPR, CW, RTTY, NAVTEX, Feld-Hell, SSTV Robot36/Martin M1, WEFAX. Firmware still owns all actual demodulation/decoding; app does not fetch live FFT/waterfall.
- [ ] Final CI release verification and hardware acceptance. Test reconnect, stop and lease with no unintended decoder restart; all decoded records/rasters must originate from Mini. No claim that all modes have been heard on the physical user's antenna. FT4 transfer/receive and intermittent watchdog symptoms remain unconfirmed. Verify final firmware + app pair, not every intermediate preview.
