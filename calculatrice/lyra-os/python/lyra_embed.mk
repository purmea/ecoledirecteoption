# Lyra : génération des sources de MicroPython (port « embed ») pour la calculatrice.
# Utilisé par construire.sh :
#   make -f lyra_embed.mk MICROPYTHON_TOP=<sources de MicroPython>
# Produit micropython_embed/ (sources du cœur et en-têtes générés).

# Fichiers de Lyra et modules de MicroPython à analyser (qstr, modules)
SRC_QSTR += mod_lyra.c lyra_port.c $(MICROPYTHON_TOP)/extmod/modrandom.c

include $(MICROPYTHON_TOP)/ports/embed/embed.mk

CFLAGS += -I$(TOP)/shared/readline

all: lyra-extra

.PHONY: lyra-extra
lyra-extra: micropython-embed-package
	$(Q)$(MKDIR) -p $(PACKAGE_DIR)/extmod $(PACKAGE_DIR)/shared/readline
	$(Q)$(CP) $(TOP)/extmod/modrandom.c $(PACKAGE_DIR)/extmod/
	$(Q)$(CP) $(TOP)/shared/readline/readline.h $(PACKAGE_DIR)/shared/readline/
	$(Q)$(CP) $(TOP)/LICENSE $(PACKAGE_DIR)/LICENSE
