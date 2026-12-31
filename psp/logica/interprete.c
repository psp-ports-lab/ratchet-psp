/* Intérprete del procesador de la PS2 para correr, sobre una copia de la memoria, funciones sueltas del juego.
   Sirve de referencia: cuenta instrucciones por función y deja la memoria con la que se compara la traducción.
   interprete memoria.bin scratch.bin vu0micro.bin cuadros salida.bin [perfil.txt]    (escrito desde cero) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <fenv.h>
#ifdef _WIN32
#include <malloc.h>
#define aligned_alloc(a, n) _aligned_malloc(n, a)
#endif
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64; typedef int8_t s8; typedef int16_t s16; typedef int32_t s32; typedef int64_t s64;
typedef union { u64 d[2]; s64 sd[2]; u32 w[4]; s32 sw[4]; u16 h[8]; s16 sh[8]; u8 b[16]; float f[4]; } Q;
#define RAM (32u<<20)
#ifdef EN_PSP   /* la memoria de la PS2 en una dirección fija; los registros, justo delante (ver traduce.py) */
#define BASE 0x08C00000u
#define ram ((u8*)BASE)
#define spr (ram + RAM)
#define r ((Q*)(BASE - 0x3000))
#define vf ((Q*)(BASE - 0x2E00))
#define vq (*(float*)(BASE - 0x2900))
#define vI (*(float*)(BASE - 0x2900 + 4))
u8 hw[65536] __attribute__((aligned(16))); static Q acc, hi, lo;      /* hw: el código traducido también escribe ahí (canal() en traduce.py) */
#else
static u8 *ram; static u8 spr[16384], hw[65536]; static float vq, vI;
static Q r[32], vf[32], acc, hi, lo;
#endif
 static u32 fr[32], facc; static int fcc; static u32 vi[32], sa; static u32 vumic[1024]; static u8 vumem[4096];
static u32 pc; static u64 cuenta; static u32 *hits; static u32 *visto; static u64 raros;
#ifdef EN_PSP
extern void alto(const char *m, u32 x);
#define muere(m, x) alto(m, x)
#else
static void camino(void);
static void muere(const char *m, u32 x) { camino(); fprintf(stderr, "ALTO %s %08x en pc=%08x ra=%08x\n", m, x, pc, r[31].w[0]); exit(1); }
#endif
#ifdef EN_PSP
#define getenv(x) 0
static inline u8 *M(u32 a, int n) { if (a >> 28 == 1) return hw + (a & 0xffff); if (a >= 0x03400000u) alto("direccion", a); return ram + a; }
#else
static u8 *M(u32 a, int n) {
    a &= 0xffffffff; if (a >> 28 == 7) return spr + (a & 0x3fff); u32 b = a & 0x0fffffff;
    if (n == 16 && (a & 15)) muere("lq desalineado", a); if (a >> 28 == 2 || a >> 28 == 3 || a >> 28 >= 8) { static u32 ya[400]; static int k; int i; for (i = 0; i < k && ya[i] != pc; i++); if (i == k && k < 400) { ya[k++] = pc; fprintf(stderr, "region %x pc=%08x\n", a >> 28, pc); } }
    if ((a >> 28 == 0 || a >> 28 == 2 || a >> 28 == 3 || a >> 28 == 8 || a >> 28 == 0xa) && b < RAM) return ram + b;
    if (a >> 28 == 1) { static u32 ya[400]; static int k; int i; for (i = 0; i < k && ya[i] != pc; i++); if (i == k && k < 400) { ya[k++] = pc; if (getenv("HWLOG")) fprintf(stderr, "registro de hardware %08x pc=%08x\n", a, pc); } return hw + (a & 0xffff); }
    muere("direccion", a); return 0; }
#endif
#define L(t,a) (*(t*)M(a,sizeof(t)))
#define HW(a) (*(u32*)(hw + (a)))
static u64 dma_q;
/* Copias entre la memoria y la memoria rápida (canales 8 y 9). Los demás canales se dan por terminados sin hacer nada. */
#ifdef EN_PSP      /* de a 16 bytes con la VFPU: C700 y C710 son temporales del código traducido */
/* Las líneas que se van a escribir enteras se crean en la caché (0x18) sin leerlas antes: con el mapa de choques era la mitad del costo. */
static void c16(u8 *d, const u8 *o, u32 n) { while (n >= 16 && (u32)d & 63) { __asm__ volatile("lv.q C700, 0(%1)\n sv.q C700, 0(%0)" : : "r"(d), "r"(o) : "memory"); n -= 16; d += 16; o += 16; }
    for (; n >= 64; n -= 64, d += 64, o += 64) __asm__ volatile("lv.q C700, 0(%1)\n lv.q C710, 16(%1)\n cache 0x18, 0(%0)\n sv.q C700, 0(%0)\n sv.q C710, 16(%0)\n lv.q C700, 32(%1)\n lv.q C710, 48(%1)\n sv.q C700, 32(%0)\n sv.q C710, 48(%0)" : : "r"(d), "r"(o) : "memory");
    for (; n >= 32; n -= 32, d += 32, o += 32) __asm__ volatile("lv.q C700, 0(%1)\n lv.q C710, 16(%1)\n sv.q C700, 0(%0)\n sv.q C710, 16(%0)" : : "r"(d), "r"(o) : "memory"); if (n) __asm__ volatile("lv.q C700, 0(%1)\n sv.q C700, 0(%0)" : : "r"(d), "r"(o) : "memory"); }
#else
#define c16 memcpy
#endif
static void copia(u32 mem, u32 *sp, u32 n, int a_spr) { dma_q += n; mem &= 0x7ffffff0; if (n && mem < RAM && mem + n * 16 <= RAM && (*sp & 0x3ff0) + n * 16 <= 16384) { u8 *q = spr + (*sp & 0x3ff0); if (a_spr) c16(q, ram + mem, n * 16); else c16(ram + mem, q, n * 16); *sp += n * 16; return; } for (; n; n--, mem += 16, *sp += 16) { u8 *p = M(mem & 0x7ffffff0, 16), *q = spr + (*sp & 0x3ff0); if (a_spr) c16(q, p, 16); else c16(p, q, 16); } }
#ifdef ARRANQUE
static void otro_canal(u32 b);
#endif
static void dma(u32 a)
{
    u32 b = a & 0xfc00, ch = HW(b); if (a & 0x3ff || !(ch & 0x100) || b < 0x8000 || b > 0xd400) return; HW(b) &= ~0x100; if (b != 0xd000 && b != 0xd400) {
#ifdef ARRANQUE
        otro_canal(b); return;
#endif
        static int k; if (k++ < 10) fprintf(stderr, "DMA canal %04x ignorado pc=%08x\n", b, pc); return; }
    u32 mod = ch >> 2 & 3, *sp = &HW(b + 0x80), n = HW(b + 0x20) & 0xffff, m = HW(b + 0x10); int to = b == 0xd400;
    if (mod == 0) { copia(m, sp, n, to); HW(b + 0x20) = 0; return; }
    if (mod == 2) muere("dma intercalado", a);
    if (!to) { for (;;) { u32 t0 = *(u32*)(spr + (*sp & 0x3ff0)), t1 = *(u32*)(spr + (*sp & 0x3ff0) + 4), id = t0 >> 28 & 7; *sp += 16; copia(t1, sp, t0 & 0xffff, 0); if (id == 7) break; } return; }
    u32 t = HW(b + 0x30), as[2] = { HW(b + 0x40), HW(b + 0x50) }; int asp = ch >> 4 & 3; copia(m, sp, n, 1);
    for (int g = 0; g < 10000; g++) { u32 *p = (u32*)M(t & 0x7ffffff0, 16), t0 = p[0], t1 = p[1], id = t0 >> 28 & 7, q = t0 & 0xffff, src = id == 0 || id == 3 || id == 4 ? t1 : t + 16, sig = id == 0 || id == 3 || id == 4 ? t + 16 : id == 1 ? t + 16 + q * 16 : t1; if (ch & 0x40) copia(t, sp, 1, 1);
        copia(src, sp, q, 1); if (id == 5) as[asp++ & 1] = t + 16 + q * 16; if (id == 6) { if (!asp) break; sig = as[--asp & 1]; } if (id == 0 || id == 7 || ((t0 >> 31) && (ch & 0x80))) break; t = sig; }
    HW(b + 0x20) = 0;
}
#ifdef EN_PSP
void dma_c(u32 a) { dma(a); }
#endif
static float F(u32 x) { if (!(x & 0x7f800000)) x &= 0x80000000; float f; memcpy(&f, &x, 4); return f; }
static u32 U(float f) { u32 x; memcpy(&x, &f, 4); if ((x & 0x7f800000) == 0x7f800000) x = (x & 0x80000000) | 0x7f7fffff; else if (!(x & 0x7f800000)) x &= 0x80000000; return x; }
static s32 toi(u32 x) { float f = F(x); if (f >= 2147483648.f) return 0x7fffffff; if (f <= -2147483648.f) return (s32)0x80000000; return (s32)f; }
static s32 maxmin(u32 a, u32 b, int mx) { s32 x = a, y = b; int m = (x < 0 && y < 0) ? x < y : x > y; return (m == mx) ? x : y; }
static u32 clipf, macf;
static void vuop(u32 op) /* parte vectorial, igual en modo macro y en la mitad alta del microcodigo */
{
    int dst = op >> 21 & 15, t = op >> 16 & 31, s = op >> 11 & 31, d = op >> 6 & 31, fn = op & 63; Q S = vf[s], T = vf[t], o; int f2 = -1, aac = 0, k;
    if (fn >= 0x3c) { f2 = (op & 3) | (op >> 4 & 0x7c); }
    #define EACH for (k = 0; k < 4; k++) if (dst >> (3 - k) & 1)
    int e = -1; Q B = T; int kind = -1; /* 0 add 1 sub 2 madd 3 msub 4 max 5 mini 6 mul */
    if (f2 < 0) {
        if (fn < 0x1c) { kind = (int[]){0,1,2,3,4,5,6}[fn >> 2]; for (k = 0; k < 4; k++) B.w[k] = T.w[fn & 3]; }
        else { static const s8 K[] = {6,4,6,5,0,2,0,2,1,3,1,3,0,2,6,4,1,3,-2,5}; if (fn > 0x2f) muere("vu", op); kind = K[fn - 0x1c]; if (fn < 0x28) { int useq = fn == 0x1c || fn == 0x20 || fn == 0x21 || fn == 0x24 || fn == 0x25; for (k = 0; k < 4; k++) B.f[k] = useq ? vq : vI; } }
        if (kind == -2) { for (k = 0; k < 3; k++) { int a = (k + 1) % 3, b = (k + 2) % 3; o.w[k] = U(F(acc.w[k]) - F(U(F(S.w[a]) * F(T.w[b])))); } if (d) for (k = 0; k < 3; k++) vf[d].w[k] = o.w[k]; return; }
    } else {
        aac = 1;
        if (f2 < 0x10) { kind = (int[]){0,1,2,3}[f2 >> 2]; for (k = 0; k < 4; k++) B.w[k] = T.w[f2 & 3]; }
        else if (f2 >= 0x18 && f2 < 0x1c) { kind = 6; for (k = 0; k < 4; k++) B.w[k] = T.w[f2 & 3]; }
        else if (f2 >= 0x20 && f2 < 0x28) { kind = (int[]){0,2,0,2,1,3,1,3}[f2 - 0x20]; int useq = !(f2 & 2); for (k = 0; k < 4; k++) B.f[k] = useq ? vq : vI; }
        else switch (f2) {
            case 0x1c: kind = 6; for (k = 0; k < 4; k++) B.f[k] = vq; break; case 0x1e: kind = 6; for (k = 0; k < 4; k++) B.f[k] = vI; break;
            case 0x28: kind = 0; break; case 0x29: kind = 2; break; case 0x2a: kind = 6; break; case 0x2c: kind = 1; break; case 0x2d: kind = 3; break;
            case 0x10: case 0x11: case 0x12: case 0x13: { static const float m[] = {1, 1/16.f, 1/4096.f, 1/32768.f}; if (t) EACH vf[t].w[k] = U((float)S.sw[k] * m[f2 & 3]); return; }
            case 0x14: case 0x15: case 0x16: case 0x17: { static const float m[] = {1, 16, 4096, 32768}; if (t) EACH vf[t].w[k] = toi(U(F(S.w[k]) * m[f2 & 3])); return; }
            case 0x1d: if (t) EACH vf[t].w[k] = S.w[k] & 0x7fffffff; return;
            case 0x1f: { float w = fabsf(F(T.w[3])); clipf <<= 6; for (k = 0; k < 3; k++) { float x = F(S.w[k]); if (x > w) clipf |= 1 << 2*k; if (x < -w) clipf |= 2 << 2*k; } clipf &= 0xffffff; return; }
            case 0x2e: for (k = 0; k < 3; k++) acc.w[k] = U(F(S.w[(k+1)%3]) * F(T.w[(k+2)%3])); return;
            case 0x2f: return;
            default: muere("vu2", op);
        }
    }
    EACH { u32 x = S.w[k], y = B.w[k]; switch (kind) {
        case 0: o.w[k] = U(F(x) + F(y)); break; case 1: o.w[k] = U(F(x) - F(y)); break; case 6: o.w[k] = U(F(x) * F(y)); break;
        case 2: o.w[k] = U(F(acc.w[k]) + F(U(F(x) * F(y)))); break; case 3: o.w[k] = U(F(acc.w[k]) - F(U(F(x) * F(y)))); break;
        case 4: o.w[k] = maxmin(x, y, 1); break; case 5: o.w[k] = maxmin(x, y, 0); break; default: muere("vuk", op); } }
    if (kind != 4 && kind != 5) { macf = 0; EACH { if (o.w[k] >> 31) macf |= 0x80 >> k; if (!(o.w[k] & 0x7fffffff)) macf |= 8 >> k; } }
    Q *D = aac ? &acc : &vf[d]; if (aac || d) EACH D->w[k] = o.w[k];
}
static int vulow(u32 op) /* operaciones comunes del modo macro y la mitad baja (codigo f2 de 0x30 en adelante) */
{
    int dst = op >> 21 & 15, t = op >> 16 & 31, s = op >> 11 & 31, f2 = (op & 3) | (op >> 4 & 0x7c), k; int fsf = op >> 21 & 3, ftf = op >> 23 & 3;
    switch (f2) {
        case 0x30: { Q S = vf[s]; if (t) EACH vf[t].w[k] = S.w[k]; return 1; } case 0x31: { Q S = vf[s]; if (t) EACH vf[t].w[k] = S.w[(k+1)&3]; return 1; }
        case 0x34: { Q x = *(Q*)(vumem + (vi[s] & 255) * 16); if (t) EACH vf[t].w[k] = x.w[k]; if (s) vi[s] = (vi[s] + 1) & 0xffff; return 1; }
        case 0x35: { EACH ((Q*)(vumem + (vi[t] & 255) * 16))->w[k] = vf[s].w[k]; if (t) vi[t] = (vi[t] + 1) & 0xffff; return 1; }
        case 0x36: { if (s) vi[s] = (vi[s] - 1) & 0xffff; if (t) EACH vf[t].w[k] = ((Q*)(vumem + (vi[s] & 255) * 16))->w[k]; return 1; }
        case 0x37: { if (t) vi[t] = (vi[t] - 1) & 0xffff; EACH ((Q*)(vumem + (vi[t] & 255) * 16))->w[k] = vf[s].w[k]; return 1; }
        case 0x38: { float a = F(vf[s].w[fsf]), b = F(vf[t].w[ftf]); u32 x = b == 0 ? 0x7f7fffff | ((vf[s].w[fsf] ^ vf[t].w[ftf]) & 0x80000000) : U(a / b); vq = F(x); return 1; }
        case 0x39: vq = sqrtf(fabsf(F(vf[t].w[ftf]))); return 1;
        case 0x3a: { float a = F(vf[s].w[fsf]), b = sqrtf(fabsf(F(vf[t].w[ftf]))); vq = b == 0 ? F(0x7f7fffff | ((vf[s].w[fsf] ^ vf[t].w[ftf]) & 0x80000000)) : F(U(a / b)); return 1; }
        case 0x3b: return 1; case 0x3c: if (t) vi[t] = vf[s].w[fsf] & 0xffff; return 1; case 0x3d: if (t) EACH vf[t].w[k] = (s32)(s16)vi[s]; return 1;
        case 0x3e: { u32 *p = (u32*)(vumem + (vi[s] & 255) * 16); if (t) EACH vi[t] = p[k] & 0xffff; return 1; } case 0x3f: { u32 *p = (u32*)(vumem + (vi[s] & 255) * 16); EACH p[k] = vi[t]; return 1; }
        case 0x40: vi[20] = ((vi[20] << 1) ^ ((vi[20] >> 4 ^ vi[20] >> 22) & 1)) & 0x7fffff; /* RNEXT */ case 0x41: if (t) EACH vf[t].w[k] = vi[20] | 0x3f800000; return 1;
        case 0x42: vi[20] = vf[s].w[fsf] & 0x7fffff; return 1; case 0x43: vi[20] = (vi[20] ^ vf[s].w[fsf]) & 0x7fffff; return 1;
    }
    return 0;
}
static int viop(u32 op) { int t = op >> 16 & 31, s = op >> 11 & 31, d = op >> 6 & 31; u32 v; switch (op & 63) { case 0x30: v = vi[s] + vi[t]; break; case 0x31: v = vi[s] - vi[t]; break; case 0x32: v = vi[s] + ((s32)(d << 27) >> 27); d = t; break; case 0x34: v = vi[s] & vi[t]; break; case 0x35: v = vi[s] | vi[t]; break; default: return 0; } if (d) vi[d] = v & 0xffff; return 1; }
static u64 micros;
/* Programa de VU0 con sus demoras: las marcas (MAC y recorte) y Q tardan en verse, y leer un registro recién escrito espera. */
typedef struct { u64 c; u32 v; } Marca; static Marca mm[64], mk[64]; static int nm;
static u32 ve(Marca *h, u64 cic) { for (int i = 1; i < 64; i++) { Marca *x = &h[(nm - i) & 63]; if (x->c + 4 <= cic) return x->v; } return h[(nm) & 63].v; }
static u32 prog_n[512];
static void micro(u32 a)
{
#ifdef ARRANQUE
    if (vumic[0] == 0x12031801) return;      /* los programas que preparan el dibujo de los personajes */
#endif
    int fin = 0, salto = -1, k; a &= 511; prog_n[a]++; u32 ini = a; u64 cic = 0, listo[32] = {0}, ql = 0; float qp = vq; for (k = 0; k < 64; k++) { mm[k].c = mk[k].c = 0; mm[k].v = macf; mk[k].v = clipf; }
    cic = 8;
    for (int n = 0; ; n++) {
        if (n > 200000) muere("vu0 sin fin", ini);
        u32 lo_ = vumic[a * 2], up = vumic[a * 2 + 1]; u32 sig = (a + 1) & 511; int j = -1; micros++;
        int nop = (up & 0x3f) >= 0x3c && ((up & 3) | (up >> 4 & 0x7c)) == 0x2f; int c = lo_ >> 25, dst = lo_ >> 21 & 15, t = lo_ >> 16 & 31, s = lo_ >> 11 & 31; int imm = up >> 31;
        #define ESP(x) do { if ((x) && listo[x] > cic) cic = listo[x]; } while (0)
        if (!nop) { ESP(up >> 11 & 31); ESP(up >> 16 & 31); }
        int f2 = c == 0x40 && (lo_ & 63) >= 0x3c ? (int)((lo_ & 3) | (lo_ >> 4 & 0x7c)) : -1;
        if (!imm && lo_ != 0x8000033c && lo_) { if (c == 1) ESP(s); if (f2 == 0x30 || f2 == 0x31 || f2 == 0x35 || f2 == 0x37 || f2 == 0x38 || f2 == 0x3a || f2 == 0x3c) ESP(s); if (f2 == 0x38 || f2 == 0x39 || f2 == 0x3a) { ESP(t); if (ql > cic) cic = ql; } if (f2 == 0x3b && ql > cic) cic = ql; }
        if (cic >= ql) vq = qp;
        Q viejo[32]; memcpy(viejo, vf, sizeof vf); u32 cl0 = clipf;
        if (!nop) { vuop(up); int uf = up & 63, u2 = (up & 3) | (up >> 4 & 0x7c); int dd = uf < 0x3c ? up >> 6 & 31 : (u2 >= 0x10 && u2 < 0x18) || u2 == 0x1d ? up >> 16 & 31 : 0; if (dd) listo[dd] = cic + 4; }
        if (imm) memcpy(&vI, &lo_, 4);
        else if (lo_ != 0x8000033c && lo_) {
            Q nuevo[32]; memcpy(nuevo, vf, sizeof vf); memcpy(vf, viejo, sizeof vf); s32 im11 = (s32)(lo_ << 21) >> 21, im15 = (lo_ & 0x7ff) | (lo_ >> 10 & 0x7800); u32 cv = ve(mk, cic), mv = ve(mm, cic);
            #define VM(x) ((u32*)(vumem + ((x) & 255) * 16))
            #define SV(x) ((s16)vi[x])
            switch (c) {
                case 0: { u32 *p = VM(vi[s] + im11); if (t) EACH vf[t].w[k] = p[k]; } break; case 1: { u32 *p = VM(vi[t] + im11); EACH p[k] = vf[s].w[k]; } break;
                case 4: { u32 *p = VM(vi[s] + im11); if (t) EACH vi[t] = p[k] & 0xffff; } break; case 5: { u32 *p = VM(vi[s] + im11); EACH p[k] = vi[t]; } break;
                case 8: if (t) vi[t] = (vi[s] + im15) & 0xffff; break; case 9: if (t) vi[t] = (vi[s] - im15) & 0xffff; break;
                case 0x12: vi[1] = (cv & (lo_ & 0xffffff)) != 0; break; case 0x10: vi[1] = cv == (lo_ & 0xffffff); break; case 0x11: clipf = lo_ & 0xffffff; break; case 0x13: vi[1] = ((cv | (lo_ & 0xffffff)) == 0xffffff); break; case 0x1c: if (t) vi[t] = cv & 0xfff; break;
                case 0x18: if (t) vi[t] = (mv & 0xffff) == vi[s]; break; case 0x1a: if (t) vi[t] = mv & vi[s]; break; case 0x1b: if (t) vi[t] = (mv | vi[s]) & 0xffff; break;
                case 0x20: j = sig + im11; break; case 0x21: if (t) vi[t] = (a + 2) & 0xffff; j = sig + im11; break; case 0x24: j = vi[s]; break; case 0x25: { u32 x = vi[s]; if (t) vi[t] = a + 2; j = x; } break;
                case 0x28: if (SV(t) == SV(s)) j = sig + im11; break; case 0x29: if (SV(t) != SV(s)) j = sig + im11; break; case 0x2c: if (SV(s) < 0) j = sig + im11; break; case 0x2d: if (SV(s) > 0) j = sig + im11; break; case 0x2e: if (SV(s) <= 0) j = sig + im11; break; case 0x2f: if (SV(s) >= 0) j = sig + im11; break;
                case 0x40: { float q0 = vq; if ((lo_ & 63) >= 0x3c ? vulow(lo_) : viop(lo_)) { if (f2 >= 0x38 && f2 <= 0x3a) { qp = vq; vq = q0; ql = cic + (f2 == 0x3a ? 13 : 7); } break; } } default: muere("vu0 bajo", lo_);
            }
            for (k = 0; k < 32; k++) if (memcmp(&vf[k], &viejo[k], 16)) { for (int q = 0; q < 4; q++) if (vf[k].w[q] != viejo[k].w[q]) nuevo[k].w[q] = vf[k].w[q]; } memcpy(vf, nuevo, sizeof vf);
            if (t && (c == 0 || f2 == 0x30 || f2 == 0x31 || f2 == 0x34 || f2 == 0x36 || f2 == 0x3d || f2 == 0x40 || f2 == 0x41)) listo[t] = cic + 4;
        }
        if (!nop || clipf != cl0) { mm[nm & 63].c = mk[nm & 63].c = cic; mm[nm & 63].v = macf; mk[nm & 63].v = clipf; nm = (nm + 1) & 63; }
        cic++;
        if (fin) { vq = qp; return; } if (up >> 30 & 1) fin = 1;
        if (salto >= 0) { a = salto & 511; salto = -1; } else a = sig; if (j >= 0) salto = j;
    }
}
static void cop2(u32 op)
{
    int c = op >> 21 & 31, t = op >> 16 & 31, d = op >> 11 & 31;
    if (op >> 25 & 1) { int fn = op & 63; if (fn == 0x38) { micro(op >> 6 & 0x7fff); return; } if (fn == 0x39) { micro(vi[27]); return; }
        if (fn >= 0x3c) { int f2 = (op & 3) | (op >> 4 & 0x7c); if (f2 >= 0x30) { if (!vulow(op)) muere("vulow", op); return; } } else if (fn >= 0x30) { if (!viop(op)) muere("viop", op); return; }
        vuop(op); return; }
    switch (c) {
        case 1: if (t) r[t] = vf[d]; return; case 5: if (d) vf[d] = r[t]; return;
        case 2: if (t) { u32 v = d == 18 ? clipf : d == 17 ? macf : d == 22 ? U(vq) : d == 21 ? U(vI) : vi[d]; r[t].sd[0] = (s32)v; } return;
        case 6: if (d == 18) clipf = r[t].w[0]; else if (d == 22) vq = F(r[t].w[0]); else if (d == 21) vI = F(r[t].w[0]); else if (d) vi[d] = d < 16 ? r[t].w[0] & 0xffff : r[t].w[0]; return;
    }
    muere("cop2", op);
}
static void mmi(u32 op)
{
    int s = op >> 21 & 31, t = op >> 16 & 31, d = op >> 11 & 31, a = op >> 6 & 31, k; Q S = r[s], T = r[t], o = {0};
    #define OUT do { if (d) r[d] = o; return; } while (0)
    switch (op & 63) {
        case 0: { s64 v = (s64)S.sw[0] * T.sw[0] + (s64)(((u64)hi.w[0] << 32) | lo.w[0]); lo.sd[0] = (s32)v; hi.sd[0] = (s32)(v >> 32); if (d) r[d].sd[0] = lo.sd[0]; return; }
        case 4: for (k = 0; k < 2; k++) { u32 x = S.w[k]; int n = __builtin_clz((s32)x < 0 ? ~x | 0 : x | 0) ; if (((s32)x < 0 ? ~x : x) == 0) n = 32; o.w[k] = n - 1; } o.d[1] = r[d].d[1]; OUT;
        case 0x10: if (d) r[d].d[0] = hi.d[1]; return; case 0x12: if (d) r[d].d[0] = lo.d[1]; return; case 0x11: hi.d[1] = S.d[0]; return; case 0x13: lo.d[1] = S.d[0]; return;
        case 0x18: { s64 v = (s64)S.sw[0] * T.sw[0]; lo.sd[1] = (s32)v; hi.sd[1] = (s32)(v >> 32); if (d) r[d].sd[0] = (s32)v; return; }
        case 0x1a: if (T.w[0]) { lo.sd[1] = S.sw[0] / T.sw[0]; hi.sd[1] = S.sw[0] % T.sw[0]; } return;
        case 0x34: for (k = 0; k < 8; k++) o.h[k] = T.h[k] << (a & 15); OUT; case 0x36: for (k = 0; k < 8; k++) o.h[k] = T.h[k] >> (a & 15); OUT; case 0x37: for (k = 0; k < 8; k++) o.sh[k] = T.sh[k] >> (a & 15); OUT;
        case 0x3c: for (k = 0; k < 4; k++) o.w[k] = T.w[k] << a; OUT; case 0x3e: for (k = 0; k < 4; k++) o.w[k] = T.w[k] >> a; OUT; case 0x3f: for (k = 0; k < 4; k++) o.sw[k] = T.sw[k] >> a; OUT;
        case 0x30: if (a == 3) { for (k = 0; k < 4; k++) { u32 *q = k < 2 ? &lo.w[(k & 1) * 2] : &hi.w[(k & 1) * 2]; (void)q; } static const u8 ix[8][2] = {{0,0},{0,1},{1,0},{1,1},{0,2},{0,3},{1,2},{1,3}}; for (k = 0; k < 8; k++) { s32 v = ix[k][0] ? hi.sw[ix[k][1]] : lo.sw[ix[k][1]]; o.sh[k] = v > 32767 ? 32767 : v < -32768 ? -32768 : v; } OUT; } break;
        case 0x08: switch (a) { /* MMI0 */
            case 0: for (k = 0; k < 4; k++) o.w[k] = S.w[k] + T.w[k]; OUT; case 1: for (k = 0; k < 4; k++) o.w[k] = S.w[k] - T.w[k]; OUT; case 2: for (k = 0; k < 4; k++) o.w[k] = S.sw[k] > T.sw[k] ? ~0u : 0; OUT; case 3: for (k = 0; k < 4; k++) o.sw[k] = S.sw[k] > T.sw[k] ? S.sw[k] : T.sw[k]; OUT;
            case 4: for (k = 0; k < 8; k++) o.h[k] = S.h[k] + T.h[k]; OUT; case 5: for (k = 0; k < 8; k++) o.h[k] = S.h[k] - T.h[k]; OUT; case 6: for (k = 0; k < 8; k++) o.h[k] = S.sh[k] > T.sh[k] ? 0xffff : 0; OUT; case 7: for (k = 0; k < 8; k++) o.sh[k] = S.sh[k] > T.sh[k] ? S.sh[k] : T.sh[k]; OUT;
            case 8: for (k = 0; k < 16; k++) o.b[k] = S.b[k] + T.b[k]; OUT; case 9: for (k = 0; k < 16; k++) o.b[k] = S.b[k] - T.b[k]; OUT;
            case 0x12: o.w[0] = T.w[0]; o.w[1] = S.w[0]; o.w[2] = T.w[1]; o.w[3] = S.w[1]; OUT; case 0x13: o.w[0] = T.w[0]; o.w[1] = T.w[2]; o.w[2] = S.w[0]; o.w[3] = S.w[2]; OUT;
            case 0x16: for (k = 0; k < 4; k++) { o.h[2*k] = T.h[k]; o.h[2*k+1] = S.h[k]; } OUT; case 0x17: for (k = 0; k < 4; k++) { o.h[k] = T.h[2*k]; o.h[k+4] = S.h[2*k]; } OUT;
            case 0x19: for (k = 0; k < 16; k++) { int v = (s8)S.b[k] - (s8)T.b[k]; o.b[k] = v > 127 ? 127 : v < -128 ? -128 : v; } OUT;
            case 0x1a: for (k = 0; k < 8; k++) { o.b[2*k] = T.b[k]; o.b[2*k+1] = S.b[k]; } OUT; case 0x1b: for (k = 0; k < 8; k++) { o.b[k] = T.b[2*k]; o.b[k+8] = S.b[2*k]; } OUT;
            case 0x1e: for (k = 0; k < 4; k++) { u32 x = T.w[k]; o.w[k] = (x & 31) << 3 | (x >> 5 & 31) << 11 | (x >> 10 & 31) << 19 | (x >> 15 & 1) << 31; } OUT; } break;
        case 0x28: switch (a) { /* MMI1 */
            case 2: for (k = 0; k < 4; k++) o.w[k] = S.w[k] == T.w[k] ? ~0u : 0; OUT; case 3: for (k = 0; k < 4; k++) o.sw[k] = S.sw[k] < T.sw[k] ? S.sw[k] : T.sw[k]; OUT; case 7: for (k = 0; k < 8; k++) o.sh[k] = S.sh[k] < T.sh[k] ? S.sh[k] : T.sh[k]; OUT;
            case 0x10: for (k = 0; k < 4; k++) { u64 v = (u64)S.w[k] + T.w[k]; o.w[k] = v >> 32 ? ~0u : v; } OUT; case 0x18: for (k = 0; k < 16; k++) { int v = S.b[k] + T.b[k]; o.b[k] = v > 255 ? 255 : v; } OUT;
            case 0x12: o.w[0] = T.w[2]; o.w[1] = S.w[2]; o.w[2] = T.w[3]; o.w[3] = S.w[3]; OUT; case 0x16: for (k = 0; k < 4; k++) { o.h[2*k] = T.h[k+4]; o.h[2*k+1] = S.h[k+4]; } OUT; case 0x1a: for (k = 0; k < 8; k++) { o.b[2*k] = T.b[k+8]; o.b[2*k+1] = S.b[k+8]; } OUT;
            case 0x1b: { u8 z[32]; memcpy(z, &T, 16); memcpy(z + 16, &S, 16); memcpy(&o, z + (sa & 15), 16); OUT; } } break;
        case 0x09: switch (a) { /* MMI2 */
            case 0x0e: o.d[0] = T.d[0]; o.d[1] = S.d[0]; OUT; case 0x12: o.d[0] = S.d[0] & T.d[0]; o.d[1] = S.d[1] & T.d[1]; OUT; case 0x13: o.d[0] = S.d[0] ^ T.d[0]; o.d[1] = S.d[1] ^ T.d[1]; OUT;
            case 0x1c: { s64 p[8]; for (k = 0; k < 8; k++) p[k] = (s64)S.sh[k] * T.sh[k]; lo.w[0] = p[0]; lo.w[1] = p[1]; hi.w[0] = p[2]; hi.w[1] = p[3]; lo.w[2] = p[4]; lo.w[3] = p[5]; hi.w[2] = p[6]; hi.w[3] = p[7]; o.w[0] = p[0]; o.w[1] = p[2]; o.w[2] = p[4]; o.w[3] = p[6]; OUT; }
            case 0x1e: o = T; o.w[0] = T.w[2]; o.w[2] = T.w[0]; OUT; case 0x1f: o.w[0] = T.w[1]; o.w[1] = T.w[2]; o.w[2] = T.w[0]; o.w[3] = T.w[3]; OUT; } break;
        case 0x29: switch (a) { /* MMI3 */
            case 0x0c: { Q x = r[s], y = r[t], z; for (int i = 0; i < 2; i++) { u64 v = (u64)x.w[i * 2] * y.w[i * 2]; z.d[i] = v; lo.sd[i] = (s32)v; hi.sd[i] = (s32)(v >> 32); } if (d) r[d] = z; return; }
            case 0x0e: o.d[0] = S.d[1]; o.d[1] = T.d[1]; OUT; case 0x12: o.d[0] = S.d[0] | T.d[0]; o.d[1] = S.d[1] | T.d[1]; OUT; case 0x13: o.d[0] = ~(S.d[0] | T.d[0]); o.d[1] = ~(S.d[1] | T.d[1]); OUT;
            case 0x1a: { static const u8 q[] = {0,2,1,3}; for (k = 0; k < 4; k++) { o.h[k] = T.h[q[k]]; o.h[k+4] = T.h[4+q[k]]; } OUT; }
            case 0x1b: for (k = 0; k < 4; k++) { o.h[k] = T.h[0]; o.h[k+4] = T.h[4]; } OUT; case 0x1e: o.w[0] = T.w[0]; o.w[1] = T.w[2]; o.w[2] = T.w[1]; o.w[3] = T.w[3]; OUT; } break;
    }
    muere("mmi", op);
}
#define G(x) r[x].d[0]
#define SG(x) r[x].sd[0]
#define W(x) r[x].w[0]
#define S32(d,v) do { if (d) SG(d) = (s32)(v); } while (0)
#define S64(d,v) do { if (d) G(d) = (v); } while (0)
#ifndef EN_PSP
static u32 llamadas[200000]; static struct { u32 pc, ra; u64 c, n; } pila[512]; static int np; static u64 *incl, *excl, *veces;
static void camino(void) { for (int i = 0; i <= np; i++) fprintf(stderr, "%x ", pila[i].pc); fprintf(stderr, "\n"); }
static int entra(u32 dst, u32 ra); /* 1 si la funcion se sustituye */
#endif
static int paso(u32 op, u32 at, u32 *dst) /* 0 normal, 1 salta, 2 no salta y anula el hueco */
{
    int o = op >> 26, s = op >> 21 & 31, t = op >> 16 & 31, d = op >> 11 & 31, a = op >> 6 & 31; s32 im = (s16)op; u32 ui = op & 0xffff, br = at + 4 + (im << 2), ea = W(s) + im; int c = 0;
    #define BR(x) do { if (x) { *dst = br; return 1; } return 0; } while (0)
    #define BL(x) do { if (x) { *dst = br; return 1; } return 2; } while (0)
    switch (o) {
    case 0: switch (op & 63) {
        case 0: S32(d, W(t) << a); return 0; case 2: S32(d, W(t) >> a); return 0; case 3: S32(d, (s32)W(t) >> a); return 0; case 4: S32(d, W(t) << (W(s) & 31)); return 0; case 6: S32(d, W(t) >> (W(s) & 31)); return 0; case 7: S32(d, (s32)W(t) >> (W(s) & 31)); return 0;
        case 8: *dst = W(s); return 1; case 9: *dst = W(s); S32(d, at + 8); return 1;
        case 10: if (!G(t)) S64(d, G(s)); return 0; case 11: if (G(t)) S64(d, G(s)); return 0; case 15: return 0; case 13: return 0; case 12: { static u32 n[256]; u32 k = W(3) & 255; if (!n[k]++) fprintf(stderr, "syscall %u pc=%08x ra=%08x\n", W(3), at, W(31)); SG(2) = 0; return 0; }
        case 16: S64(d, hi.d[0]); return 0; case 17: hi.d[0] = G(s); return 0; case 18: S64(d, lo.d[0]); return 0; case 19: lo.d[0] = G(s); return 0; case 20: S64(d, G(t) << (W(s) & 63)); return 0; case 22: S64(d, G(t) >> (W(s) & 63)); return 0; case 23: S64(d, SG(t) >> (W(s) & 63)); return 0;
        case 24: { s64 v = (s64)(s32)W(s) * (s32)W(t); lo.sd[0] = (s32)v; hi.sd[0] = (s32)(v >> 32); if (d) SG(d) = (s32)v; return 0; } case 25: { u64 v = (u64)W(s) * W(t); lo.sd[0] = (s32)v; hi.sd[0] = (s32)(v >> 32); if (d) SG(d) = (s32)v; return 0; }
        case 26: { s32 x = W(s), y = W(t); if (!y) { lo.sd[0] = x < 0 ? 1 : -1; hi.sd[0] = x; } else if (y == -1) { lo.sd[0] = (s32)(0u - x); hi.sd[0] = 0; } else { lo.sd[0] = x / y; hi.sd[0] = x % y; } return 0; } case 27: { u32 x = W(s), y = W(t); if (!y) { lo.sd[0] = -1; hi.sd[0] = (s32)x; } else { lo.sd[0] = (s32)(x / y); hi.sd[0] = (s32)(x % y); } return 0; }
        case 32: case 33: S32(d, W(s) + W(t)); return 0; case 34: case 35: S32(d, W(s) - W(t)); return 0; case 36: S64(d, G(s) & G(t)); return 0; case 37: S64(d, G(s) | G(t)); return 0; case 38: S64(d, G(s) ^ G(t)); return 0; case 39: S64(d, ~(G(s) | G(t))); return 0;
        case 40: S64(d, sa); return 0; case 41: sa = W(s) & 15; return 0; case 42: S64(d, SG(s) < SG(t)); return 0; case 43: S64(d, G(s) < G(t)); return 0; case 44: case 45: S64(d, G(s) + G(t)); return 0; case 46: case 47: S64(d, G(s) - G(t)); return 0; case 52: if (G(s) == G(t)) muere("teq", 0); return 0;
        case 56: S64(d, G(t) << a); return 0; case 58: S64(d, G(t) >> a); return 0; case 59: S64(d, SG(t) >> a); return 0; case 60: S64(d, G(t) << (a + 32)); return 0; case 62: S64(d, G(t) >> (a + 32)); return 0; case 63: S64(d, SG(t) >> (a + 32)); return 0; } break;
    case 1: switch (t) { case 0: BR(SG(s) < 0); case 1: BR(SG(s) >= 0); case 2: BL(SG(s) < 0); case 3: BL(SG(s) >= 0); case 0x18: sa = (W(s) ^ ui) & 15; return 0; case 0x19: sa = ((W(s) ^ ui) & 7) * 2; return 0; case 17: c = SG(s) >= 0; SG(31) = (s32)(at + 8); BR(c); case 16: c = SG(s) < 0; SG(31) = (s32)(at + 8); BR(c); } break;
    case 2: *dst = (at + 4 & 0xf0000000) | (op & 0x3ffffff) << 2; return 1; case 3: SG(31) = (s32)(at + 8); *dst = (at + 4 & 0xf0000000) | (op & 0x3ffffff) << 2; return 1;
    case 4: BR(G(s) == G(t)); case 5: BR(G(s) != G(t)); case 6: BR(SG(s) <= 0); case 7: BR(SG(s) > 0); case 20: BL(G(s) == G(t)); case 21: BL(G(s) != G(t)); case 22: BL(SG(s) <= 0); case 23: BL(SG(s) > 0);
    case 8: case 9: S32(t, W(s) + im); return 0; case 10: S64(t, SG(s) < (s64)im); return 0; case 11: S64(t, G(s) < (u64)(s64)im); return 0; case 12: S64(t, G(s) & ui); return 0; case 13: S64(t, G(s) | ui); return 0; case 14: S64(t, G(s) ^ ui); return 0; case 15: S32(t, ui << 16); return 0; case 24: case 25: S64(t, G(s) + (s64)im); return 0;
    case 16: if ((op & 0xffe007ff) == 0x40004800 || 1) { /* mfc0 Count y parecidos */ if (s == 0) S32(t, 0); return 0; }
    case 17: { u32 ft = t, fs = d, fd = a; switch (s) { case 0: S32(t, fr[fs]); return 0; case 4: fr[fs] = W(t); return 0; case 2: S32(t, 0); return 0; case 6: return 0; case 8: switch (t) { case 0: BR(!fcc); case 1: BR(fcc); case 2: BL(!fcc); case 3: BL(fcc); } break; case 20: if ((op & 63) == 32) { fr[fd] = U((float)(s32)fr[fs]); return 0; } break;
        case 16: { float x = F(fr[fs]), y = F(fr[ft]); switch (op & 63) { case 0: fr[fd] = U(x + y); return 0; case 1: fr[fd] = U(x - y); return 0; case 2: fr[fd] = U(x * y); return 0; case 3: if (y == 0) { static u32 ya[200]; static int k; int i; for (i = 0; i < k && ya[i] != pc; i++); if (i == k && k < 200) { ya[k++] = pc; fprintf(stderr, "div0 pc=%08x\n", pc); } } fr[fd] = y == 0 ? 0x7f7fffff | ((fr[fs] ^ fr[ft]) & 0x80000000) : U(x / y); return 0; case 4: fr[fd] = U(sqrtf(fabsf(y))); return 0; case 5: fr[fd] = fr[fs] & 0x7fffffff; return 0; case 6: fr[fd] = fr[fs]; return 0; case 7: fr[fd] = fr[fs] ^ 0x80000000; return 0; case 22: { float z = sqrtf(fabsf(y)); fr[fd] = z == 0 ? 0x7f7fffff : U(x / z); return 0; }
            case 24: facc = U(x + y); return 0; case 25: facc = U(x - y); return 0; case 26: facc = U(x * y); return 0; case 28: fr[fd] = U(F(facc) + F(U(x * y))); return 0; case 29: fr[fd] = U(F(facc) - F(U(x * y))); return 0; case 30: facc = U(F(facc) + F(U(x * y))); return 0; case 31: facc = U(F(facc) - F(U(x * y))); return 0; case 36: fr[fd] = toi(fr[fs]); return 0; case 40: fr[fd] = maxmin(fr[fs], fr[ft], 1); return 0; case 41: fr[fd] = maxmin(fr[fs], fr[ft], 0); return 0; case 48: fcc = 0; return 0; case 50: fcc = x == y; return 0; case 52: fcc = x < y; return 0; case 54: fcc = x <= y; return 0; } } } } break;
    case 18: if (s == 8) { switch (t) { case 0: BR(1); case 1: BR(0); case 2: BL(1); case 3: BL(0); } } cop2(op); return 0; case 28: mmi(op); return 0;
    case 26: { int b = ea & 7; u64 m = L(u64, ea & ~7), v = G(t); int sh = (7 - b) * 8; v = sh ? (v & ((1ull << sh) - 1)) | m << sh : m; S64(t, v); return 0; } case 27: { int b = ea & 7; u64 m = L(u64, ea & ~7), v = G(t); v = b ? (v & ~(~0ull >> b * 8)) | m >> b * 8 : m; S64(t, v); return 0; }
    case 30: { Q q = L(Q, ea); if (t) r[t] = q; return 0; } case 31: L(Q, ea) = r[t]; return 0;
    case 32: S64(t, (s64)L(s8, ea)); return 0; case 33: if (ea & 1) muere("lh", ea); S64(t, (s64)L(s16, ea)); return 0; case 35: if (ea & 3) muere("lw", ea); S64(t, (s64)L(s32, ea)); return 0; case 36: S64(t, L(u8, ea)); return 0; case 37: S64(t, L(u16, ea)); return 0; case 39: S64(t, L(u32, ea)); return 0; case 55: if (ea & 7) muere("ld", ea); S64(t, L(u64, ea)); return 0;
    case 34: { int b = ea & 3; u32 m = L(u32, ea & ~3), v = W(t); int sh = (3 - b) * 8; v = (sh ? v & ((1u << sh) - 1) : 0) | m << sh; S32(t, v); return 0; } case 38: { int b = ea & 3; u32 m = L(u32, ea & ~3), v = W(t); v = b ? (v & ~(~0u >> b * 8)) | m >> b * 8 : m; if (b) { if (t) r[t].w[0] = v; } else S32(t, v); return 0; }
    case 40: L(u8, ea) = W(t); return 0; case 41: L(u16, ea) = W(t); return 0; case 43: L(u32, ea) = W(t); if (ea >> 28 == 1) dma(ea); return 0; case 63: L(u64, ea) = G(t); if (ea >> 28 == 1) dma(ea); return 0;
    case 42: { int b = ea & 3; u32 m = L(u32, ea & ~3); int sh = (3 - b) * 8; m = (sh ? m & ~(~0u >> sh) : 0) | W(t) >> sh; L(u32, ea & ~3) = m; return 0; } case 46: { int b = ea & 3; u32 m = L(u32, ea & ~3); m = b ? (m & ((1u << b * 8) - 1)) | W(t) << b * 8 : W(t); L(u32, ea & ~3) = m; return 0; }
    case 44: { int b = ea & 7; u64 m = L(u64, ea & ~7); int sh = (7 - b) * 8; m = (sh ? m & ~(~0ull >> sh) : 0) | G(t) >> sh; L(u64, ea & ~7) = m; return 0; } case 45: { int b = ea & 7; u64 m = L(u64, ea & ~7); m = b ? (m & ((1ull << b * 8) - 1)) | G(t) << b * 8 : G(t); L(u64, ea & ~7) = m; return 0; }
    case 47: case 51: return 0; case 49: fr[t] = L(u32, ea); return 0; case 57: L(u32, ea) = fr[t]; return 0; case 54: { Q q = L(Q, ea); if (t) vf[t] = q; return 0; } case 62: L(Q, ea) = vf[t]; return 0;
    }
    muere("instruccion", op); return 0;
}
#include "sustitutos.h"
#ifndef EN_PSP
static int entra(u32 dst, u32 ra)
{
    for (unsigned k = 0; k < sizeof SUST / sizeof *SUST; k++) if (SUST[k].a == dst) { SUST[k].n++; if (dst == 0x0012dfb0u) responde_sonido(); if (SUST[k].v >= 0) { SG(2) = SUST[k].v; } return 1; }
    return 0;
}
static void cierra(void) { u64 n = cuenta - pila[np].c; u32 i = pila[np].pc >> 2; incl[i] += n; excl[i] += n - pila[np].n; veces[i]++; if (np) pila[np - 1].n += n; }
static u8 *tzpc; static FILE *tzf; static int tzn, tzmax;   /* TRZ=lista de pcs: anota los registros al pasar por ellos */
static void traza(u32 at) { u32 e[320] = { at }; for (int k = 1; k < 32; k++) e[k] = r[k].w[0]; memcpy(e + 32, fr, 128); memcpy(e + 192, vf, 512); fwrite(e, 4, 320, tzf); if (++tzn >= tzmax) { fclose(tzf); exit(0); } }
static void corre(u32 f)
{
    np = 0; pila[0].pc = f; pila[0].ra = 0x00000ff0; pila[0].c = cuenta; pila[0].n = 0; SG(31) = 0x00000ff0; pc = f;
    while (pc != 0x00000ff0) {
        if (pc >= RAM) muere("pc", pc); u32 at = pc, op = *(u32*)(ram + at), dst = 0; if (tzpc && tzpc[at >> 2]) traza(at); visto[at >> 2]++; cuenta++; int j = paso(op, at, &dst); r[0].d[0] = r[0].d[1] = 0; if (cuenta > 3000000000ull) muere("no termina", 0);
        if (j == 0) { pc = at + 4; if ((op >> 26) >= 2 && (op >> 26) <= 7 || (op >> 26) == 1 && (op >> 16 & 31) < 4 || (op >> 26) == 17 && (op >> 21 & 31) == 8) { /* salto no tomado: el hueco corre igual */ } continue; }
        if (j == 2) { pc = at + 8; continue; }
        pc = at + 4; visto[pc >> 2]++; cuenta++; paso(*(u32*)(ram + pc), pc, &(u32){0}); r[0].d[0] = r[0].d[1] = 0;
        int call = op >> 26 == 3 || op >> 26 == 0 && (op & 63) == 9;
        if (call) { if (entra(dst, 0)) { pc = at + 8; continue; } if (np > 500) muere("pila", dst); np++; pila[np].pc = dst; pila[np].ra = at + 8; pila[np].c = cuenta; pila[np].n = 0; }
        else if (op >> 26 == 0 && (op & 63) == 8 && (op >> 21 & 31) == 31) { while (np && pila[np].ra != dst) { cierra(); np--; } cierra(); if (np) np--; }
        else if (op >> 26 == 2 && entra(dst, 0)) { dst = W(31); while (np && pila[np].ra != dst) { cierra(); np--; } cierra(); if (np) np--; }
        pc = dst;
    }
}
static void lee(const char *n, void *p, int k) { FILE *f = fopen(n, "rb"); if (!f || fread(p, 1, k, f) == 0) { fprintf(stderr, "no leo %s\n", n); exit(1); } fclose(f); }
int main(int c, char **v)
{
    ram = aligned_alloc(16, RAM); lee(v[1], ram, RAM); lee(v[2], spr, 16384); lee(v[3], vumic, 4096); int n = atoi(v[4]); fesetround(FE_TOWARDZERO);
    visto = calloc(RAM / 4, 4); incl = calloc(RAM / 4, 8); excl = calloc(RAM / 4, 8); veces = calloc(RAM / 4, 8); vf[0].f[3] = 1;
    prepara_memoria(); if (getenv("TRZ")) { u32 x; FILE *f = fopen(getenv("TRZ"), "r"); tzpc = calloc(RAM / 4, 1); while (fscanf(f, "%x", &x) == 1) tzpc[x >> 2] = 1; fclose(f); tzf = fopen(getenv("TRZSAL"), "wb"); tzmax = atoi(getenv("TRZMAX")); }
    for (int i = 0; i < n; i++) { for (int k = 1; k < 32; k++) r[k].d[0] = r[k].d[1] = 0; W(28) = GP; W(29) = PILA; u64 a = cuenta, m = micros; entrada(i); corre(ENTRADA); if (i < 3 || i % 25 == 0) printf("cuadro %d: heroe %.2f %.2f %.2f | %llu instrucciones, %llu de VU0\n", i, *(float*)(ram + HEROE), *(float*)(ram + HEROE + 4), *(float*)(ram + HEROE + 8), (unsigned long long)(cuenta - a), (unsigned long long)(micros - m)); }
    FILE *f = fopen(v[5], "wb"); fwrite(ram, 1, RAM, f); fwrite(spr, 1, 16384, f); fclose(f);
    for (unsigned k = 0; k < sizeof SUST / sizeof *SUST; k++) if (SUST[k].n) printf("sustituida %08x: %u veces\n", SUST[k].a, SUST[k].n);
    for (int k = 0; k < 512; k++) if (prog_n[k]) printf("programa VU0 %d: %u veces\n", k, prog_n[k]);
    if (c > 6) { f = fopen(v[6], "w"); for (u32 i = 0; i < RAM / 4; i++) if (veces[i]) fprintf(f, "%08x %llu %llu %llu\n", i * 4, (unsigned long long)excl[i], (unsigned long long)incl[i], (unsigned long long)veces[i]); fclose(f); char q[300]; snprintf(q, 300, "%s.pcs", v[6]); f = fopen(q, "wb"); fwrite(visto, 4, 0x400000 / 4, f); fclose(f); }
    return 0;
}
#endif
