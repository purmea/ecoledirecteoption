# Lyra : module de compilation, importé dans l'arbre de compilation NumWorks
# par construire.sh (voir README.md).

$(call create_module,lyra,1,$(addprefix src/, \
  main.c \
  ui.c \
  editor.c \
  num.c \
  expr.c \
  unites.c \
  valeur.c \
  complexe.c \
  layout.c \
  calculs.c \
  grapheur.c \
  parametres.c \
  res_font.c \
  res_icons.c \
  fmt.c \
  work.c \
  widgets.c \
  proba.c \
  app_probas.c \
  app_inference.c \
  app_stats.c \
  app_regressions.c \
  app_equations.c \
  app_suites.c \
  app_finance.c \
  app_elements.c \
  res_elements.c \
  app_python.c \
  plat_ion.cpp \
) \
  python/lyra_port.c \
  python/mod_lyra.c \
  python/lyra_pylib.c \
  python/micropython_embed/extmod/modrandom.c \
  python/micropython_embed/shared/runtime/gchelper_generic.c \
  $(patsubst $(PATH_lyra)/%,%,$(wildcard $(PATH_lyra)/python/micropython_embed/py/*.c)) \
)

SFLAGS_lyra += -Wno-unused-function -Wno-missing-field-initializers

# MicroPython (sources produites par construire.sh dans python/micropython_embed)
PRIVATE_SFLAGS_lyra += -I$(PATH_lyra)/python -I$(PATH_lyra)/python/micropython_embed
