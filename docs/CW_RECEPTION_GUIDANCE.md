# CW – Tonlagen- und Empfangshilfe (30.12.2026)

## Nutzerbefund

Der Nutzer hört klares Morse/CW, sieht aber im CW-Decoder überwiegend einzelne E. Ein E steht für einen einzelnen Dit; das kann ein echtes E oder ein kurzer als Dit klassifizierter Impuls sein. Keine tatsächliche Ursache bewiesen, da keine Referenzaufnahme vorliegt. Vorhandener Goertzel-Tonsucher sucht zwischen 400 und 1000 Hz, Startpitch 700 Hz. `pitchHz()` war intern bereits verfügbar, aber nicht angezeigt. Bestehende Levelanzeige misst breitbandige Audioabweichung, nicht tatsächliche Nutztonqualität.

## Dev-Paket

- Aus vorhandener spektraler Suche wird ausschließlich das Verhältnis des stärksten Tonkandidaten zur schon vorhandenen Rauschleistungs-Schätzung beobachtet, auch vor eigentlichem Tonsynchronisationslock. Q ist ein relativer 0–100-Index (logarithmisch für Verhältnis 1..100), kein kalibriertes SNR/S-Wert. Keine Änderung von Suche, Hysterese, Frequenzgrenzen, Mark-/Pausenentscheidungen oder Morse-Ausgabe.
- Tatsächlich intern gelockte Tonlage in Hz (ohne Lock -- Hz), WPM und zuletzt akzeptierte Marklänge M / vorangegangene Pause P in ms, keine erfundenen Standardwerte. FT8/FT4 und andere UIs unverändert. Frequenzformat MHz korrekt; BFO-Menü und vorhandenes optionale Spektrum erhalten, Q und LED auch im Spektrummodus im Header, Q-Balken nur bei ausgeschaltetem Spektrum.
- LED rot: keine frischen Blöcke/Ton-Lock; gelb: Ton gefunden; grün: Ton-Lock plus frische akzeptierte Impulse und konservative plausible gemischte Punkt-/Strich-Zeiten (≥5 gespeicherte Markwerte, mindestens zwei Dits und ein Dah, ≥80% in plausiblen Zeitfenstern, ≥3 frische akzeptierte Marks seit Beobachtungsreset, letzte ≤2,5 s). Reine einzelne E/Dits reichen nicht für grün. CW hat keine CRC, daher bedeutet Grün ausdrücklich nur „Timing plausibel“, nicht sicher korrekt dekodierten Text. Bei BFO-Drehung nur Anzeigevertrauen zurücksetzen – kein zusätzliches Zurücksetzen des Decoders, keine Tuner-/Audio-Änderung. Blockalter >500 ms zeigt keinen Live-Lock. Textausgabe bleibt identisch, keine Filterung echter E oder erfundener Zeichen.
- Hosttest vorbereitet: monotone Qualität, reine Dits vs. plausible Mischung, Statusampel, echte vorhandene Tonsuche an synthetischem 700-Hz-Ton, fehlende Morse-Timing-Evidenz beim Dauerton, Zeitfrische/Rollover; kein manuell gestarteter Build/Test. Automatische CI und vier Sprach-BINs prüfen.

## Gerätetest

Bei öffentlichen CW-Sendungen BFO vorsichtig so einstellen, dass ein klarer Ton (z. B. ca. 700 Hz) im 400–1000-Hz-Suchfenster liegt. Ortswechsel/Q beobachten. Tonlage, M/P und WPM mit tatsächlich hörbaren Punkten/Strichen vergleichen; wenn weiterhin E-Salat bei gelbem oder grünem Status, Foto/kurze erlaubte Empfangsaufnahme mit Uhrzeit/Frequenz/Modulation/Tonhöhe erbeten. Erst danach konkrete DSP-Korrektur und unabhängige Referenzprüfung. Main/Release 1.2 unverändert.
