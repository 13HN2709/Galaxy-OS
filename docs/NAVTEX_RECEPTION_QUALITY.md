# NAVTEX – Empfangsqualität und Decoderampel (30.12.2026)

## Echtes Gerät, Befund

- Nutzer testete gegen 22:50 MEZ öffentliches DWD-NAVTEX auf 490 kHz (USB-Dial 489 kHz) mit kurzer Teleskopantenne und störender Umgebung/LED-Netzteilen; ein paar Meter Ortswechsel machte ein hörbares Signal möglich.
- Foto: SIGNAL SITOR-B / 100 Bd, TXT 000, WARTE AUF NAVTEX, voller Balken; danach Rauschen. Keine bestätigte Dekodierung oder sichere Stationserkennung. Signalbalken war bisher binär `v.signal?500:0`; „SIGNAL“ bedeutet, dass der vorhandene FSK-Tonpaarsucher gelockt hat, nicht dass ein SITOR-B-Frame gelesen wurde. `v.frequency` ist bereits kHz; Ausgabe 0.489 kHz war reine falsche Formatierung.
- Nutzer möchte eine fein abgestufte Anzeige und Ampel, insbesondere zur Antennenposition. Kein kalibriertes S-Meter behaupten, keine Änderung der HF-Abstimmung oder Dekodierentscheidungen.

## Änderung auf Dev

- Vorhandene spektrale Tonpaar-Suche in RTTY-Demodulator wird **nur beobachtet**: `min(a,b)/noise` der vom bestehenden Suchalgorithmus ausgewählten beiden Kandidatentonleistungen und des vorhandenen spektralen Rauschschätzers. Vor der unveränderten Lock-Prüfung speichern, damit auch unterhalb der Lock-Grenze eine Verbesserung sichtbar wird. Kein zusätzlicher FFT, keine Änderung der Suche, Töne, Schwellen, Framing, ADC, DSP-Entscheidungen oder Audio. Shared-Rtty-Telemetrie ändert keine RTTY-Anzeige oder -Decodierung.
- NAVTEX-Service liest das Ergebnis unter dem bereits vorhandenen Mutex alle 100 ms. `Q` ist eine relative Anzeige 0–100: 0 bei Verhältnis ≤1, 50 bei 10, 100 bei ≥100 (logarithmische Skala 0–20 dB geschätztes **lokales FFT-Tonleistungs-/Rausch-Verhältnis**, nicht kalibriertes HF-SNR/S-Wert oder Wahrscheinlichkeit eines perfekten Textes). Ein hoher Wert kann auch Störungen darstellen.
- LED rot: kein frischer Ton-Lock; gelb: Tonpaar erkannt, noch keine gültige SITOR-B-Ausrichtung; grün: Ton-Lock UND echte vorhandene Protokollsynchronisation. `TXT` ist weiterhin Zeichenzähler, Grün garantiert keinen fehlerfreien Text. Bei ausbleibendem Block >500ms kein live grün und Q --; kein Eingriff in Aufnahmetakt oder eigentliche Sync-Logik. Neustart/Reset setzt Beobachtung zurück.
- NAVTEX-Zeile 34–45 px separat: Status-LED links, cyanfarbener proportionaler Balken, Q-Prozent rechts; bestehende Text-/Menüfläche bleibt. Dial in ganzzahligen kHz (489 kHz statt 0.489 kHz). Code gilt für DE/EN/IT/RU, universelle Q-/kHz-Beschriftung. FT8/FT4 und alle übrigen Decoder-Oberflächen bleiben unverändert.
- CI-Hosttest prüft Prozentgrenzen, monotone Skala, relativen Wert aus echter synthetischer Tonpaar-Suche, LED-Kombinationen und Alter/Timer-Wrap. Keine manuelle Ausführung. Vier Sprach-BINs und echte Sicht-/Empfangsprüfung nach CI offen.

## Andere Decoder – geprüfte Prioritäten (nur Audit in diesem Paket)

Nutzer wünscht, andere Decoder außer FT8/FT4 ebenfalls auf sinnvolle Empfangshilfe zu prüfen. Aus den vorhandenen Service/UI-Statuswerten, nicht aus hypothetischen SNR-Werten:

| Modus | Aktueller beobachteter Zustand | Sinnvolle Anzeige / Grenze |
|---|---|---|
| CW | Audiolevel, optionales Spektrum, Tonstatus, WPM, Text; kein CRC oder Protokoll-Lock. Nutzer hat Probleme mit Tonhöhe und einzelnen falschen E durch kurze Impulse. | **Nächster Fokus.** Relative Ton-/Rauschqualität, tatsächlich gemessene Tonschwerpunktsfrequenz/Abweichung zum Ziel, gelb Kandidat, erst plausibles Morse-Zeitmuster als grün „Timing erkannt“ (keine Garantie richtiger Zeichen). Keine automatischen Tuning-/Filter-/Schwellenänderungen ohne separate Abstimmung. |
| RTTY | Binärer Balken (wie NAVTEX), optionale FFT, Mark/Space-Frequenzen, Baud/Polarität, Ton-Lock und Text. | Sehr sinnvoll: beobachteter Q-Wert der gleichen Tonpaarsuche, gelb Lock, grün nur glaubwürdige frische Start-/Stop-Rahmen. Kein CRC: nie „fehlerfrei“. FFT als eigenes UI beibehalten. |
| PSK31/63/125 | Level, Frequenzfehler, Lock, Text. | Gelb Träger/Lock, grün konsistentes Timing und gültige Varicode-Zeichen, Q nicht bloß Lautstärke. |
| Olivia/Contestia | Vorhandene Walsh-Peak/Noise-RMS-Quality, Lock, Frequenzfehler, Überläufe. | Sehr geeignet: vorhandenes echtes relatives Maß, gelb Signal/Lock, grün stabile Dekodierung; kein RF-SNR. |
| HF-APRS | Pegel/Signal, gültige Frames und CRC-Fehler. | Ampel mit gelb Träger, grün frisches CRC-gültiges Paket; kein Dauergrün von altem Frame. |
| JS8 | UTC/Offline-Lock, Fensterfortschritt, bestätigte Frames, Drop/Error; JSC-Dictionary separat. | Slot-Fortschritt nicht als Qualität tarnen, UTC separat. Grün bei frischem gültigem Frame, gelb Synchronisierung/Empfang, Positionierungs-Q nur aus echten Messwerten. Kein FT8/FT4-Eingriff. |
| WSPR | Slot/Countdown/Analyse, Decode/NoDecode/Gap, im bestätigten Ergebnis Q. | 120-s-Fortschritt nicht Pegel. Grün frischer gültiger Decode, gelb Aufnahme; Echtzeit-Q nur aus unabhängiger Messung. |
| SSTV Robot36/Martin | VIS/Empfang/Bildzeilen/partial/complete/Offset. | gelb VIS-Suche, grün echte Empfangszeilen/Sync; Fortschritt getrennt. |
| WEFAX | START/PHASING/IMAGE, Zeilen/Offset/ppm, man. Start Here. | Statusampel aus tatsächlich automatisch erkanntem Start/Phasing/Zeilen, manuelles Starten nicht als beweiskräftigen Lock behandeln; Q separat. |
| Feld-Hell | Aktivität und Raster, kein Zeichen-CRC/harte Synchronisation. | Signal-/Rasteraktivität sinnvoll; keine angeblich fehlerfreie Zeichendekodierung anzeigen. |
| MFSK16/32 TEST | Frische Daten, Center-/Symbolsuche, Quality-Gate, Receiving, Picture Paused. | Bestehende Qualitätsschranke als ehrlich beschriftete Synchronisationsampel möglich; kein bestätigter Nachrichtendecode aus bloßem Lock, Testmodus bleibt. |

FT8 ORIGINAL/FFT und FT4 ausdrücklich ausgenommen. Priorität nach Nutzerwunsch CW, danach RTTY und Olivia/Contestia, dann APRS/PSK; slot- und bildbasierte Modi gezielt separat prüfen. Diese Liste enthält keine Änderungen der anderen Decoder.

## Nächster Gerätetest

Bei trockenem Wetter, öffentliche NAVTEX-Aussendung, stabile Frequenz. Q beim Ortswechsel beobachten; rot bei nicht gelocktem/no fresh, gelb wenn passendes Tonpaar, grün bei SITOR-B-Sync, TXT beim tatsächlichen Text. Vergleich mit Störgeräuschen/anderer Station, ggf. kurze vom Nutzer bereitgestellte rechtegeklärte WAV. Bei ausbleibendem Text nicht als erfolgreich markieren. CW-Tonlagen separat untersuchen.

Main/Tag v1.2 unverändert. Kein manuell ausgelöster Build/Flash/Test.

## 31.12.2026 – erster realer NAVTEX-Klartext

- [x] 22:50 MEZ laut offiziellem DWD-Sendeplan deutsch auf 490 kHz (USB-Dial 489 kHz), Station L geplant: https://www.dwd.de/DE/fachnutzer/schifffahrt/service/dauerbrenner_072025_barrierearm.pdf?__blob=publicationFile&v=1#page=3 . Tatsächlicher Empfang am ATS Mini von André um 22:51 MEZ durch zwei Gerätefotos nachgewiesen; keine Simulation und kein PC-Test.
- [x] Anzeige 489 kHz, SIGNAL SITOR-B, 100 Bd, TXT 100/Q 100 %; danach TXT 212/Q 97 %. Verständlicher deutscher Text (u. a. „NAUT. WARN.“, „NOERDLICH OFFSHORE“, „WINDPARK“, „DEUTSCHE BUCHT“). Einzelne falsche Zeichen bzw. Sternchen; die erste echte NAVTEX-Dekodierung ist damit bestätigt, nicht als fehlerfreier kompletter Datensatz oder verifizierte vollständige Stationskennung bewerten. Station L entspricht Sendeplan, kein Header-Nachweis im Foto.
- [x] André meldet hohe relative Q-Anzeige, aber gelbe LED und akustisch nicht sehr klares Signal. Im aktuellen Dev-Code überprüft: `NavtexQuality::reception(fresh,tonePair,sync)` unterscheidet aktiven Tonpaar-Lock (gelb) von aktueller SITOR-B-Ausrichtung (grün). `Q` ist logarithmisches Verhältnis der schwächeren Kandidatentonleistung zum geschätzten lokalen FFT-Rauschen, kein gemessener absoluter RF-SNR oder Prozent fehlerfreier Zeichen. Der Balken ist absichtlich cyan, LED separat. Der TXT-Zähler zeigt bereits ausgegebenen Text; bei Bildaufnahme gelb kann zwischenzeitliche Synchronisation/erneutes Verlieren vorliegen. Nichts an DSP, Sync-Entscheidung, Anzeige oder Schwellen geändert.
- [ ] Optional nächste gezielte Qualitätsprüfung auf ausdrücklichen Nutzerwunsch: längere stabile Aufnahme, Position/Antennenvergleich, Ton-Ausrichtung, Dauer grün vs gelb und mögliche erneute Sync-Verluste; vollständigen Nachrichtenkopf/Ende und Textfehler protokollieren. Kein regelmäßiger NAVTEX-Funkwecker mehr erforderlich, weil grundsätzlicher echter Empfang bestätigt. Weitere offene Decoder separat.

Dokumentationsstand auf Dev `93fb96c7775a6137995f11e8e202be9e68ce8f2b`, Main `e2b67a188cde67489ad45ece8d5723f8b4a0bd9f` unverändert; keine manuell gestartete CI, keine Binär-/Firmwareänderung.

### Bestätigung 22:53–22:54 MEZ
- [x] Drittes Foto 22:53:39: `SYNC SITOR-B`, 489 kHz, 100 Bd, Q 100 %, TXT 357, klarer Seewettertext. Damit auch tatsächliche Protokollsynchronisation und nicht nur Tonpaar-Lock am Gerät bestätigt.
- [x] Viertes Foto 22:54:24: weiterhin verständlicher Wettertext, TXT 512 (maximaler laufender Textpuffer); alte Zeichen werden bei weiterer Ausgabe überschrieben. André bestätigt um 22:54:51 ausdrücklich funktionierenden Realempfang trotz akustisch nicht glasklarem Signal und weiterer Zeichenfehler. Keine Behauptung vollständiger fehlerfreier Nachricht oder absoluter Signalpegel.
- [ ] Neue Idee nach Andrés Frage: NAVTEX-TXT-Logfunktion. Der bestehende Service besitzt nur einen 512-Zeichen-Ringspeicher, keine persistente Empfangsprotokollierung. André bestätigt am 31.12.2026 22:58 MEZ: in die To-do-Liste, vorerst nur Dokumentation; Gecko hat Vorrang. Vor späterer Umsetzung sichere Speicher-/Lebenszyklusstrategie klären: keine Flash-Schreibvorgänge im ADC-/DSP-Pfad, begrenzte nichtblockierende Queue und getrennte persistente Ausgabe, echte Lücken kennzeichnen, keine erfundenen Korrekturen, keine automatische Löschung fremder Dateien und bestehende Flash-Reserve respektieren. DSP/Sync aktuell unverändert.

- [x] Beobachtung am Ende der Sendung (22:57 MEZ): bei seiner heutigen Empfangslage begann verständlicher Text ungefähr oberhalb Q 90 %, bei Q 80 % noch nicht zuverlässig. Q ist ein ganzzahliger relativer Prozentwert (keine 0,8 %); diese empirische Beobachtung ist keine fest verdrahtete Dekodierschwelle und nicht als allgemeingültiger Grenzwert zu übernehmen. README-Funktionsübersicht in allen vier Sprachen als live getestet markiert; TXT-Log bleibt geplant.
