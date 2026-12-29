# MFSK RX – isolierter Entwicklungsplan

29.12.2026 · Ausgangscommit `9777c32f308e5f3f4092751c2e38a41fe66a7a20`. Reiner Empfang, keine Hardwaremodifikation, kein TX, Main und DBFM-Slotgrenzen unverändert. Ziel zuerst MFSK32-Text für öffentlich ausgestrahlte Kurzwellen-Radiogramme; MFSK16/64, Bilder und weitere Varianten getrennt qualifizieren.

## Technische Quellen und Grenzen

- [Fldigi MFSK-Handbuch](https://www.w1hkj.org/FldigiHelp/mfsk_page.html), [Modustabelle](https://www.w1hkj.org/FldigiHelp/mode_table_page.html) und [ARRL MFSK-Protokollspezifikation](https://www.arrl.org/mfsk-spec): 16-FSK, Gray-kodierte Tonlabels, FEC R=1/2 K=7, diagonal-interleaved Varicode. Keine Übernahme von GPL-Implementierung.
- Parametervergleich lesend mit w1hkj/fldigi, [Stand 61b97f4](https://github.com/w1hkj/fldigi/tree/61b97f4133c488063f3de1795c894d22d5032e8a), `src/mfsk/mfsk.cxx` Blob `0dcfe28da5e64723b3364ddde218c3790e989568`: 16 Töne, 8000-Hz-Referenzrate, Symbollängen 512/256/128 für MFSK16/32/64, Interleaver-Tiefe 10. Projekt GPL-3.0; nur faktische Protokollparameter betrachtet, keine Codeübernahme. Die hier implementierte Tonbank ist unabhängig nach Goertzel-Formel erstellt.
- 16/32/64: 15,625 / 31,25 / 62,5 Baud, Tonabstand gleich Symbolrate, 16 Töne; MFSK32 nicht mit 8-Ton-MFSK31 verwechseln. 4 kHz Rate ergibt 256/128/64 Samples; bei 6 kHz 384/192/96. 1500 Hz Mitte für MFSK64 bei 4 kHz liegt zu nah an Nyquist, daher der neue Kern für diesen Fall bewusst konservativ auf 6 kHz vorgesehen. Der existierende 4-/6-kHz-Audiopfad wurde **nicht** verändert.
- [Programmhinweise des Radiogram-Autors](https://4sqrp.groups.io/g/DigitalFM/topic/shortwave_radiogram_23_30/118980182) zeigen MFSK32-Text und MFSK64-Bilder als konkrete Anwendung; aktuelle Sendetermine und Empfangbarkeit separat verifizieren.

## Paket 1 – Tonmetriken für exakte, bereits ausgerichtete Symbole

- [x] Eigenständiger `MfskToneBank.h`: feste Goertzel-Tonbank, DC-Entfernung, Gray-Demap auf vier MSB-first weiche Metriken. 4/6 kHz auswählbar, Tonbereich mit DC-/Nyquist-Schutz. Kein Heap, kein Worker, keine Änderung an bestehendem Capture/DSP/FEC/Scan/Decoder. 72 Byte Eigenzustand im x86_64-Host-Build (kein ESP32-Link- oder Stack-Messwert). Stille/konstante Eingabe und ungültige Daten werden abgelehnt; gleich starke Töne sind nicht dominant. Einzelton-Dominanz ist **keine MFSK-Modusidentifikation**, keine FEC-Gültigkeit, kein Text und kein kalibrierter SNR.
- [x] Lokal g++ C++17 -O2 -Wall -Wextra -Werror -pedantic erfolgreich: 192 exakt generierte reine Tonvektoren (alle 16 Symbole x vier Phasen x drei Modi), 384 zusätzliche unabhängige Sinusvektoren mit DC, Amplitudenvariation, Rauschen und positiver/negativer Frequenzverschiebung von 12% Tonabstand. Beide Gruppen verlangen korrektes Gray-Wort und alle vier Bit-Vorzeichen; Null-/DC-/Zweiliniensignal, ungültige Konfiguration/Eingang und Center-Wechsel separat geprüft. MFSK16/32 bei 4000, MFSK64 bei 6000 Hz. Diese synthetischen Testsignale sind keine realen Funkmitschnitte oder vollständigen Nachrichtensignale.
- [x] Host-Testschritt in bestehendem automatischen Dev-CI ergänzt. Der neue Header wird noch von keinem Firmware-Produktionspfad verwendet. Manuell kein GitHub-Run gestartet.
- [ ] Automatischen CI-Build verifizieren; keine neue auswählbare Gerätefunktion.

## Weitere isolierte Pakete

1. [ ] Kontinuierliche Symbol-/Frequenzakquisition und begrenzte Tonverfolgung ohne neue dauerhafte Puffer; kein falscher Lock bei Stille, Trägern, impulsiven Störungen oder konkurrierenden Betriebsarten.
2. [ ] Protokollgenauer Zeit-Deinterleaver und FEC-Viterbi, selbstständige Bitreihenfolge- und Varicode-Prüfung mit unabhängig erstellten, vollständigen kompatiblen Nachrichtenvektoren. FEC-Metrik, echte Zeichenabgrenzung, Abbruch/Reset; keine erfundenen Nachrichten.
3. [ ] Authentische Aufnahmen mit klarer Nutzungsgrundlage (MFSK32 und 16/64 jeweils separat) gegen die Host-Pipeline prüfen; reale Erfassungs- und Schwachsignalgrenzen dokumentieren.
4. [ ] Erst danach exklusive Receiver-Session, bedarfsgesteuerter Worker und bestehende ADC-Pfade ohne gemeinsame Capture-/Timing-Änderung. RAM/PSRAM, Stack, Watchdog, Unterbrechungen und Wechsel messen; Einstellungen, vier Sprachen, Frequenzvorgaben.
5. [ ] Reine Textanzeige und Benutzer-Hardwaretest; digitale Bildübertragung erst getrennt, wenn Protokoll, Puffergröße und Speicherbudget nachgewiesen sind. Kein vorzeitiger TX oder automatische Veröffentlichung empfangener Texte.
