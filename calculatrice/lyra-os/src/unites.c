// Lyra : table des unités (facteurs vers le Système international).
#include "unites.h"

#include <string.h>

#define MU "\xc2\xb5"
#define OHM "\xce\xa9"

enum { C_LEN, C_TIME, C_MASS, C_ELEC, C_TEMP, C_SURF, C_FORCE, C_ENERGY, C_POWER, C_PRESS, C_FREQ };

const char *const UNIT_CATS[] = {
    "Longueur", "Temps", "Masse", "\xc3\x89lectricit\xc3\xa9", "Temp\xc3\xa9rature, quantit\xc3\xa9",
    "Surface et volume", "Force", "\xc3\x89nergie", "Puissance", "Pression", "Fr\xc3\xa9quence"};
const int UNIT_NCATS = sizeof UNIT_CATS / sizeof UNIT_CATS[0];

#define D(m, kg, s, A, K, mol, cd) {m, kg, s, A, K, mol, cd}

const unit_t UNITS[] = {
    // longueur
    {"m", C_LEN, D(1, 0, 0, 0, 0, 0, 0), 1, 1, 0, "m" "\xc3\xa8" "tre"},
    {"km", C_LEN, D(1, 0, 0, 0, 0, 0, 0), 1000, 1, 0, "kilom" "\xc3\xa8" "tre"},
    {"cm", C_LEN, D(1, 0, 0, 0, 0, 0, 0), 1, 100, 0, "centim" "\xc3\xa8" "tre"},
    {"mm", C_LEN, D(1, 0, 0, 0, 0, 0, 0), 1, 1000, 0, "millim" "\xc3\xa8" "tre"},
    {MU "m", C_LEN, D(1, 0, 0, 0, 0, 0, 0), 1, 1000000, 0, "microm" "\xc3\xa8" "tre"},
    {"nm", C_LEN, D(1, 0, 0, 0, 0, 0, 0), 1, 1000000000, 0, "nanom" "\xc3\xa8" "tre"},
    {"au", C_LEN, D(1, 0, 0, 0, 0, 0, 0), 149597870700LL, 1, 0, "unit" "\xc3\xa9" " astronomique"},
    {"ly", C_LEN, D(1, 0, 0, 0, 0, 0, 0), 9460730472580800LL, 1, 0, "ann" "\xc3\xa9" "e-lumi" "\xc3\xa8" "re"},
    {"mi", C_LEN, D(1, 0, 0, 0, 0, 0, 0), 1609344, 1000, 0, "mile"},
    {"yd", C_LEN, D(1, 0, 0, 0, 0, 0, 0), 9144, 10000, 0, "yard"},
    {"ft", C_LEN, D(1, 0, 0, 0, 0, 0, 0), 3048, 10000, 0, "pied"},
    {"in", C_LEN, D(1, 0, 0, 0, 0, 0, 0), 254, 10000, 0, "pouce"},
    // temps
    {"s", C_TIME, D(0, 0, 1, 0, 0, 0, 0), 1, 1, 0, "seconde"},
    {"ms", C_TIME, D(0, 0, 1, 0, 0, 0, 0), 1, 1000, 0, "milliseconde"},
    {MU "s", C_TIME, D(0, 0, 1, 0, 0, 0, 0), 1, 1000000, 0, "microseconde"},
    {"ns", C_TIME, D(0, 0, 1, 0, 0, 0, 0), 1, 1000000000, 0, "nanoseconde"},
    {"min", C_TIME, D(0, 0, 1, 0, 0, 0, 0), 60, 1, 0, "minute"},
    {"h", C_TIME, D(0, 0, 1, 0, 0, 0, 0), 3600, 1, 0, "heure"},
    {"day", C_TIME, D(0, 0, 1, 0, 0, 0, 0), 86400, 1, 0, "jour"},
    {"week", C_TIME, D(0, 0, 1, 0, 0, 0, 0), 604800, 1, 0, "semaine"},
    {"year", C_TIME, D(0, 0, 1, 0, 0, 0, 0), 31557600, 1, 0, "ann" "\xc3\xa9" "e"},
    // masse
    {"kg", C_MASS, D(0, 1, 0, 0, 0, 0, 0), 1, 1, 0, "kilogramme"},
    {"g", C_MASS, D(0, 1, 0, 0, 0, 0, 0), 1, 1000, 0, "gramme"},
    {"mg", C_MASS, D(0, 1, 0, 0, 0, 0, 0), 1, 1000000, 0, "milligramme"},
    {MU "g", C_MASS, D(0, 1, 0, 0, 0, 0, 0), 1, 1000000000, 0, "microgramme"},
    {"t", C_MASS, D(0, 1, 0, 0, 0, 0, 0), 1000, 1, 0, "tonne"},
    {"lb", C_MASS, D(0, 1, 0, 0, 0, 0, 0), 45359237, 100000000, 0, "livre"},
    {"oz", C_MASS, D(0, 1, 0, 0, 0, 0, 0), 28349523125LL, 1000000000000LL, 0, "once"},
    // électricité
    {"A", C_ELEC, D(0, 0, 0, 1, 0, 0, 0), 1, 1, 0, "amp" "\xc3\xa8" "re"},
    {"mA", C_ELEC, D(0, 0, 0, 1, 0, 0, 0), 1, 1000, 0, "milliamp" "\xc3\xa8" "re"},
    {"V", C_ELEC, D(2, 1, -3, -1, 0, 0, 0), 1, 1, 0, "volt"},
    {"mV", C_ELEC, D(2, 1, -3, -1, 0, 0, 0), 1, 1000, 0, "millivolt"},
    {"kV", C_ELEC, D(2, 1, -3, -1, 0, 0, 0), 1000, 1, 0, "kilovolt"},
    {OHM, C_ELEC, D(2, 1, -3, -2, 0, 0, 0), 1, 1, 0, "ohm"},
    {"k" OHM, C_ELEC, D(2, 1, -3, -2, 0, 0, 0), 1000, 1, 0, "kilo-ohm"},
    {"C", C_ELEC, D(0, 0, 1, 1, 0, 0, 0), 1, 1, 0, "coulomb"},
    {"F", C_ELEC, D(-2, -1, 4, 2, 0, 0, 0), 1, 1, 0, "farad"},
    {MU "F", C_ELEC, D(-2, -1, 4, 2, 0, 0, 0), 1, 1000000, 0, "microfarad"},
    // température, quantité de matière, intensité lumineuse
    {"K", C_TEMP, D(0, 0, 0, 0, 1, 0, 0), 1, 1, 0, "kelvin"},
    {"mol", C_TEMP, D(0, 0, 0, 0, 0, 1, 0), 1, 1, 0, "mole"},
    {"mmol", C_TEMP, D(0, 0, 0, 0, 0, 1, 0), 1, 1000, 0, "millimole"},
    {"cd", C_TEMP, D(0, 0, 0, 0, 0, 0, 1), 1, 1, 0, "candela"},
    // surface et volume
    {"ha", C_SURF, D(2, 0, 0, 0, 0, 0, 0), 10000, 1, 0, "hectare"},
    {"L", C_SURF, D(3, 0, 0, 0, 0, 0, 0), 1, 1000, 0, "litre"},
    {"cL", C_SURF, D(3, 0, 0, 0, 0, 0, 0), 1, 100000, 0, "centilitre"},
    {"mL", C_SURF, D(3, 0, 0, 0, 0, 0, 0), 1, 1000000, 0, "millilitre"},
    // force
    {"N", C_FORCE, D(1, 1, -2, 0, 0, 0, 0), 1, 1, 0, "newton"},
    {"kN", C_FORCE, D(1, 1, -2, 0, 0, 0, 0), 1000, 1, 0, "kilonewton"},
    // énergie
    {"J", C_ENERGY, D(2, 1, -2, 0, 0, 0, 0), 1, 1, 0, "joule"},
    {"kJ", C_ENERGY, D(2, 1, -2, 0, 0, 0, 0), 1000, 1, 0, "kilojoule"},
    {"MJ", C_ENERGY, D(2, 1, -2, 0, 0, 0, 0), 1000000, 1, 0, "m" "\xc3\xa9" "gajoule"},
    {"Wh", C_ENERGY, D(2, 1, -2, 0, 0, 0, 0), 3600, 1, 0, "wattheure"},
    {"kWh", C_ENERGY, D(2, 1, -2, 0, 0, 0, 0), 3600000, 1, 0, "kilowattheure"},
    {"cal", C_ENERGY, D(2, 1, -2, 0, 0, 0, 0), 4184, 1000, 0, "calorie"},
    {"eV", C_ENERGY, D(2, 1, -2, 0, 0, 0, 0), 0, 0, 1.602176634e-19, "\xc3\xa9lectronvolt"},
    // puissance
    {"W", C_POWER, D(2, 1, -3, 0, 0, 0, 0), 1, 1, 0, "watt"},
    {"kW", C_POWER, D(2, 1, -3, 0, 0, 0, 0), 1000, 1, 0, "kilowatt"},
    {"MW", C_POWER, D(2, 1, -3, 0, 0, 0, 0), 1000000, 1, 0, "m" "\xc3\xa9" "gawatt"},
    // pression
    {"Pa", C_PRESS, D(-1, 1, -2, 0, 0, 0, 0), 1, 1, 0, "pascal"},
    {"hPa", C_PRESS, D(-1, 1, -2, 0, 0, 0, 0), 100, 1, 0, "hectopascal"},
    {"kPa", C_PRESS, D(-1, 1, -2, 0, 0, 0, 0), 1000, 1, 0, "kilopascal"},
    {"bar", C_PRESS, D(-1, 1, -2, 0, 0, 0, 0), 100000, 1, 0, "bar"},
    {"atm", C_PRESS, D(-1, 1, -2, 0, 0, 0, 0), 101325, 1, 0, "atmosph" "\xc3\xa8" "re"},
    // fréquence
    {"Hz", C_FREQ, D(0, 0, -1, 0, 0, 0, 0), 1, 1, 0, "hertz"},
    {"kHz", C_FREQ, D(0, 0, -1, 0, 0, 0, 0), 1000, 1, 0, "kilohertz"},
    {"MHz", C_FREQ, D(0, 0, -1, 0, 0, 0, 0), 1000000, 1, 0, "m" "\xc3\xa9" "gahertz"},
    {"GHz", C_FREQ, D(0, 0, -1, 0, 0, 0, 0), 1000000000, 1, 0, "gigahertz"},
};
const int UNIT_COUNT = sizeof UNITS / sizeof UNITS[0];

int unit_find(const char *name, int len) {
  for (int i = 0; i < UNIT_COUNT; i++)
    if ((int)strlen(UNITS[i].name) == len && !strncmp(UNITS[i].name, name, len)) return i;
  return -1;
}

int unit_named_si(const int8_t *dim) {
  for (int i = 0; i < UNIT_COUNT; i++) {
    const unit_t *u = &UNITS[i];
    if (u->d == 0 || u->n != 1 || u->d != 1 || u->cat == C_SURF) continue;
    if (!memcmp(u->dim, dim, NDIM)) return i;
  }
  return -1;
}

/* Unité d'affichage d'un résultat : parmi les unités métriques courantes de
 * même dimension, la plus grande qui laisse une valeur d'au moins 1
 * (1500 J → 1,5 kJ ; 0,002 m → 2 mm ; 7200 s → 2 h). -1 : aucune. */
int unit_best(const int8_t *dim, double v) {
  static const char *const OK[] = {
      "m", "km", "mm", MU "m", "nm", "s", "ms", MU "s", "ns", "min", "h", "day",
      "kg", "g", "mg", MU "g", "t", "A", "mA", "V", "mV", "kV", OHM, "k" OHM, "C", "F", MU "F",
      "K", "mol", "mmol", "cd", "N", "kN", "J", "kJ", "MJ", "W", "kW", "MW", "Pa", "kPa",
      "Hz", "kHz", "MHz", "GHz"};
  if (v < 0) v = -v;
  int best = -1, small = -1;
  double fb = 0, fs = 0;
  for (int k = 0; k < (int)(sizeof OK / sizeof OK[0]); k++) {
    int i = unit_find(OK[k], (int)strlen(OK[k]));
    if (i < 0 || memcmp(UNITS[i].dim, dim, NDIM)) continue;
    const unit_t *u = &UNITS[i];
    double f = u->d ? (double)u->n / (double)u->d : u->f;
    if (f <= v * (1 + 1e-12) && f > fb) { best = i; fb = f; }
    if (small < 0 || f < fs) { small = i; fs = f; }
  }
  if (v == 0) return unit_named_si(dim);
  return best >= 0 ? best : small;
}
