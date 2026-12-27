# ratchet_video.prx: módulo de kernel que abre los 4 MB de memoria de video (PSP-2000 en adelante).
TARGET = ratchet_video
OBJS = main.o sysctrl.o
CFLAGS = -O2 -G0 -Wall -Wno-unused-parameter
BUILD_PRX = 1
USE_KERNEL_LIBC = 1
USE_KERNEL_LIBS = 1
PSP_FW_VERSION = 660
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build_prx.mak
