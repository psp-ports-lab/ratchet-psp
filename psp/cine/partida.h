/* Lo que se pasan el inicio y los niveles. Cada nivel es un programa aparte (nivelN/EBOOT.PBP) y se lanzan uno a otro; todo queda en la carpeta del juego:
 *   orden.bin       qué hacer al arrancar el siguiente programa; quien la lee la borra, así un apagón no deja órdenes viejas
 *   partidaN.dat    resumen de la partida N y los datos que el juego lleva de un nivel a otro (tornillos, armas, planetas abiertos, contadores)
 *   puntoN.dat      copia del último punto de control, para seguir en el mismo lugar */
#pragma once
#include <pspkernel.h>
#include <psploadexec.h>
#include <psputility.h>
#include <string.h>
#include <stdio.h>
enum { ORD_MENU = 1, ORD_VIAJE, ORD_MAPA, ORD_NIVEL, ORD_TITULO };      /* menú; ir de `de` a `nivel`; elegir planeta; jugar `nivel`; pantalla de título (la muestra Veldin, que tiene su menú) */
typedef struct { char m[4]; int accion, nivel, de, ranura, punto; } Orden;
#define NNIV 19
/* Direcciones de la tabla de guardado del juego (mc_gamedata y mc_leveldata): son las mismas en todos los niveles. Falta a propósito el nivel actual. */
#define TABLA { { 0x15ee98, 4 }, { 0x15ef20, 4 }, { 0x15ef24, 4 }, { 0x13d490, 0x80 }, { 0x15eeb0, 12 }, { 0x13d510, 0x20 }, { 0x13d530, 0x94 }, { 0x13d5c8, 0x25 }, { 0x13d5f0, 0x25 }, { 0x15eed0, 12 }, \
    { 0x141fa0, 0x20 }, { 0x15eea0, 4 }, { 0x13de48, 0x14 }, { 0x13d618, 0x50 }, { 0x13d6b8, 0x790 }, { 0x141a68, 0x4a0 }, { 0x141948, 0x120 }, { 0x141820, 0x128 }, { 0x15ee8c, 12 }, { 0x15ee9c, 4 }, { 0x13e620, 0x28 }, { 0x15efa0, 4 }, \
    { 0x141760, 0x1c }, { 0x15eec0, 12 }, { 0x13de78, 0x94 }, { 0x13df10, 0x94 }, { 0x13dfa8, 0x94 }, { 0x15efa4, 12 }, { 0x15ef28, 8 }, { 0x141f08, 0x96 }, { 0x15ef30, 4 }, \
    { 0x13de60, 0x14 }, { 0x141fc0, 0xa000 }, { 0x14bfc0, 0x50 }, { 0x14c010, 0x280 }, { 0x14c290, 0x2800 }, { 0x13e040, 0x50 }, { 0x13e090, 0x50 }, { 0x13e0e0, 0x50 } }
#define TAM_TABLA 60000
typedef struct { char m[4]; int nivel, tornillos, vida_max, segundos, muertes; u8 abierto[20], visto[20]; u32 n; u8 datos[TAM_TABLA]; } Partida;
static char base[200];      /* carpeta del juego, con / al final */
static const char *ruta_de(const char *fmt, int n) { static char t[2][256]; static int k; k ^= 1; int l = snprintf(t[k], 256, "%s", base); snprintf(t[k] + l, 256 - l, fmt, n); return t[k]; }
static int lee_todo(const char *r, void *d, int n) { SceUID f = sceIoOpen(r, PSP_O_RDONLY, 0); if (f < 0) return 0; int l = sceIoRead(f, d, n); sceIoClose(f); return l; }
/* Escribe en un archivo aparte y recién al final reemplaza al anterior: si se apaga a la mitad, queda el viejo. */
static int escribe_todo(const char *r, const void *c, int nc, const void *d, int n)
{
#ifdef RECORRE
    return 1;      /* el recorrido de prueba no guarda nada */
#endif
    char t[260]; snprintf(t, sizeof t, "%s.tmp", r); SceUID f = sceIoOpen(t, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777); if (f < 0) return 0; int ok = sceIoWrite(f, c, nc) == nc;
    for (int i = 0; ok && i < n; i += 65536) { int l = n - i < 65536 ? n - i : 65536; ok = sceIoWrite(f, (const u8 *)d + i, l) == l; } sceIoClose(f); if (!ok) { sceIoRemove(t); return 0; }
    sceIoRemove(r); return sceIoRename(t, r) >= 0;
}
#ifdef TECLADO      /* prueba en la PC: los botones salen de teclas.bin, que escribe work/completo.py */
#include <pspctrl.h>
#ifdef LENTO      /* leer el archivo cuesta 6 a 9 ms: que no ensucie las medidas de ritmo */
#define TECLA_CADA 400000
#else
#define TECLA_CADA 30000
#endif
#ifdef TECLASUELTA      /* un nivel suelto: el archivo está en su carpeta */
static const char *ruta_teclas(void) { static char t[256]; snprintf(t, sizeof t, "%steclas.bin", dir); return t; }
#else
#define ruta_teclas() ruta_de("teclas.bin", 0)
#endif
static int teclado(SceCtrlData *p, int n) { static u32 q[2], t; int x = sceCtrlPeekBufferPositive(p, n); u32 h = sceKernelGetSystemTimeLow(); if (h - t > TECLA_CADA) { t = h; u32 z[2]; if (lee_todo(ruta_teclas(), z, 8) == 8) memcpy(q, z, 8); } { p->Buttons |= q[0]; if (q[1]) { p->Lx = q[1]; p->Ly = q[1] >> 8; } } return x; }
#define sceCtrlPeekBufferPositive teclado
#define sceCtrlReadBufferPositive teclado
#endif
static int lee_orden(Orden *o) { const char *r = ruta_de("orden.bin", 0); int ok = lee_todo(r, o, sizeof *o) == sizeof *o && !memcmp(o->m, "ORD1", 4); sceIoRemove(r); return ok; }
/* El idioma elegido en Opciones (ajustes.dat) o, la primera vez, el de la consola: 0 inglés, 2 francés, 3 alemán, 4 español, 5 italiano. */
static int idioma_de(void)
{
    struct { char m[4]; int idioma, libre[6]; } a; if (lee_todo(ruta_de("ajustes.dat", 0), &a, sizeof a) == sizeof a && !memcmp(a.m, "AJU1", 4) && a.idioma >= 0 && a.idioma < 6 && a.idioma != 1) return a.idioma;
    int z = 1; sceUtilityGetSystemParamInt(PSP_SYSTEMPARAM_ID_INT_LANGUAGE, &z); return z == PSP_SYSTEMPARAM_LANGUAGE_FRENCH ? 2 : z == PSP_SYSTEMPARAM_LANGUAGE_GERMAN ? 3 : z == PSP_SYSTEMPARAM_LANGUAGE_SPANISH ? 4 : z == PSP_SYSTEMPARAM_LANGUAGE_ITALIAN ? 5 : 0;
}
static int lee_partida(int ranura, Partida *p) { return lee_todo(ruta_de("partida%d.dat", ranura), p, sizeof *p) == sizeof *p && !memcmp(p->m, "RCP1", 4) && p->nivel >= 0 && p->nivel < NNIV; }
typedef struct { SceSize size, args; void *argp; const char *key; u32 vargs; void *vargp; const char *conf; u32 u4, u5; } ParVsh;
int sctrlKernelLoadExecVSHWithApitype(int tipo, const char *ruta, void *par);
/* Lanza otro programa del juego. Solo vuelve si no se pudo. */
static int lanza(int accion, int nivel, int de, int ranura, int punto)
{
#ifdef RECORRE
    static char r[256]; strcpy(r, reg_dir); { int l = strlen(r); if (l) r[l - 1] = 0; char *z = strrchr(r, '/'); if (z) strcpy(z + 1, "EBOOT.PBP"); } int x = -1;
#else
    Orden o = { { 'O', 'R', 'D', '1' }, accion, nivel, de, ranura, punto }; if (!escribe_todo(ruta_de("orden.bin", 0), &o, sizeof o, 0, 0)) return -1;
    static char r[256]; strcpy(r, accion >= ORD_NIVEL ? ruta_de("nivel%d/EBOOT.PBP", nivel) : ruta_de("EBOOT.PBP", 0)); int x = -1;
#endif
    if (sceIoDevctl("kemulator:", 3, 0, 0, 0, 0) != 0) { static ParVsh v; memset(&v, 0, sizeof v); v.size = sizeof v; v.args = strlen(r) + 1; v.argp = r; v.key = "game"; x = sctrlKernelLoadExecVSHWithApitype(0x141, r, &v); }
    struct SceKernelLoadExecParam q = { sizeof q, strlen(r) + 1, r, 0 }; int y = sceKernelLoadExec(r, &q); sceIoRemove(ruta_de("orden.bin", 0)); return y ? y : x;
}
