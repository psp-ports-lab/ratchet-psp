/* Prueba de lógica: corre en la PSP la función del juego que actualiza un cuadro, traducida desde la PS2, sobre una copia de su memoria.
   No dibuja. Mide cada cuadro y anota dónde queda el héroe, para compararlo con la misma corrida en la PC. */
#include <pspkernel.h>
#include <pspdebug.h>
#include <pspctrl.h>
#include <psppower.h>
#include <pspsysmem.h>
#include <stdarg.h>
#define EN_PSP 1
#include "interprete.c"
#ifndef JUNTO
PSP_MODULE_INFO("ratchet_logica", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER | PSP_THREAD_ATTR_VFPU);
PSP_MAIN_THREAD_STACK_SIZE_KB(256);
PSP_HEAP_SIZE_KB(1024);
#define PANTALLA 1
#else
#define PANTALLA 0
#endif
extern const u32 tabla_saltos[]; extern void llama_ps2(u32 funcion, u32 a, u32 b); u32 arg_ps2[2];
static char dir[200]; static u32 lentas;
#ifdef JUNTO
void reg_escribe(int, const char *, int), reg_vacia(void);
#else
#define reg_vacia()
#endif
static void anota(const char *fmt, ...) { char p[256], t[300]; va_list a; va_start(a, fmt); int n = vsnprintf(t, sizeof t - 1, fmt, a); va_end(a); if (n > (int)sizeof t - 2) n = sizeof t - 2; if (PANTALLA) { pspDebugScreenPuts(t); pspDebugScreenPuts("\n"); } t[n++] = '\n'; 
#ifdef JUNTO
    reg_escribe(1, t, n); }
#else
    snprintf(p, sizeof p, "%slogica.txt", dir); SceUID f = sceIoOpen(p, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777); if (f >= 0) { sceIoWrite(f, t, n); sceIoClose(f); } }
#endif
void alto(const char *m, u32 x) { anota("ALTO %s %08x", m, x); reg_vacia();
#ifdef RECORRE
    { void rec_sale(const char *); char t[80]; snprintf(t, sizeof t, "FALLO %s %08x", m, x); rec_sale(t); }
#endif
    if (!PANTALLA) { pspDebugScreenInit(); pspDebugScreenPrintf("ALTO %s %08x\nQuedo en logica.txt", m, x); } for (;;) sceKernelDelayThread(100000); }
#ifndef JUNTO
void no_traducida_c(u32 ra, u32 f) { anota("sin traducir %08x", f); alto("funcion sin traducir, se llamo desde (PSP)", ra); }
#else
#include <setjmp.h>
static jmp_buf vuelta; static int salio;      /* 1: murió el héroe, 2: función sin traducir, 3: llegó al final */
static void corta(int m) { __asm__ volatile("ctc1 $0, $31"); salio = m; longjmp(vuelta, 1); }
void no_traducida_c(u32 ra, u32 f) { anota("funcion sin traducir %08x, se llamo desde (PSP) %08x", f, ra); corta(2); }
u32 se_salto; static void mira_salto(void) { static u32 v[32]; static int n; u32 f = se_salto; if (!f) return; se_salto = 0; for (int i = 0; i < n; i++) if (v[i] == f) return; if (n < 32) { v[n++] = f; anota("sin traducir %08x: se salta", f); } }
u32 sust_00211908(void) { corta(1); return 0; }
#ifndef NIVEL
#define NIVEL 0
#endif
#ifdef MENU
/* Lo que abre una escena no corre dentro del paso: se anota y empieza al siguiente, en log_cuadro */
static u32 esc_f, esc_a, esc_b; static void esc_pide(u32 f, u32 a, u32 b) { anota("pide la escena %06x %d", (unsigned)f, (int)a); esc_f = f; esc_a = a; esc_b = b; }
u32 sust_00299b68(u32 n) { if ((int)n >= 0) esc_pide(0x299b68, n, 0); return 0; }
#else
u32 sust_00299b68(u32 n) { anota("pide la escena %d", (int)n); if (NIVEL == 0) corta(3); return 0; }
#endif
      /* escenas con el motor: la de Clank termina Veldin; las demás se saltan */
#endif
#ifdef CUENTALENTAS      /* prueba: qué instrucciones se interpretan y desde dónde */
static struct { u32 ra, op, n; } le_t[4096];
void lentas_di(int pasos) { anota("LENTAS %u en %d pasos", (unsigned)lentas, pasos); for (int k = 0; k < 60; k++) { int b = 0; for (int i = 1; i < 4096; i++) if (le_t[i].n > le_t[b].n) b = i; if (!le_t[b].n) break; anota("LE %08x %08x %u", (unsigned)le_t[b].ra, (unsigned)le_t[b].op, (unsigned)le_t[b].n); le_t[b].n = 0; } }
void lento(u32 op) { static u32 d; lentas++; { u32 ra = *(u32 *)(BASE - 0x2A00 + 124), h = ra >> 2 & 4095; while (le_t[h].n && le_t[h].ra != ra) h = (h + 1) & 4095; le_t[h].ra = ra; le_t[h].op = op; le_t[h].n++; }
#else
void lento(u32 op) { static u32 d; lentas++;
#endif
 r[0].d[0] = r[0].d[1] = 0; paso(op, 0, &d); }
#ifdef PRUEBAESCENA
u32 esc_vueltas; u32 sust_0011b4c8(void) { if (++esc_vueltas == 3000) { for (int k = 0; k < 0x90; k += 32) { u32 *q = (u32 *)(ram + 0x1517d0 + k); anota("espera %02x: %x %x %x %x %x %x %x %x", k, (unsigned)q[0], (unsigned)q[1], (unsigned)q[2], (unsigned)q[3], (unsigned)q[4], (unsigned)q[5], (unsigned)q[6], (unsigned)q[7]); } reg_vacia(); } return 0; }
#else
u32 sust_0011b4c8(void) { return 0; }
#endif
 u32 sust_0011b6b8(void) { return 0; } u32 sust_00118d80(void) { return 0; } u32 sust_00119008(void) { return 0; } u32 sust_0012dfb0(void) { responde_sonido(); return 1; }
static int cmpf(const void *a, const void *b) { u32 x = *(u32*)a, y = *(u32*)b; return x < y ? -1 : x > y; }
static int salir(void) { SceCtrlData p; sceCtrlPeekBufferPositive(&p, 1); return p.Buttons & PSP_CTRL_CROSS; }
#ifdef TRAZA
u32 tz[328] __attribute__((aligned(16))); static u32 tzb[4][320]; static SceUID tzf = -1; static int tzn;
void traza(void) { char p[256]; if (tzn >= TRAZA) return; if (tzf < 0) { snprintf(p, sizeof p, "%straza.bin", dir); tzf = sceIoOpen(p, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777); }
    memcpy(tzb[tzn & 3], tz, 768); memcpy((u8*)tzb[tzn & 3] + 768, vf, 512); if ((++tzn & 3) == 0) sceIoWrite(tzf, tzb, sizeof tzb); if (tzn >= TRAZA) { sceIoClose(tzf); alto("traza completa", tzn); } }
#endif
static volatile u32 caja[1024] __attribute__((aligned(64))); static volatile u32 contadores[24]; extern void fallo(void); SceUID kuKernelLoadModule(const char *, int, void *);
/* psp/caja deja aquí los registros y sigue en `fallo` (puente.S), que vuelve a la pila de la PSP y llama a esta función */
void fallo_c(void) {
    const volatile u32 *k = caja, *g = caja + 8; if (k[0] > 2) for (;;) sceKernelDelayThread(1000000);
    anota("FALLO %u epc %08x cause %08x bad %08x status %08x fcsr %08x lento %08x", k[0], k[1], k[2], k[3], k[4], k[5], (u32)&lento); for (int i = 0; i < 32; i += 8) anota("r%d %08x %08x %08x %08x %08x %08x %08x %08x", i, g[i], g[i + 1], g[i + 2], g[i + 3], g[i + 4], g[i + 5], g[i + 6], g[i + 7]);
    if (k[1] >= 0x08804000 && k[1] < BASE) anota("codigo %08x %08x [%08x] %08x", ((u32*)k[1])[-2], ((u32*)k[1])[-1], ((u32*)k[1])[0], ((u32*)k[1])[1]);
    anota("bloque %08x, op lenta %08x", *(u32*)(BASE - 0x28DC), *(u32*)(BASE - 0x2C00 + 12)); alto("fallo del procesador", k[1]); }
#ifndef PERFIL
#define PERFIL 0
#endif
#define NPERF (PERFIL ? 15000 : 1)      /* medio minuto */
static volatile u32 perfil[3 + NPERF];
/* arranca el muestreo; cuando se llena, lo escribe en perfil.bin */
void log_perfil(void) { if (!PERFIL || perfil[0] == 2) return; perfil[2] = NPERF; if (!perfil[0]) { perfil[0] = 1; return; } if (perfil[1] < NPERF) return; perfil[0] = 2; char p[256]; snprintf(p, sizeof p, "%sperfil.bin", dir); SceUID f = sceIoOpen(p, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777); if (f >= 0) { u32 b = (u32)&log_perfil; sceIoWrite(f, &b, 4); sceIoWrite(f, (void *)(perfil + 3), NPERF * 4); sceIoClose(f); } }
u32 log_redondeos(u32 *donde) { for (int i = 0; i < 8; i++) donde[i] = caja[41 + i]; return caja[40]; }      /* accesos de 128 bits mal alineados que arregló psp/caja, y dónde fueron los últimos */
#ifdef RECORRE
volatile u32 log_atasco[3 + 2500];      /* muestreo para saber dónde se quedó */
#endif
static void carga_caja(void) { char p[256]; static u32 a[4]; a[0] = (u32)caja; a[1] = (u32)fallo; a[2] = sceIoDevctl("kemulator:", 3, 0, 0, 0, 0) == 0 ? 0 : (u32)contadores; a[3] = a[2] && PERFIL ? (u32)perfil : 0; snprintf(p, sizeof p, "%sratchet_caja.prx", dir);
#ifdef RECORRE
    extern char reg_dir[]; snprintf(p, sizeof p, "%s../ratchet_caja.prx", reg_dir); if (a[2]) a[3] = (u32)log_atasco;
#endif
    SceUID m = kuKernelLoadModule(p, 0, 0); int st = 0, x = m >= 0 ? sceKernelStartModule(m, sizeof a, a, &st, 0) : m; anota("caja negra %08x %d", x, st); }
#ifdef VIGIA
void prueba_pila(void) { for (volatile int i = 0; i < 4000000; i++); }   /* unos 100 ms en la pila de la PS2, con cambios de hilo de por medio */
static int vigia(SceSize n, void *p) { __asm__ volatile("ctc1 $0, $31"); for (;;) { sceKernelDelayThread(1300000); anota("vigia: v0 %08x", (unsigned)*(u32 *)(BASE - 12256)); anota("vigia: op %x bloque %x lentas %u", *(u32*)(BASE - 0x2C00 + 12), *(u32*)(BASE - 0x28DC), lentas); { static int ya; if (!ya++) for (u32 m = E32(0x160098); m < E32(0x1600a0) && ram[m + 0x20] != 255; m += 0x100) { u32 q = E32(m + 0x54); if (ram[m + 0x20] < 253 && (q >= 0x3f800000 || *(short *)(ram + m + 0xa6) == 71)) { u32 k = E32(m + 0x24); int sq = ram[m + 0x53]; u32 a = k ? E32(k + 0x48 + 4 * sq) : 0;
            sceKernelDelayThread(60000); anota("  raro %06x st %d c %d>%d a %d>%d frac %08x vel %08x n %d", (unsigned)m, ram[m + 0x20], ram[m + 0x50], ram[m + 0x51], ram[m + 0x52], sq, (unsigned)q, (unsigned)E32(m + 0x5c), a ? ram[a + 0x10] : -1);
            anota("   p %06x>%06x: %08x %08x; sec %06x: vel %08x, %06x", (unsigned)E32(m + 0x68), (unsigned)E32(m + 0x6c), (unsigned)E32(E32(m + 0x68)), (unsigned)E32(E32(m + 0x6c)), (unsigned)a, (unsigned)E32(a + 0x18), (unsigned)E32(a + 0x1c)); } } } } }
#endif
#ifdef JUNTO
#include "../junto/junto.h"
#ifdef MA_TAM
u8 log_ma[MA_TAM] __attribute__((aligned(64)));
#endif
static int en_hueco(u32 a) { static const u32 HU[][2] = HUECOS; for (u32 i = 0; i < sizeof HU / 8; i++) if (a >= HU[i][0] && a < HU[i][1]) return 1; return 0; }
#else
#define FIN_DATOS 0x1400000
#define en_hueco(a) 0
#endif
/* Lee una copia de la memoria de la PS2 y la deja lista para correr. */
static int carga(const char *e)
{
    char q[256];
        snprintf(q, sizeof q, "%s%s.mem", dir, e); SceUID f = sceIoOpen(q, PSP_O_RDONLY, 0); if (f < 0) { anota("falta %s", e); return 0; } memset((void*)(BASE - 0x4000), 0, 0x4000);
        
#ifdef JUNTO      /* los huecos son del dibujo: ni se leen ni se tocan */
        { static const u32 HU[][2] = HUECOS; u32 a = 0; for (u32 i = 0; i <= sizeof HU / 8; i++) { u32 b = i < sizeof HU / 8 ? HU[i][0] : RAM + 16384; sceIoLseek32(f, a, PSP_SEEK_SET); while (a < b) { u32 n = b - a > 1 << 20 ? 1 << 20 : b - a; sceIoRead(f, ram + a, n); a += n; } if (i < sizeof HU / 8) a = HU[i][1]; }
#ifdef MA_TAM
          sceIoLseek32(f, E32(0x15f53c), PSP_SEEK_SET); sceIoRead(f, log_ma, MA_TAM);
#endif
          sceIoClose(f); }
#else
        for (u32 k = 0; k < RAM + 16384; k += 1 << 20) sceIoRead(f, ram + k, k < RAM ? 1 << 20 : 16384); sceIoClose(f);
#endif
        /* punteros a la memoria rápida guardados en los datos: variables globales, esqueletos de los modelos y la propia memoria rápida */
        { static const u32 Z[][3] = { { 0x12f578, 0x1ead80, 4 }, { 0x500000, FIN_DATOS, 16 }, { RAM, RAM + 16384, 4 } }; int n = 0;
          for (int z = 0; z < 3; z++) for (u32 a = Z[z][0] + (Z[z][2] == 16 ? 12 : 0); a < Z[z][1]; a += Z[z][2]) { if (en_hueco(a)) continue; u32 *p = (u32*)(ram + a); if (*p >= 0x70000000 && *p < 0x70004000 && (Z[z][2] == 4 || !(*p & 63))) *p = *p - 0x70000000 + RAM, n++; }
#ifndef SIN_ARREGLO
          /* esqueletos que están fuera de esa zona: la nave de viaje (clase 531) tiene su modelo aparte */
          for (u32 m = E32(0x160098); m < E32(0x1600a0) && m < RAM && ram[m + 0x20] != 255; m += 0x100) { u32 c = E32(m + 0x24); if (c < 0x100000 || c >= RAM - 64) continue; u32 s = E32(c + 0x14), h = s + ram[c + 8] * 64, h2 = E32(c + 0x1c); if (h2 > h && h2 < s + 0x4000) h = h2; if (s < 0x100000 || h > RAM) continue;
              for (u32 a = s + 12; a < h; a += 16) { u32 *p = (u32*)(ram + a); if (*p >= 0x70000000 && *p < 0x70004000 && !(*p & 63)) *p = *p - 0x70000000 + RAM, n++; } }
#endif
          /* y los de toda clase cargada (la del que va en la espalda, las armas), aunque todavía no haya un objeto que los use */
          for (u32 q = 0x197680; q < 0x197680 + 560 * 4; q += 4) { u32 c = E32(q); if (c < 0x100000 || c >= RAM - 64 || c & 15) continue;
              if (!en_hueco(c)) for (int k = 0; k < ram[c + 12]; k++) { u32 a = E32(c + 0x48 + k * 4); if (a < 0x100000 || a > RAM - 1100 || a & 3 || en_hueco(a)) continue;      /* cuadros con ritmo infinito: en la PS2 es un número enorme; en la PSP infinito * 0 no es un número y la animación da vueltas sin fin */
                  for (int j = 0; j < ram[a + 16]; j++) { u32 d = E32(a + 28 + j * 4); if (d >= 0x100000 && d < RAM - 4 && !(d & 3) && E32(d) == 0x7F800000) E32(d) = 0x71000000; } }
              u32 s = E32(c + 0x14), h = s + ram[c + 8] * 64, h2 = E32(c + 0x1c); if (h2 > h && h2 < s + 0x4000) h = h2; if (s < 0x100000 || h > RAM || s & 3 || en_hueco(c) || en_hueco(s)) continue;
              for (u32 a = s + 12; a < h; a += 16) { u32 *p = (u32*)(ram + a); if (*p >= 0x70000000 && *p < 0x70004000 && !(*p & 63)) *p = *p - 0x70000000 + RAM, n++; } }
          /* articulaciones movidas a mano (torretas, puertas): la cadena que cuelga de cada objeto guarda el puntero a la matriz */
          for (u32 m = E32(0x160098); m < E32(0x1600a0) && m < RAM && ram[m + 0x20] != 255; m += 0x100) { if (ram[m + 0x20] >= 128) continue; u32 x = E32(m + 0x64); for (int k = 0; x >= 0x100000 && x < RAM - 64 && k < 32; k++, x = E32(x + 8)) { u32 *p = (u32*)(ram + x + 4); if (*p >= 0x70000000 && *p < 0x70004000) *p = *p - 0x70000000 + RAM, n++; } }
          anota("punteros convertidos: %d", n); }
        for (const u32 *p = tabla_saltos; *p; p += 2) *(u32*)(ram + p[0]) = p[1]; sceKernelDcacheWritebackAll();
    return 1;
}
#ifdef JUNTO
#include "../junto/logica.h"
#else
u32 se_salto;
int main(int c, char **v)
{
    static const char *E[] = { "quieto", "enemigos", "pelea2" }; static u32 t[600]; char q[256]; const char *b = c ? strrchr(v[0], '/') : 0; if (b) snprintf(dir, sizeof dir, "%.*s", (int)(b - v[0]) + 1, v[0]);
    __asm__ volatile("ctc1 $0, $31"); scePowerSetClockFrequency(333, 333, 166); pspDebugScreenInit(); snprintf(q, sizeof q, "%slogica.txt", dir); sceIoRemove(q);
    carga_caja(); SceUID m = sceKernelAllocPartitionMemory(2, "ps2", PSP_SMEM_Addr, RAM + 0x4000 + 0x4000, (void*)(BASE - 0x4000)); if (m < 0) alto("memoria", m);
    anota("CPU %d MHz, bus %d, codigo %u KB", scePowerGetCpuClockFrequency(), scePowerGetBusClockFrequency(), 0); int nf = 300;
#ifdef VIGIA
    sceKernelStartThread(sceKernelCreateThread("vigia", vigia, 0x10, 0x4000, PSP_THREAD_ATTR_USER, 0), 0, 0);
#endif
#ifndef DESDE
#define DESDE 0
#endif
    for (int e = DESDE; e < 3; e++) {
        if (!carga(E[e])) continue;
        anota("== %s", E[e]);
#ifdef VIGIA
        { u32 g = E32(0x100); E32(0x100) = (u32)prueba_pila; anota("prueba de pila"); llama_ps2(0x100, 0, 0); E32(0x100) = g; anota("pila bien"); }
#endif
 u64 s = 0; lentas = 0; u32 l0 = 0;
        for (int i = 0; i < nf; i++) {
            entrada(i); memset(r, 0, 512); if (i < 2) anota("entra %d", i); u32 a = sceKernelGetSystemTimeLow(); llama_ps2(ENTRADA, 0, 0); t[i] = sceKernelGetSystemTimeLow() - a; s += t[i];
            if (i < 3 || i % 25 == 0) { anota("cuadro %d: heroe %.2f %.2f %.2f | %.2f ms, %u lentas", i, EF(HEROE), EF(HEROE + 4), EF(HEROE + 8), t[i] / 1000., lentas - l0); } l0 = lentas;
#ifdef VUELCA
            if (i == VUELCA) { snprintf(q, sizeof q, "%s%s.sal", dir, E[e]); SceUID f = sceIoOpen(q, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777); sceIoWrite(f, ram, RAM + 16384); sceIoClose(f); }
#endif
        }
        qsort(t, nf, 4, cmpf); anota("%s: media %.2f ms, mediana %.2f, peor 10%% %.2f, maximo %.2f; %u lentas por cuadro", E[e], s / 1000. / nf, t[nf / 2] / 1000., t[nf * 9 / 10] / 1000., t[nf - 1] / 1000., lentas / nf);
    }
    anota("LISTO. X para salir"); while (!salir()) sceKernelDelayThread(50000); sceKernelExitGame(); return 0;
}
#endif
