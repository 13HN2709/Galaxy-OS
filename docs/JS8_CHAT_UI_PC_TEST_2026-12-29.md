# JS8-Chat: isolierter PC-Ausgabetest auf Build #247

**29.12.2026 · Getesteter Firmware-Commit:** `9a9f0c642e100ca87cf4e0615454cda1c6376f03`

- [x] #247 Workflow [52402618374](https://github.com/firetvstick2k2-afk/Galaxy-OS/actions/runs/52402618374), Job 162094636998 vollständig success. Pflichtschritt JS8 protokolliert ausdrücklich "JS8 chat presentation tests passed". Vier verifizierte App-only-BINs und SHA256SUMS: DE 2772896, EN 2752464, IT 2772720, RU 2795360 Byte, alle unter 3670016 Byte. Main blieb `f54f782ce1dec21671e449762841ea13ab593b6e`.
- [x] Am ATS Mini wurde ein UTC-OK-Popup mit korrektem Zeitversatz gesehen; JS8 NORMAL auf 7078 kHz zeigt JSC bereit und Dekodiervorgang bei 0 Frames. Das ist kein nachgewiesener JS8-Empfang.
- [x] Zusätzlicher lokaler Test auf demselben Quellstand: `Js8Ui::draw` und `LocaleFont::drawFit` tatsächlich als C++ ausgeführt, die unveränderten UI-/Mode-/Preset-/Lokalisierungsheader vorab per Git-Blob-SHA und Bytezahl abgeglichen. Kleine Host-Stubs stellen nur den View/Snapshot, abstrakte Canvas-Operationen und **synthetische** Fontmetriken bereit; keine Firmwarekompilierung, keine tatsächliche LovyanGFX-Displayausgabe, kein Audio, kein Funkgerät. 
- [x] In DE, EN, IT und RU gleicher Test: leere History, drei kurze getrennte Blöcke in der richtigen Reihenfolge, sechs unabhängige 255-Byte-ASCII-Nachrichten über exakt 24 Seiten (alle 1530 Bytes vollständig und unverändert aus den tatsächlichen Text-Zeichenoperationen zusammengesetzt); UTF-8-Kurztest, ungültiger Scrollindex und Bounds-Prüfung aller Mock-Text-/Rechteckoperationen innerhalb 320×170. Alle vier PASS. Die künstlichen Beispieltexte sind kein Empfangsnachweis. Die vorhandenen fünf Moduslabels wurden in der synthetischen AUTO-History verwendet. Zusätzlich isolierter `js8_chat_presentation_host_test.cpp` erneut lokal PASS.
- [x] Reproduzierbare Host-Hilfe außerhalb des Firmware-CI-Pfadfilters: `tools/js8_chat_ui_pc_test.py`. Verwendet die echten aktuellen UI-/Locale-Header, keine Netzwerkdownloads und keine Hardware. Keine Änderung der Firmware, DSP-/Audio-/Watchdog- oder Flashpartitionen.

```sh
python3 tools/js8_chat_ui_pc_test.py
# optional zeichnerische Text-Trace-Dateien der simulierten Ansichten:
python3 tools/js8_chat_ui_pc_test.py --preview-dir /tmp/js8-chat-preview
```

**Offen:** tatsächliche Fontmetriken, Darstellung der Chatblöcke am physischen LCD und Empfang realer JS8-Signale. Sichere mehrteilige Nachrichten-Zusammensetzung und lokales Log sind separate spätere Pakete. Keine echte RF-Funktion nur aus den PC-Tests ableiten.
