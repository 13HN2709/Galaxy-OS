[🇩🇪 Deutsch](https://github.com/13HN2709/Galaxy-OS/blob/main/README.md) · [🇬🇧 English](https://github.com/13HN2709/Galaxy-OS/blob/main/README.en.md) · [🇮🇹 Italiano](https://github.com/13HN2709/Galaxy-OS/blob/main/README.it.md) · [🇷🇺 Русский](https://github.com/13HN2709/Galaxy-OS/blob/main/README.ru.md)

## ⚠️ IMPORTANT: READ BEFORE FLASHING!

> [!WARNING]
> **Galaxy OS is optimized for the GNBD DualBoot Firmware Manager (DBFM). Install only as an app BIN into a suitable DBFM app slot. Other flashing methods are explicitly without guarantee.** Back up the entire flash and keep a working fallback slot. Do not overwrite bootloaders, partition tables or recovery data.
>
> **[Full DBFM installation guide](#dbfm-installation)**

<div align="center">

<img src="firmware/galaxy-os/assets/splash.png" alt="Galaxy OS splash screen" width="360">

# Galaxy OS 1.2

**The whole world of radio reception in a small device.**

**Independent firmware developed from the ground up** for the ATS Mini V4 with ESP32-S3 and SI4732/4735.

[![Version](https://img.shields.io/badge/Version-1.2-269C5B)](https://github.com/13HN2709/Galaxy-OS/releases/tag/v1.2)
[![Platform](https://img.shields.io/badge/Platform-ESP32--S3-202A44)](docs/HARDWARE_INVENTORY.md)
[![CI](https://github.com/13HN2709/Galaxy-OS/actions/workflows/galaxy-os-first-compile.yml/badge.svg?branch=dev%2Ffirst-build-preparation)](https://github.com/13HN2709/Galaxy-OS/actions/workflows/galaxy-os-first-compile.yml)

[**Firmware downloads**](https://github.com/13HN2709/Galaxy-OS/releases) · [**Features**](#what-can-galaxy-os-do) · [**Development**](#behind-the-scenes) · [**Acknowledgements**](#acknowledgements)

**Galaxy OS 1.2:** [Four language BINs DE · EN · IT · RU and checksums](https://github.com/13HN2709/Galaxy-OS/releases/tag/v1.2). First official release in the new repository. Historical [version 1.0](https://github.com/firetvstick2k2-afk/Galaxy-OS/releases/tag/v1.0) and [version 1.1](https://github.com/firetvstick2k2-afk/Galaxy-OS/releases/tag/v1.1) remain available in the original repository.

**New in 1.2:** the development state through the former build #272, including frequency display, decoder text and companion app improvements. MFSK16/MFSK32 are explicitly TEST modes; real reception and stability tests remain pending. MFSK64 is not enabled.

**JS8 CALL:** Compressed text requires a separate dictionary: [Download js8.jsc](https://raw.githubusercontent.com/13HN2709/Galaxy-OS/e018588e3529f01b21a5c37520c01b66d04e7d93/assets/js8/js8.jsc) · [LittleFS instructions](#js8-littlefs).

</div>

---

> **Language editions:** The four separate BINs offer identical functionality with the necessary fonts for each language. Select exactly one language. [Localization plan](docs/LOCALIZATION_PLAN.md).

## Welcome to Galaxy OS

Whether you listen to FM music, distant shortwave broadcasters, your first Morse characters or weather fax images from the airwaves, Galaxy OS turns the compact ATS Mini into a versatile portable **radio receiver**.

Our goal is an attractive, clear interface with large digits, a choice of designs and powerful reception tools. Everything can be operated directly on the radio. Additional functions are available through a web interface served by the device itself.

### From the first line to a complete system

**Galaxy OS was developed from scratch as an independent firmware project.** Instead of starting from an existing firmware fork, we created a new repository, our own architecture and modular system framework with a clear goal: a stable, extendable radio receiver.

The foundation came first: hardware integration, reception logic, controls, display, settings management and careful use of memory and background tasks. Once that foundation was built and had passed initial stability tests on a real ATS Mini, we extended it step by step.

The second phase added digital decoders, reception tools, the web interface and additional layouts. Some components were developed specifically for Galaxy OS; others were selectively adapted from established community projects and integrated into our architecture. Overall stability remained the priority for each addition.

Galaxy OS combines its own system foundation with the valuable work and ideas of the amateur radio and open-source communities.

## What can Galaxy OS do?

### 📻 Radio reception

- **FM (VHF):** selectable European, US, Japanese and Full VHF reception ranges (64–108 MHz by default). The selected region also applies to the keypad and spectrum.
- **Longwave, medium wave and shortwave:** 100 kHz to 30 MHz overall AM coverage, predefined broadcast and amateur bands, CB, and USB/LSB (SSB) within the supported frequency limits.
- **Precise controls:** tune by encoder, digit selection or keypad; set frequency step, bandwidth, BFO, squelch, AGC/attenuation, soft mute and FM stereo/mono.
- **Station search and memories:** seek, scan and manage up to 99 named stations. Two independently saved tuning states (VFO A/B) make it easier to switch frequencies.
- **Dual RX:** alternate monitoring of two frequencies in the same reception mode. The ATS Mini uses a single tuner, not two simultaneous receivers.
- **RDS:** station name, radio text, programme information, PI and RDS time where supplied by the station. Supported layouts can also show available station logos.

**About Galaxy OS:** A two-page Rocky-style About view with a dark radio-dish photo. Page 1 shows actual firmware version, release date, ATS Mini - ESP32-S3 and the full repository URL. Page 2 presents English acknowledgements and a QR code to the GitHub account. Text/date/QR are drawn separately from the compact embedded photo; no LittleFS access.

### 🌊 Robo Rocky Waterfall

A special highlight developed for Galaxy OS itself, the **Robo Rocky Waterfall** layout combines a large frequency display, FM station name and a smooth audio waterfall.

The waterfall visualizes real frequency components of the received audio as coloured traces flowing down the screen, making a Morse tone visible while tuning, for example. Colours range from dark blue through cyan to yellow and white for the strongest components.

- 512-point FFT (spectrum analysis) with 256 measurement columns across 0–2 kHz audio.
- Immediate frequency changes via the encoder while the display is running.
- Dedicated quick menu option for **80, 160 or 240 MHz** CPU speed (default: **80 MHz**). An explicitly saved choice is retained and applies only to this layout.
- Actual measured line rate, rather than a fixed speed label.

Device testing achieved approximately 23–24 lines per second at 160 MHz and 31–32 at 240 MHz. The rate depends on system load; the audio sampling rate remains unchanged.

### 🎨 Twelve radio layouts

From familiar analogue and digital displays through highly readable frequency digits to dedicated spectrum views, choose the display that suits you.

| Layout | Features |
| --- | --- |
| Original | Familiar ATS display with frequency and reception data |
| S-Meter | Large signal-strength meter |
| NewUI | Clear digital display |
| Waterfall | Compact moving signal visualization |
| Clean | Uncluttered design with band plan hints |
| TEF6686 | Classic radio receiver-inspired display |
| TinyRadio | Compact display inspired by TinyRadio |
| HJB | Signal history and extensive reception data |
| DAB Style | FM display with station logo and radio text |
| Neon Bars | Coloured bars from measured audio FFT |
| Phys1cs | Large lettering and seven control areas; default for new installations |
| Robo Rocky Waterfall | Real-time audio waterfall, large frequency display and RDS |
| Rocky DX (Dev) | Large frequency, status chips, RDS/EiBi, RSSI/SNR and band ruler |

Eleven selectable colour themes provide further customization. Phys1cs retains its characteristic palette. DAB Style is an **FM display design**, not DAB+ reception; TEF6686 is also a design name, not a different built-in tuner.

### 🔎 Discovering signals

- **VHF spectrum and All-Band spectrum:** scan frequency ranges, visualize actual signal strength and tune directly to selected peaks.
- **RF waterfall and RF band monitor:** observe the progression of real measurements across the selected frequency range.
- **Signal history:** track signal strength (RSSI) and signal-to-noise ratio (SNR) over time.
- **FM-DX:** adaptive filter bandwidth to help receive weak or adjacent FM stations.

An RF spectrum measures radio frequencies sequentially. Robo Rocky Waterfall instead analyses audio from the currently tuned station. Both functions complement each other.

### 🔤 Digital decoders

**Decoder controls:** The Actions menus of all integrated decoders provide volume control. NAVTEX and WEFAX now include it; they start at the stored radio volume and restore that volume on exit.

Many interesting radio signals consist not of spoken words but tones carrying messages, callsigns or images. Galaxy OS can decode these signals directly on the device.

| Decoder | What it displays |
| --- | --- |
| **CW** | Morse characters as readable text, with speed and frequency aids |
| **RTTY** | Radioteletype messages |
| **FT8 ORIGINAL** | Received amateur radio FT8 short messages |
| **FT8 FFT** | Second FT8 decoder with FFT view and its own presentation |
| **FT4** | Faster digital mode with time-based synchronization |
| **NAVTEX** | Maritime messages and navigational warnings ✅ Live tested on ATS Mini (31 Dec 2026, 489 kHz USB / SITOR-B 100 Bd); readable text and SYNC. TXT logging planned. |
| **WEFAX** | Weather fax image lines received over radio |
| **JS8 CALL – NORMAL (development)** | Digital text messages, callsigns and heartbeats, 15-second windows |
| **JS8 CALL – SLOW (development)** | Same message types, 30 seconds for weaker signals |
| **JS8 CALL – FAST (development)** | Shorter 10-second windows |
| **JS8 CALL – TURBO / JS8 40 (development)** | 6-second windows with sufficiently strong reception |
| **JS8 CALL – ULTRA / JS8 60 (development, experimental)** | 4-second windows according to documented JS8I geometry |
| **JS8 CALL – AUTO (development, new test stage)** | Automatic recognition based on verified received signals |
| **PSK31/63/125 (development, experimental)** | Narrowband text messages, BPSK 31.25/62.5/125 baud, no UTC slot |
| **HF APRS / AX.25 (development, experimental)** | CRC-checked 300-baud SSB packets and raw APRS text |
| **SSTV Martin M1 / Robot 36 (development, experimental)** | Colour images (320×256 / 320×240), progress and manual full-image BMP saving |
| **Olivia / Contestia 8/250 (development, experimental)** | Narrowband text with Walsh error correction |
| **WSPR type 1 (development, experimental)** | Callsign, grid and reported transmit power in a UTC slot |
| **Feld-Hell (development, experimental)** | Actual vertically repeated Hellschreiber raster, no artificial OCR |
| **MFSK16 (TEST)** | Experimental narrow-band MFSK text reception; real reception tests pending |
| **MFSK32 (TEST)** | Experimental faster MFSK text reception; real reception tests pending |

Both FT8 variants offer an offline mode with signal-based synchronization. The Frequency collection under Programmes includes broadcast, beacon and other reception presets in addition to decoder frequencies. Dedicated Actions menus with audio previews and reception logs help users get started. FT4 requires valid UTC time. Actual decoding depends on reception, antenna, time synchronization and signal quality.

**JS8 in Galaxy OS 1.2:** NORMAL is the default mode. MODE offers NORMAL, SLOW, FAST, TURBO, experimental ULTRA and AUTO. All use the same local MIT-licensed dictionary (`/js8.jsc`) and RX worker. NORMAL and SLOW were checked in CI against official WAV references; NORMAL was opened on the device. FAST was checked in CI using a frequency-shifted and accelerated reference derived from the official SLOW file. TURBO was tested the same way. ULTRA likewise uses a time/frequency-converted reference and remains explicitly experimental; native FAST/TURBO/ULTRA recordings are missing. AUTO tests the same received audio sequentially against the five signal forms. A valid frame determines the mode shown in the reception log. Deliberately bounded 30-second windows and an 18-second time budget protect the small ATS; fast or briefly transmitted one-off messages can be missed. It is not a full simultaneous desktop MULTI replacement. Individual modes remain available for targeted reception. All five manual modes and AUTO recognition have passed CI checks; real JS8 reception on the ATS Mini is still pending. [Development details](docs/JS8_RX_IMPLEMENTATION.md).

<a name="js8-littlefs"></a>
### JS8: one-time dictionary installation on LittleFS

The dictionary is **not included in the firmware BIN**; compressed JS8 free text needs this separate data file. Uncompressed and directed messages can still be received without it, but compressed plain text will be unavailable.

1. [**Download js8.jsc**](https://raw.githubusercontent.com/13HN2709/Galaxy-OS/e018588e3529f01b21a5c37520c01b66d04e7d93/assets/js8/js8.jsc) (1,123,572 bytes). Keep the exact name `js8.jsc`; SHA-256 `99f3b584f10b74b18211cd68b5cc10bd1999f6f27099747ed857de817e806bb8`. This MIT-licensed data file is **not firmware**.
2. When the ATS Mini is connected to Wi-Fi with internet access, Galaxy OS can download and verify a missing dictionary when JS8 starts. Alternatively open DBFM, connect to its Wi-Fi/web interface and upload the file through the **LittleFS file manager** into the root directory: **`/js8.jsc`**. Do not use Firmware → Upload to flash it into an app slot.
3. Before a new upload allow at least 4,924,660 bytes (about 4.70 MiB) of free LittleFS space: dictionary + 128 KiB write margin + 3.5 MiB DBFM recovery reserve. Keep at least 3.5 MiB free afterwards. Do not format, repartition or delete other files. A valid existing file does not need uploading again.
4. Open JS8 CALL and check for **JSC READY**. Firmware checks file size and SHA-256. If missing, invalid or download fails, check exact name, checksum, Wi-Fi and free space; back up existing files, never automatically overwrite. After verification it remains in LittleFS and can be used offline.

[Dictionary and MIT license](assets/js8/README.md) · [JSC MIT license](assets/js8/JSC-MIT.LICENSE.txt).

**PSK on the development branch:** PSK31 is integrated in [test build #207](https://github.com/firetvstick2k2-afk/Galaxy-OS/releases/tag/galaxy-os-build-207) and passed CI including all four language BINs. The extension adds manual PSK31, PSK63 or PSK125 selection in Actions using the same exclusive 4 kHz receive service and existing GPIO11 audio input. The modes offer twelve, nine and nine USB activity/search frequencies respectively, audio preview after two seconds, tone selection (300–1700 Hz, 5 Hz steps), volume, clear text, reset and back. The separate Frequency collection categories launch the corresponding mode. Select a frequency and appropriate PSK tone; the first version requires a preamble. No WLAN/UTC synchronization, FEC/QPSK or simultaneous multi-channel reception. All three modes passed host checks and four firmware compilations in [#208](https://github.com/firetvstick2k2-afk/Galaxy-OS/releases/tag/galaxy-os-build-208); only the separate SHA256 manifest upload failed. The four BIN digests are documented in the [decoder roadmap](docs/DECODER_ROADMAP.md). Real reception and stability tests on an unmodified ATS Mini V4 remain pending.

**Galaxy OS is receive-only. It does not transmit amateur radio or other radio messages.** The decoders above are included in 1.2; MFSK16/32 and other explicitly experimental modes are test features. Galaxy OS 1.2 CI build #1 passed required checks and all four ESP32 compilations. Andre reported stable decoder switching without resets on 26 December; real protocol reception and device tests for the newest changes remain pending. Decoder scanner and Detecting assistant are proposals only. [Decoder roadmap](docs/DECODER_ROADMAP.md) · [V4 test matrix](docs/V4_TESTPLAN.md).

New modes have known HF presets in Actions and the frequency collection, including eleven JS8 USB dials (CB 24/25 included). Complete SSTV images can be saved on request directly under `/` as RGB565 BMP (Martin M1 163,906 B, Robot36 153,666 B), with DBFM reserve and read-back verification. WSPR type 1 needs accurate UTC, receives at most one candidate per 120 s slot and does not upload spots. Feld-Hell displays a double raster; FSK-Hell is unsupported. Olivia/Contestia currently 8/250. No hardware modification intended. [Package details](docs/DECODER_ROADMAP.md).

### 🌍 More than radio

- **EiBi ON AIR:** displays scheduled current shortwave broadcasts by time, band and language, with direct tuning. If the schedule is missing, the device can download it over Wi-Fi. A schedule match does not confirm actual reception.
- **HF band monitor:** propagation forecasts and current activity information to help search bands.
- **CW trainer:** learn Morse characters with the encoder and an additional local browser interface.
- **Weather report:** current weather and forecast for the configured location via Wi-Fi. Worldwide locations can be selected using country code plus postal code/place name (e.g. `DE:48143`, `IT:Roma`) or coordinates; live network testing of the expanded worldwide search remains pending.
- **Moon calendar:** lunar phase, illumination and upcoming full and new moons.
- **File manager, time and settings:** manage local files, set UTC and the independent local time zone, save brightness, volume, designs and CPU profile.

### 🌐 Your radio in the browser

The **GALAXY OS Controller** web interface runs directly on the receiver. A smartphone, tablet or PC on the same local network is sufficient. No cloud account is required.

After setting up Wi-Fi, access the interface at [http://galaxy-os.local](http://galaxy-os.local) (if mDNS is available) or the radio's IP address. The setup network is called **GALAXY-OS-WEB**.

- Tune the radio, control reception mode and volume, and monitor RDS and reception readings live.
- Display VHF and All-Band spectrum plots and select peaks without jumping back to the top of the page on every click.
- Edit, sort, export and re-import 99 memory slots as JSON.
- View reception logs and download available FT8/FT4 logs.
- Configure Wi-Fi (up to three networks), theme, time options and embedded DSP patch profiles.
- View firmware status information.

Local remote control via USB, TCP and Bluetooth Low Energy (ad hoc), and support for selected BLE-HID remote controls are also integrated. Bluetooth audio, arbitrary HID devices and an internal firmware updater are not currently supported. The local web interface uses HTTP; do not expose it unprotected to the internet.

## Behind the scenes

Galaxy OS is modular C++ for Arduino-ESP32. Specialized components work together behind the interface:

| Code area | Purpose |
| --- | --- |
| [Radio and tuner](firmware/galaxy-os/src/radio/) | Reception state, band selection, memories and scanning |
| [Display and layouts](firmware/galaxy-os/src/display/ats/) | Separate rendering paths, scalable fonts, themes and status |
| [Audio visualization](firmware/galaxy-os/src/audio/) | Measured audio, FFT and memory-efficient waterfall history |
| [Decoders](firmware/galaxy-os/src/digital/) and [CW](firmware/galaxy-os/src/cw/) | Digital reception signal processing |
| [Networking](firmware/galaxy-os/src/network/) | Wi-Fi, local web interface and remote control |
| [Programmes](firmware/galaxy-os/src/programmes/) | Reception tools and monitoring |
| [Settings](firmware/galaxy-os/src/settings/) and [system](firmware/galaxy-os/src/system/) | Saved preferences, diagnostics and CPU management |
| [Host tests](firmware/galaxy-os/tests/) | Automated checks including menus, signals and decoders |

Stability is a development goal in its own right: compute-intensive functions allocate memory only when needed where possible. Larger buffers use PSRAM where possible. Network tasks, scanners and decoders are coordinated to avoid competition over reception resources. Resources are released deliberately when leaving a function.

For more detail see the [architecture](docs/ARCHITECTURE.md), [layout documentation](docs/ATS_LAYOUT_PORT_2026-12-23.md), [web documentation](docs/ATS_WEB_PORT_2026-12-23.md) and [development status](docs/GALAXY_OS_NEXT_FEATURES.md).

## Download, hardware and release status

**Galaxy OS 1.2** extends the receive decoders, provides volume control in every decoder Actions menu and defaults Robo Rocky Waterfall to 80 MHz. The release uses only the four BINs from successful CI for the identical development commit, without recompilation. The ESP app descriptor reports “GALAXY OS 1.2” in DBFM and the web interface as well. The [historical 1.0 release](https://github.com/firetvstick2k2-afk/Galaxy-OS/releases/tag/v1.0) remains available.

[![Download firmware](https://img.shields.io/badge/Download-Galaxy%20OS%20v1.2-1479D6?style=for-the-badge)](https://github.com/13HN2709/Galaxy-OS/releases/tag/v1.2)

| | |
| --- | --- |
| Reference device | ATS Mini V4, ESP32-S3 with OSPI PSRAM |
| Current images | Four separate app BINs DE / EN / IT / RU; `SHA256SUMS.txt` |
| Build profile | OSPI, identical 8 MB flash setting for all four languages |
| Dual boot | Specifically for GNBD DBFM (DualBoot Firmware Manager), reference v4.2.2 (DES) |

<a name="dbfm-installation"></a>

## ⚠️ Installation with DBFM (DualBoot Firmware Manager)

> [!WARNING]
> **Important: Galaxy OS v1.2 was optimized for the [GNBD DualBoot Firmware Manager (DBFM)](https://github.com/GNBD/ats-mini-dualboot/tree/v4.2.2-dualboot). The reference device is ATS Mini V4 with ESP32-S3 N16R8 (16 MB flash and 8 MB OPI PSRAM). Other flashing methods, bootloaders and hardware variants have not been sufficiently tested and are explicitly without guarantee.**

**Why partition size matters:** Each 1.2 app image is checked against the **3.5 MiB (3,670,016 bytes)** limit before publication. The 8 MB flash setting in the build profile is not the physical flash capacity or DBFM app slot size. Other or smaller slots have not been sufficiently tested.

### Recommended installation (DBFM already set up):

1. **Check your device, PSRAM variant and installed DBFM version. If DBFM is not set up, first follow only the [official DBFM documentation](https://github.com/GNBD/ats-mini-dualboot/tree/v4.2.2-dualboot). The Galaxy OS BIN does not install the boot manager.**
2. **Back up the entire flash and important settings. Keep a known working firmware slot untouched as a fallback.**
3. **Download exactly one language BIN from [release v1.2](https://github.com/13HN2709/Galaxy-OS/releases/tag/v1.2) and verify its SHA256 checksum. Open DBFM by holding the encoder during power-on. With DBFM v4.2.2 you can load the image through its OTA menu or web interface on local Wi-Fi.**
4. **Via the web interface, open Firmware → Upload, select the BIN and the intended free app slot (App0 or App1) or one you deliberately choose to overwrite. Check the displayed slot size and destination before starting.**
5. **Wait until flashing has finished successfully, and do not power off during it. Boot Galaxy OS from the new slot. If it fails to boot, use the preserved working slot via DBFM.**

> [!CAUTION]
> **Not a full flash image: the published BIN is an app image only. Never use it as a merged/full-flash image or overwrite partition tables, bootloaders, recovery data or unknown flash addresses with it. Preserve the existing DBFM/DES layout and other app slot in particular.**

More information: [Original DBFM project and installation instructions](https://github.com/GNBD/ats-mini-dualboot/tree/v4.2.2-dualboot), [technical compatibility check](docs/DBFM_4_2_2_COMPATIBILITY_CHECK.md).

## Acknowledgements

Galaxy OS benefits from the great work of many radio enthusiasts and developers. Our sincere thanks to:

- **[Phys1csGamez](https://github.com/phys1csgamez/phys1cs-radio)** ([phys1cs.com RADIO](https://www.phys1cs.com/radio.html)) for the expressive Phys1cs design and graphical foundation from r0.13. The layout has been adapted for Galaxy OS and remains recognizable as a distinct design.
- **[lsongdev / TinyRadio](https://github.com/lsongdev/tinyradio)** for inspiring the TinyRadio layout. Our display is based on this project and implemented as a separate ATS layout.
- **Max Arnold (R9UCL)**, Marat Fayzullin and all contributors to the original [ESP32-SI4732 / ATS Mini](https://github.com/esp32-si4732/ats-mini) project for their essential foundational work on ATS Mini firmware and its radio reception.
- **[GNBD / DBFM](https://github.com/GNBD/ats-mini-dualboot)** for the DualBoot Firmware Manager, which enables multiple firmware slots and fallback to an existing image.
- **[hoanb1 / Amberwave](https://github.com/hoanb1/amberwave)** for the inspiration and reference for the FFT-oriented FT8 interface.
- **[JS8Call / Jordan Sherer (KN4CRD)](https://js8call.com/)** and contributors for the documented JS8 protocol, official WAV references and MIT relicensing of the [JSC dictionary](https://github.com/js8call/jsc). The JS8 RX signal processing is an independent implementation. [JSC MIT license](firmware/galaxy-os/src/digital/js8/JSC-MIT.LICENSE.txt).
- **[Kārlis Goba / ft8_lib](https://github.com/kgoba/ft8_lib)**, Mark Borgerding (KISS FFT), joaquimorg and the decoder authors for their signal processing work.
- **[PU2CLR SI4735](https://github.com/pu2clr/SI4735)**, **[LovyanGFX](https://github.com/lovyan03/LovyanGFX)**, **[ArduinoJson](https://github.com/bblanchon/ArduinoJson)** and the Roboto project authors for libraries, drivers and fonts.
- **EiBi**, Radio-Browser, station-logo providers, Bright Sky/DWD, Open-Meteo (geocoding), OpenPLZ, MapForHAM, WSPR.live and Skeds for accessible data sources.

The respective copyrights and license notices are preserved, for example [ATS MIT license](firmware/galaxy-os/src/display/ats/ATS-MiniDev.LICENSE.txt), [Roboto OFL](firmware/galaxy-os/src/display/ats/Phys1csFont.LICENSE.txt), [ft8_lib MIT](firmware/galaxy-os/src/digital/ftx/ft8_lib/LICENSE), [KISS FFT BSD-3-Clause](firmware/galaxy-os/src/digital/ftx/ft8_lib/fft/LICENSE-BSD-3-Clause.txt) and [RTTY MIT](firmware/galaxy-os/src/digital/rtty/LICENSE.md). Third-party components remain subject to their own licenses.

Galaxy OS is an independent hobby project, not official manufacturer firmware.

---

<div align="center">

**By radio enthusiasts, for radio enthusiasts.**

Development, ideas and device testing: [13HN2709](https://github.com/13HN2709) · AI support: Robo Rocky 🤖

Enjoy exploring the airwaves!

</div>
