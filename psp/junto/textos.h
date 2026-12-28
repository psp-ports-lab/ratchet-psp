/* Los textos del juego en sus cinco idiomas (textos.bin, tools/textos.py). El estado del nivel trae el inglés; los otros se leen a un espacio dentro de la memoria del juego
 * y se le cambia el puntero, así todo lo que el juego escribe sale en el idioma elegido. 0 inglés, 2 francés, 3 alemán, 4 español, 5 italiano, igual que en el original.
 * La elección se guarda en ajustes.dat, en la carpeta del juego; la primera vez se toma el idioma de la consola, como hace la PS2. */
#include <psputility.h>
typedef struct { char m[4]; int idioma, rend, nit; u8 op[16]; } Ajustes; static Ajustes aj; static u8 *tx; static u32 tx_max, tx_en, tx_cuantos, tx_cuantos2; static int tx_hay = -1;
static const char *tx_ruta(int nivel, const char *n) { static char za[256]; snprintf(za, sizeof za, "%s", dir); if (!nivel) { int l = strlen(za); if (l) za[l - 1] = 0; char *zb = strrchr(za, '/'); if (zb) zb[1] = 0; else snprintf(za, sizeof za, "%s", dir); } strncat(za, n, sizeof za - strlen(za) - 1); return za; }
static int tx_consola(void) { int zv = 1; sceUtilityGetSystemParamInt(PSP_SYSTEMPARAM_ID_INT_LANGUAGE, &zv); return zv == PSP_SYSTEMPARAM_LANGUAGE_FRENCH ? 2 : zv == PSP_SYSTEMPARAM_LANGUAGE_GERMAN ? 3 : zv == PSP_SYSTEMPARAM_LANGUAGE_SPANISH ? 4 : zv == PSP_SYSTEMPARAM_LANGUAGE_ITALIAN ? 5 : 0; }
static void aj_guarda(void) {
#ifdef RECORRE
    return;
#endif
    SceUID f = sceIoOpen(tx_ruta(0, "ajustes.dat"), PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777); if (f < 0) { anota("no se pudo guardar ajustes"); return; } sceIoWrite(f, &aj, sizeof aj); sceIoClose(f); }
static void tx_pone(int nuevo);
#include "opciones_psp.h"
u32 log_textos_tam(void) { SceUID f = sceIoOpen(tx_ruta(1, "textos.bin"), PSP_O_RDONLY, 0); u32 c[2] = {0}; if (f < 0) return 0; sceIoRead(f, c, 8); sceIoClose(f); return c[0] == 0x31545854 ? c[1] : 0; }
void log_textos_inicia(u8 *m, u32 tam)      /* tam: los textos; detrás van XT_TAM bytes propios */
{
    SceUID f = sceIoOpen(tx_ruta(0, "ajustes.dat"), PSP_O_RDONLY, 0); int ok = f >= 0 && sceIoRead(f, &aj, sizeof aj) == sizeof aj && !memcmp(aj.m, "AJU1", 4); if (f >= 0) sceIoClose(f);
    if (!ok) { memset(&aj, 0, sizeof aj); memcpy(aj.m, "AJU1", 4); aj.idioma = tx_consola(); }
#ifdef IDIOMA
    aj.idioma = IDIOMA;
#endif
#ifdef RENDIMIENTO
    aj.rend = RENDIMIENTO;
#endif
    aj.rend = aj.rend == 1; if (aj.nit < 0 || aj.nit > 2) aj.nit = 0; op_carga();
    if (aj.idioma < 0 || aj.idioma > 5 || aj.idioma == 1) aj.idioma = 0;
    if (m && m >= ram && m + tam + XT_TAM <= ram + RAM) { tx = m; tx_max = tam; xt = (u8 *)(((u32)m + tam + 63) & ~63) ; } anota("idioma %d%s, textos en %06x, %u KB", aj.idioma, ok ? "" : " (el de la consola)", tx ? (unsigned)(tx - ram) : 0, (unsigned)tam / 1024);
}
/* Deja los textos del idioma elegido. Se llama al cargar el nivel, al volver a un punto de control y al cambiar de idioma. */
static void tx_pone(int nuevo)
{
    if (nuevo) tx_en = E32(0x15f740), tx_cuantos = E32(0x17953c); int l = aj.idioma;
    if (l && tx && tx_hay != l) {
        u32 c[32]; SceUID f = sceIoOpen(tx_ruta(1, "textos.bin"), PSP_O_RDONLY, 0); if (f >= 0) { sceIoRead(f, c, 128); u32 *q = c + 2 + l * 3; tx_hay = -1;
            if (q[1] <= tx_max) { sceIoLseek32(f, q[0], PSP_SEEK_SET); if (sceIoRead(f, tx, q[1]) == (int)q[1]) { u32 g = tx - ram; for (u32 i = 0; i < q[2]; i++) *(u32 *)(tx + i * 16) += g - 8; tx_hay = l; tx_cuantos2 = q[2]; } } sceIoClose(f); }
        if (tx_hay != l) { anota("sin textos del idioma %d", l); l = 0; }
    }
    if (l && !tx) l = 0; E32(0x15ee88) = l; E32(0x15f740) = l ? (u32)(tx - ram) : tx_en; E32(0x17953c) = l ? tx_cuantos2 : tx_cuantos; xt_textos(); xt_pagina();
}
/* El juego cambió de idioma en Options > Language */
static void tx_mira(void) { op_mira(); int l = E32(0x15ee88); if (l == aj.idioma || l < 0 || l > 5) return; anota("cambia al idioma %d", l); aj.idioma = l; aj_guarda(); tx_pone(0); }
