/* Sombras pintadas en el terreno (plantas, arcos, árboles): mallas pegadas al suelo con una textura que solo lleva transparencia y paleta negra.
 * Las traen Veldin, Novalis, Aridia y Pokitaru. En la PS2: 0x1fc9f8 (estado), 0x1fe688 (se desvanecen en 16 metros pasado su alcance) y 0x1fe03c (tiras).
 * Cada una: esfera, alcance; su ficha: alfa, cuántas tiras, textura; cada tira: cuántos puntos, posiciones (1/1024) y textura (1/1024) de 16 bits con 0x8000 de más. */
#ifndef MA_COL
#define MA_COL 0      /* prueba: 0xFF las pinta de rojo */
#endif
#define MA_MAX 8
static struct { const float *e; const void *tex; short tam, alfa, ti, nt; } ma[MA_MAX]; static int nma = -1; static short *ma_v; static struct { int i, n; } ma_t[128]; static u32 ma_pal[256] __attribute__((aligned(16)));
#define MA_FUERA(a) ((a) - l >= MA_TAM)
#define MP(a) (log_ma + ((a) - l))
#define M32(a) (*(u32 *)MP(a))
static void ma_lee(void)
{
    nma = 0; u32 n = R32(0x15f538), l = R32(0x15f53c), x = R32(0x15f540); if (!n || n > MA_MAX || MA_FUERA(x)) { anota("sombras del terreno: %d", (int)n); return; } int pu = 0, nt = 0;
    for (int paso = 0; paso < 2; paso++) {
        if (paso && !(ma_v = memalign(16, pu * 10))) { anota("sombras del terreno: sin memoria para %d puntos", pu); return; } pu = nt = 0;
        for (u32 i = 0; i < n; i++) {
            u32 f = M32(x + i * 4); if (MA_FUERA(f) || f & 15) { anota("sombra del terreno %d: ficha %08x", (int)i, (unsigned)f); return; } u32 tx = M32(f + 4), p = f + 16; int k = *(u16 *)MP(f + 2), i0 = nt; if (tx <= f || tx - l > MA_TAM - 1100 || M32(tx) != M32(tx + 4) || M32(tx) - 3 > 5) { anota("sombra del terreno %d: datos raros", (int)i); return; }
            for (; k > 0; k--) {
                int c = M32(p); if (c < 3 || c > 600 || nt >= 128 || p + c * 10 > tx) { anota("sombra del terreno %d: tira rara", (int)i); return; } const u16 *q = (u16 *)MP(p + 4), *t = (u16 *)MP((p + 4 + c * 6 + 15) & ~15);
                if (paso) { short *v = ma_v + pu * 5; for (int j = 0; j < c; j++, v += 5) { v[0] = t[j * 2] ^ 0x8000; v[1] = t[j * 2 + 1] ^ 0x8000; for (int m = 0; m < 3; m++) v[2 + m] = q[j * 3 + m] ^ 0x8000; } ma_t[nt].i = pu * 5; ma_t[nt].n = c; }
                nt++; pu += c; p = (((p + 4 + c * 6 + 15) & ~15) + c * 4 + 15) & ~15;
            }
            if (paso) { ma[i].e = (float *)MP(l + i * 32); ma[i].tex = MP(tx + 16); ma[i].tam = 1 << M32(tx); ma[i].alfa = *(u16 *)MP(f); ma[i].ti = i0; ma[i].nt = nt - i0; sceKernelDcacheWritebackRange(ma[i].tex, ma[i].tam * ma[i].tam); }
        }
    }
    for (int i = 0; i < 256; i++) ma_pal[i] = (u32)i << 24 | MA_COL; sceKernelDcacheWritebackRange(ma_pal, 1024); sceKernelDcacheWritebackRange(ma_v, pu * 10); nma = n; anota("sombras del terreno: %d, %d tiras, %d puntos", nma, nt, pu);
}
static void manchas(void)
{
    if (nma < 0) ma_lee(); int ya = 0;
    for (int i = 0; i < nma; i++) {
        const float *e = ma[i].e; float d = hondo(e), al = (e[4] + 16 - d) * (1 / 16.f); if (!ma[i].alfa || al <= 0 || entra(e, 1e4f) < 0) continue; if (al > 1) al = 1; u32 a = ma[i].alfa * 2 * al; if (!a) continue; if (a > 255) a = 255;
        if (!ya) { ya = 1; sceGuDisable(GU_FOG); sceGuDisable(GU_LIGHTING); sceGuDisable(GU_CULL_FACE); sceGuDisable(GU_ALPHA_TEST); sceGuDisable(GU_FRAGMENT_2X); sceGuDepthMask(1); tramado(0); sceGuEnable(GU_BLEND); sceGuEnable(GU_TEXTURE_2D); sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
            sceGuClutMode(GU_PSM_8888, 0, 255, 0); sceGuClutLoad(32, ma_pal); sceGuTexMode(GU_PSM_T8, 0, 0, 0); sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA); sceGuTexFilter(GU_LINEAR, GU_LINEAR); sceGuTexWrap(GU_CLAMP, GU_CLAMP); sceGuTexOffset(0, 0); }
        /* un pelo más cerca de la cámara (la PS2 le resta 0,04 a la profundidad): achicar hacia el ojo no cambia su lugar en la pantalla */
        float s = 1 - .04f / (d > 4 ? d : 4), M[12] = { 32 * s, 0, 0, 0, 32 * s, 0, 0, 0, 32 * s, ojo[0] + (e[0] - ojo[0]) * s, ojo[1] + (e[1] - ojo[1]) * s, ojo[2] + (e[2] - ojo[2]) * s }; sceGuTexImage(0, ma[i].tam, ma[i].tam, ma[i].tam, ma[i].tex); sceGuColor(a << 24 | MA_COL);
        /* el GE descarta enteros los triángulos que pasan detrás de la cámara: si la esfera cruza un borde, sus tiras se miran y se recortan */
        float b[5]; re_fuera(e, b); int corta = 0; for (int p = 0; p < 5; p++) { float l = e[3] * (p ? 4.2f : 1.05f); if (b[p] < l) corta = 1; } int mod = 0;
        for (int t = ma[i].ti; t < ma[i].ti + ma[i].nt; t++) {
            const short *q = ma_v + ma_t[t].i; int n = ma_t[t].n;
            if (corta) {
                static VTira w[600]; const float K = 1 / 1024.f; for (int j = 0; j < n; j++) { const short *z = q + j * 5; w[j] = (VTira){ .u = z[0] * K, .v = z[1] * K, .c = a << 24 | MA_COL, .x = M[9] + z[2] * K * s, .y = M[10] + z[3] * K * s, .z = M[11] + z[4] * K * s }; }
                if (mod != 2) { static const float ID[12] = { 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0 }; modelo(ID); sceGuTexScale(1, 1); mod = 2; } if (re_tira(w, n, 0, n, 0)) continue;
            }
            if (mod != 1) { modelo(M); sceGuTexScale(32, 32); mod = 1; sceGuColor(a << 24 | MA_COL); }
            sceGuDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_3D, n, 0, q);
        }
    }
    if (!ya) return; static const float ID[12] = { 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0 }; modelo(ID); sceGuTexScale(1, 1);
    sceGuColor(0xFFFFFFFF); sceGuDepthMask(0); sceGuTexWrap(GU_REPEAT, GU_REPEAT); sceGuTexFilter(GU_LINEAR_MIPMAP_NEAREST, GU_LINEAR); sceGuEnable(GU_FOG); tramado(1); ult_tex = -1;
}
