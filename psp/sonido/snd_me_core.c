/* El mezclador de snd_spu.c corriendo en el Media Engine, con estado propio en la memoria interna de ese procesador (2 MB que
 * no pasan por el bus de la CPU). De la RAM solo lee el ADPCM y las órdenes, y escribe el resultado.
 *
 * Reglas de este archivo: nada de llamadas al sistema ni de variables globales (compartirían líneas de caché con las de la CPU: todo
 * va en la memoria propia), y toda memoria compartida se baja o se suelta de la caché a mano.
 * ME_HILO (link_game.py): un hilo de la CPU hace de Media Engine, para probar el protocolo en un emulador. */
#include "snd_irx.h"
#define SND_ME
#if defined(ME_HILO) || defined(SND_HOST)
#ifndef ME_HILO
extern unsigned char me_local[];
#endif
#define ME_LOCAL me_local
#else
#define ME_LOCAL ((unsigned char *)0x80010000)
#endif
#define ME_HOT ME_LOCAL                         /* 9 KB: lo que se toca en cada muestra */
#define SPU_ST (*(spu_state *)(ME_LOCAL + 0x2800))
#define ME_RING (ME_LOCAL + 0x8000)             /* 96 KB: reverberación */
#define ME_SLOTS (ME_LOCAL + 0x20000)           /* muestras decodificadas */
#include "snd_spu.h"
typedef char me_state_ok[sizeof(spu_state) <= 0x57C0 ? 1 : -1];
#define ME_AT (*(unsigned int *)(ME_LOCAL + 0x7FC0))      /* por dónde va en la cola de órdenes */
#define spu_init me_spu_init
#define spu_cache me_spu_cache
#define spu_set_param me_spu_set_param
#define spu_get_param me_spu_get_param
#define spu_set_switch me_spu_set_switch
#define spu_get_switch me_spu_get_switch
#define spu_set_addr me_spu_set_addr
#define spu_get_addr me_spu_get_addr
#define spu_set_core_attr me_spu_set_core_attr
#define spu_set_reverb me_spu_set_reverb
#define spu_write me_spu_write
#define spu_read me_spu_read
#define spu_mix me_spu_mix
#define spu_up2 me_spu_up2
#define spu_active me_spu_active
#define spu_silence me_spu_silence
#define spu_work me_spu_work
#define snd_usec() 0ull
#include "snd_spu.c"

#if defined(ME_HILO) || defined(SND_HOST)
#define CACHE_RANGE(op, p, n) ((void)0)
#define SYNC() __asm__ volatile("" ::: "memory")
#define TICKS_RESET() ((void)0)
#define TICKS() 0u
#else
/* Cada operación va dos veces, como en las librerías que ya usan el ME. */
#define CACHE_RANGE(op, p, n) do {                                                             \
        unsigned int a_ = (unsigned int)(p) & ~63u, e_ = (unsigned int)(p) + (n);              \
        for (; a_ < e_; a_ += 64) __asm__ volatile("cache " #op ", 0(%0)\n\tcache " #op ", 0(%0)" :: "r"(a_) : "memory"); \
        __asm__ volatile("sync" ::: "memory"); } while (0)
#define SYNC() __asm__ volatile("sync" ::: "memory")
#define TICKS_RESET() __asm__ volatile("mtc0 $0, $9")
#define TICKS() ({ unsigned int t_; __asm__ volatile("mfc0 %0, $9" : "=r"(t_)); t_; })
#endif
#define DROP(p, n) CACHE_RANGE(0x19, p, n)      /* suelta sin bajar: lo escribió la CPU */
#define FLUSH(p, n) CACHE_RANGE(0x1b, p, n)     /* baja y suelta */

static __attribute__((noinline)) void me_load(volatile me_box *b) {
    DROP(b->state, sizeof(spu_state));
    memcpy(&SPU_ST, b->state, sizeof(spu_state));
    DROP(SPU_ST.ram, RV_BASE);
    DROP(SPU_ST.ram + RV_BASE, SPU_RAM_SIZE - RV_BASE);
    memcpy(RV_RING, SPU_ST.ram + RV_BASE, SPU_RAM_SIZE - RV_BASE);
    memset(HOT, 0, sizeof *HOT);
    bell_init();
    spu_cache(ME_SLOTS, ME_SLOTS_SIZE);
}

static __attribute__((noinline)) void me_order(unsigned int op, unsigned int a, unsigned int v) {
    switch (op) {
    case ME_PARAM: spu_set_param(a, v); break;
    case ME_SWITCH: spu_set_switch(a, v); break;
    case ME_ADDR: spu_set_addr(a, v); break;
    case ME_ATTR: spu_set_core_attr(a, v); break;
    case ME_REVERB: g_rv_want = v; break;
    case ME_WRITE:
        DROP(g_ram + a, v);
        for (unsigned int p = a / PAGE; p <= (a + v - 1) / PAGE; p++)
            g_slot_of[p] = NO_SLOT;
        break;
    default: spu_silence(); break;
    }
}

void me_step(volatile me_box *b) {
    unsigned int at = ME_AT, tail = b->tail;
    ME_AT = tail;
    if (b->job == ME_LOAD) {
        me_load(b);
        return;
    }
    TICKS_RESET();
    while (at != tail) {
        volatile __typeof__(b->q[0]) *q = &b->q[at++ % ME_Q];
        me_order(q->op, q->a, q->b);
    }
    if (b->job == ME_SAVE) {   /* la CPU se pone al día para volver a comparar */
        memcpy(b->state, &SPU_ST, sizeof(spu_state));
        FLUSH(b->state, sizeof(spu_state));
        memcpy(SPU_ST.ram + RV_BASE, RV_RING, SPU_RAM_SIZE - RV_BASE);
        FLUSH(SPU_ST.ram + RV_BASE, SPU_RAM_SIZE - RV_BASE);
        spu_cache(ME_SLOTS, ME_SLOTS_SIZE);
        return;
    }
    short lo[2 * MAX_N];
    int n = b->n;
    short *out = b->out;
    b->irq = spu_mix(lo, n);
    spu_up2(lo, out, n);
    FLUSH(out, n * 8);
    me_mirror *m = b->mirror;
    for (int i = 0; i < 48; i++) {
        m->v[i].nax = spu_v[i].nax;
        m->v[i].lsa = spu_v[i].lsa;
        m->v[i].env = spu_v[i].env;
        m->v[i].state = spu_v[i].state;
    }
    m->endx[0] = g_endx[0];
    m->endx[1] = g_endx[1];
    FLUSH(m, sizeof *m);
    b->rv_mode = spu_rv_mode;
    b->ticks = TICKS();
}

#ifndef SND_HOST
#ifdef ME_HILO
#include <pspkernel.h>
#define PAUSE() sceKernelDelayThread(100)
#else
#define PAUSE() do { for (int i_ = 0; i_ < 400; i_++) __asm__ volatile("nop"); } while (0)   /* unos µs sin tocar el bus */
#endif
void me_main(volatile me_box *b) {
    unsigned int seq = b->done;
#ifndef ME_HILO
    __asm__ volatile("ctc1 $0, $31");
#endif
    b->beat = 1;
    while (!b->stop) {
        if (b->req == seq) {
            PAUSE();
            continue;
        }
        seq = b->req;
        SYNC();
        me_step(b);
        SYNC();
        b->done = seq;
    }
    b->stopped = 1;
    SYNC();
#ifndef ME_HILO
    for (;;)
        __asm__ volatile(".word 0x70000000");   /* halt */
#endif
}
#endif
