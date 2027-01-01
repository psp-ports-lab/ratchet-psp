/* Lo que snd_spu.c, snd_me.c y snd_me_core.c esperan de quien los aloja (aquí, snd989.c). */
#ifndef SND_IRX_H
#define SND_IRX_H
#include <string.h>
#ifdef ME_HILO
#define SND_CACHE_SIZE 0x100000    /* prueba en el emulador: el resto hace de memoria del segundo procesador */
extern unsigned char *me_local;
#else
#define SND_CACHE_SIZE 0x1E0000     /* muestras ya decodificadas: lo que sobra de los 4 MB de memoria volátil */
#endif
#ifdef ME_HILO
#define ME_SLOTS_SIZE 0x40000
#define ME_OTROS_TAM 0x70000
#else
#define ME_SLOTS_SIZE 0x160000      /* cabe en los 2 MB propios del segundo procesador, detrás de los primeros 128 KB */
#define ME_OTROS_TAM 0x70000        /* y detrás, lo que usan los encargos que no son de sonido */
#endif
int snd_irx_idle(void);
unsigned long long snd_usec(void);
#endif
