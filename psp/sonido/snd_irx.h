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
#else
#define ME_SLOTS_SIZE 0x1D0000      /* cabe en los 2 MB propios del segundo procesador, detrás de los primeros 128 KB */
#endif
int snd_irx_idle(void);
unsigned long long snd_usec(void);
#endif
