# Lyra : module de compilation, importé dans l'arbre de compilation NumWorks
# par construire.sh (voir README.md).

$(call create_module,lyra,1,$(addprefix src/, \
  main.c \
  ui.c \
  editor.c \
  num.c \
  expr.c \
  layout.c \
  calculs.c \
  grapheur.c \
  parametres.c \
  res_font.c \
  res_icons.c \
  fmt.c \
  work.c \
  plat_ion.cpp \
))

SFLAGS_lyra += -Wno-unused-function -Wno-missing-field-initializers
