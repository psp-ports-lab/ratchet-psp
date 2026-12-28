TARGET = ratchet_recorre
OBJS = main.o sysctrl.o
CFLAGS = -O2 -G0 -Wall -Wno-unused -Wno-parentheses -Wno-misleading-indentation -Wno-format-truncation -Wno-stringop-truncation -fno-strict-aliasing $(EXTRA)
LIBS = -lpsputility -lpsppower -lm
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = Ratchet: recorrido de prueba
PSP_LARGE_MEMORY = 1
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
