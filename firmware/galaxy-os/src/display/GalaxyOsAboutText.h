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
inline constexpr const char kReleaseDate[] = "30.12.2026";
inline constexpr const char kRepoUrlFirst[] = "https://github.com/";
inline constexpr const char kRepoUrlSecond[] = "13HN2709/Galaxy-OS";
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

// QR target: https://github.com/13HN2709 (public account, not the repo).
// Standard QR code generated offline (ReportLab QRCode, auto version, ECC M).
// Bit x of row y is the dark module at column x. Regenerate this matrix if
// the account URL changes. Nothing in the generated PNG needs to change.
inline constexpr const char kQrUrl[] = "https://github.com/13HN2709";
inline constexpr const char kQrLabel[] = "SCAN GITHUB";
inline constexpr uint8_t kQrSize = 29;
inline constexpr uint32_t kQrRows[] = {
  0x1FD7837Fu, 0x1054C941u, 0x1748FE5Du, 0x174F0D5Du, 0x17463E5Du,
  0x105A5841u, 0x1FD5557Fu, 0x001A7500u, 0x1A5B60EDu, 0x11C9912Fu,
  0x0CA4D367u, 0x116CF712u, 0x06171EFBu, 0x1C5E2B95u, 0x1C58475Au,
  0x09FCBFADu, 0x0B181DDDu, 0x0E862E82u, 0x05D414D1u, 0x05C79004u,
  0x07F0AA56u, 0x1F16FD00u, 0x0B5D277Fu, 0x0B130D41u, 0x1DF0CC5Du,
  0x0BAB575Du, 0x14919B5Du, 0x0AB13841u, 0x087B917Fu
};
static_assert(sizeof(kQrRows)/sizeof(kQrRows[0])==kQrSize,"QR rows must match module count");
}
