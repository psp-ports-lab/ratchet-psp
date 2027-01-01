/* Lado de la CPU de la mezcla en el Media Engine.
 *
 * La CPU conserva su mezclador (snd_spu.c) como espejo: cada orden del módulo de audio se aplica aquí y además va a una cola
 * que el ME lee antes de cada bloque; al terminar, el ME devuelve lo que el módulo puede preguntar (envolvente, posición y fin
 * de cada voz). Si el ME deja de contestar, la CPU sigue desde ese espejo.
 *
 * Etapas: 1) al llegar al primer menú se arranca y se le pasa el estado; 2) durante VERIFY bloques mezclan los dos y se compara
 * muestra por muestra (suena lo de la CPU); 3) si todo fue igual, mezcla solo el ME y el hilo de sonido duerme mientras. */
#include "snd_irx.h"
#include "snd_spu.h"
#include "snd_me.h"
#include "platform.h"
#include <string.h>

#ifndef SND_HOST
#include <pspkernel.h>
#include <pspiofilemgr.h>
#include <stdio.h>
SceUID kuKernelLoadModule(const char *ruta, int marcas, SceKernelLMOption *op);      /* kubridge.S */
extern int psp_snd_on;                  /* snd_psp.c */
#endif

#ifdef SND_HOST
#define UNC(p) (p)
#define VERIFY 100
#else
#define UNC(p) ((__typeof__(p))((unsigned int)(p) | 0x40000000))
#ifndef COTEJO
#define COTEJO 400
#endif
#define VERIFY COTEJO                      /* 4,6 s */
#endif
#define LIMIT 60000                     /* µs sin respuesta para darlo por perdido */

static me_box g_box_mem;
static me_mirror g_mirror;
static spu_state g_copy;
#define BOX ((volatile me_box *)UNC(&g_box_mem))
#ifdef ME_HILO
unsigned char *me_local;
#elif defined(SND_HOST)
unsigned char me_local[0x20000 + ME_SLOTS_SIZE + 64] __attribute__((aligned(64)));
#endif

enum { OFF, READY, CHECK, LIVE };
static volatile int g_mode;             /* solo lo cambia el hilo de sonido, salvo OFF -> READY */
volatile int snd_me_on;
static unsigned int g_tail, g_drained, g_seq, g_touch[48], g_touch_end[2], g_checked, g_retries;
static volatile int g_full;
static unsigned int g_wait = 500, g_blocks, g_lat, g_lat_max, g_ticks;   /* medidas */

/* La orden va primero y el espejo después: si el hilo de sonido entra en el medio, el ME ya la tiene. */
static void push(unsigned int op, unsigned int a, unsigned int b) {
    unsigned int t = g_tail;
    if (t - g_drained >= ME_Q) {
        g_full = 1;
        return;
    }
    volatile __typeof__(g_box_mem.q[0]) *q = &BOX->q[t % ME_Q];
    q->op = op; q->a = a; q->b = b;
    g_tail = ++t;
    int core = a & 1, reg = a >> 8 & 255;
    if (op == ME_SWITCH && (reg == 0x15 || reg == 0x16))
        for (int i = 0; i < 24; i++)
            if (b >> i & 1) g_touch[core * 24 + i] = t;
    if (op == ME_SWITCH && (reg == 0x15 || reg == 0x17)) g_touch_end[core] = t;
    if (op == ME_ADDR && (a >> 1 & 31) < 24) g_touch[core * 24 + (a >> 1 & 31)] = t;
    if (op == ME_SILENCE)
        for (int i = 0; i < 48; i++) g_touch[i] = t;
}

/* Escriben dos hilos, el de efectos y el de música: sin esto, si uno corta al otro en el medio, la cuenta retrocede y se pierden órdenes. */
void snd_me_push(unsigned int op, unsigned int a, unsigned int b) {
#ifdef SND_HOST
    push(op, a, b);
#else
    int k = sceKernelCpuSuspendIntr();
    push(op, a, b);
    sceKernelCpuResumeIntr(k);
#endif
}

static void submit(int job, short *out, int n) {
    volatile me_box *b = BOX;
    b->job = job; b->tail = g_tail; b->n = n; b->out = out; b->state = &g_copy; b->mirror = &g_mirror;
#ifdef SND_HOST
    me_step(b);
    b->done = ++g_seq;
#else
    __asm__ volatile("sync");
    b->req = ++g_seq;
    __asm__ volatile("sync");
#endif
}

static int finish(unsigned int first) {
#ifndef SND_HOST
    unsigned int t = sceKernelGetSystemTimeLow(), d;
    if (first) sceKernelDelayThread(first);
    while (BOX->done != g_seq) {
        if (sceKernelGetSystemTimeLow() - t > LIMIT || BOX->link.asleep) return 0;
        sceKernelDelayThread(100);
    }
    if (first) {
        d = sceKernelGetSystemTimeLow() - t;
        g_lat += d;
        if (d > g_lat_max) g_lat_max = d;
        g_wait = (g_wait * 7 + (d > 250 ? d - 100 : 150)) / 8;
        g_blocks++;
        g_ticks += BOX->ticks;
    }
    sceKernelDcacheInvalidateRange(&g_mirror, sizeof g_mirror);
#endif
    g_drained = BOX->tail;
    return 1;
}

/* La CPU retoma. Las voces siguen donde iban, sin su historia: a lo más, un chasquido. */
static void lost(const char *why) {
    snd_me_on = 0;
    if (g_mode == LIVE)
        for (int i = 0; i < 48; i++) {
            spu_voice *p = &spu_v[i];
            if (p->state & 0x80) p->state = 0, p->env = 0;
            p->pos = 0x10000; p->left = -1; p->nkeep = 4; p->blind = 8;
            memset(p->keep, 0, sizeof p->keep);
        }
    spu_st.rv_now = ~spu_st.rv_want;
    g_mode = OFF;
    psp_log("sonido: el Media Engine deja de mezclar (%s); sigue la CPU", why);
}

#ifdef SND_DIAG
/* ---- Diagnóstico (SND_DIAG=1 al enlazar) ----
 * Con la carrera en marcha, cada AGAIN bloques la CPU toma el estado del ME y durante RECHECK bloques mezclan los dos y se compara.
 * El resto del tiempo se guarda lo que suena en la memoria que la CPU usa para mezclar; cada AGAIN bloques, o al sacar una foto
 * con L + SELECT, los últimos 9,6 s van a sonido/sNN.wav. */
#define AGAIN 3000                      /* 35 s */
#define RECHECK 300
#define WAV_N (ME_SLOTS_SIZE / 4 & ~255u)
static unsigned int g_run, g_goal = VERIFY, g_wav_w, g_wav_have, g_wav_ask, g_rec_busy, g_wav_num, g_race;
static SceUID g_wav_sema = -1;

void snd_diag_wav(void) { g_wav_ask = 1; }

static int wav_thread(SceSize args, void *argp) {
    char path[300];
    snprintf(path, sizeof path, "%s/sonido", g_dir);
    sceIoMkdir(path, 0777);
    for (;;) {
        sceKernelWaitSema(g_wav_sema, 1, NULL);
        const unsigned int *ring = spu_st.slots, have = g_wav_have, from = g_wav_w + WAV_N - have;
        unsigned int h[11] = { 0x46464952, 36 + have * 4, 0x45564157, 0x20746D66, 16, 0x00020001, 22050, 88200, 0x00100004, 0x61746164, have * 4 };
        snprintf(path, sizeof path, "%s/sonido/s%02u.wav", g_dir, g_wav_num % 20);
        SceUID fd = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
        if (fd >= 0) {
            sceIoWrite(fd, h, sizeof h);
            for (unsigned int i = 0, n; i < have; i += n) {
                unsigned int at = (from + i) % WAV_N;
                n = have - i < 2048 ? have - i : 2048;
                if (n > WAV_N - at) n = WAV_N - at;
                sceIoWrite(fd, ring + at, n * 4);
            }
            sceIoClose(fd);
        }
        psp_log("sonido: s%02u.wav (%u muestras)", g_wav_num++ % 20, have);
        g_wav_have = g_wav_w = 0;
        g_rec_busy = 0;
    }
    return 0;
}

/* Lo que se acaba de mezclar, a 22050 Hz: una de cada dos muestras de salida. */
static void keep(const short *out, int n) {
    if (g_rec_busy) return;
    unsigned int *to = (unsigned int *)spu_st.slots + g_wav_w;
    const unsigned int *s = (const unsigned int *)out;
    for (int i = 0; i < n; i++) to[i] = s[2 * i];
    g_wav_w = (g_wav_w + n) % WAV_N;
    if (g_wav_have < WAV_N) g_wav_have += n;
    if (!g_wav_ask || g_wav_have < 22050) return;
    if (g_wav_sema < 0) {
        g_wav_sema = sceKernelCreateSema("wav", 0, 0, 1, NULL);
        sceKernelStartThread(sceKernelCreateThread("wav", wav_thread, 0x18, 0x2000, PSP_THREAD_ATTR_USER, NULL), 0, NULL);
    }
    g_wav_ask = 0;
    g_rec_busy = 1;
    sceKernelSignalSema(g_wav_sema, 1);
}

/* La CPU toma el estado del ME. 0: no contestó. Si entró una orden mientras tanto, se intenta en el bloque siguiente. */
static int resync(void) {
    unsigned int tail = g_tail;
    void *slots = spu_st.slots;
    sceKernelDcacheInvalidateRange(&g_copy, sizeof g_copy);
    sceKernelDcacheInvalidateRange(spu_st.ram + 0x1E8000, SPU_RAM_SIZE - 0x1E8000);
    submit(ME_SAVE, 0, 0);
    if (!finish(0)) return 0;
    if (g_tail != tail || !snd_irx_idle()) return 1;
    sceKernelDcacheInvalidateRange(&g_copy, sizeof g_copy);
    sceKernelDcacheInvalidateRange(spu_st.ram + 0x1E8000, SPU_RAM_SIZE - 0x1E8000);
    memcpy(&spu_st, &g_copy, sizeof g_copy);
    spu_cache(slots, ME_SLOTS_SIZE);
    g_wav_have = g_wav_w = 0;
    g_checked = g_retries = 0;
    g_goal = RECHECK;
    g_run = 0;
    g_mode = CHECK;
    psp_log("sonido: se compara otra vez, %d voces, reverberación %d", spu_active(), spu_rv_mode);
    return 1;
}
#undef VERIFY
#define VERIFY g_goal
#endif

static int load(void) {
    spu_cache(spu_st.slots, ME_SLOTS_SIZE);   /* los dos empiezan sin nada decodificado: así dan lo mismo */
    memcpy(&g_copy, &spu_st, sizeof g_copy);
#ifndef SND_HOST
    sceKernelDcacheWritebackInvalidateAll();
#endif
    g_drained = g_tail;
    for (int i = 0; i < 48; i++) g_touch[i] = g_tail;
    g_touch_end[0] = g_touch_end[1] = g_tail;
    g_full = 0;
    g_checked = 0;
    snd_me_on = 1;   /* antes de esperar: lo que llegue mientras tanto queda en la cola */
    submit(ME_LOAD, 0, 0);
    if (!finish(0)) return 0;
    g_mode = CHECK;
    return 1;
}

int snd_me_block(short *out, int n) {
    if (g_mode == READY && snd_irx_idle() && !load())
        lost("no tomó el estado");
    if (g_mode < CHECK)
        return -1;
    if (g_full) {
        lost("cola llena");
        return -1;
    }
#ifdef SND_DIAG
    if (g_mode == LIVE) {
        g_run++;
        if (spu_active() >= 10) g_race++;
        if (g_race == AGAIN / 2) {
            g_race++;
            g_wav_ask = 1;
        }
        if (g_race >= AGAIN && !g_rec_busy && !g_wav_ask && snd_irx_idle()) {
            if (!resync()) {
                lost("no dio su estado");
                return -1;
            }
            if (g_mode == CHECK) g_race = 0;
        }
    }
#endif
    unsigned int tail = g_tail;
    if (g_mode == CHECK) {
        static short lo[2 * SPU_MAX_N], cmp[4 * SPU_MAX_N] __attribute__((aligned(64)));
#ifndef SND_HOST
        sceKernelDcacheInvalidateRange(cmp, sizeof cmp);
#endif
        submit(ME_MIX, cmp, n);
        int irq = spu_mix(lo, n), bad = -1;
        spu_up2(lo, out, n);
        if (!finish(100)) {
            lost("no contesta");
            return irq;
        }
        for (int i = 0; i < 4 * n && bad < 0; i++)
            if (cmp[i] != out[i]) bad = i;
        for (int i = 0; i < 48 && bad < 0; i++)
            if ((int)(g_touch[i] - tail) <= 0 &&   /* si no, una orden entró mientras se esperaba */
                (g_mirror.v[i].state != spu_v[i].state || g_mirror.v[i].env != spu_v[i].env || g_mirror.v[i].nax != spu_v[i].nax))
                bad = 10000 + i;
        if (bad < 0 && (irq != (int)BOX->irq || ((int)(g_touch_end[0] - tail) <= 0 && g_mirror.endx[0] != spu_st.endx[0]) ||
                        ((int)(g_touch_end[1] - tail) <= 0 && g_mirror.endx[1] != spu_st.endx[1])))
            bad = 20000;
        if (bad >= 0) {
            int many = 0, top = 0;
            for (int i = 0; i < 4 * n; i++) {
                int d = cmp[i] > out[i] ? cmp[i] - out[i] : out[i] - cmp[i];
                many += d != 0;
                if (d > top) top = d;
            }
            psp_log("sonido: %d muestras distintas de %d, diferencia máxima %d, %d voces, reverberación %d", many, 4 * n, top, spu_active(), spu_rv_mode);
            psp_log("sonido: bloque %u distinto en el Media Engine (%d: %d, CPU %d)", g_checked, bad, bad < 4 * n ? cmp[bad] : 0,
                    bad < 4 * n ? out[bad] : 0);
            /* Una orden que entró justo en el medio la ven en bloques distintos: se vuelve a empezar unas veces. */
            if (++g_retries < 6) {
                snd_me_on = 0;
                g_mode = READY;
            } else
                lost("no da lo mismo");
        } else if (++g_checked == VERIFY) {
            g_mode = LIVE;
            g_blocks = g_lat = g_lat_max = g_ticks = 0;
            psp_log("sonido: %d bloques iguales; mezcla el Media Engine", VERIFY);
        }
        return irq;
    }
#ifndef SND_HOST
    sceKernelDcacheInvalidateRange(out, n * 8);
#endif
    submit(ME_MIX, out, n);
    if (!finish(g_wait)) {
        lost(BOX->link.asleep ? "reposo" : "no contesta");
        return -1;
    }
    for (int i = 0; i < 48; i++) {   /* salvo lo que una orden posterior ya cambió */
        if ((int)(g_touch[i] - tail) > 0) continue;
        spu_v[i].nax = g_mirror.v[i].nax;
        spu_v[i].lsa = g_mirror.v[i].lsa;
        spu_v[i].env = g_mirror.v[i].env;
        spu_v[i].state = g_mirror.v[i].state;
    }
    for (int c = 0; c < 2; c++)
        if ((int)(g_touch_end[c] - tail) <= 0) spu_st.endx[c] = g_mirror.endx[c];
    spu_rv_mode = BOX->rv_mode;
#ifdef SND_DIAG
    keep(out, n);
#endif
    return BOX->irq;
}

#ifdef SND_HOST
void snd_me_frame(int ready) { if (g_mode == OFF && ready) g_mode = READY; }
#else
int snd_me_taken(void) { return BOX->link.taken; }
int snd_me_live(void) { return g_mode == LIVE; }
/* Encargos del dibujo: solo con el sonido ya comprobado. Los hace un hilo a la vez. */
static unsigned int g_seq2;
int me_libre(void) { return g_mode == LIVE && !BOX->link.asleep; }
int me_encarga(void (*fn)(void *, unsigned char *, unsigned int, void (*)(void)), void *arg) {
    volatile me_box *b = BOX;
    if (!me_libre() || b->done2 != g_seq2) return 0;
    b->fn = fn; b->arg = arg;
    __asm__ volatile("sync");
    b->req2 = ++g_seq2;
    __asm__ volatile("sync");
    return 1;
}
int me_termino(void) { return BOX->done2 == g_seq2 ? 1 : BOX->link.asleep || g_mode != LIVE ? -1 : 0; }
void snd_me_inner(const void *p, unsigned int n) { BOX->link.inner_n = n; BOX->link.inner = (unsigned int)p; }

#ifdef ME_HILO
static int me_thread(SceSize args, void *argp) { me_main(BOX); return 0; }
#endif

static void start(void) {
    volatile me_box *b = BOX;
    static int cleaned;
    if (!cleaned) {
        memset(&g_box_mem, 0, sizeof g_box_mem);
        sceKernelDcacheWritebackInvalidateRange(&g_box_mem, sizeof g_box_mem);
        cleaned = 1;
    }
    b->beat = b->stop = b->stopped = 0;
    b->done = b->req = g_seq;
    b->done2 = b->req2 = ++g_seq2;
    b->link.entry = (unsigned int)me_main;
    b->link.status = 0;
#ifdef ME_HILO
    b->link.status = 1;
    sceKernelStartThread(sceKernelCreateThread("me", me_thread, 0x13, 0x4000, PSP_THREAD_ATTR_USER, NULL), 0, NULL);
#else
    char path[300];
    int st = 0;
    if (sceIoDevctl("kemulator:", 3, NULL, 0, NULL, 0) == 0)
        return;
    static int mod = -1, r = -1;
    if (mod < 0) {
        snprintf(path, sizeof path, "%s/ratchet_me.prx", g_dir);
        void *arg = (void *)&b->link;
        mod = kuKernelLoadModule(path, 0, NULL);
        r = mod >= 0 ? sceKernelStartModule(mod, sizeof arg, &arg, &st, NULL) : mod;
    }
    b->link.want++;
    for (int i = 0; i < 300 && r >= 0 && !b->link.status; i++) sceKernelDelayThread(1000);
    if (r < 0 || b->link.status != 1) {
        psp_log("sonido: el Media Engine no está disponible (%08x, %08x, estado %d); mezcla la CPU", mod, r, b->link.status);
        return;
    }
#endif
    for (int i = 0; i < 50 && !b->beat; i++) sceKernelDelayThread(1000);
    psp_log("sonido: Media Engine %s", b->beat ? "en marcha, se compara con la CPU" : "arrancado, pero no contesta; mezcla la CPU");
    g_retries = 0;
    if (b->beat) g_mode = READY;
}

void snd_me_frame(int ready) {
    static int n;
    if (psp_snd_on && ready && n < 60 && ++n == 60) start();
}

void snd_me_resume(void) {
    if (!snd_me_taken()) return;
    for (int i = 0; i < 200 && g_mode != OFF; i++) sceKernelDelayThread(1000);   /* el hilo de sonido nota el corte solo */
    if (g_mode == OFF) start();
}

void snd_me_halt(void) {
    if (!snd_me_taken()) return;
    BOX->stop = 1;
    for (int i = 0; i < 100000 && !BOX->stopped && !BOX->link.asleep; i++) __asm__ volatile("nop");
}

void snd_me_log(void) {
#ifdef VEME
    { volatile me_box *b = BOX; psp_log("COMPRUEBA ME: ram %u leidas %u mal (%u cambian), propia %u vueltas %u mal, estado %u mal, modo %d", b->ram_n, b->ram_mal, b->ram_dos, b->propia_n / 128, b->propia_mal, b->estado_mal, g_mode);
      static unsigned v; for (; v < b->ej_n && v < 12; v++) psp_log("  ejemplo clase %u en %x: %08x, debia %08x", b->ej[v].clase, b->ej[v].dir, b->ej[v].leido, b->ej[v].debia); }
#endif
    if (g_mode != LIVE || !g_blocks) return;
    psp_log("sonido: Media Engine: %u bloques, respuesta en %u us (máx. %u), %u pasos de su reloj por bloque, %u órdenes, %u bloques reparados", g_blocks,
            g_lat / g_blocks, g_lat_max, g_ticks / g_blocks, g_tail, BOX->reparados);
    g_blocks = g_lat = g_lat_max = g_ticks = 0;
}
#endif
