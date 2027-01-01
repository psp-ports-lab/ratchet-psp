/* Las luces de punto (explosiones, faroles, rayos) también alumbran el terreno y los objetos fijos. La PS2 las suma a los colores de cada punto al dibujar; aquí
 * esos colores van en listas fijas, así que las piezas que la luz toca se dibujan otra vez encima: cada punto de la pantalla se multiplica por (1 + luz). La mancha
 * redonda es una textura puesta desde arriba con la matriz de textura del GE, a partir de la posición. Las piezas se buscan al aparecer la luz y cuando se mueve. */
#define LZ_PIEZAS 64
int dib_luces = 1, dib_luz_n, dib_luz_p; static struct { float p[3], r, dv; u16 q[LZ_PIEZAS]; int n; } lz[8]; static u8 lz_im[32 * 32] __attribute__((aligned(64)));
static float lz_claro(int m)      /* qué tan claros son los colores de un modelo: de eso depende cuánto pesa la luz */
{
    const Malla *q = &M[m]; if (!q->np) return 1; const Parte *p = (const Parte *)(B + q->partes); u32 s = 0, n = 0; for (u32 i = 0; i < p->nv; i += 1 + p->nv / 16, n++) { u32 c = *(const u16 *)(B + p->v + i * 12 + 4); s += (c & 31) * 2 + (c >> 5 & 63) + (c >> 11) * 2; }
    return n ? s / (n * 189.f) : 1;
}
static void lz_busca(int k, const float *p, float R)
{
    u32 n01 = C->nin[0] + C->nin[1]; float d2[LZ_PIEZAS], cl = 0; int n = 0; memcpy(lz[k].p, p, 12); lz[k].r = R; R += 1;
    for (u32 i = 0; i < n01; i++) {
        const float *e = ew.esf[i]; float a = e[0] - p[0], b = e[1] - p[1], c = e[2] - p[2], s = a * a + b * b + c * c, t = R * .9f + e[3]; if (s > t * t) continue;
        s = sqrtf(s) - e[3]; if (n == LZ_PIEZAS && s >= d2[n - 1]) continue; int j = n < LZ_PIEZAS ? n++ : n - 1; for (; j && d2[j - 1] > s; j--) d2[j] = d2[j - 1], lz[k].q[j] = lz[k].q[j - 1]; d2[j] = s; lz[k].q[j] = i;
    }
    for (int i = 0; i < n; i++) cl += lz_claro(I[lz[k].q[i]].m[0]); cl = n ? cl / n : 1; lz[k].dv = 1 / (cl < .2f ? .2f : cl); lz[k].n = n;
}
static void luces_suelo(void)
{
#ifdef PRUEBALUZ      /* prueba: una luz fija delante del héroe, unas imágenes sí y otras no */
    { static int pl; float *q = (float *)RF(LUCES) + 256 + 7 * 8; const float *h = RF(R32(0x1414d0) + 0x10); dib_luces = pl++ / 250 & 1; q[0] = 1; q[1] = .6f; q[2] = .25f; q[4] = h[0] + fx[0] * 4; q[5] = h[1] + fx[1] * 4; q[6] = h[2] + 1; q[7] = 8; }
#endif
    dib_luz_n = dib_luz_p = 0; if (!dib_luces) return; int puesto = 0; const u32 n0 = C->nin[0]; float det = dib_det < 0 ? 0 : dib_det > 1 ? 1 : dib_det;
    /* Primero las cercanas: el total de piezas tiene un tope, y es menor cuando el GE no llega (dib_det baja). */
    int or_[8], tope = 60 + 160 * det; float lej[8]; for (int k = 0; k < 8; k++) { const float *p = RF(LUCES) + 260 + k * 8; float a = p[0] - ojo[0], b = p[1] - ojo[1], c = p[2] - ojo[2], s = a * a + b * b + c * c; int j = k; for (; j && lej[j - 1] > s; j--) lej[j] = lej[j - 1], or_[j] = or_[j - 1]; lej[j] = s; or_[j] = k; }
    for (int v = 0; v < 8; v++) {
        const int k = or_[v]; if (dib_luz_p >= tope) break;
        const float *q = RF(LUCES) + 256 + k * 8, *p = q + 4; float R = q[7]; if (!(R > .1f) || R > 60 || (!p[0] && !p[1]) || q[0] + q[1] + q[2] < .05f) { lz[k].r = 0; continue; }
        float a = p[0] - ojo[0], b = p[1] - ojo[1], c = p[2] - ojo[2], z = a * fx[0] + b * fx[1] + c * fx[2], f = (70 - z) / 20; if (z < -R || f <= 0) continue; if (f > 1) f = 1;
        if (fabsf(a * fr[0] + b * fr[1] + c * fr[2]) * cx - z * sx > R || fabsf(a * fu[0] + b * fu[1] + c * fu[2]) * cy_ - z * sy_ > R) continue;
        a = p[0] - lz[k].p[0]; b = p[1] - lz[k].p[1]; c = p[2] - lz[k].p[2]; if (a * a + b * b + c * c > 1 || fabsf(R - lz[k].r) > 1 || !lz[k].r) lz_busca(k, p, R);
        if (!lz[k].n) continue; dib_luz_n++;
        if (!puesto) {
            if (!lz_im[16 * 32 + 16]) { for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) { float s = 1 - sqrtf((x - 15.5f) * (x - 15.5f) + (y - 15.5f) * (y - 15.5f)) / 15; lz_im[y * 32 + x] = s > 0 ? s * 255 : 0; } sceKernelDcacheWritebackRange(lz_im, sizeof lz_im); }
            puesto = 1; sceGuDisable(GU_FOG); sceGuDisable(GU_ALPHA_TEST); sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, 0, GU_FIX, 0, 0xFFFFFF); sceGuEnable(GU_TEXTURE_2D); sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB); sceGuTexFilter(GU_LINEAR, GU_LINEAR); sceGuTexWrap(GU_CLAMP, GU_CLAMP); sceGuDepthMask(1);
            sceGuTexMapMode(GU_TEXTURE_MATRIX, 0, 0); sceGuTexProjMapMode(GU_POSITION); sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0);
        }
        u32 *pal = (u32 *)(((u32)sceGuGetMemory(256 * 4 + 64) + 63) & ~63u); float e = 255 * f * lz[k].dv; int g[3]; for (int i = 0; i < 3; i++) g[i] = q[i] > 0 ? q[i] * e : 0;
        for (int i = 0; i < 256; i++) { u32 v = 0xFF000000; for (int j = 0; j < 3; j++) { u32 x = g[j] * i >> 8; v |= (x > 255 ? 255 : x) << j * 8; } pal[i] = v; }
        sceGuClutLoad(32, pal); sceGuTexMode(GU_PSM_T8, 0, 0, 0); sceGuTexImage(0, 32, 32, 32, lz_im);
        for (int i = 0; i < lz[k].n && dib_luz_p < tope; i++) {
            const Inst *o = I + lz[k].q[i]; const float *s = o->e; float x = s[0] - ojo[0], y = s[1] - ojo[1], w = s[2] - ojo[2], d = x * fx[0] + y * fx[1] + w * fx[2]; if (d < -s[3] || d - s[3] > o->dist) continue;
            if (fabsf(x * fr[0] + y * fr[1]) * cx - d * sx > s[3] || fabsf(x * fu[0] + y * fu[1] + w * fu[2]) * cy_ - d * sy_ > s[3]) continue;
            float c0 = o->corte[0], c1 = o->corte[1], t = (c1 - c0) * det; c0 += t; if (lz[k].q[i] < n0) c1 = 1e9f; else c1 += t; int m = o->m[d < c0 ? 0 : d < c1 ? 1 : 2]; if (!M[m].np) continue;
            const float *A = o->mat; float h = .5f / R; M4 T_ = {{{A[0] * h, A[1] * h, 0, 0}, {A[3] * h, A[4] * h, 0, 0}, {A[6] * h, A[7] * h, 0, 0}, {(A[9] - p[0]) * h + .5f, (A[10] - p[1]) * h + .5f, 1, 0}}};
            sceGuSetMatrix(GU_TEXTURE, (ScePspFMatrix4 *)&T_); sceGuCallList(lmat[lz[k].q[i]]); const Parte *P = (const Parte *)(B + M[m].partes);
            for (int j = 0; j < M[m].np; j++, P++) if (P->tex == 0xFFFF || !T[P->tex].alfa) sceGuCallList(geo[p0[m] + j]), dib_luz_p++;
        }
    }
    if (!puesto) return;
    sceGuTexMapMode(GU_TEXTURE_COORDS, 0, 0); sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0); sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA); sceGuTexFilter(GU_LINEAR_MIPMAP_NEAREST, GU_LINEAR); sceGuTexWrap(GU_REPEAT, GU_REPEAT); sceGuDepthMask(0);
}
