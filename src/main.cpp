// ==========================================================
// Test 4: SD Card — File Read Verification
// Testplan.md, Phase A, Test 4
//
// Goal:    Verify SPI SD card wiring and read /1.mp3 from root.
// Method:  Mount SD over SPI, open /1.mp3, print size + first bytes.
//
// Success: Serial shows file size and "SD card test PASSED".
// Failure: Serial prints specific FAIL message with hint.
// ==========================================================

#include <Arduino.h>
#include <SPI.h>
#include <SD.h>

// External SPI SD module wired to XIAO header pins (per CLAUDE.md):
#define SD_CS_PIN   44  // D7
#define SD_SCK_PIN   7  // D8
#define SD_MISO_PIN  8  // D9
#define SD_MOSI_PIN  9  // D10

// If using the XIAO ESP32-S3 Sense built-in SD slot, CS is GPIO 21
// (internal trace, not a header pin). Switch to these if above fails:
// #define SD_CS_PIN   21
// #define SD_SCK_PIN   7
// #define SD_MISO_PIN  8
// #define SD_MOSI_PIN  9

void setup() {
  Serial.begin(115200);
  delay(2000);
  Serial.println("\n=== SD Card File Read Test ===");

  // Must pass the SPI instance explicitly — SD.begin(CS) alone ignores
  // custom pins set in SPI.begin() on ESP32.
  SPI.begin(SD_SCK_PIN, SD_MISO_PIN, SD_MOSI_PIN, SD_CS_PIN);

  if (!SD.begin(SD_CS_PIN, SPI, 4000000)) {
    Serial.println("FAIL: SD mount failed. Check wiring and card format (FAT32).");
    return;
  }

  uint8_t cardType = SD.cardType();
  if (cardType == CARD_NONE) {
    Serial.println("FAIL: No SD card detected.");
    return;
  }
  Serial.printf("SD mounted OK. Card type: %s  Size: %llu MB\n",
    cardType == CARD_MMC  ? "MMC"  :
    cardType == CARD_SD   ? "SDSC" :
    cardType == CARD_SDHC ? "SDHC" : "UNKNOWN",
    SD.cardSize() / (1024ULL * 1024ULL));

  File f = SD.open("/1.mp3");
  if (!f) {
    Serial.println("FAIL: /1.mp3 not found on SD card root.");
    SD.end();
    return;
  }

  Serial.printf("File: /1.mp3  Size: %u bytes\n", (unsigned)f.size());

  // Read and print first 16 bytes as hex to confirm valid MP3 header
  Serial.print("First bytes (hex): ");
  for (int i = 0; i < 16 && f.available(); i++) {
    Serial.printf("%02X ", f.read());
  }
  Serial.println();

  f.close();
  Serial.println("\nSD card test PASSED.");
}

void loop() {
  // Nothing — result is printed once in setup()
}
