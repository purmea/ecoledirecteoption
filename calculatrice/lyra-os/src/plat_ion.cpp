// Lyra : interface avec la calculatrice, par la bibliothèque Ion du système NumWorks.
#include <ion.h>
#include <ion/backlight.h>
#include <ion/battery.h>
#include <ion/display.h>
#include <ion/events.h>
#include <ion/power.h>
#include <ion/timing.h>
#include <ion/usb.h>

extern "C" {
#include "keys.h"
#include "lyra.h"
#include "plat.h"
#include "ui.h"
}

namespace {

constexpr uint32_t k_dimAfterMs = 45 * 1000;       // baisse la luminosité
constexpr uint32_t k_sleepAfterMs = 5 * 60 * 1000;  // mise en veille
constexpr uint8_t k_brightness[6] = {0, 40, 80, 130, 180, 240};

uint32_t s_lastActivity = 0;
bool s_dimmed = false;

void applyBrightness() {
  int b = g_settings.brightness;
  if (b < 1) b = 1;
  if (b > 5) b = 5;
  Ion::Backlight::setBrightness(k_brightness[b]);
}

void wakeUp() {
  // L'écran perd son contenu en veille : on le renvoie en entier.
  applyBrightness();
  Ion::Battery::level(true);
  s_dimmed = false;
  s_lastActivity = Ion::Timing::millis();
  ui_refresh_screen();
}

void suspend() {
  Ion::Power::suspend(true);
  wakeUp();
}

// Batterie vide hors charge : on éteint jusqu'au branchement
void checkEmptyBattery() {
  while (Ion::Battery::level() == Ion::Battery::Charge::EMPTY && !Ion::USB::isPlugged()) {
    Ion::Backlight::setBrightness(0);
    Ion::Power::suspend();
    Ion::Battery::level(true);
  }
}

/* Lyra ne s'ouvre pas à l'ordinateur : une installation ou une mise à jour se
 * fait depuis le système officiel (après RESET), ce qui le protège. */
void usbConnected() { Ion::USB::clearEnumerationInterrupt(); }

}  // namespace

extern "C" int plat_event(int32_t *timeout_ms) {
  checkEmptyBattery();
  uint32_t start = Ion::Timing::millis();
  int32_t total = *timeout_ms;
  for (;;) {
    int slice = 500;
    if (total >= 0) {
      int32_t left = total - (int32_t)(Ion::Timing::millis() - start);
      if (left <= 0) {
        *timeout_ms = 0;
        return K_SPECIAL;
      }
      if (left < slice) slice = left;
    }
    Ion::Events::Event e = Ion::Events::getEvent(&slice);
    uint32_t now = Ion::Timing::millis();
    int id = static_cast<uint8_t>(e);
    if (id == K_TERMINATION) return K_TERMINATION;
    if (id == K_USB_ENUMERATION) {
      usbConnected();
      continue;
    }
    if (id == K_USB_PLUG) {
      // câble branché ou débranché : la charge se fait seule
      if (Ion::USB::isPlugged()) applyBrightness();
      continue;
    }
    if (id < K_SPECIAL) {
      s_lastActivity = now;
      if (s_dimmed) {
        applyBrightness();
        s_dimmed = false;
      }
      if (id == K_ONOFF) {
        suspend();
        continue;
      }
      if (total >= 0) {
        int32_t left = total - (int32_t)(now - start);
        *timeout_ms = left > 0 ? left : 0;
      }
      return id;
    }
    // Inactivité : luminosité réduite puis mise en veille
    if (!s_dimmed && now - s_lastActivity > k_dimAfterMs) {
      Ion::Backlight::setBrightness(k_brightness[1] / 2);
      s_dimmed = true;
    }
    if (now - s_lastActivity > k_sleepAfterMs && !Ion::USB::isPlugged()) {
      suspend();
    }
  }
}

extern "C" void plat_push(int x, int y, int w, int h, const uint16_t *pixels) {
  Ion::Display::pushRect(KDRect(x, y, w, h), reinterpret_cast<const KDColor *>(pixels));
}

extern "C" void plat_vblank(void) { Ion::Display::waitForVBlank(); }

extern "C" void plat_msleep(uint32_t ms) { Ion::Timing::msleep(ms); }

extern "C" uint32_t plat_millis(void) { return Ion::Timing::millis(); }

extern "C" void plat_battery(int *level, bool *charging) {
  *level = static_cast<int>(Ion::Battery::level());
  *charging = Ion::Battery::isCharging();
}

extern "C" void plat_set_brightness(int level) {
  g_settings.brightness = level;
  applyBrightness();
}

void ion_main(int argc, const char *const argv[]) {
  s_lastActivity = Ion::Timing::millis();
  applyBrightness();
  lyra_main();
}
