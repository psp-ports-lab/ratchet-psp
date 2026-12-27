/* Agua de los planetas. Se incluye dos veces: en logica.h (AGUA_LOGICA), donde la lógica pide dibujar, y en efectos.h, donde se dibuja.
 * Las direcciones de cada nivel están en nivel_N.h (las pone work/agua.py): AG_ESTANQUE, AG_CAPAS y AG_MAR son las funciones que se sustituyen. */
#define SUSTC_(a) sust_##a
#define SUSTC(a) SUSTC_(a)
#if defined AG_ESTANQUE || defined AG_CAPAS
#include "nivel_1_agua.h"
#elif defined AGUA_LOGICA
static void ag_inicia(void) {}
#else
static void agua(void) {}
#endif
#ifdef AG_MAR
/* Mar: una cuadrícula de celdas de 7 x 7 cuadros con una textura de 64 x 64 que cambia, colores por vértice y su propia niebla */
typedef struct { u32 g; float esc; } Mar;
#ifdef AGUA_LOGICA
Mar ag_mar[10]; int ag_nmar;
u32 SUSTC(AG_MAR)(u32 g_) { if (ag_nmar < 10 && g_ - 0x100000 < 0x1f00000) { ag_mar[ag_nmar].g = g_; ag_mar[ag_nmar++].esc = EF(AG_MAR_UV + 16) * (-1 / 3.f); } return 0; }
#else
extern Mar ag_mar[]; extern int ag_nmar;
#ifndef AG_CELDAS
#define AG_CELDAS 64      /* celdas con mar que caben, entre todas las cuadrículas del nivel */
#endif
/* Los vértices de una celda no cambian: son los mismos en todas salvo el color. La posición y el tamaño van en la matriz. 1 KB por celda. */
typedef struct { s16 u, v; u32 c; s16 x, y, z, w; } VMar;
static VMar mar_v[AG_CELDAS * 64] __attribute__((aligned(16))); static u16 mar_i[7 * 18] __attribute__((aligned(16))), mar_t[64 * 64] __attribute__((aligned(16))); int dib_mar;
static struct { u32 g; u16 de, n; } mar_g[12]; static int mar_ng, mar_nc;
#define U_ 4096
static int mar_arma(u32 g)
{
    for (int i = 0; i < mar_ng; i++) if (mar_g[i].g == g) return i;
    if (mar_ng == 12) return -1; int nx = *(u16 *)&R8(g + 0x18) / 7, ny = *(u16 *)&R8(g + 0x1a) / 7; u32 co = R32(g + 0x34), ms = R32(g + 0x38); VMar *v = mar_v + mar_nc * 64; mar_g[mar_ng].g = g; mar_g[mar_ng].de = mar_nc;
    for (int k = 0; k < nx * ny; k++) { if (!R8(ms + k)) continue; if (mar_nc >= AG_CELDAS) { anota("mar: no caben las celdas"); break; } mar_nc++;
        for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++, v++) {
            u32 a = R32(co + k * 512 + 16 + ((r < 7 ? r : 6) * 18 + c * 2 + (r == 7)) * 4), o = 0xFF000000; for (int b = 0; b < 24; b += 8) { u32 x = (a >> b & 255) * 2; o |= (x > 255 ? 255 : x) << b; }
            v->u = v->x = c * U_; v->v = v->y = r * U_; v->z = 0; v->c = o; } }
    mar_g[mar_ng].n = mar_nc - mar_g[mar_ng].de; u16 *i = mar_i; for (int r = 0; r < 7; r++) { *i++ = r * 8; for (int c = 0; c < 8; c++) *i++ = r * 8 + c, *i++ = r * 8 + 8 + c; *i++ = r * 8 + 15; }
    sceKernelDcacheWritebackRange(mar_v, sizeof mar_v); sceKernelDcacheWritebackRange(mar_i, sizeof mar_i); return mar_ng++;
}
/* mezcla dos cuadros de la animación en una textura de 16 bits, que entra entera en la caché de la gráfica */
static int mar_textura(u32 g)
{
    static u32 antes, gx; u32 t = sceKernelGetSystemTimeLow(); if (gx == g && t - antes < 60000) return 1;
    int n = R8(g + 0x3e), tk = R8(g + 0x33), p = *(u16 *)&R8(g + 0x3c); if (!n || !tk) return 0; float f = t * (60 / 1e6f) / tk; int e = f, m = (f - e) * 32; int A = nep + p + e % n, B = nep + p + (e + 1) % n;
    if (A >= nep + nee || B >= nep + nee || te[A].w != 64 || te[A].h != 64 || te[B].w != 64 || te[B].h != 64) { static int av; if (!av++) anota("mar: falta la textura %d (%d de %d)", p, A, nep + nee); return 0; }
    static u16 pa[256], pb[256]; const u32 *qa = (u32 *)(ef + te[A].pal), *qb = (u32 *)(ef + te[B].pal); const u8 *a = ef + te[A].img, *b = ef + te[B].img; antes = t; gx = g;
    for (int i = 0; i < 256; i++) { u32 c = qa[i], d = qb[i]; pa[i] = (c >> 3 & 31) | (c >> 10 & 63) << 5 | (c >> 19 & 31) << 11; pb[i] = (d >> 3 & 31) | (d >> 10 & 63) << 5 | (d >> 19 & 31) << 11; }
    for (int s = 0; s < 4096; s++) {      /* las de 8 bits van en bloques de 16 x 8 y las de 16 bits en bloques de 8 x 8 */
        u32 x = pa[a[s]], y = pb[b[s]]; x = (x | x << 16) & 0x07E0F81F; y = (y | y << 16) & 0x07E0F81F; x = ((x * (32 - m) + y * m) >> 5) & 0x07E0F81F;
        mar_t[(s & ~127) + ((s & 8) << 3) + ((s & 0x70) >> 1) + (s & 7)] = x | x >> 16;
    }
    sceKernelDcacheWritebackRange(mar_t, sizeof mar_t); return 1;
}
/* Recorte del mar. Cinco planos: por delante de la cámara y a menos de 4 veces la profundidad hacia cada lado (lo visible llega a menos de 1). */
static float mar_p[12][5];
static int mar_fuera(float x, float y, float z, const float *f, float *b)
{
    float l = 1 / sqrtf(f[0] * f[0] + f[1] * f[1] + 1e-6f), rx = f[1] * l, ry = -f[0] * l, h = x * f[0] + y * f[1] + z * f[2], s = x * rx + y * ry, v = x * ry * f[2] - y * rx * f[2] + z * (rx * f[1] - ry * f[0]); int m = 0;
    b[0] = h - .3f; b[1] = 4 * h - s; b[2] = 4 * h + s; b[3] = 4 * h - v; b[4] = 4 * h + v; for (int i = 0; i < 5; i++) if (b[i] < 0) m |= 1 << i; return m;
}
static int mar_corta(const VMar *a, float (*B)[5], int planos)
{
    static const u8 de[4] = { 0, 1, 9, 8 }; static float t[2][12][10]; int n = 4, k = 0;
    for (int i = 0; i < 4; i++) { const VMar *q = a + de[i]; float *o = t[0][i]; o[0] = q->x; o[1] = q->y; o[2] = q->c & 255; o[3] = q->c >> 8 & 255; o[4] = q->c >> 16 & 255; memcpy(o + 5, B[i], 20); }
    for (int p = 5; p < 10; p++) { if (!(planos >> (p - 5) & 1)) continue; int m = 0; for (int i = 0; i < n; i++) { const float *u = t[k][i], *w = t[k][i + 1 < n ? i + 1 : 0];
            if (u[p] >= 0) memcpy(t[!k][m++], u, 40); if ((u[p] < 0) != (w[p] < 0)) { float g = u[p] / (u[p] - w[p]); for (int j = 0; j < 10; j++) t[!k][m][j] = u[j] + (w[j] - u[j]) * g; m++; } } n = m; k = !k; if (n < 3) return 0; }
    for (int i = 0; i < n; i++) memcpy(mar_p[i], t[k][i], 20); return n;
}
static void mar(void)
{
    dib_mar = 0; const float *oj = RF(AG_OJO), *fr = RF(AG_FRENTE); int puesto = 0; u32 pt = 0;
    for (int q = 0; q < ag_nmar; q++) {
        u32 g = ag_mar[q].g; int id = mar_arma(g); if (id < 0) continue; if (!puesto || R32(g + 0x3c) != pt) { if (!mar_textura(g)) continue; pt = R32(g + 0x3c); }
        const float *o = RF(g), *P = RF(g + 0x10), *N = RF(g + 0x20); int nx = *(u16 *)&R8(g + 0x18) / 7, ny = *(u16 *)&R8(g + 0x1a) / 7, al = R8(g + 0x3f) * 2; u32 ms = R32(g + 0x38); if (al > 255 || !al) al = 255;
        sceGuFog(N[0] / 1024, N[1] / 1024, 0xFF000000 | (R32(g + 0x30) & 0xFFFFFF)); sceGuEnable(GU_FOG); sceGuDisable(GU_ALPHA_TEST); sceGuEnable(GU_TEXTURE_2D); sceGuDepthMask(al < 192); sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGB); puesto = 1;
        if (al < 255) { sceGuEnable(GU_BLEND); u32 k = al * 0x10101; sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, k, 0xFFFFFF - k); } else sceGuDisable(GU_BLEND);
        float e = ag_mar[q].esc * (6 / 7.f) * (32768 / U_); sceGuTexMode(GU_PSM_5650, 0, 0, 1); sceGuTexImage(0, 64, 64, 64, mar_t); sceGuTexFilter(GU_LINEAR, GU_LINEAR); sceGuTexWrap(GU_REPEAT, GU_REPEAT); sceGuTexScale(e, e); sceGuTexOffset(0, 0);
        const int F = GU_INDEX_16BIT | GU_TEXTURE_16BIT | GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_3D; float ez = oj[2] - o[2], rad = 3.5f * sqrtf(P[0] * P[0] + P[1] * P[1]), cerca = 3 * P[0] + 4; VMar *v = mar_v + mar_g[id].de * 64, *fin = v + mar_g[id].n * 64;
        for (int k = 0; k < nx * ny && v < fin; k++) {
            if (!R8(ms + k)) continue; VMar *es = v; v += 64; float x0 = o[0] + k % nx * 7 * P[0], y0 = o[1] + k / nx * 7 * P[1], ex = oj[0] - x0, ey = oj[1] - y0, cx = 3.5f * P[0] - ex, cy = 3.5f * P[1] - ey, d = cx * fr[0] + cy * fr[1] - ez * fr[2]; if (cx * cx + cy * cy + ez * ez > o[3] || d < -rad) continue;
            float M[12] = { P[0] * (32768 / U_), 0, 0, 0, P[1] * (32768 / U_), 0, 0, 0, 1, x0, y0, o[2] }; modelo(M); dib_mar++;
            if (fabsf(cx) > 3.5f * P[0] + cerca || fabsf(cy) > 3.5f * P[1] + cerca) { sceGuDrawArray(GU_TRIANGLE_STRIP, F, 7 * 18, mar_i, es); continue; }
            /* celda cercana: la PSP descarta entero el cuadro que se sale mucho de la pantalla o pasa por detrás de la cámara, así que esos se recortan aquí */
            u16 *ix = sceGuGetMemory(49 * 6 * 2), *x = ix; for (int r = 0; r < 7; r++) for (int c = 0; c < 7; c++) { int z = r * 8 + c;
                float B[4][5]; int todos = 31, alguno = 0; for (int i = 0; i < 4; i++) { int m = mar_fuera((c + (i == 1 || i == 2)) * P[0] - ex, (r + (i > 1)) * P[1] - ey, -ez, fr, B[i]); todos &= m; alguno |= m; }
                if (todos) continue; if (!alguno) { *x++ = z; *x++ = z + 1; *x++ = z + 8; *x++ = z + 1; *x++ = z + 9; *x++ = z + 8; continue; }
                int n = mar_corta(es + z, B, alguno); if (n < 3) continue; VMar *w = sceGuGetMemory(n * sizeof *w); for (int i = 0; i < n; i++) { const float *a = mar_p[i]; w[i] = (VMar){ .u = a[0], .v = a[1], .x = a[0], .y = a[1], .z = 0, .c = 0xFF000000 | (u32)a[4] << 16 | (u32)a[3] << 8 | (u32)a[2] }; }
                sceGuDrawArray(GU_TRIANGLE_FAN, GU_TEXTURE_16BIT | GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_3D, n, 0, w); }
            if (x > ix) sceGuDrawArray(GU_TRIANGLES, F, x - ix, ix, es);
        }
    }
    if (puesto) { sceGuTexScale(1, 1); sceGuDisable(GU_FOG); sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0); sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA); sceGuDepthMask(0); dib_pon_niebla(); }
}
#endif
#endif
