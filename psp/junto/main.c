/* Lógica y dibujo juntos: el juego traducido mueve Veldin y la PSP dibuja lo que hay en su memoria.
 * Primero mide solo (junto.txt); después se puede jugar. */
#ifndef PASOF
#define PASOF 60
#endif
#include <math.h>
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <psppower.h>
#include <pspdebug.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "junto.h"
PSP_MODULE_INFO("ratchet_junto", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER | PSP_THREAD_ATTR_VFPU);
PSP_MAIN_THREAD_STACK_SIZE_KB(256);
PSP_HEAP_SIZE_KB(80);
#define N 199
static u32 us(void) { return sceKernelGetSystemTimeLow(); }
#include "../sonido/snd989.h"
void snd_me_frame(int), snd_me_resume(void), snd_me_halt(void);
static char dir[200];
#ifdef RECORRE
char reg_dir[200];
#endif
#include "registro.h"
#include "palanca.h"
static void apunta(const char *fmt, ...) { char t[256]; va_list a; va_start(a, fmt); int n = vsnprintf(t, sizeof t - 1, fmt, a); va_end(a); if (n > (int)sizeof t - 2) n = sizeof t - 2; t[n++] = '\n'; reg_escribe(0, t, n); }
static int cmp(const void *a, const void *b) { u32 x = *(u32 *)a, y = *(u32 *)b; return x < y ? -1 : x > y; }
enum { TOTAL, LOGICA, ARMAR, POSES, GE, ESPERA, NM };
static const char *NOM[NM] = { "cuadro completo", "logica", "armar la lista", "  de eso, poses", "GE", "CPU esperando al GE" };
static u32 med[NM][N];
/* Una imagen: la CPU corre la lógica y arma la lista k mientras el GE dibuja la anterior. */
static void imagen(int k, int act, int i, u32 *t)
{
    static u32 envio; u32 a = us(), l = 0; for (int j = 0; j < act; j++) { if (i >= 0) log_prueba(i + j); l += log_cuadro(); }
    u32 b = us(); dib_arma(k); u32 c = us(); dib_espera(); u32 d = us(); t[GE] = dib_t_fin - envio; dib_muestra(k ^ 1); envio = us(); dib_manda(k);
    t[LOGICA] = l; t[ARMAR] = c - b; t[POSES] = dib_t_poses; t[ESPERA] = d - c; t[TOTAL] = us() - a;
}
static int k;
static float mide(const char *var, const char *e, int act)
{
    int i = 0;
    int nf = act == 1 ? N : 99;      /* los dos modos recorren los mismos 200 cuadros de juego */
    u32 t[NM], s[NM] = {0}, ob = 0, po = 0, ve = 0; imagen(k, act, i, t); k ^= 1; i += act; imagen(k, act, i, t); k ^= 1; i += act;
    u32 ini = us(); for (int n = 0; n < nf; n++, i += act) { imagen(k, act, i, t); k ^= 1; for (int q = 0; q < NM; q++) { med[q][n] = t[q]; s[q] += t[q]; } ob += dib_objetos; po += dib_poses; ve += dib_vert; }
    float ms = (us() - ini) / 1000.f / nf; const float *h = log_heroe();
    apunta("== [%s] %s, %d actualizacion(es) por imagen: %.1f ms, %.1f FPS | heroe %.2f %.2f %.2f", var, e, act, ms, 1000 / ms, h[0], h[1], h[2]);
    for (int q = 0; q < NM; q++) { qsort(med[q], nf, 4, cmp); apunta("%-22s media %5.1f  peor 10%% %5.1f  maximo %5.1f", NOM[q], s[q] / 1000.f / nf, med[q][nf * 9 / 10] / 1000.f, med[q][nf - 1] / 1000.f); }
    apunta("objetos %u, personajes con pose %u, vertices %u; ultimo cuadro: %u piezas, %u cambios de textura", (unsigned)ob / nf, (unsigned)po / nf, (unsigned)ve / nf, (unsigned)dib_piezas, (unsigned)dib_binds);
    char p[64]; dib_espera(); snprintf(p, sizeof p, "foto_%s_%s_%d", var, e, act); dib_foto(p, k ^ 1); return ms;
}
static volatile int desperto; static int energia(int n, int q, void *c) { if (q & PSP_POWER_CB_RESUME_COMPLETE) desperto = 1; return 0; }
static int salir(int a, int b, void *c) { snd_me_halt(); reg_vacia(); sceKernelExitGame(); return 0; }
static int avisos(SceSize n, void *a) { sceKernelRegisterExitCallback(sceKernelCreateCallback("salir", salir, 0)); scePowerRegisterCallback(-1, sceKernelCreateCallback("energia", energia, 0)); sceKernelSleepThreadCB(); return 0; }
/* Ritmo: el juego avanza en pasos de 20 ms. Se usa el menor número de pasos por imagen en el que caben los tiempos medidos (CPU y GE).
 * Se decide con el trabajo real y nunca con lo que duró la imagen: esa duración incluye la espera y dejaba el juego trabado en 3 pasos. */
#ifndef ROBOT
static int ritmo(int act, float log1, float otros, float ge)
{
    static int calma, pide = 25, dura; int n = 1;
    if (op_cuadros >= 2 && otros + 1.9f * log1 < 38000 && ge < 38000) { calma = 0; return 1; }      /* Libre: un paso por imagen, y el atraso pide el segundo cuando hace falta */
     for (; n < 3; n++) if (n * log1 + otros < n * 20000 - 1000 && ge < n * 20000 - 1000) break;
    if (n == 1 && act > 1 && (log1 + otros > 17000 || ge > 17000)) n = 2; if (op_cuadros == 1 && n < 2) n = 2;
    if (act == 1) { if (++dura > 250) pide = 25; }      /* 50 por segundo: 5 segundos seguidos borran la cuenta */
    if (n >= act) { calma = 0; if (act == 1 && n > 1) { if (dura < 250 && pide < 400) pide *= 2; dura = 0; } return n; }
    if (++calma < (act == 2 ? pide : 15)) return act; calma = dura = 0; return act - 1;      /* para subir pide varias imágenes con holgura; si se cayó enseguida, espera cada vez más: ir y venir entre 25 y 50 molesta */
}
#ifdef LENTO        /* en la PC: gasta el tiempo que gasta la consola, para probar el ritmo */
static void gasta(u32 d) { u32 i = us(); while (us() - i < d) ; }
#endif
#endif
static const char *NOMN[] = { "Veldin", "Novalis", "Aridia", "Kerwan", "Eudora", "Rilgar", "Estación Blarg", "Umbris", "Batalia", "Gaspar", "Orxon", "Pokitaru", "Hoven", "Gemlik", "Oltanis", "Quartu", "Kalebo III", "Flota de Drek", "Veldin" };
#define E_(a) (*(u32 *)(log_ram + (a)))
#include "integra.h"
static int pide_fin;
/* Fotos con Select + L, en la carpeta de fotos de la consola: se ven desde su menú. */
static void saca_foto(int k)
{
    static int nf = -1; char q[64]; SceIoStat st; sceIoMkdir("ms0:/PSP/PHOTO", 0777); sceIoMkdir("ms0:/PSP/PHOTO/RATCHET", 0777);
    do { if (++nf > 999) nf = 0; snprintf(q, sizeof q, "ms0:/PSP/PHOTO/RATCHET/foto_%03d.bmp", nf); } while (nf < 999 && sceIoGetstat(q, &st) >= 0); q[strlen(q) - 4] = 0;
    dib_espera(); dib_foto(q, k); static const char *T[] = { "Photo saved", "Photo saved", "Photo enregistrée", "Foto gespeichert", "Foto guardada", "Foto salvata" }; snprintf(dib_nota, sizeof dib_nota, "%s", T[log_idioma() % 6]); dib_nota_t = 50; apunta("foto %s", q);
}
#ifdef RECORRE
#include "recorre.h"
#endif
/* La batería se consulta cada 10 segundos: la consulta es lenta. */
static void mira_pila(void)
{
    static u32 t; static int aviso = 100; if (t && us() - t < 10000000) return; t = us() | 1; dib_pila = scePowerIsBatteryExist() ? scePowerGetBatteryLifePercent() : -1; int en = scePowerIsPowerOnline(); if (en || dib_pila > 20) aviso = 100; if (dib_pila < 0 || en) return;
    int n = dib_pila <= 5 ? 5 : dib_pila <= 15 ? 15 : 100; if (n >= aviso) return; aviso = n; static const char *T[] = { "Low battery", "Low battery", "Batterie faible", "Akku fast leer", "Batería baja", "Batteria scarica" }; snprintf(dib_nota, sizeof dib_nota, "%s: %d%%", T[log_idioma() % 6], dib_pila); dib_nota_t = 100;
}
static void juega(const char *inicio)
{
#ifndef REGVIEJO
    reg_empieza();
#endif
    SceCtrlData p; u32 antes = us(), tarde = 0, n = 0, s[2] = {0}, ini = us(); float fps = 0; int pri = 1; u32 ant = ~0u, pasos = 0; int saca = 0, menu_ps2 = 0, tras_dormir = 0;      /* al volver de la suspensión el juego queda en pausa */
    { int mu = dib_m.muertes; memset(&dib_m, 0, sizeof dib_m); dib_m.muertes = mu; } dib_m.integrado = integrado; dib_m.negro = 255; sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
#ifdef MENU
    if (en_titulo) { titulo(); log_titulo(1); log_menu_abre(45); menu_ps2 = 1; dib_m.negro = 0; }      /* 45: la página del título */
#endif
    for (;;) {
        sceCtrlPeekBufferPositive(&p, 1);
#ifdef RECORRE
        rec_botones(&p, menu_ps2, k);
#ifdef BOTS      /* el jugador automático en la tienda y los menús: compra una vez y sale */
        { static int nm; if (!menu_ps2) nm = 0; else if (++nm > 100 && nm % 40 < 4) p.Buttons |= nm < 200 || nm > 1500 && nm / 40 & 1 ? PSP_CTRL_CROSS : PSP_CTRL_TRIANGLE; }
#endif
#endif
#ifdef PRUEBAF
        if (PRUEBAF == 4 && !menu_ps2 && pasos >= PASOF + 300 && pasos < PASOF + 310) p.Buttons |= PSP_CTRL_TRIANGLE;      /* abre la tienda como el jugador */
        if (PRUEBAF == 4 && menu_ps2 == 2) { static int nt; if (++nt > 400 && nt < 410) p.Buttons |= PSP_CTRL_TRIANGLE; }      /* y sale sin comprar */
        if (PRUEBAF == 4 && !menu_ps2 && pasos > PASOF + 500 && pasos % 100 < 6) p.Buttons |= PSP_CTRL_SQUARE;      /* y usa la llave */
#endif

#ifdef ROBOT        /* prueba en la PC: botones al azar y sin límite de velocidad, para buscar partes del juego sin traducir */
        static u32 az = ROBOT, cu; static SceCtrlData pp; if (cu % 40 == 0) { az = az * 1664525 + 1013904223; pp.Lx = az >> 8; pp.Ly = az >> 16 & 1 ? 0 : az >> 18; } if (cu % 7 == 0) { az = az * 1664525 + 1013904223; pp.Buttons = az >> 5 & 0xF3F0 & az >> 14; } p.Lx = pp.Lx; p.Ly = pp.Ly; p.Buttons = pp.Buttons;
        if (cu % 1000 == 999) { const float *h = log_heroe(); apunta("robot %u: heroe %.1f %.1f %.1f", (unsigned)cu, h[0], h[1], h[2]); char q[32]; snprintf(q, sizeof q, "robot_%u", (unsigned)(cu / 1000)); dib_foto(q, k); if (cu > 25000 || dib_m.fin) { apunta("LISTO robot"); break; } } cu++;
#ifdef FOTOS      /* una foto cada tantas imágenes, para recorrer un tramo */
        if (cu % FOTOS == 30 && cu / FOTOS < 16) { char q[32]; const float *h = log_heroe(); snprintf(q, sizeof q, "tramo_%02d", cu / FOTOS); dib_foto(q, k ^ 1); apunta("%s: heroe %.1f %.1f %.1f", q, h[0], h[1], h[2]); }
#endif
        { extern u32 dib_efectos, dib_clase; static int ult[6], veces[6]; static u32 mx; if (dib_efectos > mx) mx = dib_efectos; for (int e = 0; e < 6; e++) if (dib_clase >> e & 1 && veces[e] < 3 && cu - ult[e] > 200) { ult[e] = cu; char q[32]; snprintf(q, sizeof q, "efec_%d_%d", e, veces[e]++); dib_foto(q, k ^ 1); } if (cu % 5000 == 0) apunta("maximo de efectos %u", (unsigned)mx); }
#endif
#ifdef PULSA        /* prueba en la PC: un botón a la vez, a la vista del registro */
        static const struct { const char *n; u32 b; int y; } PR[] = { { "nada", 0, 0 }, { "X", PSP_CTRL_CROSS, 0 }, { "cuadrado", PSP_CTRL_SQUARE, 0 }, { "circulo", PSP_CTRL_CIRCLE, 0 }, { "triangulo", PSP_CTRL_TRIANGLE, 0 }, { "R", PSP_CTRL_RTRIGGER, 0 }, { "L", PSP_CTRL_LTRIGGER, 0 }, { "stick", 0, 1 }, { "camara", PSP_CTRL_RIGHT, 0 }, { "pausa", PSP_CTRL_START, 0 }, { "sigue", PSP_CTRL_CIRCLE, 0 }, { "final", 0, 0 } };
        static int cu; int pr = cu / 100, f = cu % 100; 
#ifdef ROMPE
        { extern void dib_rompe(void); static int r; if (cu == 60) { dib_espera(); dib_rompe(); r = 1; } if (r && cu <= 64) { char q[32]; snprintf(q, sizeof q, "rompe_%d", cu - 60); dib_espera(); dib_foto(q, k ^ 1); } if (cu == 150) dib_foto("rompe_9", k ^ 1); }
#endif
        if (pr == 11) dib_m.fin = 1; if (pr == 12) { apunta("LISTO pulsa"); break; } p.Buttons = f < 12 ? PR[pr].b : 0; p.Lx = 128; p.Ly = PR[pr].y && f < 40 ? 0 : 128;
        if (f % 8 == 0) log_estado(PR[pr].n, f); if (f == 14) { char q[32]; snprintf(q, sizeof q, "pulsa_%d", pr); dib_foto(q, k); } cu++;
#endif
#ifdef MENU
#define MAPA_SELECT 1
#else
#define MAPA_SELECT 0
#endif
#define TE_MAPA { { 500, PSP_CTRL_SELECT }, { 640, 0 } }
#define TE_VIAJE { { 60, 0 }, { 150, 0 }, { 260, 0 }, { 380, 0 } }
#ifdef TECLAS       /* prueba: botones en ciertas imágenes */
        { static const struct { int c; u32 b; } TE[] = TECLAS; static int cu; cu++; for (u32 i = 0; i < sizeof TE / sizeof *TE; i++) if (cu >= TE[i].c && cu < TE[i].c + 4) { p.Buttons |= TE[i].b; if (!TE[i].b && cu == TE[i].c) { char q[32]; snprintf(q, sizeof q, "m_%04d", cu); dib_foto(q, k ^ 1); } } }
#endif
        u32 nue = p.Buttons & ~ant; ant = p.Buttons;
        if (nue & PSP_CTRL_SELECT) { if (p.Buttons & PSP_CTRL_LTRIGGER) saca_foto(k ^ 1); else if (p.Buttons & PSP_CTRL_RTRIGGER || !MAPA_SELECT) dib_m.fps ^= 1; }
        if (dib_m.fin) { if (nue & PSP_CTRL_CROSS) saca = 1; }
        else if (dib_menu.modo) {      /* tienda, o la lista de armas y aparatos */
            Menu *q = &dib_menu; static int sos; sos = p.Buttons & PSP_CTRL_CROSS ? sos + 1 : 0; if (nue & PSP_CTRL_DOWN && q->n) q->sel = (q->sel + 1) % q->n, q->dice = 0; if (nue & PSP_CTRL_UP && q->n) q->sel = (q->sel + q->n - 1) % q->n, q->dice = 0;
            if (nue & PSP_CTRL_CIRCLE) { if (q->modo == 1) log_cierra_tienda(); else dib_m.pausa = 1; q->modo = 0; }
            else if (q->n && (nue & PSP_CTRL_CROSS || (sos > 14 && q->modo == 1 && q->f[q->sel].bala))) {      /* sostener X compra munición seguida */
                if (q->modo == 2) { log_elige(q->f[q->sel].item); q->modo = 0; dib_m.pausa = 0; }
                else { int c = log_compra(&q->f[q->sel]); q->dice = c > 0 ? "¡Gracias!" : c ? "Ya llevas el máximo" : "No te alcanzan los tornillos"; q->n = log_filas(q->f, 0); if (q->sel >= q->n) q->sel = q->n ? q->n - 1 : 0; log_datos(&dib_m.vida, &dib_m.vida_max, &dib_m.tornillos); }
            }
        }
        else if (log_tienda) { memset(&dib_menu, 0, sizeof dib_menu); dib_menu.n = log_filas(dib_menu.f, 0); dib_menu.modo = 1; }
#ifdef MENU
        else if (menu_ps2) tras_dormir = 0;
        else if ((tras_dormir || (nue & (PSP_CTRL_START | PSP_CTRL_SELECT) && !(p.Buttons & (PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER)))) && log_menu_puede()) { reg_vacia(); log_menu_abre(tras_dormir || nue & PSP_CTRL_START ? 0 : 10); tras_dormir = 0; menu_ps2 = 1; }      /* 10: el mapa */
        else if (0) ;      /* sin otra pausa: si el juego no deja abrir el menú, Start no hace nada */
#else
        else if (nue & PSP_CTRL_START) { dib_m.pausa ^= 1; dib_m.opcion = 0; if (dib_m.pausa) reg_vacia(); }
        else if (dib_m.pausa) {
            if (nue & PSP_CTRL_DOWN) dib_m.opcion = (dib_m.opcion + 1) % 5; if (nue & PSP_CTRL_UP) dib_m.opcion = (dib_m.opcion + 4) % 5; if (nue & PSP_CTRL_CIRCLE) dib_m.pausa = 0;
            if (nue & PSP_CTRL_CROSS) { dib_m.pausa = 0; if (dib_m.opcion == 1) { memset(&dib_menu, 0, sizeof dib_menu); dib_menu.n = log_filas(dib_menu.f, 1); dib_menu.modo = 2; } if (dib_m.opcion == 2) { snd_calla(); log_vuelve(); pri = 1; } if (dib_m.opcion == 3) saca = 1; if (dib_m.opcion == 4) { if (integrado) { gu_espera(); if (dib_m.vida > 0) { log_punto_control(1); guarda(pasos, 1); } sale(ORD_MENU, NIVEL); } break; } }
        }
#endif
        if (saca) { snd_calla(); snd_pausa(1);     /* vuelve a leer el nivel: tarda unos 3 s, con la pantalla en negro */
            dib_espera(); dib_muestra(k ^ 1); dib_m.fin = 0; dib_m.negro = 255; dib_m.aviso_t = 0; dib_arma(k); dib_manda(k); dib_espera(); dib_muestra(k); k ^= 1; seg0 += pasos / 50; if (!entra(inicio, 0)) return;
            { int mu = integrado ? dib_m.muertes : 0; memset(&dib_m, 0, sizeof dib_m); dib_m.muertes = mu; dib_m.integrado = integrado; } snd_reinicia(); pri = 1; pasos = 0; saca = 0; antes = us(); tarde = 0;
        }
#ifdef MENU
        static int espera_menu; if (espera_menu) { espera_menu = 0; if (log_menu_solo()) { menu_ps2 = 1; pri = 1; reg_vacia(); } }
#endif
        int quieto = dib_m.pausa || dib_m.fin || dib_menu.modo || menu_ps2, corre = 0; snd_pausa(dib_m.pausa || dib_menu.modo); snd_me_frame(1); if (desperto) { desperto = 0; snd_me_resume(); apunta("desperto de la suspension"); tras_dormir = 1; ant = ~0u; dib_repara(1); } else dib_repara(0); if (dib_m.negro > 0 && !quieto) dib_m.negro -= 17;
        static Palanca pal; static int nc; int lx = p.Lx, ly = p.Ly; u32 ahora = us(); if (palanca_centro(&pal, lx, ly, ahora) && nc++ < 40) apunta("palanca quieta en %d %d: se toma como centro", lx, ly); int cx = pal.cx, cy = pal.cy;
        { static u32 tl; if (ahora - tl > 5000000) { tl = ahora; apunta("palanca %d %d, botones %04x", lx, ly, (unsigned)(p.Buttons & 0xffff)); } }
        /* El juego tiene dos marchas: con menos de ~0,8 Ratchet va en puntitas, seis veces más lento, y desde ahí corre. La palanca de la PSP es corta y se quedaba
         * en la lenta sin querer. Zona muerta de 32, puntitas hasta 50 y a fondo desde 58 (de 127). La dirección no cambia. */
        float x = lx - cx, y = ly - cy; { float ex = x > 0 ? 250 - cx : cx - 5, ey = y > 0 ? 250 - cy : cy - 5; float zf = op_zona + 26; if (ex < zf) x *= zf / ex; if (ey < zf) y *= zf / ey; float m = sqrtf(x * x + y * y); if (m < op_zona) x = y = 0; else { float k = .3f + .7f * (m - op_zona) / 26; if (k > 1) k = 1; x *= k / m; y *= k / m; } }
        float rx, ry; u32 b = log_cara(p.Buttons); log_botones(p.Buttons & PSP_CTRL_SELECT ? p.Buttons & ~(PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER) : p.Buttons, &rx, &ry, &b);      /* con Select, L y R sacan la foto o muestran los FPS */
#ifdef MENU
        if (log_modo() == 2 || log_modo() == 6) { b &= ~15; if (p.Buttons & PSP_CTRL_LTRIGGER) b |= 5; if (p.Buttons & PSP_CTRL_RTRIGGER) b |= 10; if (p.Buttons & PSP_CTRL_START) b |= 0x800; }      /* en una escena L y R valen por los cuatro gatillos: con Start la saltan, como en el original */
#endif
#ifdef ROBOT
        int act = 1;
#else
        static int act = 2; static float log1 = 12000, otros = 8000; static u32 ge, envio, peor, uso[4]; if (tarde > 60000) tarde = 20000; int normal = act;
        /* Si dos pasos no caben en 40 ms, no se hacen siempre tres esperando hasta los 60: van dos, y tres solo cuando el juego se atrasó un paso
         * entero respecto del reloj. Con pasos de 16 ms son 50 ms por imagen en vez de 60, a la misma velocidad de juego. */
#ifndef RITMOVIEJO
        if (act > 2) act = 2; if (tarde >= 20000 && act < 3) act++;
#else
        if (tarde >= 20000 && act < 3) { act++; tarde -= 20000; }
#endif
#endif
#ifdef BOTS_PASOS      /* jugador automático en la PC: muchos pasos por imagen, sin esperar */
        act = BOTS_PASOS;
#endif
        u32 a = us(), l = 0; for (int j = 0; j < act && !quieto; j++) { corre++;
#ifdef CHARLA      /* prueba: se para junto al personaje de esa clase, con tornillos, y pulsa triángulo; -DSINSEGUIR deja la falla para comparar */
            { extern void log_charla(int, u32 *); log_charla(CHARLA, &b); }
#endif
#ifdef HISTORIA      /* prueba: cumple la condición de cada paso que abre un planeta, ver historia.h */
            { extern void log_historia(u32 *); x = y = rx = ry = 0; log_historia(&b); }
#endif
#ifdef CARRERA      /* prueba: juega las carreras, el cañón y la caza, ver carrera.h */
            { extern void log_carrera(float *, float *, u32 *); rx = ry = 0; log_carrera(&x, &y, &b); }
#endif
#ifdef ARMAS      /* prueba: dispara cada arma, ver armas.h */
            { extern void log_armas(float *, float *, u32 *); rx = ry = 0; log_armas(&x, &y, &b); }
#endif
#ifdef NANO      /* prueba del truco de nanotech, ver trucos.h */
            { extern void log_nano(float *, float *, u32 *); rx = ry = 0; log_nano(&x, &y, &b); }
#endif
#ifdef SUBE      /* prueba: intenta subir a la nave; -DNAVEPRESA deja la falla para comparar */
            { extern void log_sube(u32 *); log_sube(&b); }
#endif
#ifdef CAZA
            log_caza(&x, &y, &b); rx = ry = 0;
#endif
#ifdef RECORRE
            rec_paso(&x, &y, &rx, &ry, &b);
#endif
#ifdef MATA       /* prueba: vuelve al punto de control cada tantos pasos, tenga lo que tenga en la mano */
            if (pasos % MATA == MATA - 1) { log_pierde(); log_vuelve(); apunta("vuelve"); }
#endif
#ifdef SUELTA     /* prueba: 300 pasos de botones al azar y 200 sin tocar nada */
            if (pasos % 500 >= 300) { x = y = rx = ry = 0; b = 0; }
#endif
#ifdef BOMBA      /* prueba: guante de bombas */
            x = y = 0; b = pasos > 40 && pasos % 60 < 6 ? 0x20 : 0;
#endif
#ifdef VISTA      /* prueba: primera persona con L */
            x = y = 0; b = pasos > 60 && pasos < 420 ? 4 : 0;
#endif
#ifdef UNAVEZ     /* prueba: cada 500 pasos lanza una vez la llave y después solo camina, sin tocar círculo */
            { int f = pasos % 500; b = 0; rx = ry = 0; if (f < 30) { b = 8; x = y = 0; if (f > 12 && f < 17) b |= 0x80; } else if (f < 150) x = y = 0; else { x = pasos / 500 & 1 ? .7f : -.7f; y = 0; }
              if (f == 149 || f == 260) { const float *h = log_heroe(); apunta("unavez %d: heroe %.2f %.2f %.2f, tiempo %08x", pasos, h[0], h[1], h[2], (unsigned)log_tiempo()); } }
#endif
#ifdef LANZA      /* prueba: lanza la llave (R + cuadrado) cada LANZA pasos y a veces usa círculo */
            { int f = pasos % LANZA; if (f < 24) { b = 8; x = y = 0; if (f > 12 && f < 17) b |= 0x80; } if (pasos % (LANZA * 7) > LANZA * 7 - 60) { b = pasos % (LANZA * 7) > LANZA * 7 - 50 && pasos % 20 < 4 ? 0x20 : 0; } }
#endif
#ifdef LUGAR      /* prueba: empieza en otro lugar del nivel; con SINVIDA lo deja sin vida cada tantos pasos */
            log_lugar(pasos);
#endif
#define ENSAYO_VIAJE { { -1500, 8 } }
#define ENSAYO_ARMA { { -1500, 6 }, { -2000, 7 }, { -2700, 7 } }      /* consigue un arma, muere y mira si la tiene */
#ifdef ENSAYO       /* prueba: pide cosas en ciertos pasos: 1 fin del nivel, 2 nave, 3 un video, 4 guardar y salir. Solo la primera vez que entra a la partida (paso < 0: también al continuar) */
            { static const struct { int paso, que; } PI[] = ENSAYO; for (u32 i = 0; i < sizeof PI / sizeof *PI; i++) if (pasos == abs(PI[i].paso) && (PI[i].paso < 0 || !ord.punto)) { apunta("prueba: pide %d", PI[i].que); if (PI[i].que == 1) pide_fin = 1; if (PI[i].que == 2) log_viaje = 1; if (PI[i].que == 3) log_video = 24; if (PI[i].que == 5) { *(u32 *)(log_ram + 0x15ee98) = 9000; log_tienda = 0x100; } if (PI[i].que == 6) { extern void log_da(int); log_da(11); } if (PI[i].que == 8) log_viaje_a = 2; if (PI[i].que == 7) apunta("prueba: tiene el arma %d", log_ram[0x13d5c8 + 11]); if (PI[i].que == 4) { log_punto_control(1); guarda(pasos, 1); sale(ORD_MENU, NIVEL); } } }
#endif
#ifndef REV0
#define REV0 0
#endif
#ifdef REVISA
            {
#include "revisa.h"
                int e = (pasos - 45) / 40, np = sizeof RP / sizeof *RP; x = y = 0; b = 0; rx = pasos % 40 > 2 ? 1 : 0; if (pasos >= 45 && (pasos - 45) % 120 == 0 && e / 3 + REV0 < np) { extern void log_lleva(const float *); log_lleva(RP[e / 3 + REV0]); }
            }
#endif
            { float rc = rx; log_camara_sigue(x, y, &rc, ry, b); log_mando(x, y, rc, ry, b, pri); pri = 0; }
#ifdef PRUEBAMENU
            if (pasos == 40) { reg_vacia(); log_menu_abre(PRUEBAMENU); menu_ps2 = 1; pri = 1; break; }
#endif
#ifdef PRUEBANAVE
            if (pasos == PRUEBANAVE) { void log_prueba_planetas(void); log_prueba_planetas(); log_viaje = 1; }
#endif
#ifdef PRUEBATIENDA
            if (pasos == PRUEBATIENDA) log_prueba_tienda();
#endif
            l += log_cuadro(); pasos++;
#ifdef MENU
            if (log_tienda_abierta()) break;
#ifdef PRUEBAF      /* prueba: otra función que abre una escena, en el paso 60 */
            if (pasos == PASOF) log_prueba_f(PRUEBAF);
#endif
#ifdef PRUEBAESCENA      /* prueba: una escena detrás de otra, desde la indicada; cada una se corta a los ESCENACORTA cuadros */
            { static int cual = PRUEBAESCENA, sale_ = 60; if (log_modo() != 2 && !--sale_) { sale_ = 60; if (!log_escena_prueba(cual++)) { apunta("LISTO escenas"); reg_vacia(); sale_ = 1 << 30; } } }
#endif
            if (log_modo() == 2 || log_modo() == 6) { dib_m.negro = 0; continue; } if (log_modo() == 3) break;
#ifdef RECORRE
            log_viaje_a = -1;
#endif
            if (log_viaje_a % 100 == 1 && NIVEL == 0) { log_viaje_a = -1; pide_fin = 1; }      /* la nave de Clank deja Veldin */
            if (log_viaje_a >= 0) { int n = log_viaje_a % 100; log_viaje_a = -1; if (integrado && n < NNIV) { apunta("viaja al nivel %d", n); log_autoguarda(n); log_punto_control(1); guarda(pasos, 1); sale(ORD_VIAJE, n); } }
#endif
#ifdef CUENTALENTAS
             { extern void lentas_di(int); if (pasos == 700) lentas_di(700); }
#endif
             log_mano(pasos); log_solo(p.Lx, p.Ly, p.Buttons); int q = log_salio(); if (pide_fin) q = 3, pide_fin = 0;
#ifdef RECORRE
            log_viaje = log_video = 0; if (q == 3) q = 1; if (q) rec.cayo = 1;
#endif
#ifdef MUERE      /* prueba: vuelve al punto de control cada MUERE pasos */
            if (pasos % MUERE == 0) q = 1;
#endif
            if (q == 3 && integrado) { log_ram[0x13de60 + NIVEL] = 2; log_ram[0x13de48 + 1] = 1; log_punto_control(1); apunta("fin del nivel"); guarda(pasos, 1); sale(ORD_VIAJE, NIVEL + 1); }
            if (q == 3) { dib_m.fin = 1; dib_m.tiempo = pasos / 50; const float *h = log_heroe(); apunta("FINAL: %d s, %d tornillos, %d muertes, heroe %.1f %.1f %.1f", dib_m.tiempo, dib_m.tornillos, dib_m.muertes, h[0], h[1], h[2]); reg_vacia(); break; }
            if (q) { { const float *h = log_heroe(); apunta("en %.1f %.1f %.1f, vida %d", h[0], h[1], h[2], dib_m.vida); } apunta(q == 1 ? "murio: vuelve al punto de control" : "funcion sin traducir: vuelve al punto de control"); if (q == 1) dib_m.muertes++;
                { static int ult, seg; if (pasos < ult || pasos - ult > 100) seg = 0; ult = pasos; if (++seg >= 3) { seg = ult = 0; apunta("el punto de control no sirve, muere al revivir: vuelve a la entrada del planeta"); saca = 1; } }
                u32 v = us(); snd_calla(); log_vuelve(); apunta("  revive en %.1f ms", (us() - v) / 1000.f); dib_m.negro = 255; pri = 1;
#ifdef CAZA
                log_reini();
#endif
                break; }
            { int g = log_punto_control(0); if (g == 1) { dib_m.aviso = "Punto de control"; dib_m.aviso_t = 60; } if (g) guarda(pasos, 0); }
#ifdef MENU
            if (log_viaje) { log_viaje = 0; reg_vacia(); log_menu_abre(14); menu_ps2 = 1; pri = 1; break; }      /* 14: elegir el planeta, en la pantalla del juego */
#endif
            if (log_viaje && integrado) { log_viaje = 0; gu_espera(); log_punto_control(1); guarda(pasos, 1); sale(ORD_MAPA, NIVEL); } log_viaje = 0;
            if (log_video) { int n = log_video; log_video = 0; if (integrado) { ve_video(n); antes = us(); tarde = 0; pri = 1; dib_m.negro = 255; }
#ifdef MENU
                if (log_menu_pendiente()) { reg_vacia(); log_menu_abre(0); menu_ps2 = 1; pri = 1; }
#endif
                break; }
            { extern int log_punto_pide; int c = log_nuevo(); if (c) { log_punto_pide = 1; static char t[80]; const char *s = dib_txt(log_nombre(c)); if (s) { snprintf(t, sizeof t, "¡Tienes: %s!", s); dib_m.aviso = t; dib_m.aviso_t = 200; } } }
            { static u8 ab[20]; static int ya; const u8 *o = log_ram + 0x13de48; if (ya && memcmp(ab, o, 20)) for (int i = 0; i < 19; i++) if (o[i] && !ab[i]) { static char t[64]; snprintf(t, sizeof t, "¡Nuevo destino: %s!", NOMN[i]); dib_m.aviso = t; dib_m.aviso_t = 200; if (integrado) { extern int log_punto_pide; log_punto_pide = 1; } apunta("se abre el planeta %d", i); } memcpy(ab, o, 20); ya = 1; } }
#ifdef MENU
        if (!menu_ps2 && log_modo() == 4) { menu_ps2 = 3; pri = 1; reg_vacia(); dib_m.negro = 0; }
        if (!menu_ps2 && log_modo() == 3) { if (log_video) { int n = log_video; log_video = 0; if (integrado) { ve_video(n); antes = us(); tarde = 0; pri = 1; ant = ~0u; } } espera_menu = 1; dib_m.negro = 0; }      /* primero se dibuja el planeta: es el fondo del menú */
        if (!menu_ps2 && log_modo() == 7) { menu_ps2 = 4; pri = 1; reg_vacia(); dib_m.negro = 0; }      /* los créditos del final */
        if (!menu_ps2 && log_tienda_abierta()) { log_tienda_abre(); menu_ps2 = 2; pri = 1; reg_vacia(); }
        if (menu_ps2) { static const u32 BM[][2] = { { PSP_CTRL_CROSS, 0x40 }, { PSP_CTRL_CIRCLE, 0x20 }, { PSP_CTRL_TRIANGLE, 0x10 }, { PSP_CTRL_SQUARE, 0x80 }, { PSP_CTRL_LTRIGGER, 4 }, { PSP_CTRL_RTRIGGER, 8 }, { PSP_CTRL_START, 0x800 }, { PSP_CTRL_SELECT, 0x100 } }; float rz = 0; u32 cr = p.Buttons; if (log_en_mapa()) { rz = cr & PSP_CTRL_UP ? -1 : cr & PSP_CTRL_DOWN ? 1 : 0; cr &= ~(PSP_CTRL_UP | PSP_CTRL_DOWN | PSP_CTRL_LEFT | PSP_CTRL_RIGHT); }      /* en el mapa la cruceta acerca y aleja: es la segunda palanca del original */
            u32 bm = 0; for (int i = 0; i < 8; i++) if (p.Buttons & BM[i][0]) bm |= BM[i][1];
            float mx = cr & PSP_CTRL_LEFT ? -1 : cr & PSP_CTRL_RIGHT ? 1 : x, my = cr & PSP_CTRL_UP ? -1 : cr & PSP_CTRL_DOWN ? 1 : y; for (int j = 0; j < act && menu_ps2; j++) { log_mando(mx, my, 0, rz, bm, pri); pri = 0; if (!(menu_ps2 == 3 ? log_aviso_paso() : menu_ps2 == 2 ? log_tienda_paso() : menu_ps2 == 4 ? log_dia_paso() : log_menu_paso())) { menu_ps2 = 0; pri = 1; if (en_titulo && log_viaje_a < 0) { titulo(); log_menu_abre(45); menu_ps2 = 1; dib_m.negro = 0; break; } } }
            if (log_viaje_a >= 0) { int n = log_viaje_a % 100, carga = log_viaje_a >= 100; log_viaje_a = -1; apunta(carga ? "carga una partida en el nivel %d" : "viaja al nivel %d", n); if (integrado && n == 99) sale(ORD_MENU, NIVEL); if (integrado && n < NNIV) { if (carga) { int nueva = !n && !log_ram[0x13de60]; gu_espera(); seg0 = 0; llena_partida(0); par.nivel = n; gu_escribe(); sceIoRemove(ruta_de("punto%d.dat", ord.ranura)); sale_de(nueva ? ORD_VIAJE : ORD_NIVEL, n, n); } log_autoguarda(n); log_punto_control(1); guarda(pasos, 1); sale(ORD_VIAJE, n); } } }
#endif
#ifdef MENU
        if (corre && !menu_ps2) log_tarjeta();
#endif
        if (corre) { log_efectos(); log_perfil(); }
#ifdef MENU
        if (corre && !menu_ps2) { u32 th = us(); log_hud_arma(); th = us() - th; static u32 hs, hc, hm; hs += th; if (th > hm) hm = th; if (++hc == 500) { apunta("marcador: %u us por imagen, peor %u", (unsigned)(hs / 500), (unsigned)hm); hs = hc = hm = 0; } }
#endif
        if (!menu_ps2 || menu_ps2 == 3) log_cielo();
        log_datos(&dib_m.vida, &dib_m.vida_max, &dib_m.tornillos); dib_m.bombas = log_bombas();
#ifdef LENTO
        { u32 q = act * (LENTO + 0 > 1 ? LENTO + 0 : 12000); gasta(q - (l < q ? l : q)); l = q; }
#endif
#ifdef MENU
        if (menu_ps2 == 4) { log_dia_dibuja(); dib_espera(); dib_arma_dia(k); } else
        if (menu_ps2 == 3) { log_hud_arma(); dib_arma(k); } else
        if (menu_ps2 == 2) { int esc = log_tienda_dibuja(); dib_espera(); dib_m.negro = log_fundido * 255; if (esc) dib_arma(k); else dib_arma_menu(k); log_menu_listo(); } else
        if (menu_ps2) { log_menu_dibuja(); dib_espera(); dib_arma_menu(k); log_menu_listo(); } else
#endif
        { int ne = dib_m.negro; if (log_modo() == 2 || log_modo() == 6) dib_m.negro = log_fundido_escena(); dib_arma(k); dib_m.negro = ne; }
#ifdef LENTO
        static int im; gasta(++im % 400 == 100 ? 90000 : LENTO + 0 > 1 ? 6000 : 4000);      /* de vez en cuando un tirón, para ver que se recupera */
#endif
        u32 e = us(); dib_espera(); u32 d = us(); dib_m.fps_v = fps; dib_muestra(k ^ 1);
#ifdef ARMAS
        { extern int log_pidefoto, log_quefoto; if (log_pidefoto) { char q[32]; log_pidefoto = 0; snprintf(q, sizeof q, "arma_%03d", log_quefoto); dib_foto(q, k ^ 1); } }
#endif
#ifdef VELUCES      /* prueba: luces de punto a la vista, y fotos con y sin ellas */
        { extern int dib_luz_n, dib_luz_p, dib_luces; static int vl, ult = -99, nf, con; if (dib_luces && dib_luz_n) con++; if (++vl % 500 == 0) apunta("[luces] %d de %d imágenes con luces; ahora %d, %d piezas", con, vl, dib_luz_n, dib_luz_p);
          if (dib_luces && dib_luz_p && vl - ult > 150 && nf < 8) { char q[16]; snprintf(q, sizeof q, "luz_%d", nf++); dib_foto(q, k ^ 1); apunta("[luces] foto %d: %d luces, %d piezas", nf - 1, dib_luz_n, dib_luz_p); ult = vl; } }
#endif
#ifdef VECIELO
#ifndef VC_CADA
#define VC_CADA 250
#endif
        { static int vf; if (++vf % VC_CADA == VC_CADA - 50 && vf < 1800) { char q[16]; snprintf(q, sizeof q, "cielo_%02d", vf / VC_CADA); dib_foto(q, k ^ 1); } }
#endif
#ifndef ROBOT
        ge = envio ? dib_t_fin - envio : 0; envio = us();
#endif
        static u32 esp_ge, dormido, vuelta, fin_v; esp_ge += d - e; if (fin_v) vuelta += a - fin_v;
        dib_manda(k); k ^= 1; s[1] += l;
#if !defined ROBOT && !defined DETFIJO      /* los modelos detallados llegan tan lejos como en la PS2 mientras el GE termine antes que la CPU o quepa en 60 por segundo */
        { extern float dib_det; static float gs_ = 16000; gs_ += (ge - gs_) * .1f; float li = log1 + otros; if (li < 16600) li = 16600; if (gs_ < li * .8f) dib_det += .01f; else if (gs_ > li * .95f) dib_det -= .02f; if (dib_det < 0) dib_det = 0; if (dib_det > 1) dib_det = 1; }
#endif
#ifdef REVISA
        {
#include "revisa.h"
            extern int rev_modo; void rev_cam(int); static int hecha = -1; int e = pasos / 40 - 2, np = REVISA + 0 > 1 ? REVISA : sizeof RP / sizeof *RP;
            if (e >= 0 && e != hecha && e / 3 + REV0 < np) { hecha = e; rev_cam(e + REV0 * 3); for (rev_modo = 0; rev_modo < 7; rev_modo += REVISA + 0 > 1 && !rev_modo ? 3 : rev_modo == 3 ? 2 : rev_modo > 4 ? 1 : 4) { char f[32]; dib_espera(); dib_arma(k); dib_manda(k); dib_espera(); snprintf(f, sizeof f, "rev_%03d_%d", e + REV0 * 3, rev_modo); dib_foto(f, k); } rev_modo = 0; if (e == np * 3 - 1) apunta("REVISION LISTA"); antes = us(); tarde = 0; }
        }
#endif
#ifndef ROBOT
#ifdef BOTS_PASOS
        if (act > 2) act = 2;
#endif
        u32 cpu = us() - a - (d - e); if (corre) log1 += (l / (float)corre - log1) * .25f; otros += (cpu - l - otros) * .25f; s[0] += ge; if (cpu > peor) peor = cpu; uso[act]++; int hecho = act;
#ifdef RECORRE
        rec_cuadro(l, cpu, ge, corre);
#endif
        act = ritmo(normal, log1, otros, ge);
        if (op_cuadros == 3) { static u32 m3; m3 += 33333; int f3 = m3 - us(); if (f3 < -16000 || f3 > 33333) m3 = us(); else if (f3 > 500) sceKernelDelayThread(f3); }      /* 30 fijos: Libre con un mínimo de 33 ms por imagen */
        u32 meta = antes + hecho * 20000, h = us(); if ((int)(meta - h) > 0) { u32 falta = meta - h; if (falta > tarde) { falta -= tarde; tarde = 0; if (falta > 500) sceKernelDelayThread(falta); } else tarde -= falta; } else tarde += h - meta;
        fin_v = us(); dormido += fin_v - h; antes = fin_v;
#endif
        if (++n == 60) { float q = (us() - ini) / 1000.f / 60; fps = 1000 / q; apunta("jugando: %.1f ms por imagen, logica %.1f", q, s[1] / 60000.f);
#ifndef ROBOT
            apunta("  pasos 1/2/3: %u %u %u, un paso %.1f, resto de CPU %.1f, GE %.1f, peor CPU %.1f, atraso %.1f, texturas %d, rendimiento %d, espera del GE %.1f, dormido %.1f, entre imágenes %.1f", (unsigned)uso[1], (unsigned)uso[2], (unsigned)uso[3], log1 / 1000, otros / 1000, s[0] / 60000.f, peor / 1000.f, tarde / 1000.f, dib_nit, dib_rend, esp_ge / 60000.f, dormido / 60000.f, vuelta / 60000.f); peor = esp_ge = dormido = vuelta = 0; memset(uso, 0, sizeof uso);
#endif
            { extern u32 dib_t[3]; extern float dib_det; apunta("  armar la imagen: escenario %.1f, móviles %.1f, efectos y agua %.1f, detalle %.2f, piezas %d, móviles %d", dib_t[0] / 60000.f, dib_t[1] / 60000.f, dib_t[2] / 60000.f, dib_det, dib_piezas, dib_moviles); dib_t[0] = dib_t[1] = dib_t[2] = 0;
              extern int dib_seg; extern u32 dib_seg_t[]; if (dib_seg_t[0]) apunta("  segundo procesador: modo %d, %u imágenes, la CPU lo esperó %.2f ms", dib_seg, (unsigned)dib_seg_t[0], dib_seg_t[1] / 1000.f / dib_seg_t[0]); else apunta("  segundo procesador: modo %d", dib_seg); if (dib_seg != 1) dib_seg_t[0] = dib_seg_t[1] = dib_seg_t[2] = 0; }
            mira_pila(); static int inf; if (++inf % 5 == 0) snd_informe();
            n = s[0] = s[1] = 0; ini = us(); }
    }
}
#ifdef EXPLORA
#include "explora.h"
#endif
int main(int c, char **v)
{
    static const char *E[] = ESTADOS; char q[256]; const char *b = strrchr(v[0], '/'); if (b) snprintf(dir, sizeof dir, "%.*s", (int)(b - v[0]) + 1, v[0]);
    __asm__ volatile("ctc1 $0, $31"); sceKernelStartThread(sceKernelCreateThread("avisos", avisos, 0x11, 0x1000, 0, 0), 0, 0);
#ifdef RECORRE
    strcpy(reg_dir, dir); { char *z = strstr(dir, "REC/"); if (z) memmove(z, z + 3, strlen(z + 3) + 1); } rec_empieza();
#endif
    scePowerSetClockFrequency(333, 333, 166); snprintf(q, sizeof q, "%sjunto.txt", reg_dir); reg_guarda(q); apunta("arranca en %s, memoria libre %u KB", dir, (unsigned)sceKernelTotalFreeMemSize() >> 10);
#ifndef EXPLORA
    log_inicia(dir); apunta("memoria del juego lista");      /* primero: instala el registro de caidas */
#endif
    prepara_integrado(); apunta("parte del juego completo: %d", integrado); if (!integrado) { pspDebugScreenInit(); pspDebugScreenPrintf("Cargando...\n"); }
#ifdef EXPLORA
    dib_inicia(dir); if (!dib_nivel("nivel.bin")) { pspDebugScreenPrintf("Falta nivel.bin\n"); sceKernelSleepThread(); }
    dib_orden(1); dib_cielo(1); dib_color(16); apunta("explorador: nivel leido"); reg_empieza(); explora();
#endif
#ifdef EXPLORA
    log_inicia(dir);
#endif
    dib_inicia(dir); apunta("dibujo listo"); if (integrado) { u32 t; dib_presta(&t); pinta_carga(dib_otra()); }
#ifdef MIDE
    const char *niv = "nivel.bin";
#else
    const char *niv = "nivel3.bin";
#endif
#ifndef MIDE
    log_puntos(dib_aparta(log_punto_tam)); { u32 t = log_textos_tam(); log_textos_inicia(t ? dib_aparta(t + 48 * 1024 + 64) : 0, t); }
#ifdef MENU
    dib_hud_memoria();
#endif
#endif
#ifdef MENU
    if (en_titulo && vuelo_lee()) niv = "titulo3d.bin";
#endif
    if (!dib_nivel(niv)) { pspDebugScreenPrintf("Falta %s\n", niv); sceKernelSleepThread(); } apunta("modelos listos");
#define PRUEBA(var, e, a) (log_carga(e) ? mide(var, e, a) : 999)
#ifdef MIDE        /* compara las mejoras una por una */
    float mejor = 0, x; for (int e = 2; e >= 0; e--) mejor = PRUEBA("base", E[e], 2);      /* la última, quieto, es la más pesada: con ella se comparan las mejoras */
    /* cada mejora se prueba encima de las que ya ganaron y se queda solo si baja el tiempo */
#ifdef TODAS
    #define MARGEN -999
#else
    #define MARGEN .1f
#endif
    #define GANA(n) (x < mejor - MARGEN ? (mejor = x, apunta("-> se queda: %s", n), 1) : (apunta("-> no se queda: %s", n), 0))
    static const char *NV[] = { "nivel3.bin", "nivel3c.bin" }, *NN[] = { "3huesos", "cosidas" };
    dib_orden(1); x = PRUEBA("orden", E[0], 2); if (!GANA("orden")) dib_orden(0);
    for (int q = 0; q < 2; q++) if (dib_nivel(NV[q])) { x = PRUEBA(NN[q], E[0], 2); if (GANA(NN[q])) niv = NV[q]; }
    if (strcmp(niv, NV[1])) dib_nivel(niv);
    dib_cielo(1); x = PRUEBA("cielo", E[0], 2); if (!GANA("cielo")) dib_cielo(0);
    dib_texturas(1); x = PRUEBA("video", E[0], 2); int tv = GANA("video");
    dib_color(16); dib_texturas(tv); x = PRUEBA("color16", E[0], 2); if (!GANA("color16")) { dib_color(32); dib_texturas(tv); }
    for (int e = 0; e < 3; e++) for (int a = 1; a < 3; a++) PRUEBA("final", E[e], a);
    apunta("LISTO");
#elif !defined ROBOT        /* lo que ganó en la consola; el recorrido corto sirve para elegir las texturas que van a video */
    dib_orden(1); dib_color(16); 
#ifdef CALIENTA      /* solo para preparar uso.bin en la PC: mueve a Ratchet y cuenta qué texturas se dibujan */
    for (int e = NESTADOS - 1; e >= 0; e--) PRUEBA("calienta", E[e], 2); dib_uso(1); reg_vacia();
#else
    if (!dib_uso(0)) { apunta("uso.bin no sirve para este nivel: se eligen texturas por tamano"); dib_uso_parejo(); }
#endif
    dib_texturas(1);
#else
    E[0] = E[ROBOT % NESTADOS];
    dib_orden(1); dib_cielo(1); if (ROBOT & 1) { dib_color(16); dib_texturas(0); }
#endif
#ifdef PULSA
    E[0] = E[PULSA];
#endif
#ifndef MIDE
    apunta("texturas listas"); snd_abre(dir); apunta("sonido listo");
#endif
    if (entra(E[0], integrado && ord.punto)) juega(E[0]);
    snd_me_halt(); reg_vacia(); sceKernelExitGame(); return 0;
}
