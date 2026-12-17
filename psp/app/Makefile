# PSP-Calibrate's calibration app: EBOOT.PBP, for PSP/GAME/Calibrate on the memory stick.
TARGET = Calibrate
OBJS = main.o gfx.o font_data.o input.o measure.o store.o core.o

CFLAGS = -O2 -G0 -std=gnu99 -Wall -Wextra -Werror -Wno-unused-parameter
LIBS = -lpsprtc -lm

PSP_FW_VERSION = 660
BUILD_PRX = 1
# The app needs little memory and behaves the same on every model.
PSP_LARGE_MEMORY = 0

EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = PSP-Calibrate
PSP_EBOOT_ICON = assets/ICON0.PNG
PSP_EBOOT_PIC1 = assets/PIC1.PNG

PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak

$(OBJS): $(wildcard *.h) ../common/cal_core.h ../common/cal_link.h
core.o: ../common/cal_core.c
