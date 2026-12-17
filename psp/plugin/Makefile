TARGET = calibrate
OBJS = main.o core.o menu.o raven/rsui.o raven/rsfont.o sysctrl.o exports.o

CFLAGS = -O2 -G0 -Wall -Wextra -Werror -fno-pic -fno-strict-aliasing -mno-check-zero-division
# The in-game menu's log, written only if the file is there already (raven/rsui.c)
CFLAGS += -DRS_LOG_FILE='"ms0:/calibrate-menu.log"'
INCDIR = .
LIBS = -lpsppower -lpsprtc_driver

PSP_FW_VERSION = 660

BUILD_PRX = 1
PRX_EXPORTS = exports.exp

USE_KERNEL_LIBC = 1
USE_KERNEL_LIBS = 1

PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build_prx.mak

main.o core.o: ../common/cal_core.h ../common/cal_core.c
main.o menu.o: menu.h
menu.o: raven/rsmenu.inc raven/rsui.h draw.h
raven/rsui.o: raven/rsui.h draw.h systemctrl.h
# The menu files shared with PSP-Connect are kept as they are there (without -Wextra)
raven/rsui.o raven/rsfont.o: CFLAGS += -Wno-extra
