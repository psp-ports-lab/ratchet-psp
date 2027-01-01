/* El cielo como lo arma el juego: cada planeta tiene su función (draw_level_sky), que gira capas enteras alrededor de la cámara y pone estrellas y chispas entre una y otra.
 * log_cielo (logica.h) la corre y deja anotado qué capa va, con qué giro y dónde van las estrellas; aquí se dibuja en ese orden. Sin esa lista (título, explorador) van las capas quietas. */
#define CAPAS_MAX 12
typedef struct { int capa; float m[9]; } CapaC;      /* capa -1: las estrellas */
CapaC dib_capa[CAPAS_MAX]; int dib_ncapa; const u8 *dib_estrella; int dib_nestrella;
int dib_capas(void) { return C ? C->nciel : 0; }
typedef struct { float u, v; u32 c; float x, y, z; } VC;
/* 32 bytes cada una: +2 textura, +4 color, +8 giro, +16 lugar, +28 tamaño. El microcódigo pone las esquinas en +-(cos, sen) y +-(-sen, cos): el tamaño es media diagonal. */
static void estrellas(const u16 *tx)
{
    const float (*v)[4] = mv.m; float de[3] = { v[0][0], v[1][0], v[2][0] }, ar[3] = { v[0][1], v[1][1], v[2][1] }, ha[3] = { -v[0][2], -v[1][2], -v[2][2] }; int puesto = 0;
    static u8 ve[256]; int nv[4] = { 0 }; if (dib_nestrella > 256) dib_nestrella = 256;      /* solo las que caen en la pantalla */
    for (int i = 0; i < dib_nestrella; i++) {
        const u8 *e = dib_estrella + i * 32; const float *p = (const float *)(e + 16); float h = p[0] * ha[0] + p[1] * ha[1] + p[2] * ha[2], x = p[0] * de[0] + p[1] * de[1] + p[2] * de[2], y = p[0] * ar[0] + p[1] * ar[1] + p[2] * ar[2];
        ve[i] = e[2] < 4 && h > 5 && fabsf(x) < h * TX + 1 && fabsf(y) < h * TY + 1; nv[e[2] & 3] += ve[i];
    }
    for (int t = 0; t < 4; t++) {
        int n = nv[t]; if (tx[t] == 0xFFFF) continue;
        if (!n) continue; VC *q = sceGuGetMemory(n * 6 * sizeof *q), *w = q; if (!q) break;
        for (int i = 0; i < dib_nestrella; i++) {
            const u8 *e = dib_estrella + i * 32; const float *p = (const float *)(e + 16); if (e[2] != t || !ve[i]) continue;
            float g = *(const float *)(e + 8), r = *(const float *)(e + 28), c = cosf(g) * r, s = sinf(g) * r; u32 o = *(const u32 *)(e + 4), a = (o >> 24) * 2; o = (o & 0xFFFFFF) | (a > 255 ? 255 : a) << 24; VC k[4];
            static const float E[4][4] = { { 1, 0, 0, 0 }, { 0, 1, 1, 0 }, { 0, -1, 0, 1 }, { -1, 0, 1, 1 } };      /* esquina: (c, s), (-s, c) y su textura */
            for (int j = 0; j < 4; j++) { float x = E[j][0] * c - E[j][1] * s, y = E[j][0] * s + E[j][1] * c; k[j] = (VC){ E[j][2], E[j][3], o, p[0] + de[0] * x + ar[0] * y, p[1] + de[1] * x + ar[1] * y, p[2] + de[2] * x + ar[2] * y }; }
            *w++ = k[0]; *w++ = k[1]; *w++ = k[2]; *w++ = k[2]; *w++ = k[1]; *w++ = k[3];
        }
        if (!puesto) { puesto = 1; static const float ID[12] = { 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0 }; modelo(ID); sceGuDisable(GU_ALPHA_TEST); sceGuDisable(GU_CULL_FACE); sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_FIX, 0, 0xFFFFFF); sceGuEnable(GU_TEXTURE_2D); sceGuEnable(GU_FRAGMENT_2X); sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA); sceGuTexScale(1, 1); sceGuTexOffset(0, 0); sceGuTexFilter(GU_LINEAR, GU_LINEAR); sceGuTexWrap(GU_CLAMP, GU_CLAMP); }
        Tex *z = &T[tx[t]]; sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0); sceGuClutLoad(32, PALETA(tx[t])); sceGuTexMode(GU_PSM_T8, 0, 0, 1); sceGuTexImage(0, z->w, z->h, z->bw[0], PIX(tx[t], 0)); sceGuDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, n * 6, 0, q);
    }
    if (puesto) { sceGuDisable(GU_FRAGMENT_2X); sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0); sceGuTexFilter(GU_LINEAR_MIPMAP_NEAREST, GU_LINEAR); sceGuTexWrap(GU_REPEAT, GU_REPEAT); }
}
static void cielo_juego(void)
{
    if (!dib_ncapa) { cielo(); return; }
    M4 v = mv; v.m[3][0] = v.m[3][1] = v.m[3][2] = 0; sceGuSetMatrix(GU_VIEW, (ScePspFMatrix4 *)&v); sceGuDepthMask(1); if (cielo_tarde) sceGuDepthRange(0, 0); else sceGuDisable(GU_DEPTH_TEST); sceGuDisable(GU_FOG); sceGuEnable(GU_BLEND); const u16 *c = (const u16 *)(B + C->cielo);
    for (int i = 0; i < dib_ncapa; i++) {
        const CapaC *q = dib_capa + i; if (q->capa < 0) { estrellas(c + C->nciel); continue; } if (q->capa >= (int)C->nciel || c[q->capa] == 0xFFFF) continue;
        int k = c[q->capa]; Malla *m = &M[k]; float s = m->esc * 8, a[12] = { 0 }; for (int j = 0; j < 9; j++) a[j] = q->m[j] * s; modelo(a); sceGuCallList(sub[k]); USA(k); n_vert += m->nv; n_obj++;
    }
    sceGuDepthMask(0); if (cielo_tarde) sceGuDepthRange(65535, 0); else sceGuEnable(GU_DEPTH_TEST); sceGuEnable(GU_FOG); sceGuSetMatrix(GU_VIEW, (ScePspFMatrix4 *)&mv);
}
