TARGET = ratchet_logica
OBJS = main.o puente.o codigo.o kubridge.o
CFLAGS = -O2 -G0 -Wall -Wno-unused -Wno-parentheses -Wno-misleading-indentation -fno-strict-aliasing $(EXTRA)
ASFLAGS = $(CFLAGS) -DBASE_ALTA=0x08C0
LIBS = -lpsppower -lm
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = Ratchet logica: $(if $(findstring VIGIA,$(EXTRA)),diagnostico,Veldin)
PSP_LARGE_MEMORY = 1
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
