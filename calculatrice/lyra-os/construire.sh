#!/usr/bin/env bash
# Lyra : compile le système pour les trois modèles de calculatrice et le simulateur,
# puis fabrique la page d'installation.
#
#   ./construire.sh            tout (calculatrices + simulateur + page d'installation)
#   ./construire.sh appareil   seulement les calculatrices et la page d'installation
#   ./construire.sh simulateur seulement le simulateur (sortie/lyra-simulateur.bin)
#
# Lyra s'appuie sur la couche matérielle « Ion » du dépôt public numworks/epsilon
# (écran, clavier, batterie, démarrage). Ce script télécharge ce dépôt à une version fixe
# dans $EPSILON_DIR (par défaut ~/numworks/epsilon), hors de ce dépôt-ci, et y branche Lyra
# comme module. Aucun fichier d'Epsilon n'est copié dans le dépôt de Lyra.
set -euo pipefail

ICI="$(cd "$(dirname "$0")" && pwd)"
EPS="${EPSILON_DIR:-$HOME/numworks/epsilon}"
COMMIT=ea4d93bac83ccdf2ab7bc562e994408f3be11d60   # branche version-26 (26.1.0)
MPY="${MICROPYTHON_DIR:-$HOME/micropython}"
MPY_COMMIT=0fd6c573ea815774668bbb16b8e197c8822368b2   # MicroPython v1.29.0 (licence MIT)
SORTIE="$ICI/sortie"
JOBS="$(nproc 2>/dev/null || echo 4)"

manque() { echo "Il manque : $1" >&2; exit 1; }
command -v git >/dev/null || manque "git"
command -v python3 >/dev/null || manque "python3"
if [ "${1:-}" != simulateur ]; then
  command -v arm-none-eabi-gcc >/dev/null || manque "arm-none-eabi-gcc (paquet gcc-arm-none-eabi)"
fi

# 1. Epsilon à la version attendue
if [ ! -d "$EPS/.git" ]; then
  echo "Téléchargement de numworks/epsilon dans $EPS"
  mkdir -p "$EPS"
  git -C "$EPS" init -q
  git -C "$EPS" remote add origin https://github.com/numworks/epsilon
fi
if [ "$(git -C "$EPS" rev-parse HEAD 2>/dev/null || true)" != "$COMMIT" ]; then
  git -C "$EPS" fetch -q --depth 1 origin "$COMMIT"
  git -C "$EPS" checkout -q "$COMMIT"
fi
# Version du système officiel annoncée par défaut dans l'en-tête de Lyra. La page
# d'installation la remplace par celle que l'utilisateur tape (voir README).
VERSION="${VERSION_OS:-26.4.1}"

# 2. MicroPython (application Python de Lyra) : sources du cœur à une version fixe,
#    préparées dans python/micropython_embed (non suivi par git)
if [ ! -d "$MPY/.git" ]; then
  echo "Téléchargement de MicroPython dans $MPY"
  mkdir -p "$MPY"
  git -C "$MPY" init -q
  git -C "$MPY" remote add origin https://github.com/micropython/micropython
fi
if [ "$(git -C "$MPY" rev-parse HEAD 2>/dev/null || true)" != "$MPY_COMMIT" ]; then
  git -C "$MPY" fetch -q --depth 1 origin "$MPY_COMMIT"
  git -C "$MPY" checkout -q "$MPY_COMMIT"
fi
make -s -C "$ICI/python" -f lyra_embed.mk MICROPYTHON_TOP="$MPY" >/dev/null
python3 "$ICI/outils/generer_pylib.py" >/dev/null

# 3. Outils Python d'Epsilon (environnement isolé)
if [ ! -x "$EPS/.venv/bin/python3" ]; then
  python3 -m venv "$EPS/.venv"
  "$EPS/.venv/bin/pip3" install -q setuptools lz4 parse pyelftools pypng pyyaml rich stringcase
fi
[ -e "$EPS/epsilon/.venv" ] || ln -s ../.venv "$EPS/epsilon/.venv"

# 4. Lyra branché comme module (sans toucher aux applications d'Epsilon)
ln -sfn "$ICI" "$EPS/epsilon/lyra"
grep -q 'import_module,lyra,lyra' "$EPS/epsilon/Makefile" ||
  sed -i 's/^\$(call import_module,apps,apps)$/&\n$(call import_module,lyra,lyra)/' "$EPS/epsilon/Makefile"
grep -q 'import_module,lyra,lyra' "$EPS/epsilon/Makefile" || manque "point d'ancrage dans epsilon/Makefile"

grep -q 'create_goal,lyra,' "$EPS/epsilon/build/rules.device.mak" || cat >> "$EPS/epsilon/build/rules.device.mak" <<'FIN'

# Lyra : système original lancé comme logiciel non officiel
$(call create_goal,lyra, \
  lyra \
  ion.userland \
  kandinsky \
  liba.aeabirt.armv7m.openbsd \
  libaxx \
  omg \
)
FIN
grep -q 'create_goal,lyra,' "$EPS/epsilon/build/rules.simulator.mak" || cat >> "$EPS/epsilon/build/rules.simulator.mak" <<'FIN'

# Lyra : système original (simulateur)
$(call create_goal,lyra, \
  lyra \
  eadk \
  ion \
  kandinsky \
  liba_bridge \
  omg \
  sdl \
)
FIN

# 5. Compilation
mkdir -p "$SORTIE"
cd "$EPS/epsilon"
if [ "${1:-}" != appareil ]; then
  echo "Simulateur…"
  make -s -j"$JOBS" PLATFORM=simulator lyra.bin
  cp output/release/linux/lyra.bin "$SORTIE/lyra-simulateur.bin"
fi
if [ "${1:-}" != simulateur ]; then
  for modele in n0110 n0115 n0120; do
    echo "Calculatrice $modele…"
    # l'en-tête (version attendue) est recompilé à chaque fois
    rm -f "output/release/$modele/shared/ion/src/device/userland/drivers/userland_header.cpp.o"
    make -s -j"$JOBS" PLATFORM="$modele" APP_VERSION="$VERSION" lyra.A.dfu lyra.B.dfu
    mkdir -p "$SORTIE/dfu/$modele"
    cp "output/release/$modele/lyra.A.dfu" "output/release/$modele/lyra.B.dfu" "$SORTIE/dfu/$modele/"
  done
  python3 "$ICI/outils/faire_installeur.py" "$SORTIE/dfu" "$SORTIE/installer-lyra.html" "$VERSION"
fi

echo
echo "Terminé (version annoncée par défaut : $VERSION ; la page d'installation l'adapte)."
ls -1 "$SORTIE"
