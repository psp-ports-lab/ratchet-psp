TARGET = ratchet_dibujo
OBJS = main.o
CFLAGS = -O2 -G0 -Wall -Wno-unused-parameter -Wno-misleading-indentation -Wno-unused-value
LIBS = -lpspgu -lpspge -lpsppower -lpspdebug -lm
BUILD_PRX = 1
PSP_FW_VERSION = 600
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = $(TITULO)
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
