/* El nivel como parte del juego completo: recibe la orden del inicio (cine/partida.h), aplica la partida, guarda en cada punto de control y avisa al salir.
 * Sin orden.bin el programa funciona suelto, como en las pruebas. */
#include "../cine/partida.h"
#define CINE_ANOTA apunta
#include "../cine/cine.h"
static int integrado, en_titulo; static Orden ord; static Partida par; static int seg0;      /* segundos jugados antes de entrar */
static const u32 TB[][2] = TABLA; typedef char cabe_[sizeof par.datos >= 53000 ? 1 : -1];
static void tabla(int guarda) { u8 *p = par.datos; for (u32 i = 0; i < sizeof TB / 8; i++) { if (guarda) memcpy(p, log_ram + TB[i][0], TB[i][1]); else memcpy(log_ram + TB[i][0], p, TB[i][1]); p += TB[i][1]; } par.n = p - par.datos; }
static u32 marca_(void) { u32 h = 2166136261u ^ NIVEL; for (const char *s = __DATE__ __TIME__; *s; s++) h = (h ^ *s) * 16777619u; return h; }
/* Guardado en segundo plano: el punto de control ya está copiado aparte, así que se puede escribir mientras se juega. */
static SceUID gu_sema = -1; static volatile int gu_ocupado; static struct { u32 marca, tam; u32 cab[4]; } gu_cab;
#ifdef MENU      /* las partidas van en la tarjeta: aquí solo queda lo que pasa de un planeta a otro */
static void gu_escribe(void) { u32 t0 = us(); int b = escribe_todo(ruta_de("partida%d.dat", ord.ranura), &par, sizeof par, 0, 0); apunta("datos para el siguiente planeta: %d, %.0f ms", b, (us() - t0) / 1000.f); }
#else
static void gu_escribe(void) { u32 t0 = us(); u8 *d; u32 n; log_punto_datos(&d, &n, gu_cab.cab); gu_cab.marca = marca_(); gu_cab.tam = n; int a = escribe_todo(ruta_de("punto%d.dat", ord.ranura), &gu_cab, sizeof gu_cab, d, n), b = escribe_todo(ruta_de("partida%d.dat", ord.ranura), &par, sizeof par, 0, 0); apunta("partida guardada: %d %d, %.0f ms", a, b, (us() - t0) / 1000.f); }
#endif
static int gu_hilo(SceSize n, void *p) { __asm__ volatile("ctc1 $0, $31"); for (;;) { sceKernelWaitSema(gu_sema, 1, 0); gu_escribe(); gu_ocupado = 0; } return 0; }
static void gu_espera(void) { while (gu_ocupado) sceKernelDelayThread(5000); }
#define PC_(p) ((s32 *)((p).datos + TAM_TABLA - 16))      /* al final de la tabla: la partida elegida en la tarjeta */
static void llena_partida(int pasos) { PC_(par)[0] = 0x3143434d; log_tarjeta_lee(PC_(par) + 1); memcpy(par.m, "RCP1", 4); par.nivel = NIVEL; tabla(1); par.tornillos = E_(0x15ee98); par.vida_max = E_(0x15eea0); par.segundos = seg0 + pasos / 50; par.muertes = dib_m.muertes; memcpy(par.abierto, log_ram + 0x13de48, 20); memcpy(par.visto, log_ram + 0x13de60, 20); }
/* Se llama justo después de copiar un punto de control. */
static void guarda(int pasos, int ya)
{
#ifdef MENU
    if (!ya) return;
#endif
    if (!integrado) return; gu_espera(); llena_partida(pasos); gu_ocupado = 1; if (ya || gu_sema < 0) { gu_escribe(); gu_ocupado = 0; } else sceKernelSignalSema(gu_sema, 1); }
static int lee_punto(void)
{
    u8 *d; u32 n, cab[4]; log_punto_datos(&d, &n, cab); SceUID f = sceIoOpen(ruta_de("punto%d.dat", ord.ranura), PSP_O_RDONLY, 0); if (f < 0) return 0; int ok = sceIoRead(f, &gu_cab, sizeof gu_cab) == sizeof gu_cab && gu_cab.marca == marca_() && gu_cab.tam == n && sceIoRead(f, d, n) == (int)n; sceIoClose(f);
    if (ok) log_punto_pone(gu_cab.cab); else apunta("el punto guardado es de otra version: empieza el nivel"); return ok;
}
/* Deja el nivel listo para jugar: en el punto guardado o desde el comienzo con lo que se trae de otros planetas. */
/* Una partida nueva entra a Veldin con el estado limpio del nivel; en la segunda vuelta (0x15ef20, segundo de TABLA) se lleva lo ganado. */
static int entra(const char *inicio, int punto)
{
    gu_espera(); if (!log_carga(inicio)) return 0; if (!integrado || en_titulo) { log_punto_control(1); return 1; }
#ifdef RECORRE
    int hay = 0;
#ifdef VUELVE      /* prueba: como si se volviera a un planeta con todo hecho */
    tabla(1); hay = 1; par.nivel = 1; par.visto[0] = 1; for (int i = 0; i < 0x2800; i++) log_ram[0x14c290 + i] = 255; for (int i = 0; i < 320; i++) log_ram[0x14c150 + i] = 255; log_ram[0x13de60 + NIVEL] = 2; tabla(1);
#endif
#else
    int hay = lee_partida(ord.ranura, &par);
#endif
    if (hay) seg0 = par.segundos, dib_m.muertes = par.muertes;
    if (hay && punto && par.nivel == NIVEL && lee_punto()) { log_vuelve(); if (PC_(par)[0] == 0x3143434d) log_tarjeta_pon(PC_(par) + 1); apunta("sigue la partida %d", ord.ranura); return 1; }
    int trae = hay && par.nivel >= 0 && !(NIVEL == 0 && !par.visto[0] && !*(int *)(par.datos + 4)); if (trae) { tabla(0); if (ord.de != NIVEL) log_ram[0x13de60 + ord.de] = 2; E_(0x13f450 + 0x22a8) = E_(0x15eea0); }
    if (hay && PC_(par)[0] == 0x3143434d) log_tarjeta_pon(PC_(par) + 1);
    if (!log_ram[0x13de60 + NIVEL]) log_ram[0x13de60 + NIVEL] = 1; E_(0x15ee84) = NIVEL; log_planetas(NIVEL); if (trae) { u32 tam; dib_espera(); u8 *m = dib_presta(&tam); log_regresa(m, tam); } log_nave_libre(); log_nave(); log_punto_control(1); guarda(0, 1); log_llegada(); return 1;
}
static void sale_de(int accion, int a, int de) { gu_espera(); dib_espera(); snd_calla(); sceKernelDelayThread(60000); snd_me_halt(); reg_vacia(); int x = lanza(accion, a, de, ord.ranura, 0); apunta("no se pudo lanzar el inicio: %08x", (unsigned)x); reg_vacia(); sceKernelExitGame(); }
/* Con el menú del título abierto la escena sigue sonando: un hilo lee solo el sonido del video, desde donde se quedó, y al terminar vuelve a empezar */
static volatile int ts_fin; static SceUID ts_h = -1; static char ts_r[256];
static int ts_hilo(SceSize n_, void *a_)
{
    static u8 b[2][CR * 4] __attribute__((aligned(64))), so[8192] __attribute__((aligned(64))); static u8 h[64] __attribute__((aligned(64))); CabVid c; SceUID f = sceIoOpen(ts_r, PSP_O_RDONLY, 0); if (f < 0) return 0; int ca = -1, k = 0, n = 0; u32 po = cine_sigue, malas = 0;
    if (sceIoRead(f, &c, sizeof c) == sizeof c && c.son <= 8192) ca = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, CR, PSP_AUDIO_FORMAT_STEREO);
    if (ca >= 0) for (sceIoLseek32(f, po, PSP_SEEK_SET); !ts_fin && malas < 5;) {
        u32 l; if (sceIoRead(f, h, 64) != 64 || (l = *(u32 *)h + 63 & ~63) > 200000 || sceIoLseek32(f, l, PSP_SEEK_CUR) < 0 || sceIoRead(f, so, c.son) != (int)c.son) { malas++; sceIoClose(f); sceKernelDelayThread(200000); f = sceIoOpen(ts_r, PSP_O_RDONLY, 0); sceIoLseek32(f, 64, PSP_SEEK_SET); continue; }
        malas = 0; for (int x = 0; x < (int)c.son && !ts_fin;) { int m = c.son - x; if (m > CR * 4 - n) m = CR * 4 - n; memcpy(b[k] + n, so + x, m); x += m; n += m; if (n == CR * 4) { sceAudioOutputPannedBlocking(ca, 0x8000, 0x8000, b[k]); k ^= 1; n = 0; } } }
    if (ca >= 0) { while (sceAudioGetChannelRestLen(ca) > 0) sceKernelDelayThread(2000); sceAudioChRelease(ca); } if (f >= 0) sceIoClose(f); return 0;
}
/* Lo mismo con la escena 3D: el sonido sale de titulo.pcm, sin comprimir: dura lo mismo que una vuelta de la escena */
static int ts_crudo(SceSize n_, void *a_)
{
    static u8 b[2][CR * 4] __attribute__((aligned(64))); SceUID f = sceIoOpen(ts_r, PSP_O_RDONLY, 0); if (f < 0) return 0; int ca = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, CR, PSP_AUDIO_FORMAT_STEREO), k = 0, malas = 0;
    while (ca >= 0 && !ts_fin && malas < 5) { int l = sceIoRead(f, b[k], CR * 4); if (l != CR * 4) { malas++; if (l < 0) { sceIoClose(f); sceKernelDelayThread(200000); f = sceIoOpen(ts_r, PSP_O_RDONLY, 0); } else sceIoLseek32(f, 0, PSP_SEEK_SET); continue; } malas = 0; sceAudioOutputPannedBlocking(ca, 0x8000, 0x8000, b[k]); k ^= 1; }
    if (ca >= 0) { while (sceAudioGetChannelRestLen(ca) > 0) sceKernelDelayThread(2000); sceAudioChRelease(ca); } if (f >= 0) sceIoClose(f); return 0;
}
static void titulo_musica(void) { if (ts_h >= 0) return; strcpy(ts_r, ruta_de("titulo.pcm", 0)); ts_fin = 0; ts_h = sceKernelCreateThread("titulo", ts_crudo, 0x14, 0x2000, PSP_THREAD_ATTR_USER, 0); if (ts_h >= 0) sceKernelStartThread(ts_h, 0, 0); }
static void titulo_calla(void) { if (ts_h < 0) return; ts_fin = 1; sceKernelWaitThreadEnd(ts_h, 0); sceKernelDeleteThread(ts_h); ts_h = -1; }
static void titulo_suena(const char *r) { if (!cine_sigue) return; strcpy(ts_r, r); ts_fin = 0; ts_h = sceKernelCreateThread("titulo", ts_hilo, 0x14, 0x2000, PSP_THREAD_ATTR_USER, 0); if (ts_h >= 0) sceKernelStartThread(ts_h, 0, 0); apunta("sigue el sonido del titulo"); }
static void sale(int accion, int a) { titulo_calla(); sale_de(accion, a, NIVEL); }
#include "titulo3d.h"
/* Pantalla de título: la escena original grabada en cada idioma (v90 a v95) y, cada 25 segundos, uno de los tres avances. Sale al pulsar Start. */
static void titulo(void)
{
    if (vuelo) { titulo_vivo(); return; }      /* sin titulo3d.bin queda la grabación, como antes */
    titulo_calla(); static int t; for (;;) { char r[256]; strcpy(r, ruta_de("videos/v%02d.vid", 90 + log_idioma())); u32 tam; dib_espera(); u8 *m = dib_presta(&tam); snd_calla(); snd_pausa(1); cine_idioma = 4; cine_foto = (u16 *)1; int x = cine(r, m, tam); snd_pausa(0);
        if (cine_foto) { dib_pon(cine_foto); cine_foto = 0; } if (x != 1) { titulo_suena(r); break; } strcpy(r, ruta_de("videos/v%02d.vid", 85 + t)); t = (t + 1) % 3; snd_pausa(1); cine_idioma = log_idioma(); cine(r, m, tam); snd_pausa(0); }
}
static void ve_video(int n)
{
    char r[256]; strcpy(r, ruta_de("videos/v%02d.vid", n)); u32 tam; dib_espera(); u8 *m = dib_presta(&tam); snd_calla(); snd_pausa(1); apunta("video %d", n); cine_idioma = log_idioma(); cine(r, m, tam); snd_pausa(0); dib_repara(1);      /* el video usa la memoria donde están las texturas copiadas */
}
/* Vista del planeta mientras carga. Primero en video; cuando el dibujo ocupa esa memoria, pasa a la segunda lista, que no se usa hasta la segunda imagen. */
static void pinta_carga(u8 *v)
{
    SceUID f = sceIoOpen(en_titulo ? ruta_de("titulo.bin", 0) : ruta_de("nivel%d/carga.bin", NIVEL), PSP_O_RDONLY, 0); if (f < 0) return;      /* por trozos: en la consola no se lee de la tarjeta directo a la memoria de video */
    static u8 tr[32768] __attribute__((aligned(64))); u8 *d = (u8 *)((u32)v | 0x40000000); for (int i = 0; i < 512 * 272 * 4; i += sizeof tr) { int l = sceIoRead(f, tr, sizeof tr); if (l <= 0) break; memcpy(d + i, tr, l); } sceIoClose(f);
    if (!en_titulo && (f = sceIoOpen(ruta_de("nombres.bin", 0), PSP_O_RDONLY, 0)) >= 0) { static const u8 L[] = { 0, 0, 1, 2, 3, 4 }; u8 *b = tr; sceIoLseek32(f, (L[idioma_de()] * 19 + NIVEL) * 8192, PSP_SEEK_SET); if (sceIoRead(f, b, 8192) == 8192) for (int y = 0; y < 32; y++) for (int x = 0; x < 256; x++) ((u32 *)d)[(y + 224) * 512 + 112 + x] = 0xFF000000 | b[y * 256 + x] * 0x10101; sceIoClose(f); }
    sceDisplaySetMode(0, 480, 272); sceDisplaySetFrameBuf(v, 512, PSP_DISPLAY_PIXEL_FORMAT_8888, 1); sceDisplayWaitVblankStart();
}
static void prepara_integrado(void)
{
    char d[200]; strcpy(d, dir); int l = strlen(d); if (l) d[l - 1] = 0; char *b = strrchr(d, '/'); if (!b) return; b[1] = 0; strcpy(base, d);
#ifdef RECORRE
    ord = (Orden){ { 0 }, ORD_NIVEL, NIVEL, NIVEL ? NIVEL - 1 : 0, 0, 0 };
#else
    if (!lee_orden(&ord) || (ord.accion != ORD_NIVEL && ord.accion != ORD_TITULO) || ord.ranura < 0 || ord.ranura > 2 || ord.de < 0 || ord.de >= NNIV) return;
#endif
    integrado = 1; en_titulo = ord.accion == ORD_TITULO; apunta("orden leida: nivel %d desde %d", ord.nivel, ord.de);
    pinta_carga((u8 *)0x44000000); apunta("imagen de carga puesta");
    gu_sema = sceKernelCreateSema("guarda", 0, 0, 1, 0); SceUID h = sceKernelCreateThread("guarda", gu_hilo, 0x1f, 0x2000, PSP_THREAD_ATTR_USER, 0); if (gu_sema < 0 || h < 0 || sceKernelStartThread(h, 0, 0) < 0) gu_sema = -1;
}
