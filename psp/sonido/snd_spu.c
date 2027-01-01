/* SPU2 por software para el módulo de audio del juego (ver snd_irx.c). Todo en enteros.
 * No incluye el ruido ni la modulación de tono: el módulo no los usa. SND_SIN_REVERB quita la reverberación. */
#include "snd_spu.h"
#include "snd_irx.h"
#include "snd_me.h"
#ifdef SND_ME
#undef ME_PUSH
#define ME_PUSH(op, a, b) ((void)0)
#endif
#include <string.h>
#if defined(__psp__) && !defined(SND_ME)
void sceKernelDcacheWritebackRange(const void *p, unsigned int size);
#endif

#ifndef SND_ME
spu_state spu_st;
#endif
#define ST SPU_ST
#define g_ram ST.ram
#define g_mvol ST.mvol
#define g_avol ST.avol
#define g_vmix ST.vmix
#define g_endx ST.endx
#define g_irqa ST.irqa
#define g_tsa ST.tsa
#define g_irq_on ST.irq_on
#define g_mmix ST.mmix
#define g_vmixe ST.vmixe
#define g_evol ST.evol
#define g_rv_on ST.rv_on
#define g_rv_want ST.rv_want
#define g_irq_hit ST.irq_hit
#define g_slot_of ST.slot_of
#define g_on ST.on
#define g_nslots ST.nslots
#define g_hand ST.hand
#define g_mark ST.mark
#define g_page_of ST.page_of
#define g_used ST.used
#define g_loud ST.loud
#define g_half_h ST.half_h
#define g_half_on ST.half_on
#define g_sub ST.sub
#define g_core ST.core
#define g_rv_now ST.rv_now
#define g_rv_pos ST.rv_pos
#define g_rv_mode ST.rv_kind
#define g_rv_quiet ST.rv_quiet
#define g_rv_d1 ST.rv_d1
#define g_rv_d2 ST.rv_d2
#define g_rv_fb ST.rv_fb
#define g_rv_last ST.rv_last
#define g_rv ST.rv
#define g_slots ((cache_slot *)ST.slots)

/* Lo que la mezcla toca en cada muestra va en la memoria interna de la PSP (16 KB en 0x00010000, tan rápida como la caché):
 * no hay fallos de caché ni se le quita caché al juego. El sonido usa los 9 KB finales; lo demás está libre. */
#define MAX_N SPU_MAX_N
typedef struct {
    int acc[2 * MAX_N];
    int half[MAX_N];                /* voces de poca frecuencia, a 11025 Hz */
    short bell[128][4];
    short buf[MAX_N * 9];           /* con el tono más alto (0x3FFF) hacen falta 2270 */
} spu_hot;
#if defined(SND_ME)
#define HOT ((spu_hot *)ME_HOT)
#elif defined(__psp__)
static spu_hot *g_hot_p = (spu_hot *)0x00011C00;
#define HOT g_hot_p
/* Con la mezcla en el Media Engine esa memoria es para el código del dibujo (interna.c): si la CPU vuelve a mezclar, usa RAM. */
void spu_hot_to_ram(void) {
    static spu_hot ram __attribute__((aligned(64)));
    if (g_hot_p == &ram) return;
    memcpy(&ram, g_hot_p, sizeof ram);
    g_hot_p = &ram;
}
#else
static spu_hot g_hot __attribute__((aligned(64)));
#define HOT (&g_hot)
#endif
typedef char hot_fits[sizeof(spu_hot) <= 0x2400 ? 1 : -1];
#define g_bell HOT->bell
#define g_half HOT->half

#define PAGE SPU_PAGE
#define NO_SLOT 255
#define SEEN SPU_SEEN     /* sin hueco, pero ya se leyó hasta el bloque que dice la marca */

/* Filtro del SPU2 (una campana de 4 muestras). B-spline cúbica: difiere de su tabla en menos de 4 %. */
static void bell_init(void) {
    for (int i = 0; i < 128; i++) {
        int t = i, u = 128 - i;
        g_bell[i][0] = u * u * u / 3072;                                   /* suma 4096 */
        g_bell[i][3] = t * t * t / 3072;
        g_bell[i][1] = (4 * 2097152 - 6 * t * t * 128 + 3 * t * t * t) / 3072;
        g_bell[i][2] = 4096 - g_bell[i][0] - g_bell[i][1] - g_bell[i][3];
    }
}

void spu_init(unsigned char *ram) {
    g_ram = ram;
    memset(spu_v, 0, sizeof spu_v);
    memset(ram, 0, SPU_RAM_SIZE);
    memset(HOT, 0, sizeof *HOT);
    ST.quiet = 4;
    memset((void *)g_on, 0, sizeof g_on);
    for (unsigned int i = 0; i < SPU_RAM_SIZE / PAGE; i++)
        g_slot_of[i] = NO_SLOT;
    bell_init();
    for (int c = 0; c < 2; c++) {
        g_mvol[c][0] = g_mvol[c][1] = g_avol[c][0] = g_avol[c][1] = 0;
        g_vmix[c][0] = g_vmix[c][1] = 0xFFFFFF;
        g_endx[c] = 0;
        g_irqa[c] = SPU_RAM_SIZE - 1;
        g_irq_on[c] = 0;
    }
}

/* Volumen de registro (15 bits con fase) a Q15. El modo deslizante (bit 15) no lo usa el juego. */
static int vol_q15(unsigned int v) {
    v &= 0x7FFF;
    return (int)(v & 0x4000 ? v | ~0x7FFFu : v) * 2;
}

/* Entradas de libsd: bits 0 núcleo, 1-5 voz, 8-15 registro. */
#define E_CORE(e) ((e) & 1)
#define E_VOICE(e) (((e) >> 1) & 31)

static spu_voice *voice_of(unsigned int e) {
    unsigned int n = E_VOICE(e);
    return n < 24 ? &spu_v[E_CORE(e) * 24 + n] : 0;
}

void spu_set_param(unsigned int e, unsigned int v) {
    spu_voice *p = voice_of(e);
    /* volumen o tono que ya estaba puesto: no gasta lugar en la cola del Media Engine */
    int r = (e >> 8) & 0xFF;
    if (p && ((r == 0 && p->voll == vol_q15(v)) || (r == 1 && p->volr == vol_q15(v)) || (r == 2 && p->pitch == (v & 0x3FFF))))
        return;
    ME_PUSH(ME_PARAM, e, v);
    int c = E_CORE(e);
    switch ((e >> 8) & 0xFF) {
    case 0x00: if (p) p->voll = vol_q15(v); break;
    case 0x01: if (p) p->volr = vol_q15(v); break;
    case 0x02: if (p) p->pitch = v & 0x3FFF; break;
    case 0x03: if (p) p->adsr1 = v; break;
    case 0x04: if (p) p->adsr2 = v; break;
    case 0x09: g_mvol[c][0] = vol_q15(v); break;
    case 0x0A: g_mvol[c][1] = vol_q15(v); break;
    case 0x08: if (c) g_mmix = v; break;
    case 0x0B: if (c) g_evol[0] = (short)v; break;
    case 0x0C: if (c) g_evol[1] = (short)v; break;
    case 0x0D: g_avol[c][0] = v & 0x8000 ? 0 : v; break;
    case 0x0E: g_avol[c][1] = v & 0x8000 ? 0 : v; break;
    default: break;   /* entrada en bloque */
    }
}

unsigned int spu_get_param(unsigned int e) {
    spu_voice *p = voice_of(e);
    if (!p)
        return 0;
    switch ((e >> 8) & 0xFF) {
    case 0x02: return p->pitch;
    case 0x05: return p->env;
    default: return 0;
    }
}

/* El mezclador corre en otro hilo y puede entrar en cualquier punto: la voz se apaga, se llena y recién se enciende. */
#define ORDEN() __asm__ volatile("" : : : "memory")

static void key_on(spu_voice *p) {
    p->state = 0;
    ORDEN();
    p->nax = p->ssa;
    p->lsa = p->ssa;
    p->lsa_fixed = 0;
    p->cnt = 0;
    p->pos = 0x10000;
    p->left = -1;
    p->blind = 0;
    p->nkeep = 4;
    p->keep[0] = p->keep[1] = p->keep[2] = p->keep[3] = 0;
    p->env = 1;      /* distinto de 0: el módulo toma ENVX = 0 como "voz terminada" */
    ORDEN();
    p->state = 1;
    ORDEN();
    g_on[p - spu_v] = 1;
    spu_kon_count++;
}

void spu_set_switch(unsigned int e, unsigned int v) {
    ME_PUSH(ME_SWITCH, e, v);
    int c = E_CORE(e);
    v &= 0xFFFFFF;
    switch ((e >> 8) & 0xFF) {
    case 0x15:
        g_endx[c] &= ~v;
        for (int i = 0; i < 24; i++)
            if (v >> i & 1)
                key_on(&spu_v[c * 24 + i]);
        break;
    case 0x16:
        for (int i = 0; i < 24; i++)
            if ((v >> i & 1) && spu_v[c * 24 + i].state) {
                spu_v[c * 24 + i].cnt = 0;
                spu_v[c * 24 + i].state = (spu_v[c * 24 + i].state & 0x80) | 4;
            }
        break;
    case 0x17: g_endx[c] = 0; break;
    case 0x18: g_vmix[c][0] = v; break;
    case 0x19: if (c) g_vmixe = v; break;   /* el derecho (0x1B) siempre va igual */
    case 0x1A: g_vmix[c][1] = v; break;
    default: break;   /* modulación y ruido */
    }
}

unsigned int spu_get_switch(unsigned int e) {
    return ((e >> 8) & 0xFF) == 0x17 ? g_endx[E_CORE(e)] : 0;
}

void spu_set_addr(unsigned int e, unsigned int v) {
    ME_PUSH(ME_ADDR, e, v);
    spu_voice *p = voice_of(e);
    switch ((e >> 8) & 0xFF) {
    case 0x1E: g_tsa[E_CORE(e)] = v; break;
    case 0x1F: g_irqa[E_CORE(e)] = v & ~15u; break;
    case 0x20: if (p) p->ssa = v & (SPU_RAM_SIZE - 16); break;
    case 0x21: if (p) { p->lsa = v & (SPU_RAM_SIZE - 16); p->lsa_fixed = 1; } break;
    case 0x22: if (p) p->nax = v & (SPU_RAM_SIZE - 16); break;
    default: break;
    }
}

unsigned int spu_get_addr(unsigned int e) {
    spu_voice *p = voice_of(e);
    if (!p)
        return 0;
    switch ((e >> 8) & 0xFF) {
    case 0x20: return p->ssa;
    case 0x21: return p->lsa;
    case 0x22: return p->nax;
    default: return 0;
    }
}

/* Atributo 1: habilitar la reverberación. 2: habilitar la IRQ del núcleo. */
void spu_set_core_attr(unsigned int e, unsigned int v) {
    ME_PUSH(ME_ATTR, e, v);
    if (e == 3)
        g_rv_on = v != 0;
    if ((e & ~1u) == 4)
        g_irq_on[e & 1] = v != 0;
}

void spu_write(unsigned int a, const void *src, unsigned int n) {
    if (a >= SPU_RAM_SIZE || n > SPU_RAM_SIZE - a || !n)
        return;
    memcpy(g_ram + a, src, n);
#if defined(__psp__) && !defined(SND_ME)
    if (snd_me_on)
        sceKernelDcacheWritebackRange(g_ram + a, n);
#endif
    ME_PUSH(ME_WRITE, a, n);
    ORDEN();
    for (unsigned int p = a / PAGE; p <= (a + n - 1) / PAGE; p++)
        g_slot_of[p] = NO_SLOT;
}

void spu_read(unsigned int a, void *dst, unsigned int n) {
    if (a < SPU_RAM_SIZE && n <= SPU_RAM_SIZE - a)
        memcpy(dst, g_ram + a, n);
}

#ifdef SND_HOST     /* cuenta de trabajo para la prueba en PC */
unsigned int spu_work[8];   /* muestras: mudas, directas, lineales, campana, con dos lados distintos; bloques: decodificados, copiados */
#ifdef SND_ME
#define WORK(i, n) ((void)0)
#else
#define WORK(i, n) (spu_work[i] += (n))
#endif
#else
#define WORK(i, n) ((void)0)
#endif

/* ADPCM de Sony: 16 bytes -> 28 muestras. Byte 0: filtro y desplazamiento; byte 1: 1 fin, 2 repetir, 4 inicio de bucle.
 * La historia del decodificador son las dos muestras anteriores a `o`. */
static const signed char k_f0[16] = { 0, 60, 115, 98, 122 };
static const signed char k_f1[16] = { 0, 0, -52, -55, -60 };

static void decode(const u8_t *b, short *o) {
    int sh = 16 + (b[0] & 15), f0 = k_f0[b[0] >> 4], f1 = k_f1[b[0] >> 4], h1 = o[-1], h2 = o[-2];
    const u8_t *e = b + 16;
    if (!f0) {
        for (b += 2; b < e; b++, o += 2) {
            unsigned int d = *b;
            o[0] = (int)(d << 28) >> sh;
            o[1] = (int)((d >> 4) << 28) >> sh;
        }
        return;
    }
    for (b += 2; b < e; b++, o += 2) {
        unsigned int d = *b;
        h2 = ((int)(d << 28) >> sh) + ((h1 * f0 + h2 * f1 + 32) >> 6);
        if (h2 != (short)h2) h2 = h2 < 0 ? -32768 : 32767;
        o[0] = h2;
        h1 = ((int)((d >> 4) << 28) >> sh) + ((h2 * f0 + h1 * f1 + 32) >> 6);
        if (h1 != (short)h1) h1 = h1 < 0 ? -32768 : 32767;
        o[1] = h1;
    }
}

/* Muestras ya decodificadas, por páginas de 64 bloques. Los autos comparten los mismos bucles de motor y cada bucle se
 * repite varias veces por segundo: con esto se decodifican una sola vez. La página se pierde al reescribir la RAM.
 * Cada bloque ocupa una línea de caché con todo lo suyo; vale si su marca es la de la página, que cambia con cada
 * asignación. */
typedef struct {
    short pcm[28];
    u32_t flags;
    u32_t mark;
} __attribute__((aligned(64))) cache_block;
typedef cache_block cache_slot[PAGE / 16];


void spu_cache(void *mem, unsigned int size) {
    unsigned int skip = -(__SIZE_TYPE__)mem & 63;
    int n = size < skip ? 0 : (size - skip) / sizeof(cache_slot);
    ST.slots = (char *)mem + skip;
    g_nslots = n > SEEN ? SEEN : n;
    g_hand = 0;      /* si la caché nueva es más chica, el turno viejo quedaba afuera y se escribía encima de lo que hay detrás */
    for (unsigned int i = 0; i < SPU_RAM_SIZE / PAGE; i++)
        g_slot_of[i] = NO_SLOT;
    for (int i = 0; i < g_nslots; i++) {
        g_page_of[i] = 0;
        g_used[i] = 0;
        for (int k = 0; k < PAGE / 16; k++)
            g_slots[i][k].mark = 0;
    }
}

/* Hueco de la página para leer su bloque k: marca << 8 | número, o NO_SLOT. Lo recibe recién cuando se lee por segunda
 * vez: la música y las locuciones, que pasan una sola vez y se reescriben, no desalojan a los bucles de los motores. */
static u32_t slot_for(unsigned int page, unsigned int k) {
    u32_t i = g_slot_of[page];
    if ((i & 255) < SEEN)
        return i;
    if (!g_nslots || i == NO_SLOT || k > i >> 8) {
        g_slot_of[page] = k << 8 | SEEN;
        return NO_SLOT;
    }
    while (g_used[g_hand]) {
        g_used[g_hand] = 0;
        g_hand = g_hand + 1 == g_nslots ? 0 : g_hand + 1;
    }
    u32_t n = g_hand;
    g_hand = g_hand + 1 == g_nslots ? 0 : g_hand + 1;
    if ((g_slot_of[g_page_of[n]] & 255) == n)
        g_slot_of[g_page_of[n]] = NO_SLOT;
    if (++g_mark >> 24)
        g_mark = 1;
    g_page_of[n] = page;
    return g_slot_of[page] = g_mark << 8 | n;
}

static inline void copy_words(short *to, const short *from, int n) {   /* n múltiplo de 4 o de 2, alineado a 4 */
    typedef u32_t __attribute__((may_alias)) word;
    const word *x = (const word *)from;
    word *y = (word *)to, *e = y + (n >> 1);
    if (n & 2)
        *y++ = *x++;
    while (y < e) {
        y[0] = x[0];
        y[1] = x[1];
        y += 2;
        x += 2;
    }
}

/* Lee el bloque que toca y deja sus 28 muestras en o (alineado a 4; antes de o está lo anterior de la voz). Con o = 0
 * la voz no se oye y solo avanza; al volver, la historia del decodificador tarda unos bloques en ser la correcta y
 * esos no se guardan. */
#if defined(VEME) && defined(SND_ME)
#define VE (*(volatile me_box **)(ME_LOCAL + 0x7FC8))
static __attribute__((noinline)) void ve_ej(unsigned clase, unsigned dir, unsigned leido, unsigned debia) {
    volatile me_box *b = VE; unsigned n = b->ej_n++;
    if (n < 12) b->ej[n].clase = clase, b->ej[n].dir = dir, b->ej[n].leido = leido, b->ej[n].debia = debia;
}
static __attribute__((noinline)) void ve_ram(unsigned int a) {
    const u32_t *x = (const u32_t *)(g_ram + a); const volatile u32_t *y = (const volatile u32_t *)((__UINTPTR_TYPE__)x | 0x40000000);
    VE->ram_n++;
    for (int i = 0; i < 4; i++) {
        u32_t u = x[i], v = y[i];
#ifdef FALLA
        if (VE->ram_n % FALLA == 7 && i == 2) u ^= 0x100;
#endif
        if (u != v) { u32_t w = y[i]; VE->ram_mal++; if (w != v) VE->ram_dos++; ve_ej(w != v ? 2 : 1, a + i * 4, u, v); }
    }
}
#define VE_RAM(a) ve_ram(a)
#else
#define VE_RAM(a) ((void)0)
#endif
#ifdef SND_ME
/* La memoria propia del Media Engine pierde bits cuando pasa un rato sin tocarse: medido en una PSP-2000, 3 de cada 1000 bloques leídos, y se oye como
 * estática. Cada bloque decodificado lleva una suma en los 24 bits altos de sus marcas; si no cuadra, se decodifica otra vez de la RAM. */
static inline u32_t suma_de(const cache_block *q) {
    typedef u32_t __attribute__((may_alias)) word;
    const word *w = (const word *)q->pcm;
    u32_t x = q->flags & 255;
    for (int i = 0; i < 14; i++)
        x = (x << 1 | x >> 31) ^ w[i];
    return (x ^ x >> 13) << 8;
}
#define PON_SUMA(q) ((q)->flags |= suma_de(q))
static inline int sano(cache_block *q) {
#ifdef FALLA      /* prueba: voltea un bit cada tantas lecturas */
    if (++ME_FALLAS % FALLA == 0) q->pcm[ME_FALLAS / FALLA % 28] ^= 1 << ME_FALLAS / FALLA % 15;
#endif
    if (((q->flags ^ suma_de(q)) & ~255u) == 0)
        return 1;
    REPARADOS++;
    return 0;
}
#else
#define PON_SUMA(q) ((void)0)
#define sano(q) 1
#endif
static void next_block(spu_voice *p, int c, int bit, short *o) {
    unsigned int a = p->nax, fl;
    if ((g_irq_on[0] && g_irqa[0] == a) || (g_irq_on[1] && g_irqa[1] == a))
        g_irq_hit = 1;
    unsigned int k = a % PAGE / 16;
    u32_t s = o ? slot_for(a / PAGE, k) : NO_SLOT;
    if (s != NO_SLOT) {
        cache_block *q = &g_slots[s & 255][k];
        g_used[s & 255] = 1;
        if (q->mark == s >> 8 && sano(q)) {
            WORK(6, 1);
            copy_words(o, q->pcm, 28);
            fl = q->flags & 255;
            p->blind = 0;
        } else {
            WORK(5, 1);
            decode(g_ram + a, o);
            fl = g_ram[a + 1];
            if (p->blind)
                p->blind--;
            else {
                copy_words(q->pcm, o, 28);
                q->flags = fl;
                PON_SUMA(q);
                q->mark = s >> 8;
            }
        }
    } else {
        if (o) {
            WORK(5, 1);
            decode(g_ram + a, o);
            if (p->blind)
                p->blind--;
        } else
            p->blind = 8;
        fl = g_ram[a + 1];
    }
    if (o) VE_RAM(a);
    if ((fl & 4) && !p->lsa_fixed)
        p->lsa = a;
    a = (a + 16) & (SPU_RAM_SIZE - 16);
    if (fl & 1) {
        g_endx[c] |= 1u << bit;
        a = p->lsa;
        if (!(fl & 2))
            p->state |= 0x80;   /* se apaga cuando termine de sonar este bloque */
    }
    p->nax = a;
}

/* Avanza la envolvente ADSR `t` pasos de 1/48000 s. */
static void env_step(spu_voice *p, int t) {
    int st = p->state & 7, rate, step, neg = 0, exp = 0, env = p->env;
    unsigned int a1 = p->adsr1, a2 = p->adsr2;
    switch (st) {
    case 1: rate = (a1 >> 8) & 0x7F; exp = a1 >> 15; break;
    case 2: rate = ((a1 >> 4) & 15) << 2; exp = neg = 1; break;
    case 3: rate = (a2 >> 6) & 0x7F; neg = (a2 >> 14) & 1; exp = a2 >> 15; break;
    default: rate = (a2 & 31) << 2; neg = 1; exp = (a2 >> 5) & 1; break;
    }
    int sh = rate >> 2, per = sh > 11 ? sh - 11 : 0;
    step = neg ? 8 - (rate & 3) : 7 - (rate & 3);
    if (sh < 11)
        step <<= 11 - sh;
    if (exp && !neg && env > 0x6000)
        per += 2;
    p->cnt += t;
    int n = p->cnt >> per;
    p->cnt &= (1 << per) - 1;
    if (!n)
        return;
    if (!neg) {
        env += step * n;
        if (env >= 0x7FFF) {
            env = 0x7FFF;
            if (st == 1) { p->state = (p->state & 0x80) | 2; p->cnt = 0; }
        }
    } else if (!exp) {
        env -= step * n;
    } else {
        int piso = st == 2 ? (int)((a1 & 15) + 1) << 11 : 0;     /* la caída no baja del nivel de sostenido */
        while (n-- > 0 && env > piso)
            env -= ((step * env) >> 15) + 1;
    }
    if (env < 0)
        env = 0;
    if (st == 2 && env <= (int)((a1 & 15) + 1) << 11) {
        p->state = (p->state & 0x80) | 3;
        p->cnt = 0;
    }
    if (st == 4 && env == 0)
        p->state = 0;
    p->env = env;
}

static void voice_off(spu_voice *p) {
    p->state = 0;
    p->env = 0;
}

void spu_silence(void) {
    ME_PUSH(ME_SILENCE, 0, 0);
    for (int i = 0; i < 48; i++)
        voice_off(&spu_v[i]);
}

int spu_active(void) {
    int n = 0;
    for (int i = 0; i < 48; i++)
        n += g_on[i] && spu_v[i].state;
    return n;
}

/* Volúmenes en Q13: acc no se desborda mientras la suma de los volúmenes no pase de 8 voces a tope. */
#define GAIN_Q 13
#define SOFT 64             /* por debajo de -42 dB alcanza la interpolación lineal */
#ifdef SND_REF
#define g_quiet 1
#define HALF_MAX 0
#else
#define g_quiet ST.quiet     /* lo que queda 42 dB por debajo de la voz más fuerte no se oye: solo avanza (mínimo -66 dB) */
#define HALF_MAX 0x9000     /* las voces de hasta 12400 Hz se mezclan a 11025 y suben todas juntas */
#endif
#define QUIET g_quiet

#ifdef __psp__
#define MAC4(a, s, k)                                                                \
    __asm__("mult %1, %2\n\tmadd %3, %4\n\tmadd %5, %6\n\tmadd %7, %8\n\tmflo %0" : "=r"(a)   \
            : "r"((int)s[0]), "r"((int)k[0]), "r"((int)s[1]), "r"((int)k[1]), "r"((int)s[2]), "r"((int)k[2]), "r"((int)s[3]), "r"((int)k[3]) : "hi", "lo"); \
    a >>= 12
#else
#define MAC4(a, s, k) a = (s[0] * k[0] + s[1] * k[1] + s[2] * k[2] + s[3] * k[3]) >> 12
#endif

#define RUN(body)                                                                    \
    if (gl == gr)                                                                    \
        do { int a; body; a *= gl; acc[0] += a; acc[1] += a; acc += 2; } while (acc < end); \
    else if (gr < QUIET && gr > -QUIET)                                              \
        do { int a; body; acc[0] += a * gl; acc += 2; } while (acc < end);           \
    else if (gl < QUIET && gl > -QUIET)                                              \
        do { int a; body; acc[1] += a * gr; acc += 2; } while (acc < end);           \
    else                                                                             \
        do { int a; body; acc[0] += a * gl; acc[1] += a * gr; acc += 2; } while (acc < end)

/* Suma n muestras. s[1] es la muestra actual, s[0] la anterior. Tres maneras: a la misma frecuencia que la mezcla, sin
 * interpolar; a menos de 3/4 (motores en ralentí, que van a 4000 u 8000 Hz), con la campana del SPU2, porque la lineal
 * les deja un zumbido metálico encima; el resto, lineal. */
static __attribute__((noinline)) u32_t mix_run(const short *src, u32_t pos, u32_t step, int *acc, int n, int gl, int gr, u32_t bell_max) {
    int *end = acc + 2 * n;
    if (gl < QUIET && gl > -QUIET && gr < QUIET && gr > -QUIET) {
        WORK(0, n);
        return pos + step * n;
    }
    if (gl != gr && (gl >= QUIET || gl <= -QUIET) && (gr >= QUIET || gr <= -QUIET))
        WORK(4, n);
#ifndef SND_REF
    if (step == 0x10000 && !(pos & 0xFFFF)) {
        const short *s = src + (pos >> 16) + 1;
        WORK(1, n);
        RUN(a = *s++);
        return pos + ((u32_t)n << 16);
    }
    if (step >= bell_max || (gl < SOFT && gr < SOFT)) {
        WORK(2, n);
        RUN(const short *s = src + (pos >> 16); a = s[1]; a += ((s[2] - a) * (int)((pos >> 4) & 0xFFF)) >> 12; pos += step);
        return pos;
    }
#endif
    WORK(3, n);
    RUN(const short *s = src + (pos >> 16); const short *k = g_bell[(pos >> 9) & 127];
        MAC4(a, s, k); pos += step);
    return pos;
}

#define BELL_MAX 0xC000


static void mix_voice(spu_voice *p, int c, int bit, int *acc, int n, int full) {
    u32_t step = (u32_t)(((unsigned long long)p->pitch * (u32_t)(16.0 * 65536.0 * 48000.0 / SND_RATE)) >> 16);
    if (step - 0x10000 + 64 < 128)   /* 22042 Hz (el tono más cercano del SPU a 22050) */
        step = 0x10000;
    /* Junta lo que quedó y los bloques que hagan falta. len es siempre par, así todo va alineado a 4. */
    int len = p->nkeep, left = p->left, need = (int)((p->pos + step * n) >> 16) + 4;
    short *src = HOT->buf + 2;
    int ml = g_vmix[c][0] >> bit & 1 ? g_core[c][0] : 0, mr = g_vmix[c][1] >> bit & 1 ? g_core[c][1] : 0;
    int gl = p->voll * ml >> 15, gr = p->volr * mr >> 15, lim = QUIET << (15 - GAIN_Q);
    int mute = gl < lim && gl > -lim && gr < lim && gr > -lim;
    copy_words(src, p->keep, len);
    while (len < need) {
        if (p->state & 0x80) {
            memset(src + len, 0, (need + 1 - len) * 2);
            len = (need + 1) & ~1;
            break;
        }
        next_block(p, c, bit, mute ? 0 : src + len);
        len += 28;
        if (p->state & 0x80)
            left = len;
    }
    u32_t pos = p->pos;
    int half = step <= HALF_MAX && !full;
    if (half && !mute) {
        acc = g_half;
        g_half_on = 1;
    }
    for (int k = 0, m; n > 0; n -= m, k++, acc += half ? m : 2 * m) {
        m = SPU_SUB;
        if ((p->state & 7) == 3 && ((p->adsr2 >> 6) & 0x7F) == 0x7F)
            m = n;      /* sostenido sin caída: el volumen no cambia en todo el bloque */
        else {
            env_step(p, g_sub[k]);
            if (!p->state) {
                voice_off(p);
                return;
            }
        }
        int env = p->env;
        gl = ((((p->voll * env) >> 15) * ml) >> 15) + 2;
        gr = ((((p->volr * env) >> 15) * mr) >> 15) + 2;
        gl >>= 15 - GAIN_Q;
        gr >>= 15 - GAIN_Q;
        int big = (gl < 0 ? -gl : gl) + (gr < 0 ? -gr : gr);
        if (big > g_loud)
            g_loud = big;
        pos = mute ? pos + step * m : half ? mix_run(src, pos, step * 2, acc, m / 2, gl, gr, ~0u) : mix_run(src, pos, step, acc, m, gl, gr, BELL_MAX);
    }
    int i = pos >> 17 << 1;
    if (left >= 0) {
        left -= i;
        if (left <= 0) {
            voice_off(p);
            return;
        }
    }
    p->left = left;
    p->pos = pos & 0x1FFFF;
    len -= i;
    if (len > 36)       /* solo pasa con el relleno del final */
        len = 36;
    p->nkeep = len;
    if (mute)
        memset(p->keep, 0, len * 2);
    else
        copy_words(p->keep, src + i, len);
}

/* Sube lo de g_half al doble y lo suma: mismo filtro que spu_up2. */
static void add_half(int *acc, int n) {
    int rest = 0;
    for (int c = 0; c < 2; c++) {
        int *h = g_half_h[c], a = h[0], b = h[1], d = h[2];
        const int *s = g_half + c;
        int *o = acc + c;
        for (int i = n / 2; i > 0; i--, s += 2, o += 4) {
            int e = *s >> 6;
            o[0] += b * 64;
            o[2] += ((b + d) * 9 - a - e) * 4;
            a = b; b = d; d = e;
        }
        h[0] = a; h[1] = b; h[2] = d;
        rest |= a | b | d;
    }
    memset(g_half, 0, n * 4);
    g_half_on = rest != 0;
}

/* ---- Reverberación ----
 * El juego la usa en el núcleo 1, con un ajuste por pista y zona (al aire libre, túnel...). Pasan las voces marcadas en
 * VMIXE y todo el núcleo 0, que entra por SINE; la música va seca. Casi todas las pistas llevan los modos 7 y 8 de libsd:
 * una sola repetición, que sale barata a 22050 Hz. Los demás llevan la red completa del SPU2 (dos reflexiones por lado,
 * cuatro tomas y dos pasatodos), que es cara: va a 5512 Hz, o a 11025 con SND_REVERB=2, y sin su filtro de entrada, que a
 * esas frecuencias casi no actúa.
 * La memoria es la misma que el SPU2 aparta para esto: el final de su RAM. */
#ifndef SND_SIN_REVERB
#ifdef SND_REVERB_FINA
#define RV_DIV 2
#else
#define RV_DIV 4
#endif
#define RV_BASE 0x1E8000u
#ifdef SND_ME
#define RV_RING ((short *)ME_RING)
#else
#define RV_RING ((short *)(g_ram + RV_BASE))
#endif
#define RV_FRAMES ((SPU_RAM_SIZE - RV_BASE) / 4)    /* eco: pares izq/der */
#define RV_N 16384                                  /* red: muestras, más una copia del principio al final */
#define RV_M (MAX_N / RV_DIV)
/* Los bucles de la red tienen largo fijo: desenrollados, los saltos y punteros casi no pesan. */
#define UNROLL __attribute__((noinline, optimize("unroll-loops")))

enum { APF1, APF2, WALL = 7, V1 = 8, V2, LSAME, RSAME, LC1, RC1, LC2, RC2, DLSAME, DRSAME, LDIFF, RDIFF, LC3, RC3, LC4, RC4,
       DLDIFF, DRDIFF, LA1, RA1, LA2, RA2, RV_REGS };
typedef char rv_regs_ok[RV_REGS == SPU_RV_REGS ? 1 : -1];
/* Registros del SPU2 para los modos que pide el juego: 1 cuarto, 4 estudio grande, 5 sala. Posiciones en 8 bytes a 24 kHz. */
static const u16_t k_rv[3][RV_REGS] = {
    { 0x07D, 0x05B, 0x6D80, 0x54B8, 0xBED0, 0x0000, 0x0000, 0xBA80, 0x5800, 0x5300, 0x4D6, 0x333, 0x3F0, 0x227, 0x374, 0x1EF, 0x336,
      0x1B7, 0x335, 0x1B6, 0x334, 0x1B5, 0x334, 0x1B5, 0x334, 0x1B5, 0x1B4, 0x136, 0x0B8, 0x05C },
    { 0x0E3, 0x0A9, 0x6F60, 0x4FA8, 0xBCE0, 0x4510, 0xBEF0, 0xA680, 0x5680, 0x52C0, 0xDFB, 0xB58, 0xD09, 0xA3C, 0xBD9, 0x973, 0xB59,
      0x8DA, 0x8D9, 0x5E9, 0x7EC, 0x4B0, 0x6EF, 0x3D2, 0x5EA, 0x31D, 0x31C, 0x238, 0x154, 0x0AA },
    { 0x1A5, 0x139, 0x6000, 0x5000, 0x4C00, 0xB800, 0xBC00, 0xC000, 0x6000, 0x5C00, 0x15BA, 0x11BB, 0x14C2, 0x10BD, 0x11BC, 0xDC1, 0x11C0,
      0xDC3, 0xDC0, 0x9C1, 0xBC4, 0x7C1, 0xA00, 0x6CD, 0x9C2, 0x5C1, 0x5C0, 0x41A, 0x274, 0x13A },
};

#define CLIP(a) if (a != (short)a) a = a < 0 ? -32768 : 32767

static void rv_setup(void) {
    g_rv_now = g_rv_want;
    int m = spu_rv_mode = g_rv_now & 255, d = g_rv_now >> 8 & 255;
    g_rv_mode = m == 7 || m == 8 ? 2 : m ? 1 : 0;
    if (g_rv_mode == 2) {   /* el retardo es (d + 1) / 128 del máximo, 0.68 s */
        g_rv_d2 = ((d + 1) * 128 - 48) * (SND_RATE / 50) / 480;
        g_rv_d1 = g_rv_d2 + 24 * (SND_RATE / 50) / 480;     /* los dos pasatodos quedan como un retardo corto */
        if (g_rv_d2 < MAX_N)
            g_rv_d2 = g_rv_d1 = MAX_N;
        if (g_rv_d1 > (int)RV_FRAMES - 1)
            g_rv_d1 = RV_FRAMES - 1;
        g_rv_fb = (g_rv_now >> 16 & 127) * 258;
    } else if (g_rv_mode) {
        const u16_t *k = k_rv[m == 1 ? 0 : m == 5 ? 2 : 1];
        for (int i = 0; i < RV_REGS; i++)
            g_rv[i] = i < 2 || i > V2 ? k[i] * (8 / RV_DIV) * (SND_RATE / 50) / 960 : k[i];
    }
    memset(RV_RING, 0, SPU_RAM_SIZE - RV_BASE);
    memset(g_rv_last, 0, sizeof g_rv_last);
    g_rv_pos = 0;
    g_rv_quiet = 1 << 20;
}

static void rv_echo(int *acc, int n) {
    short *ring = RV_RING;
    int vl = g_evol[0], vr = g_evol[1], fb = g_rv_fb, any = 0;
    while (n > 0) {
        int w = g_rv_pos, a = w - g_rv_d1, b = w - g_rv_d2, m = n;
        if (a < 0) a += RV_FRAMES;
        if (b < 0) b += RV_FRAMES;
        if (m > (int)RV_FRAMES - w) m = RV_FRAMES - w;
        if (m > (int)RV_FRAMES - a) m = RV_FRAMES - a;
        if (m > (int)RV_FRAMES - b) m = RV_FRAMES - b;
        short *o = ring + 2 * w, *e = o + 2 * m;
        const short *p = ring + 2 * a, *q = ring + 2 * b;
        for (; o < e; o += 2, p += 2, q += 2, acc += 2) {
            int x = acc[0], y = acc[1];
            any |= x | y;
            x = ((q[0] * fb) >> 15) - (x >> GAIN_Q);    /* la entrada del SPU2 invierte la señal */
            y = ((q[1] * fb) >> 15) - (y >> GAIN_Q);
            CLIP(x);
            CLIP(y);
            acc[0] += p[0] * vl >> (15 - GAIN_Q);
            acc[1] += p[1] * vr >> (15 - GAIN_Q);
            o[0] = x;
            o[1] = y;
        }
        g_rv_pos = w + m == (int)RV_FRAMES ? 0 : w + m;
        n -= m;
    }
    if (any)
        g_rv_quiet = 0;
}

/* Tramo de la línea de retardo. Se lee seguido hasta RV_M muestras; quien escribe lo cierra con rv_close. */
#define AT(r) (ring + ((g_rv_pos + (r)) & (RV_N - 1)))

static void rv_close(short *ring, const short *p) {
    int i = p - ring;
    if (i < RV_M)
        memcpy(ring + RV_N + i, p, (RV_M - i) * 2);
    else if (i + RV_M > RV_N)
        memcpy(ring, ring + RV_N, (i + RV_M - RV_N) * 2);
}

static UNROLL void rv_wall(short *ring, const short *in, int to, int from) {
    short *o = AT(to);
    const short *p = AT(from);
    int k = g_rv[WALL];
    for (int i = 0; i < RV_M; i++) {
        int a = in[i] + ((p[i] * k) >> 15);
        CLIP(a);
        o[i] = a;
    }
    rv_close(ring, o);
}

static UNROLL void rv_apf(short *ring, short *x, int to, int d, int k) {
    short *o = AT(to);
    const short *p = AT(to - d);
    for (int i = 0; i < RV_M; i++) {
        int b = p[i], a = x[i] - ((b * k) >> 15);
        CLIP(a);
        o[i] = a;
        a = ((a * k) >> 15) + b;
        CLIP(a);
        x[i] = a;
    }
    rv_close(ring, o);
}

static UNROLL void rv_taps(const short *ring, short *x, const short *t) {   /* t: tomas de un lado, de dos en dos */
    const short *a = AT(t[0]), *b = AT(t[2]), *c = AT(t[LC3 - LC1]), *d = AT(t[LC4 - LC1]);
    int k0 = g_rv[3], k1 = g_rv[4], k2 = g_rv[5], k3 = g_rv[6];
    for (int i = 0; i < RV_M; i++) {
        int v;
#ifdef __psp__
        __asm__("mult %1, %2\n\tmadd %3, %4\n\tmadd %5, %6\n\tmadd %7, %8\n\tmflo %0" : "=r"(v)
                : "r"((int)a[i]), "r"(k0), "r"((int)b[i]), "r"(k1), "r"((int)c[i]), "r"(k2), "r"((int)d[i]), "r"(k3) : "hi", "lo");
#else
        v = (u32_t)(a[i] * k0) + b[i] * k1 + c[i] * k2 + d[i] * k3;
#endif
        v >>= 15;
        CLIP(v);
        x[i] = v;
    }
}

/* Baja a la frecuencia de la red con un promedio. */
static int rv_down(const int *s, short *o) {
    int any = 0;
    for (short *e = o + RV_M; o < e; s += 2 * RV_DIV) {
        int a = (s[0] >> 2) + (s[2] >> 2);
#if RV_DIV == 4
        a = (a >> 1) + (s[4] >> 3) + (s[6] >> 3);
#endif
        a = -(a >> (GAIN_Q - 1));     /* la entrada del SPU2 invierte la señal */
        any |= a;
        CLIP(a);
        *o++ = a;
    }
    return any;
}

/* Sube y suma a la mezcla. El punto medio usa el filtro de spu_up2; a 5512 Hz, los cuartos son lineales. */
static void rv_up(const short *s, int *o, int c) {
    int *h = g_rv_last[c], a = h[0], b = h[1], d = h[2], v = g_evol[c];
    for (const short *e = s + RV_M; s < e; o += 2 * RV_DIV) {
        int f = *s++ * v >> (15 - GAIN_Q), m = ((b + d) * 9 - a - f) >> 4;
        o[0] += b;
#if RV_DIV == 4
        o[2] += (b + m) >> 1;
        o[4] += m;
        o[6] += (m + d) >> 1;
#else
        o[2] += m;
#endif
        a = b; b = d; d = f;
    }
    h[0] = a; h[1] = b; h[2] = d;
}

/* Las posiciones están pegadas unas a otras: cada tramo se lee justo antes de que otro lo pise. De ahí el orden. */
static void rv_net(int *acc) {
    short *ring = RV_RING, *in = HOT->buf, *out = in + 2 * RV_M;
    for (int c = 0; c < 2; c++) {
        if (rv_down(acc + c, in + c * RV_M))
            g_rv_quiet = 0;
        rv_taps(ring, out + c * RV_M, g_rv + LC1 + c);
    }
    rv_wall(ring, in, g_rv[LSAME], g_rv[DLSAME]);
    rv_wall(ring, in + RV_M, g_rv[RSAME], g_rv[DRSAME]);
    rv_wall(ring, in, g_rv[LDIFF], g_rv[DRDIFF]);
    rv_wall(ring, in + RV_M, g_rv[RDIFF], g_rv[DLDIFF]);
    for (int k = 0; k < 2; k++)
        for (int c = 0; c < 2; c++)
            rv_apf(ring, out + c * RV_M, g_rv[LA1 + 2 * k + c], g_rv[APF1 + k], g_rv[V1 + k]);
    for (int c = 0; c < 2; c++)
        rv_up(out + c * RV_M, acc + c, c);
    g_rv_pos += RV_M;
}

static void rv_run(int *acc, int n) {
    if (g_rv_want != g_rv_now)
        rv_setup();
    if (!g_rv_mode || n != MAX_N)
        return;
    if (g_rv_quiet > 4 * SND_RATE) {    /* 4 s sin entrada: la cola ya se apagó */
        const int *p = acc, *e = acc + 2 * n;
        while (p < e && !*p)
            p++;
        if (p == e)
            return;
    }
    g_rv_quiet += n;
    if (g_rv_mode == 2)
        rv_echo(acc, n);
    else
        rv_net(acc);
}
#endif

/* Suma las voces que suenan. pass 0: todas; 1: solo las que van a la reverberación; 2: solo las secas. */
static void mix_all(int *acc, int n, int pass) {
    for (int i = 0; i < 48; i++) {
        if (!g_on[i])
            continue;
        if (!spu_v[i].state)
            g_on[i] = 0;
        else if (!pass || (i < 24 || (g_vmixe >> (i - 24) & 1)) == (pass == 1))
            mix_voice(&spu_v[i], i >= 24, i % 24, acc, n, pass == 2);
    }
    if (g_half_on && pass < 2)
        add_half(acc, n);
}

void spu_set_reverb(unsigned int core, unsigned int mode, unsigned int delay, unsigned int feedback) {
    if (core == 1)
{
        u32_t w = (mode & 15) | (delay & 127) << 8 | (feedback & 127) << 16;
        ME_PUSH(ME_REVERB, 0, w);
        g_rv_want = w;
    }
}

int spu_mix(short *out, int n) {
    int *acc = HOT->acc;
#define rem ST.rem
    g_irq_hit = 0;
    if (n > MAX_N)
        n = MAX_N;
    for (int i = 0; i < n / SPU_SUB; i++) {
        rem += SPU_SUB * 48000;
        g_sub[i] = rem / SND_RATE;
        rem %= SND_RATE;
    }
    for (int i = 0; i < 2; i++) {   /* el núcleo 0 sale por la entrada del núcleo 1 */
        g_core[1][i] = g_mvol[1][i];
        g_core[0][i] = ((((int)g_mvol[0][i] * (int)g_avol[1][i]) >> 15) * (int)g_mvol[1][i]) >> 15;
    }
    memset(acc, 0, n * 8);
#ifndef SND_SIN_REVERB
    if (g_rv_on && (g_mmix & 3)) {      /* lo que hay en acc tras la primera pasada es la entrada de la reverberación */
        mix_all(acc, n, 1);
        unsigned int t = snd_usec();
        rv_run(acc, n);
        spu_rv_us += (unsigned int)snd_usec() - t;
        mix_all(acc, n, 2);
    } else
#endif
        mix_all(acc, n, 0);
#ifndef SND_REF
    g_quiet = g_loud >> 8 > 4 ? g_loud >> 8 : 4;   /* g_loud suma los dos lados */
#endif
    g_loud = 0;
    for (int i = 0; i < 2 * n; i += 2) {
        int a = acc[i] >> GAIN_Q, b = acc[i + 1] >> GAIN_Q;
        if (a != (short)a) a = a < 0 ? -32768 : 32767;
        if (b != (short)b) b = b < 0 ? -32768 : 32767;
        out[i] = a;
        out[i + 1] = b;
    }
    return g_irq_hit;
}

/* Duplica la frecuencia: cada muestra nueva sale de sus 4 vecinas (-1, 9, 9, -1)/16. Dos muestras de retardo. */
void spu_up2(const short *in, short *out, int n) {
#define h ST.up_h
    for (int c = 0; c < 2; c++) {
        int a = h[c][0], b = h[c][1], d = h[c][2];
        const short *s = in + c;
        short *o = out + c;
        for (int i = n; i > 0; i--, s += 2, o += 4) {
            int e = *s, v = ((b + d) * 9 - a - e) >> 4;
            if (v != (short)v) v = v < 0 ? -32768 : 32767;
            o[0] = b;
            o[2] = v;
            a = b; b = d; d = e;
        }
        h[c][0] = a; h[c][1] = b; h[c][2] = d;
    }
}
#undef h
#undef rem
