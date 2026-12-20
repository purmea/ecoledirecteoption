// Lyra : interface avec la calculatrice, par la bibliothèque Ion du système NumWorks.
#include <ion.h>
#include <ion/backlight.h>
#include <ion/battery.h>
#include <ion/display.h>
#include <ion/events.h>
#include <ion/keyboard.h>
#include <ion/power.h>
#include <ion/timing.h>
#include <ion/storage/file_system.h>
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

extern "C" void plat_pull(int x, int y, int w, int h, uint16_t *pixels) {
  Ion::Display::pullRect(KDRect(x, y, w, h), reinterpret_cast<KDColor *>(pixels));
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

/* ---------- stockage ---------- */

namespace {
Ion::Storage::FileSystem *fs() { return Ion::Storage::FileSystem::sharedFileSystem.get(); }
Ion::Storage::Record find(const char *name, const char *ext) {
  return fs()->recordBaseNamedWithExtension(name, ext);
}
}  // namespace

extern "C" int plat_load(const char *name, const char *ext, void *buf, int max) {
  Ion::Storage::Record r = find(name, ext);
  if (r.isNull()) return -1;
  Ion::Storage::Record::Data d = r.value();
  int n = static_cast<int>(d.size);
  if (n > max) n = max;
  memcpy(buf, d.buffer, n);
  return n;
}

extern "C" bool plat_save(const char *name, const char *ext, const void *buf, int size) {
  Ion::Storage::Record r = find(name, ext);
  if (!r.isNull()) {
    return r.setValue({buf, static_cast<size_t>(size)}) == Ion::Storage::Record::ErrorStatus::None;
  }
  return fs()->createRecordWithExtension(name, ext, buf, size) == Ion::Storage::Record::ErrorStatus::None;
}

extern "C" const char *plat_record(const char *name, const char *ext, int *size) {
  Ion::Storage::Record r = find(name, ext);
  if (r.isNull()) return nullptr;
  Ion::Storage::Record::Data d = r.value();
  *size = static_cast<int>(d.size);
  return static_cast<const char *>(d.buffer);
}

extern "C" int plat_count(const char *ext) { return fs()->numberOfRecordsWithExtension(ext); }

extern "C" bool plat_name_at(const char *ext, int i, char *base, int max) {
  Ion::Storage::Record r = fs()->recordWithExtensionAtIndex(ext, i);
  if (r.isNull()) return false;
  r.nameWithoutExtension(base, max);
  return true;
}

extern "C" bool plat_remove(const char *name, const char *ext) {
  Ion::Storage::Record r = find(name, ext);
  if (r.isNull()) return false;
  r.destroy();
  return true;
}

extern "C" bool plat_rename(const char *old_name, const char *ext, const char *new_name) {
  Ion::Storage::Record r = find(old_name, ext);
  if (r.isNull() || !find(new_name, ext).isNull()) return false;
  return Ion::Storage::Record::SetBaseNameWithExtension(&r, new_name, ext) ==
         Ion::Storage::Record::ErrorStatus::None;
}

extern "C" int plat_free_space(void) { return static_cast<int>(fs()->availableSize()); }

extern "C" bool plat_key_down(int key) {
  return Ion::Keyboard::scan().keyDown(static_cast<Ion::Keyboard::Key>(key));
}

void ion_main(int argc, const char *const argv[]) {
  s_lastActivity = Ion::Timing::millis();
  applyBrightness();
  lyra_main();
}
