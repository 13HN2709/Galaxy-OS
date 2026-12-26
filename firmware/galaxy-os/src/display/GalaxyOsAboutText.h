#pragma once
#include <stddef.h>
#include <stdint.h>

// Editable About information; the photo contains no text.
// Version is read at runtime from the shared ESP app descriptor.
// Update only this release date when preparing the next release.
namespace GalaxyOsAboutText {
inline constexpr const char kTitle[] = "GALAXY OS";
inline constexpr const char kReceiver[] = "Allband Receiver";
inline constexpr const char kHardware[] = "ATS Mini - ESP32-S3";
inline constexpr const char kReleaseDate[] = "27.12.2026";
inline constexpr const char kRepoUrlFirst[] = "https://github.com/";
inline constexpr const char kRepoUrlSecond[] = "firetvstick2k2-afk/Galaxy-OS";
inline constexpr const char kCreditsTitle[] = "BUILT FROM SCRATCH";
inline constexpr const char kThanksTitle[] = "SPECIAL THANKS TO";
inline constexpr const char* kCredits[] = {
  "Phys1csGamez / lsongdev",
  "TinyRadio / GNBD / DBFM",
  "Max Arnold (R9UCL)",
  "Marat Fayzullin / ATS team",
  "hoanb1 / Amberwave",
  "Jordan Sherer / JS8Call / JSC",
  "Karlis Goba / ft8_lib",
  "Mark Borgerding / KISS FFT",
  "joaquimorg / decoder authors",
  "PU2CLR SI4735 / LovyanGFX",
  "ArduinoJson / Roboto",
  "EiBi / Radio-Browser / logos",
  "Bright Sky/DWD / Open-Meteo",
  "OpenPLZ / MapForHAM",
  "WSPR.live / Skeds"
};
inline constexpr size_t kCreditCount = sizeof(kCredits)/sizeof(kCredits[0]);
inline constexpr const char kAiCredit[] = "AI support: Robo-Rocky";
static_assert(kCreditCount<=15,"Credits must fit the 170-pixel About page");

// QR target: https://github.com/firetvstick2k2-afk (public account, not the repo).
// Standard QR code generated offline (ReportLab QRCode, auto version, ECC M).
// Bit x of row y is the dark module at column x. Regenerate this matrix if
// the account URL changes. Nothing in the generated PNG needs to change.
inline constexpr const char kQrUrl[] = "https://github.com/firetvstick2k2-afk";
inline constexpr const char kQrLabel[] = "SCAN GITHUB";
inline constexpr uint8_t kQrSize = 29;
inline constexpr uint32_t kQrRows[] = {
  0x1FDD217Fu, 0x10567F41u, 0x1744FC5Du, 0x17528B5Du, 0x174FE65Du,
  0x105C5E41u, 0x1FD5557Fu, 0x00126500u, 0x1A4776EDu, 0x11D91827u,
  0x0CB54252u, 0x117078A6u, 0x0602134Cu, 0x1C4EA69Cu, 0x1C5B487Au,
  0x09F83302u, 0x0B1D0ED9u, 0x0E85BDA2u, 0x05D198E9u, 0x05C28FB8u,
  0x07F7B2D2u, 0x1F177900u, 0x0B5A377Fu, 0x1B159341u, 0x05F3C65Du,
  0x13AAC35Du, 0x14925F5Du, 0x0AB06241u, 0x087CF37Fu
};
static_assert(sizeof(kQrRows)/sizeof(kQrRows[0])==kQrSize,"QR rows must match module count");
}
