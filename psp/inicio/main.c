/* Inicio del juego: presentación y viajes con sus videos y textos y sus dibujos. Lanza cada nivel (nivelN/EBOOT.PBP). */
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspctrl.h>
#include <psppower.h>
#include <pspaudio.h>
#include <malloc.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
PSP_MODULE_INFO("ratchet_inicio", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER | PSP_THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(12 * 1024);
#include "../cine/partida.h"
static void anota(const char *fmt, ...) { char t[256]; va_list a; va_start(a, fmt); int n = vsnprintf(t, sizeof t - 1, fmt, a); va_end(a); if (n > (int)sizeof t - 2) n = sizeof t - 2; t[n++] = '\n'; SceUID f = sceIoOpen(ruta_de("inicio.txt", 0), PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777); if (f >= 0) { sceIoWrite(f, t, n); sceIoClose(f); } }
#define CINE_ANOTA anota
#include "../cine/cine.h"
/* --- Dibujo --- */
static u32 lista[65536] __attribute__((aligned(64))); static u8 *datos, *hud; static int cua; static void *pant = (void *)0x88000;
typedef struct { u32 pos, w, h, tipo; } Img; typedef struct { u16 u, v; u32 c; s16 x, y, z, r; } V2;
static Img *im;
static void gu_prende(void)
{
    sceGuInit(); sceGuStart(GU_DIRECT, lista); sceGuDrawBuffer(GU_PSM_8888, (void *)0x88000, 512); sceGuDispBuffer(480, 272, (void *)0, 512); sceGuOffset(2048 - 240, 2048 - 136); sceGuViewport(2048, 2048, 480, 272); sceGuScissor(0, 0, 480, 272); sceGuEnable(GU_SCISSOR_TEST); sceGuDisable(GU_DEPTH_TEST);
    sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0); sceGuEnable(GU_TEXTURE_2D); sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA); sceGuTexFilter(GU_LINEAR, GU_LINEAR); sceGuTexWrap(GU_CLAMP, GU_CLAMP); sceGuFinish(); sceGuSync(0, 0); sceGuDisplay(GU_TRUE); pant = (void *)0x88000;
}
static void empieza(u32 c) { sceGuStart(GU_DIRECT, lista); sceGuClearColor(c); sceGuClear(GU_COLOR_BUFFER_BIT); }
static volatile int pide_salir;
static void muestra(void) { sceGuFinish(); sceGuSync(0, 0); sceDisplayWaitVblankStart(); pant = sceGuSwapBuffers(); cua++; if (pide_salir) sceKernelExitGame(); }
static int pot(int n) { int p = 1; while (p < n) p <<= 1; return p; }
static void trozo(int x, int y, int w, int h, int tx, int ty, int tw, int th, u32 c) { V2 *v = sceGuGetMemory(2 * sizeof *v); v[0] = (V2){ tx, ty, c, x, y, 0, 0 }; v[1] = (V2){ tx + tw, ty + th, c, x + w, y + h, 0, 0 }; sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, v); }
static void liso(int x, int y, int w, int h, u32 c) { sceGuDisable(GU_TEXTURE_2D); trozo(x, y, w, h, 0, 0, 0, 0, c); sceGuEnable(GU_TEXTURE_2D); }
static void imagen(int i, int x, int y, int w, int h, u32 c)      /* las de 480 van en franjas: así el GE aprovecha su memoria intermedia */
{
    Img *m = im + i; int W = pot(m->w), H = pot(m->h); u8 *p = datos + m->pos; if (m->tipo) { sceGuClutMode(GU_PSM_8888, 0, 255, 0); sceGuClutLoad(32, p); p += 1024; } sceGuTexMode(m->tipo ? GU_PSM_T8 : GU_PSM_8888, 0, 0, 0); sceGuTexImage(0, W, H, W, p); sceGuTexFlush();
    for (int a = 0; a < (int)m->w; a += 32) { int b = a + 32 < (int)m->w ? a + 32 : m->w; int x0 = x + a * w / (int)m->w, x1 = x + b * w / (int)m->w; trozo(x0, y, x1 - x0, h, a, 0, b - a, m->h, c); }
}
static float tl = 1;
static int letras(const char *s, int x, int y, u32 c)
{
    static const u8 X[] = { 0xe1, 0xe9, 0xed, 0xf3, 0xfa, 0xf1, 0xa1, 0xbf }; float xx = x; if (c) { sceGuClutMode(GU_PSM_8888, 0, 255, 0); sceGuClutLoad(32, hud + 128); sceGuTexMode(GU_PSM_T8, 0, 0, 1); sceGuTexImage(0, 256, 256, 256, hud + 1152); sceGuTexFlush(); }
    for (; *s; s++) { int q = (u8)*s; if (q < 32) continue; if (q == 0xc3 || q == 0xc2) q = ((u8)*++s & 63) | (q == 0xc3 ? 0xc0 : 0x80); int n = 31; if (q >= 32 && q < 127) n = q - 32; else for (int i = 0; i < 8; i++) if (X[i] == q) n = 95 + i;
        if (c && n) trozo(xx + .5f, y, 16 * tl + .5f, 20 * tl + .5f, n % 16 * 16, 96 + n / 16 * 20, 16, 20, c); xx += hud[4 + n] * tl; }
    return xx - x + .5f;
}
static void centra(const char *s, int cx, int y, u32 c) { letras(s, cx - letras(s, 0, 0, 0) / 2, y, c); }
/* --- Música: el sonido del viaje, repetido --- */
static u8 *mus; static int nmus; static volatile int suena;
static int hilo_mus(SceSize n, void *p)
{
    static s16 b[2][2048] __attribute__((aligned(64))); int k = 0, pos = 0, vol = 0, ca = -1; for (;;) { if (!suena && !vol) { if (ca >= 0) { sceAudioChRelease(ca); ca = -1; } sceKernelDelayThread(20000); continue; } if (ca < 0 && (ca = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, 1024, PSP_AUDIO_FORMAT_STEREO)) < 0) { sceKernelDelayThread(50000); continue; }
        const s16 *m = (const s16 *)mus; int tot = nmus / 4, cr = 22050;      /* el final se mezcla con el principio para que no se note el corte */
        for (int i = 0; i < 1024; i++) { int l = m[pos * 2], r = m[pos * 2 + 1]; if (pos >= tot - cr) { int j = pos - (tot - cr); l = (l * (cr - j) + m[j * 2] * j) / cr; r = (r * (cr - j) + m[j * 2 + 1] * j) / cr; } b[k][i * 2] = l; b[k][i * 2 + 1] = r; if (++pos >= tot) pos = cr; }
        vol += suena ? 0x300 : -0x600; if (vol > 0x6000) vol = 0x6000; if (vol < 0) vol = 0; sceAudioOutputPannedBlocking(ca, vol, vol, b[k]); k ^= 1; }
    return 0;
}
/* --- Botones --- */
static u32 ant = ~0u, nue; static int sin_tocar;
static void botones(void) { SceCtrlData p; sceCtrlPeekBufferPositive(&p, 1); u32 b = p.Buttons; if (p.Ly < 40) b |= PSP_CTRL_UP; if (p.Ly > 215) b |= PSP_CTRL_DOWN; if (p.Lx < 40) b |= PSP_CTRL_LEFT; if (p.Lx > 215) b |= PSP_CTRL_RIGHT; nue = b & ~ant; ant = b;
#ifdef GUION      /* prueba en la PC: pulsa botones según el momento */
    { static const struct { int t; u32 b; } G[] = GUION; static int i, t; t++; if (i < (int)(sizeof G / sizeof *G) && t >= G[i].t) { nue |= G[i].b; i++; t = 0; anota("guion %d", i); } }
#endif
    if (nue) sin_tocar = 0; else sin_tocar++; }
static u8 *memcine; static int hay(const char *r) { SceIoStat s; return sceIoGetstat(r, &s) >= 0; }
static int video(int n) { suena = 0; sceGuDisplay(GU_FALSE); sceGuTerm(); int r = cine(ruta_de("videos/v%02d.vid", n), memcine, 4 << 20); gu_prende(); ant = ~0u; sin_tocar = 0; return r; }
static int nivel_hay(int n) { return hay(ruta_de("nivel%d/EBOOT.PBP", n)); }
/* Uno o dos textos de la historia sobre negro. Los tiempos son los del juego. */
static void textos(int a, int b, int dura)
{
    int lim = a == b ? 0 : 64; for (int f = 0; f < dura; f++) { botones(); if (f > 20 && nue & (PSP_CTRL_CROSS | PSP_CTRL_START)) f = dura - 16; empieza(0xFF000000); int al = f < 32 ? f * 8 : 255; if (f > dura - 16) al = (dura - f) * 16; if (al > 255) al = 255; int y = a == b ? 104 : 80; 
        imagen(39 + a, -16, y, 512, 64, (u32)al << 24 | 0xFFD8B0); if (b != a && f > lim) { int q = (f - lim) * 8; if (q > al) q = al; imagen(39 + b, -16, y + 54, 512, 64, (u32)q << 24 | 0xFFD8B0); } muestra(); }
}
static void avisa(const char *a, const char *b, const char *c) { for (;;) { botones(); if (nue & (PSP_CTRL_CROSS | PSP_CTRL_CIRCLE | PSP_CTRL_START)) return; empieza(0); imagen(0, 0, 0, 480, 272, 0xFF606060); centra(a, 240, 96, 0xFF40D0FF); centra(b, 240, 124, -1); if (c) centra(c, 240, 146, -1); centra("X: seguir", 240, 190, 0xFFC0C0C0); muestra(); } }
static Partida pa[3];
static void a_nivel(int n, int de, int r, int punto) { empieza(0xFF000000); imagen(56 + n, 0, 40, 480, 171, -1); imagen(20 + n, 112, 224, 256, 32, -1); muestra(); empieza(0xFF000000); imagen(56 + n, 0, 40, 480, 171, -1); imagen(20 + n, 112, 224, 256, 32, -1); muestra(); anota("lanza nivel %d, partida %d, punto %d", n, r, punto); suena = 0; sceKernelDelayThread(400000);
    int x = lanza(ORD_NIVEL, n, de, r, punto); anota("no se pudo lanzar: %08x", (unsigned)x); char t[64]; snprintf(t, sizeof t, "Error %08x", (unsigned)x); avisa("No se pudo abrir el nivel", t, 0); }
/* El camino a otro planeta: textos y videos de la historia que tocan la primera vez, igual que en el juego. */
static void viaja(int de, int a, int r)
{
    Partida *p = pa + r; anota("viaje de %d a %d", de, a);
    if (a == 0) { textos(0, 1, 240); video(52); textos(2, 2, 180); video(53); textos(3, 4, 240); video(54); }
    else if (de == 0 && a == 1 && !p->visto[1]) { textos(5, 6, 240); video(55); video(56); textos(7, 7, 180); video(57); textos(8, 8, 240); }
    else {
        if (a == 4 && !p->visto[4]) { textos(9, 10, 240); video(58); }
        if (de == 7 && p->visto[7] != 2 && p->abierto[8]) { textos(11, 11, 240); video(59); }
        if (a == 13 && !p->visto[13]) { textos(12, 13, 240); video(60); }
        if (de == 14 && p->visto[14] != 2 && p->abierto[15]) { textos(14, 14, 240); video(61); }
        if (a == 16 && !p->visto[16]) { textos(15, 16, 240); video(62); }
        suena = 1; for (int f = 0; f < 200; f++) { botones(); if (f > 20 && nue & (PSP_CTRL_CROSS | PSP_CTRL_START)) break; empieza(0xFF000000); for (int i = 0; i < 90; i++) { int z = 1 + i % 3, x = (i * 9973 + 480000 - f * z * 2) % 480, y = i * 7919 % 272; liso(x, y, z, 1, 0xFF505050 * 1u + 0x202020 * z); }
            float q = f / 200.f, t = 60 + 150 * q * q; imagen(1 + a, 240 - t / 2, 120 - t / 2, t, t, -1); int al = f < 40 ? 0 : (f - 40) * 6; if (al > 255) al = 255; imagen(20 + a, 112, 228, 256, 32, (u32)al << 24 | 0xFFFFFF); muestra(); }
    }
    a_nivel(a, de, r, 0);
}
/* A la pantalla de título: la lleva el programa de Veldin, que tiene el menú original en la memoria. */
static void al_titulo(void) { suena = 0; empieza(0xFF000000); muestra(); empieza(0xFF000000); muestra(); anota("lanza el titulo"); sceKernelDelayThread(200000); int x = lanza(ORD_TITULO, 0, 0, 0, 0); anota("no se pudo lanzar el titulo: %08x", (unsigned)x); avisa("No se pudo abrir el juego", "Falta la carpeta nivel0", 0); sceKernelExitGame(); }
static int salir(int a, int b, void *c) { pide_salir = 1; return 0; }
static int avisos(SceSize n, void *a) { sceKernelRegisterExitCallback(sceKernelCreateCallback("salir", salir, 0)); sceKernelSleepThreadCB(); return 0; }
int main(int c, char **v)
{
    const char *b = strrchr(v[0], '/'); if (b) snprintf(base, sizeof base, "%.*s", (int)(b - v[0]) + 1, v[0]); __asm__ volatile("ctc1 $0, $31"); sceKernelStartThread(sceKernelCreateThread("avisos", avisos, 0x11, 0x1000, 0, 0), 0, 0); scePowerSetClockFrequency(333, 333, 166); sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    Orden o; int hay_o = lee_orden(&o); if (!hay_o) { SceIoStat z; if (sceIoGetstat(ruta_de("inicio.txt", 0), &z) >= 0 && z.st_size > 32768) sceIoRemove(ruta_de("inicio.txt", 0)); anota("---- se abre el juego, memoria libre %u KB", (unsigned)sceKernelTotalFreeMemSize() >> 10); } anota("inicio en %s, orden %d (de %d a %d, partida %d)", base, hay_o ? o.accion : 0, hay_o ? o.de : 0, hay_o ? o.nivel : 0, hay_o ? o.ranura : 0);
    cine_idioma = idioma_de(); SceIoStat s; int n = sceIoGetstat(ruta_de("inicio%d.bin", cine_idioma), &s) >= 0 ? s.st_size : 0; datos = n ? memalign(64, n) : 0; hud = memalign(64, 1152 + 65536); memcine = memalign(64, 4 << 20); int leido = 0; for (int i = 0; i < 5 && !leido && datos && hud && memcine; i++) { if (i) { anota("la lectura fallo, otra vez"); sceKernelDelayThread(300000); } leido = lee_todo(ruta_de("inicio%d.bin", cine_idioma), datos, n) == n && lee_todo(ruta_de("marcador.bin", 0), hud, 1152 + 65536) == 1152 + 65536; }
    if (!leido) { anota("faltan los dibujos del inicio (idioma %d) o marcador.bin", cine_idioma); sceKernelExitGame(); return 0; }
    im = (Img *)(datos + 8); nmus = sceIoGetstat(ruta_de("musica.pcm", 0), &s) >= 0 ? s.st_size : 0; if (nmus > 176400 && (mus = memalign(64, nmus))) { lee_todo(ruta_de("musica.pcm", 0), mus, nmus); sceKernelStartThread(sceKernelCreateThread("musica", hilo_mus, 0x12, 0x1000, PSP_THREAD_ATTR_USER, 0), 0, 0); }
    sceKernelDcacheWritebackAll(); for (int i = 0; i < 3; i++) lee_partida(i, pa + i); gu_prende(); if (hay_o && (o.ranura < 0 || o.ranura > 2 || o.nivel < 0 || o.nivel >= NNIV || o.de < 0 || o.de >= NNIV)) hay_o = 0;
    if (hay_o && o.accion == ORD_VIAJE) viaja(o.de, o.nivel, o.ranura);
    if (!hay_o) video(1); al_titulo(); return 0;
}
