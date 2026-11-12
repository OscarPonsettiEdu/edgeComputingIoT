#include "wifi_ctl.h"

#include <Arduino.h>
#include <WiFi.h>

#include "BlockDevice.h"
#include "stm32h7xx.h"

namespace {

constexpr char kSsid[] = "IceSense";
constexpr char kPassword[] = "icesense";
bool gUp = false;

}  // namespace

void qspiReleaseMap() {
  mbed::BlockDevice* root = mbed::BlockDevice::get_default_instance();
  if (root != nullptr) {
    root->deinit();
  }
  if ((RCC->AHB3ENR & RCC_AHB3ENR_QSPIEN) == 0) {
    return;
  }
  QUADSPI->CR |= QUADSPI_CR_ABORT;
  const uint32_t start = millis();
  while ((QUADSPI->SR & QUADSPI_SR_BUSY) != 0 && millis() - start < 200) {
  }
  QUADSPI->CCR &= ~QUADSPI_CCR_FMODE;
  QUADSPI->CR &= ~QUADSPI_CR_EN;
}

bool wifiStart() {
  WiFi.config(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1),
              IPAddress(255, 255, 255, 0));
  gUp = WiFi.beginAP(kSsid, kPassword) == WL_AP_LISTENING;
  return gUp;
}

void wifiStop() {
  WiFi.disconnect();
  WiFi.end();
  gUp = false;
  qspiReleaseMap();
}

bool wifiIsUp() { return gUp; }
