/* Corre en la PC el arranque del propio juego, desde el disco, con el intérprete de psp/logica. Deja la memoria con la que empieza cada nivel:
 * los 32 MB, la memoria rápida y los programas de VU0. No usa BIOS ni emulador: lo que el juego le pide al sistema (disco, hilos, semáforos,
 * procesador de sonido, imagen) se contesta aquí.
 *   arranca disco.iso programa.elf nivel salida   -> salida.mem (RAM + memoria rápida), salida.vum, salida.alijo
 * Con CAPTURA=1 deja además salida.cap (ver captura.h). */
#define ARRANQUE
#define main main_interprete
#define entra entra_interprete
#include "../logica/interprete.c"
#undef main
#undef entra
#include <stdarg.h>
static FILE *iso; static int nivel, listo; static const char *sal; static u64 tope = 60000000000ull;
static u32 vs_f[8], vs_a[8], vs_c[8]; static int nvs; static u32 dm_f[16], dm_c[16], dm_a[16]; static int ndm; static u32 vsync_n, sema_n = 1, sema[256];
static u32 eie = 1, iop = 0x180000;
#define ALIJO 0xde4d0u
 static u8 alijo[4 << 20]; 
static int ver; static void di(const char *f, ...) { if (!ver) return; va_list a; va_start(a, f); vfprintf(stderr, f, a); va_end(a); fputc('\n', stderr); }
static void corre2(u32 f, u32 fin);
typedef struct { Q r[32], vf[32], acc, hi, lo; u32 fr[32], facc, vi[32], sa, pc; int fcc; float vq, vI; } Estado;
static void llama(u32 f, u32 a, u32 b, u32 c)      /* una interrupción: corre la rutina del juego y deja los registros como estaban */
{
    static int dentro; if (dentro > 3 || !f) return; dentro++; Estado *e = malloc(sizeof *e);
#define GUARDA(x) memcpy(&e->x, &x, sizeof x)
#define REPONE(x) memcpy(&x, &e->x, sizeof x)
#define TODO(F) F(r); F(vf); F(acc); F(hi); F(lo); F(fr); F(facc); F(vi); F(sa); F(pc); F(fcc); F(vq); F(vI);
    TODO(GUARDA) W(4) = a; W(5) = b; W(6) = c; W(29) = 0xf0000 - dentro * 0x8000; SG(29) = (s32)W(29);      /* pila propia, en la zona del sistema */ W(28) = GP; corre2(f, 0xff0); TODO(REPONE) free(e); dentro--;
}
static u32 aviso; static int fin_disco;      /* a quién se le dice que terminó una lectura */
static u32 banco_cb, banco_arg;
static void vsync(void) { vsync_n++; if (banco_cb) { u32 b = banco_cb; banco_cb = 0; llama(b, 0x1b0000, banco_arg, 0); } if (fin_disco && aviso && !--fin_disco) llama(aviso, 1, 0, 0); for (int i = 0; i < nvs; i++) if (vs_f[i]) llama(vs_f[i], vs_c[i], vs_a[i], 0); }
static void lee_disco(u32 sec, u32 n, u32 a) { a &= 0x1ffffff; di("disco %u x %u -> %06x", sec, n, a); if (a + n * 2048 > RAM) muere("disco", a); if (_fseeki64(iso, (s64)sec * 2048, SEEK_SET) || fread(ram + a, 2048, n, iso) != n) muere("lectura del disco", sec); }
static u32 sys_(u32 n)
{
    switch (n > 0x80000000u ? -n : n) {
    case 16: di("intc %u -> %x arg %x", W(4), W(5), W(7)); if ((W(4) == 2 || W(4) == 3) && nvs < 8) { vs_c[nvs] = W(4); vs_a[nvs] = W(7); vs_f[nvs++] = W(5); } return nvs;
    case 18: di("dmac %u -> %x arg %x", W(4), W(5), W(7)); if (ndm < 16) { dm_c[ndm] = W(4); dm_a[ndm] = W(7); dm_f[ndm++] = W(5); } return ndm;
    case 17: di("quita intc %u", W(4)); for (int i = 0; i < nvs; i++) if (vs_c[i] == W(4) && i + 1 == (int)W(5)) vs_f[i] = 0; return 0; case 19: if (W(5) && W(5) <= 16) dm_f[W(5) - 1] = 0; return 0;
    case 60: return 0x01ffc000; case 61: return W(4) + W(5); case 62: return 0x01f00000;
    case 32: return 2; case 47: return 1;
    case 64: { u32 p = W(4); sema[sema_n & 255] = E32((p & 0x1ffffff) + 8); return sema_n++; } case 66: case 67: sema[W(4) & 255]++; return W(4); case 68: if (sema[W(4) & 255]) sema[W(4) & 255]--; return W(4); case 69: case 70: if (!sema[W(4) & 255]) return ~0u; sema[W(4) & 255]--; return W(4);
    case 4: muere("el programa termina", W(4)); return 0;
    default: { static u8 ya[256]; if (!ya[n & 255]++) di("sistema %d pc=%x ra=%x", (int)n, pc, W(31)); return 0; } }
}
#include "captura.h"
#include "respuestas.h"
static void corre2(u32 f, u32 fin)
{
    static u32 ult[64]; static int iu; SG(31) = fin; pc = f; u64 sig = cuenta + 6000000;
    while (pc != fin && !listo) {
        if (pc >= RAM || pc & 3) muere("pc", pc);
        if (cuenta > tope) { for (int i = 0; i < 64; i++) fprintf(stderr, "%x ", ult[(iu + i) & 63]); muere("no termina", 0); }
        if (cuenta >= sig && np < 1) { sig = cuenta + 6000000; np++; vsync(); np--; }
        if (init_pc) rg_mira(pc, *(u32 *)(ram + pc));
        u32 at = pc, op = *(u32 *)(ram + at), dst = 0; cuenta++; if (op == 0x0000000c) { u32 n = W(3); SG(2) = (s32)sys_(n); pc = at + 4; continue; }
        if (op >> 26 == 16 && (op >> 21 & 31) == 0) { u32 t = op >> 16 & 31, d = op >> 11 & 31; S32(t, d == 9 ? (u32)cuenta : d == 12 ? 0x70020c11 | eie << 16 : 0); r[0].d[0] = 0; pc = at + 4; continue; }
        if (op >> 26 == 16) { if (op == 0x42000038) eie = 1; if (op == 0x42000039) eie = 0; pc = at + 4; continue; }
        int j = paso(op, at, &dst); r[0].d[0] = r[0].d[1] = 0; if (j == 0) { pc = at + 4; continue; } if (j == 2) { pc = at + 8; continue; }
        pc = at + 4; cuenta++; { u32 o2 = *(u32 *)(ram + pc); if (o2 == 0x42000038) eie = 1; else if (o2 == 0x42000039) eie = 0; else if (o2 >> 26 != 16) paso(o2, pc, &(u32){0}); } r[0].d[0] = r[0].d[1] = 0;
        int call = op >> 26 == 3 || op >> 26 == 0 && (op & 63) == 9, salto = op >> 26 == 2 || op >> 26 == 0 && (op & 63) == 8 && (op >> 21 & 31) != 31;
        if (call || salto) { ult[iu++ & 63] = dst; if (responde(dst)) { pc = W(31); continue; } }
        pc = dst;
    }
}
/* La lista de bloques guardados: 64 entradas de dirección, cuartetos, comentario y cero, seguidas en la otra memoria. */
static u32 tabla_alijo(void) { for (u32 a = 0x130000; a < 0x400000; a += 4) if (E32(a) == ALIJO && E32(a + 4) && E32(a + 4) < 0x9400 && E32(a + 16) == ALIJO + E32(a + 4) * 16) return a; return 0; }
static void vuelca(void) { FILE *f = getenv("VER") ? fopen("caida.vum", "wb") : 0; if (f) { fwrite(vumic, 1, 4096, f); fclose(f); } }
int main(int c, char **v)
{
    if (c < 5) { fprintf(stderr, "arranca disco.iso programa.elf nivel salida\n"); return 1; }
    iso = fopen(v[1], "rb"); FILE *f = fopen(v[2], "rb"); if (!iso || !f) { fprintf(stderr, "no abro el disco o el programa\n"); return 1; } nivel = atoi(v[3]); sal = v[4]; ver = getenv("VER") != 0; if (getenv("TOPE")) tope = strtoull(getenv("TOPE"), 0, 10) * 1000000ull;
    if (getenv("CAPTURA")) { BASE_M = 0x160058; fuerza = getenv("FUERZA") != 0; init_pc = strtoul(getenv("INIT"), 0, 16); paso_pc = strtoul(getenv("PASO"), 0, 16); pide_pc = strtoul(getenv("PIDE"), 0, 16); }
    ram = _aligned_malloc(RAM, 16); memset(ram, 0, RAM); u32 h[13]; fread(h, 4, 13, f); u32 n = h[11] & 0xffff;
    for (u32 i = 0; i < n; i++) { u32 p[8]; fseek(f, h[7] + i * 32, SEEK_SET); fread(p, 4, 8, f); if (p[0] != 1 || !p[4]) continue; fseek(f, p[1], SEEK_SET); fread(ram + p[2], 1, p[4], f); di("programa %x + %x", p[2], p[4]); } fclose(f);
    atexit(vuelca); visto = calloc(RAM / 4, 4); fesetround(FE_TOWARDZERO); vf[0].f[3] = 1; W(28) = GP; W(29) = PILA; corre2(h[6], 0xff0);
    if (init_pc) { rg_captura(); if (fuerza) return 0; }
    char z[600]; snprintf(z, 600, "%s.mem", sal); f = fopen(z, "wb"); fwrite(ram, 1, RAM, f); fwrite(spr, 1, 16384, f); fclose(f); snprintf(z, 600, "%s.vum", sal); f = fopen(z, "wb"); fwrite(vumic, 1, 4096, f); fclose(f); snprintf(z, 600, "%s.alijo", sal); f = fopen(z, "wb"); { u32 t = tabla_alijo(), a = 0, z = 0; for (int i = 0; i < 64 && t; i++) if (E32(t + i * 16 + 4)) { u32 x = E32(t + i * 16), y = x + E32(t + i * 16 + 4) * 16; if (!a) a = x; if (y > z) z = y; } if (z > a) fwrite(alijo + a, 1, z - a, f); } fclose(f);
    printf("nivel %d: %llu millones de instrucciones, %u imágenes%s\n", nivel, (unsigned long long)(cuenta / 1000000), vsync_n, listo ? "" : " (SIN LLEGAR)"); return !listo;
}
