TARGET = ratchet_junto
OBJS = main.o logica.o dibujo.o puente.o codigo.o kubridge.o snd989.o snd_spu.o snd_me.o snd_me_core.o esc_trab.o
CFLAGS = -O2 -G0 -Wall -Wno-unused -Wno-parentheses -Wno-misleading-indentation -Wno-unused-value -Wno-stringop-truncation -Wno-format-truncation -fno-strict-aliasing -DJUNTO -DSONIDO $(EXTRA)
ASFLAGS = $(CFLAGS) -DBASE_ALTA=0x08C0
LIBS = -ljpeg -lpspgu -lpspge -lpspaudio -lpsppower -lpsprtc -lpspdebug -lm
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = Ratchet: Veldin
PSP_LARGE_MEMORY = 1
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
