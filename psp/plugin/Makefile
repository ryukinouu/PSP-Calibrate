TARGET = calibrate
OBJS = main.o core.o sysctrl.o exports.o

CFLAGS = -O2 -G0 -Wall -Wextra -Werror -fno-pic -fno-strict-aliasing -mno-check-zero-division

PSP_FW_VERSION = 660

BUILD_PRX = 1
PRX_EXPORTS = exports.exp

USE_KERNEL_LIBC = 1
USE_KERNEL_LIBS = 1

PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build_prx.mak

main.o core.o: ../common/cal_core.h ../common/cal_core.c
