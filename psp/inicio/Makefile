TARGET = ratchet_inicio
OBJS = main.o sysctrl.o
CFLAGS = -O2 -G0 -Wall -Wno-unused -Wno-parentheses -Wno-misleading-indentation -Wno-unused-value -Wno-format-truncation -Wno-stringop-truncation -Wno-clobbered -fno-strict-aliasing $(EXTRA)
LIBS = -ljpeg -lpspjpeg -lpsputility -lpspaudio -lpspgu -lpspge -lpsppower -lm
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = Ratchet & Clank
PSP_LARGE_MEMORY = 1
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
