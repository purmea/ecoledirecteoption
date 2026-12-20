// Lyra : interface avec la calculatrice, par la bibliothèque Ion du système NumWorks.
#include <ion.h>
#include <ion/backlight.h>
#include <ion/battery.h>
#include <ion/circuit_breaker.h>
#include <ion/led.h>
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

// Mise en veille (Paramètres) : 30 s, 1 min, 2 min ou 5 min sans toucher le clavier.
// La luminosité baisse un peu avant (aux trois quarts du délai).
uint32_t sleepAfterMs() {
  static const uint32_t k_ms[4] = {30 * 1000, 60 * 1000, 2 * 60 * 1000, 5 * 60 * 1000};
  return k_ms[(unsigned)g_settings.sleep < 4 ? g_settings.sleep : 3];
}
uint32_t dimAfterMs() { return sleepAfterMs() * 3 / 4; }
// Luminosité de 1 à 10 (curseur des Paramètres)
uint8_t brightnessValue(int level) { return static_cast<uint8_t>(level * 24); }

uint32_t s_lastActivity = 0;
bool s_dimmed = false;

void applyBrightness() {
  int b = g_settings.brightness;
  if (b < 1) b = 1;
  if (b > 10) b = 10;
  Ion::Backlight::setBrightness(brightnessValue(b));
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
    if (!s_dimmed && now - s_lastActivity > dimAfterMs()) {
      Ion::Backlight::setBrightness(brightnessValue(1) / 2);
      s_dimmed = true;
    }
    if (now - s_lastActivity > sleepAfterMs() && !Ion::USB::isPlugged()) {
      suspend();
    }
  }
}

/* Mode sombre (Paramètres > Accessibilité) : la clarté de chaque point est
 * inversée en gardant sa teinte (le blanc devient noir, le jaune reste jaune).
 * La transformation est sa propre inverse : elle s'applique aussi à la lecture. */
namespace {
inline uint16_t darkPixel(uint16_t p) {
  int r = (p >> 11) << 1, g = (p >> 5) & 63, b = (p & 31) << 1;  // sur 6 bits
  int mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
  int mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
  int k = 63 - mx - mn;
  r += k;
  g += k;
  b += k;
  return static_cast<uint16_t>(((r >> 1) << 11) | (g << 5) | (b >> 1));
}
}  // namespace

extern "C" void plat_pull(int x, int y, int w, int h, uint16_t *pixels) {
  Ion::Display::pullRect(KDRect(x, y, w, h), reinterpret_cast<KDColor *>(pixels));
  if (g_settings.dark) {
    for (int i = 0; i < w * h; i++) pixels[i] = darkPixel(pixels[i]);
  }
}

extern "C" void plat_push(int x, int y, int w, int h, const uint16_t *pixels) {
  if (!g_settings.dark) {
    Ion::Display::pushRect(KDRect(x, y, w, h), reinterpret_cast<const KDColor *>(pixels));
    return;
  }
  // par morceaux de lignes, dans un petit tampon
  static uint16_t buf[320];  // une ligne d'écran
  int rows = w > 0 ? 320 / w : 0;
  if (rows < 1) return;
  for (int j = 0; j < h; j += rows) {
    int n = h - j < rows ? h - j : rows;
    for (int i = 0; i < w * n; i++) buf[i] = darkPixel(pixels[j * w + i]);
    Ion::Display::pushRect(KDRect(x, y + j, w, n), reinterpret_cast<const KDColor *>(buf));
  }
}

// État du point de reprise de la touche Maison (diagnostic, voir À propos)
static int s_homeState = -1;

extern "C" const char *plat_info(int which) {
  switch (which) {
    case 3:
      return s_homeState == 0 ? "active" : s_homeState == 1 ? "active (utilis" "\xc3\xa9" "e)"
             : s_homeState == 2 ? "refus" "\xc3\xa9" "e par le syst" "\xc3\xa8" "me" : "inconnue";
    case 0: return Ion::softwareVersion();  // système officiel installé
    case 1: return Ion::serialNumber();
    default: return Ion::fccId();
  }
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
/* Pendant une écriture du stockage, la touche Maison attend la fin de
 * l'écriture (pas de fichier à moitié écrit). */
struct StorageLock {
  StorageLock() { Ion::CircuitBreaker::lock(); }
  ~StorageLock() { Ion::CircuitBreaker::unlock(); }
};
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
  StorageLock lock;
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
  StorageLock lock;
  Ion::Storage::Record r = find(name, ext);
  if (r.isNull()) return false;
  r.destroy();
  return true;
}

extern "C" bool plat_rename(const char *old_name, const char *ext, const char *new_name) {
  StorageLock lock;
  Ion::Storage::Record r = find(old_name, ext);
  if (r.isNull() || !find(new_name, ext).isNull()) return false;
  return Ion::Storage::Record::SetBaseNameWithExtension(&r, new_name, ext) ==
         Ion::Storage::Record::ErrorStatus::None;
}

extern "C" int plat_free_space(void) { return static_cast<int>(fs()->availableSize()); }

extern "C" bool plat_key_down(int key) {
  return Ion::Keyboard::scan().keyDown(static_cast<Ion::Keyboard::Key>(key));
}

extern "C" void plat_led(int color) {
  /* Couleurs de la LED (Paramètres). Aucune n'est celle d'un mode examen
   * (rouge, vert, jaune-vert) ni de la charge (orange). */
  static const uint32_t k_colors[5] = {0x000000, 0x0050FF, 0x9020FF, 0xFFFFFF, 0x00D0D0};
  Ion::LED::setColor(KDColor::RGB24(k_colors[(unsigned)color < 5 ? color : 0]));
}

void ion_main(int argc, const char *const argv[]) {
  s_lastActivity = Ion::Timing::millis();
  applyBrightness();
  /* Touche Maison : sur la calculatrice, le noyau du système interrompt le
   * programme et reprend ici, au point déclaré (sans ce point, il redémarre sur
   * le système officiel). Lyra revient alors à son écran d'accueil. */
  using namespace Ion::CircuitBreaker;
  Status st = setCheckpoint(CheckpointType::Home);
  s_homeState = st == Status::Interrupted ? 1 : st == Status::Ignored ? 2 : 0;
  if (st == Status::Interrupted) {
    s_dimmed = false;
    s_lastActivity = Ion::Timing::millis();
    applyBrightness();
  }
  lyra_main();
}
