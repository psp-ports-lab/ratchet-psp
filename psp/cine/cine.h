/* Videos: lee los archivos VID1 de tools/videos.py y los muestra con su sonido. Lo usan el inicio y los niveles.
 * Cada cuadro es un JPEG completo. En el inicio lo abre el segundo procesador (sceJpeg); en los niveles ese procesador está ocupado con el sonido
 * del juego, así que lo abre la CPU con libjpeg. El sonido manda: si un cuadro llega tarde, se salta.
 * No reserva memoria: usa la que le pasan (`mem`, unos 900 KB o más). Dibuja directo en dos pantallas de 32 bits al comienzo de la memoria de video. */
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspaudio.h>
#include <pspctrl.h>
#include <pspge.h>
#include <string.h>
#include <setjmp.h>
#include <stdio.h>
#include <jpeglib.h>
#ifdef CINE_ME
#include <psputility.h>
#include <pspjpeg.h>
#endif
void CINE_ANOTA(const char *fmt, ...);
/* Memoria de libjpeg: un tramo fijo, sin malloc. */
static u8 *cj_p, *cj_f;
static void *cj_toma(size_t n) { n = n + 15 & ~15; if (cj_p + n > cj_f) return 0; void *r = cj_p; cj_p += n; return r; }
void *jpeg_get_small(j_common_ptr c, size_t n) { return cj_toma(n); } void jpeg_free_small(j_common_ptr c, void *o, size_t n) { }
void *jpeg_get_large(j_common_ptr c, size_t n) { return cj_toma(n); } void jpeg_free_large(j_common_ptr c, void *o, size_t n) { }
size_t jpeg_mem_available(j_common_ptr c, size_t mi, size_t ma, size_t ya) { return ma; }
void jpeg_open_backing_store(j_common_ptr c, void *i, long n) { c->err->error_exit(c); }
long jpeg_mem_init(j_common_ptr c) { return 0; } void jpeg_mem_term(j_common_ptr c) { }
static jmp_buf cj_err; static void cj_falla(j_common_ptr c) { longjmp(cj_err, 1); } static void cj_calla(j_common_ptr c) { }
static struct jpeg_error_mgr cj_em;
static int cine_cpu(const u8 *j, u32 n, u8 *dst, int ancho)      /* dst: 32 bits, `ancho` puntos por fila */
{
    static struct jpeg_decompress_struct c; c.err = jpeg_std_error(&cj_em); cj_em.error_exit = cj_falla; cj_em.output_message = cj_calla; if (setjmp(cj_err)) { return 0; }
    jpeg_create_decompress(&c); jpeg_mem_src(&c, j, n); jpeg_read_header(&c, 1); c.out_color_space = JCS_EXT_RGBX; c.dct_method = JDCT_IFAST; c.do_fancy_upsampling = 0; jpeg_start_decompress(&c);
    while (c.output_scanline < c.output_height) { JSAMPROW f[4]; for (int i = 0; i < 4; i++) f[i] = dst + (c.output_scanline + i) * ancho * 4; jpeg_read_scanlines(&c, f, 4); }
    jpeg_finish_decompress(&c); jpeg_destroy_decompress(&c); return 1;
}
typedef struct { char m[4]; u32 w, h, n, fps, hz, reg, son; } CabVid;
#define CR 1152      /* muestras por envío: múltiplo de 64 */
static struct { SceUID f, h1, h2; CabVid c; u8 *anillo; int ranuras; volatile int lleno, v, a, fin; volatile u32 son_hecho; int canal; u32 b[2][CR]; } ci;
/* Doblaje: el sonido de los otros idiomas está en un archivo aparte (vNN.sL), en IMA ADPCM estéreo. Se abre aquí y reemplaza al del video, cuadro por cuadro. */
static int cine_idioma = 4; static SceUID cd_f = -1; static s16 cd_p[2041][2]; static int cd_n, cd_i;
static void cine_bloque(const u8 *b)
{
    static const s16 PA[89] = { 7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767 };
    static const s8 IA[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };
    for (int c = 0; c < 2; c++) {
        int m = (s16)(b[c * 4] | b[c * 4 + 1] << 8), x = b[c * 4 + 2], o = 1; if (x > 88) x = 88; cd_p[0][c] = m;
        for (int g = 0; g < 255; g++) { const u8 *q = b + 8 + g * 8 + c * 4; for (int k = 0; k < 8; k++) { int n = q[k >> 1] >> (k & 1) * 4 & 15, s = PA[x], d = s >> 3; if (n & 4) d += s; if (n & 2) d += s >> 1; if (n & 1) d += s >> 2; m += n & 8 ? -d : d; if (m > 32767) m = 32767; if (m < -32768) m = -32768; x += IA[n & 7]; if (x < 0) x = 0; if (x > 88) x = 88; cd_p[o++][c] = m; } }
    }
    cd_n = 2041; cd_i = 0;
}
static void cine_dobla(s16 *d, int n)
{
    static u8 b[2048] __attribute__((aligned(64))); while (n) { if (cd_i >= cd_n) { if (cd_f < 0 || sceIoRead(cd_f, b, 2048) != 2048) { memset(d, 0, n * 4); return; } cine_bloque(b); } int m = cd_n - cd_i; if (m > n) m = n; memcpy(d, cd_p[cd_i], m * 4); d += m * 2; cd_i += m; n -= m; }
}
static u32 cine_sit[64], cine_sigue;      /* dónde empieza en el archivo cada cuadro del anillo; por dónde iba el sonido al saltar el video */
static int cine_lee(SceSize n, void *p)      /* cada registro va a su ranura: 64 bytes con el largo, el JPEG y su sonido */
{
    u32 po = 64; for (int i = 0; i < (int)ci.c.n && !ci.fin; i++) {
        while (!ci.fin && i - (ci.v < ci.a ? ci.v : ci.a) >= ci.ranuras) sceKernelDelayThread(4000);
        u8 *q = ci.anillo + i % ci.ranuras * ci.c.reg; if (ci.fin || sceIoRead(ci.f, q, 64) != 64) break; u32 l = *(u32 *)q + 63 & ~63; if (l + 64 + ci.c.son > ci.c.reg) break; cine_sit[i % ci.ranuras] = po; po += 64 + l + ci.c.son;
        if (sceIoRead(ci.f, q + 64, l + ci.c.son) != (int)(l + ci.c.son)) break; if (cd_f >= 0) cine_dobla((s16 *)(q + 64 + l), ci.c.son / 4); sceKernelDcacheWritebackRange(q, ci.c.reg); ci.lleno = i + 1; }
    return 0;
}
static int cine_suena(SceSize n, void *p)
{
    int i = 0, pos = 0, k = 0, tot = ci.c.son / 4;      /* cuadro y muestra dentro de él */
    while (!ci.fin && i < (int)ci.c.n) {
        u32 *d = ci.b[k]; int t = 0; while (t < CR) { while (i >= ci.lleno && i < (int)ci.c.n && !ci.fin) sceKernelDelayThread(2000); if (ci.fin || i >= (int)ci.c.n) { memset(d + t, 0, (CR - t) * 4); break; }
            u8 *q = ci.anillo + i % ci.ranuras * ci.c.reg; u32 *s = (u32 *)(q + 64 + (*(u32 *)q + 63 & ~63)); int m = tot - pos; if (m > CR - t) m = CR - t; memcpy(d + t, s + pos, m * 4); t += m; pos += m; if (pos == tot) { pos = 0; i++; ci.a = i; } }
        sceAudioOutputPannedBlocking(ci.canal, 0x8000, 0x8000, d); k ^= 1; ci.son_hecho += CR; }
    ci.a = 1 << 30; return 0;
}
#ifdef CINE_ME
static int cme;      /* 0 sin probar, 1 funciona, -1 no se puede: sigue la CPU */
static int cine_me(u8 *j, u32 n, u8 *dst, u8 *yuv, u32 tam)
{
    int info = 0, r = sceJpegGetOutputInfo(j, n, &info, 0); if (r > 0 && (u32)r <= tam) { r = sceJpegDecodeMJpegYCbCr(j, n, yuv, tam, 0); if (r >= 0) r = sceJpegCsc(dst, yuv, r, 512, info); } else if (r >= 0) r = -1;
    if (r < 0) { CINE_ANOTA("video por el segundo procesador: error %08x, sigue la CPU", (unsigned)r); cme = -1; } return r >= 0;
}
#endif
/* Con `cine_foto` puesto en 1 y si lo saltaron, deja ahí la última imagen (565, 512 de ancho) dentro de la memoria prestada: es el fondo del menú del título. */
static u16 *cine_foto;
/* Devuelve 1 si terminó, 2 si lo saltaron con Start o X, 0 si no se pudo abrir. */
static int cine(const char *ruta, u8 *mem, u32 tam)
{
    memset(&ci, 0, sizeof ci); ci.f = sceIoOpen(ruta, PSP_O_RDONLY, 0); if (ci.f < 0 || sceIoRead(ci.f, &ci.c, sizeof ci.c) != sizeof ci.c || memcmp(ci.c.m, "VID1", 4) || (ci.c.w != 448 && ci.c.w != 480) || ci.c.h != 272) { CINE_ANOTA("video %s: no se pudo abrir (%08x)", ruta, ci.f); if (ci.f >= 0) sceIoClose(ci.f); return 0; }
    sceIoLseek32(ci.f, 64, PSP_SEEK_SET); u8 *fin = mem + tam, *prin = (u8 *)((u32)mem + 63 & ~63); int marg = (480 - (int)ci.c.w) / 2 * 4; mem = (u8 *)((u32)mem + 63 & ~63); ci.c.reg = ci.c.reg + 63 & ~63;
    static u8 *cjm; cj_p = mem; mem += 192 * 1024; cj_f = mem; cjm = cj_p;
    u8 *yuv = 0; u32 tyuv = 0;
#ifdef CINE_ME
    yuv = mem; tyuv = 480 * 272 * 2; mem += tyuv + 63 & ~63; if (!cme) { int r = sceUtilityLoadAvModule(PSP_AV_MODULE_AVCODEC), s = r < 0 ? r : sceJpegInitMJpeg(); if (s >= 0) s = sceJpegCreateMJpeg(480, 272); cme = s >= 0 ? 1 : -1; CINE_ANOTA("video: modulo %08x, jpeg %08x", (unsigned)r, (unsigned)s); }
#endif
    ci.anillo = mem; ci.ranuras = (fin - mem) / (int)ci.c.reg; if (ci.ranuras > 60) ci.ranuras = 60; if (ci.ranuras < 4) { CINE_ANOTA("video %s: falta memoria (%d ranuras)", ruta, ci.ranuras); sceIoClose(ci.f); return 0; }
    cd_n = cd_i = 0; cd_f = -1; if (cine_idioma != 4) { char z[256]; int l = strlen(ruta); if (l > 4 && l < 250) { strcpy(z, ruta); snprintf(z + l - 3, 8, "s%d", cine_idioma); cd_f = sceIoOpen(z, PSP_O_RDONLY, 0); } }
    ci.canal = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, CR, PSP_AUDIO_FORMAT_STEREO); if (ci.canal < 0) ci.a = 1 << 30;
    u8 *vram = (u8 *)(0x44000000); int k = 0; memset(vram, 0, 0x110000); sceDisplayWaitVblankStart(); sceDisplaySetFrameBuf(vram, 512, PSP_DISPLAY_PIXEL_FORMAT_8888, PSP_DISPLAY_SETBUF_IMMEDIATE);
    ci.h1 = sceKernelCreateThread("cine_lee", cine_lee, 0x18, 0x1000, PSP_THREAD_ATTR_USER, 0); ci.h2 = ci.canal >= 0 ? sceKernelCreateThread("cine_suena", cine_suena, 0x10, 0x1000, PSP_THREAD_ATTR_USER, 0) : -1; sceKernelStartThread(ci.h1, 0, 0);
    int res = 1, saltos = 0, vistos = 0; u32 t0, peor = 0, suma = 0, ini = sceKernelGetSystemTimeLow(); while (ci.lleno < ci.ranuras * 3 / 4 && ci.lleno < (int)ci.c.n && sceKernelGetSystemTimeLow() - ini < 3000000) sceKernelDelayThread(5000);
    if (ci.h2 >= 0) sceKernelStartThread(ci.h2, 0, 0); t0 = sceKernelGetSystemTimeLow(); SceCtrlData p; sceCtrlPeekBufferPositive(&p, 1); u32 ant = p.Buttons; float us = 1e9f / ci.c.fps; int quieto = 0;
    /* `toca` es el cuadro que corresponde al sonido que ya salió por el parlante */
    while (ci.v < (int)ci.c.n) {
        sceCtrlPeekBufferPositive(&p, 1); u32 nue = p.Buttons & ~ant; ant = p.Buttons; if (nue & (PSP_CTRL_START | PSP_CTRL_CROSS)) { res = 2; break; }
#ifdef CINE_MAX      /* prueba: solo el comienzo */
        if (ci.v >= CINE_MAX) { res = 2; break; }
#endif
        if (ci.v >= ci.lleno) { if (++quieto > 1000) { CINE_ANOTA("video %s: la lectura se detuvo en %d", ruta, ci.v); break; } sceKernelDelayThread(3000); continue; } quieto = 0;
        int toca = ci.h2 >= 0 && ci.a < 1 << 30 ? (int)(((s32)ci.son_hecho - CR) / (int)(ci.c.son / 4)) : (int)((sceKernelGetSystemTimeLow() - t0) / us); if (toca >= (int)ci.c.n) toca = ci.c.n - 1;
        while (ci.v < toca - 1 && ci.v + 1 < ci.lleno) { ci.v++; saltos++; }
        u8 *q = ci.anillo + ci.v % ci.ranuras * ci.c.reg, *d = vram + (k ^ 1) * 0x88000 + marg; u32 a = sceKernelGetSystemTimeLow(); int ok = 0;
#ifdef CINE_ME
        if (cme > 0) ok = cine_me(q + 64, *(u32 *)q, d, yuv, tyuv);
#endif
        if (!ok) { cj_p = cjm; ok = cine_cpu(q + 64, *(u32 *)q, d, 512); } a = sceKernelGetSystemTimeLow() - a; suma += a; if (a > peor) peor = a; vistos++;
        for (int e = 0; e < 400; e++) { toca = ci.h2 >= 0 && ci.a < 1 << 30 ? (int)(((s32)ci.son_hecho - CR) / (int)(ci.c.son / 4)) : (int)((sceKernelGetSystemTimeLow() - t0) / us); if (toca >= ci.v) break; sceKernelDelayThread(1000); }
        sceDisplaySetFrameBuf(vram + (k ^ 1) * 0x88000, 512, PSP_DISPLAY_PIXEL_FORMAT_8888, PSP_DISPLAY_SETBUF_NEXTFRAME); sceDisplayWaitVblankStart(); if (ok) k ^= 1; ci.v++; }
    cine_sigue = res == 2 && ci.a < ci.lleno ? cine_sit[ci.a % ci.ranuras] : 0;
    ci.v = 1 << 30; ci.fin = 1; sceKernelWaitThreadEnd(ci.h1, 0); sceKernelDeleteThread(ci.h1); if (ci.h2 >= 0) { sceKernelWaitThreadEnd(ci.h2, 0); sceKernelDeleteThread(ci.h2); } if (ci.canal >= 0) { while (sceAudioGetChannelRestLen(ci.canal) > 0) sceKernelDelayThread(2000); sceAudioChRelease(ci.canal); } sceIoClose(ci.f); if (cd_f >= 0) sceIoClose(cd_f);
    if (cine_foto) { cine_foto = 0; if (res == 2) { const u32 *o = (u32 *)(vram + k * 0x88000); cine_foto = (u16 *)prin; for (int i = 0; i < 512 * 272; i++) { u32 c = o[i]; cine_foto[i] = (c >> 3 & 31) | (c >> 10 & 63) << 5 | (c >> 19 & 31) << 11; } } }
    memset(vram, 0, 0x110000); CINE_ANOTA("video %s: %d cuadros vistos, %d saltados, abrir un cuadro %.1f ms, peor %.1f%s", ruta, vistos, saltos, vistos ? suma / 1000.f / vistos : 0, peor / 1000.f, res == 2 ? ", lo saltaron" : ""); return res;
}
