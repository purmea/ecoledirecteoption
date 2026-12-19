# Lyra pour NumWorks — application externe (.nwa)
#
# D'après l'application d'exemple de NumWorks (epsilon-sample-app-c) :
# Copyright (c) 2022 NumWorks. All rights reserved.
# Redistribution and use in source and binary forms, with or without
# modification, are permitted under the terms of the BSD License.
#
#   make          -> output/lyra.nwa (à installer sur la calculatrice)
#   make sim      -> output/lyra.nwb (pour le simulateur NumWorks)

Q ?= @
CC = arm-none-eabi-gcc
HOSTCC ?= gcc
BUILD_DIR = output
NWLINK = npx --yes -- nwlink@1.0.0

src = $(addprefix src/,main.c ui.c editor.c num.c expr.c layout.c calculs.c grapheur.c parametres.c)

CFLAGS = -std=gnu99 -Os -Wall -Wno-unused-function
DEVICE_CFLAGS = $(CFLAGS) $(shell $(NWLINK) eadk-cflags-device)
DEVICE_CFLAGS += -fdata-sections -ffunction-sections -flto -fno-fat-lto-objects -fwhole-program -fvisibility=internal
DEVICE_LDFLAGS = $(shell $(NWLINK) eadk-ldflags-device) --specs=nano.specs
DEVICE_LDFLAGS += -Wl,-e,main -Wl,-u,eadk_app_name -Wl,-u,eadk_app_icon -Wl,-u,eadk_api_level -Wl,--gc-sections
DEVICE_LDFLAGS += -flinker-output=nolto-rel

.PHONY: build sim clean
build: $(BUILD_DIR)/lyra.nwa

obj = $(patsubst src/%.c,$(BUILD_DIR)/%.o,$(src))

$(BUILD_DIR)/lyra.nwa: $(obj) $(BUILD_DIR)/icon.o
	@echo "LD      $@"
	$(Q) $(CC) $(DEVICE_CFLAGS) $(DEVICE_LDFLAGS) $^ -lm -o $@

$(BUILD_DIR)/%.o: src/%.c src/*.h | $(BUILD_DIR)
	@echo "CC      $<"
	$(Q) $(CC) $(DEVICE_CFLAGS) -c $< -o $@

.PHONY: check
check: $(BUILD_DIR)/lyra.bin

$(BUILD_DIR)/lyra.bin: $(BUILD_DIR)/lyra.nwa
	@echo "BIN     $@"
	$(Q) $(NWLINK) nwa-bin $< $@

$(BUILD_DIR)/icon.o: src/icon.png | $(BUILD_DIR)
	@echo "ICON    $<"
	$(Q) $(NWLINK) png-icon-o $< $@

sim: $(BUILD_DIR)/lyra.nwb

$(BUILD_DIR)/lyra.nwb: $(src) src/*.h | $(BUILD_DIR)
	@echo "SIM     $@"
	$(Q) $(HOSTCC) $(CFLAGS) -O1 -g $(shell $(NWLINK) eadk-cflags-simulator) $(src) $(shell $(NWLINK) eadk-ldflags-simulator) -lm -o $@

$(BUILD_DIR):
	$(Q) mkdir -p $@

clean:
	$(Q) rm -rf $(BUILD_DIR)
