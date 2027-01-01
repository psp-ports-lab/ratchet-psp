/* Las luces de punto (explosiones, faroles, rayos) también alumbran el terreno y los objetos fijos. La PS2 las suma a los colores de cada punto al dibujar; aquí
 * esos colores van en listas fijas, así que las piezas que la luz toca se dibujan otra vez encima: cada punto de la pantalla se multiplica por (1 + luz). Cuánta
 * luz recibe cada punto sale de las cuentas del original (LightTfrags 0x2362b0 y su par de los objetos fijos, 0x238688): (1 - distancia / radio) por lo que la cara
 * mira hacia la luz. En los objetos fijos la distancia es la de su centro. Hacia dónde mira cada punto lo esconde el conversor en los bits más bajos de la textura y
 * del verde (luz.Normales). Se guarda como coordenada de una textura de una fila, y la paleta pone el color: si la luz parpadea no hay que repetir las cuentas. */
#define LZ_PIEZAS 64
#define LZ_POZO (128u << 10)
#define LZ_POR_IMAGEN 1500      /* puntos nuevos por imagen; lo que falte sigue en la próxima */
typedef struct { u8 u, v; s16 p[3]; } LVert;
int dib_luces = 1, dib_luz_n, dib_luz_p, dib_luz_v; static struct { float p[3], r; u16 q[LZ_PIEZAS], m[LZ_PIEZAS]; u32 en[LZ_PIEZAS]; int n; } lz[8]; static u8 lz_im[256] __attribute__((aligned(64)));
static LVert *lz_pozo; static u32 lz_va;      /* lz_va: bytes pedidos desde el comienzo; en: dónde está cada pieza en esa cuenta, 0 si falta */
#define LZ_CLARO .25f      /* lo más oscuro que se cuenta un punto: la textura llega a 1 / LZ_CLARO veces la luz */
static void lz_olvida(void) { lz_pozo = 0; for (int k = 0; k < 8; k++) lz[k].r = 0; }
/* Cuánta luz recibe cada punto de un modelo. Devuelve cuántos puntos; en 1 si ninguno recibe nada. */
static int lz_pieza(int k, int i, int m)
{
    static float dir[128][3]; static s16 inv[256]; if (!inv[1]) { for (int a = 0; a < 128; a++) { float z = 1 - (2 * a + 1) / 128.f, r = sqrtf(1 - z * z), f = a * 2.39996323f; dir[a][0] = cosf(f) * r; dir[a][1] = sinf(f) * r; dir[a][2] = z; }
        for (int a = 0; a < 256; a++) { float c = a / 189.f; inv[a] = 255 * LZ_CLARO / (c < LZ_CLARO ? LZ_CLARO : c) + .5f; } }
    const Inst *o = I + lz[k].q[i]; const Malla *q = &M[m]; const Parte *P = (const Parte *)(B + q->partes); const float *A = o->mat, R = lz[k].r, *p = lz[k].p; u32 n = 0, tam; int fijo = lz[k].q[i] >= C->nin[0], algo = 0;
    for (int j = 0; j < q->np; j++) n += P[j].nv; tam = n * sizeof(LVert) + 63 & ~63u; lz[k].m[i] = m; lz[k].en[i] = 1; if (!n || tam > LZ_POZO / 2) return 0;
    if (lz_va % LZ_POZO + tam > LZ_POZO) lz_va += LZ_POZO - lz_va % LZ_POZO; const u32 en = lz_va; LVert *w0 = (LVert *)((u8 *)lz_pozo + en % LZ_POZO), *w = w0; float L[3], e = 0, ie = 0, kd = 1 / R;
    if (fijo) {      /* la dirección de la luz, en los ejes del modelo */
        float d[3], s = 0; for (int a = 0; a < 3; a++) d[a] = p[a] - o->e[a], s += d[a] * d[a]; s = sqrtf(s); e = s < R && s > 0 ? (1 - s * kd) / s : 0; if (e == 0) return 0;
        for (int a = 0; a < 3; a++) { const float *c = A + a * 3; float l = sqrtf(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]); L[a] = l > 0 ? (c[0] * d[0] + c[1] * d[1] + c[2] * d[2]) / l * e : 0; }
    } else { e = A[0] / 32768; ie = 1 / e; for (int a = 0; a < 3; a++) L[a] = (p[a] - A[9 + a]) * ie; kd *= e; }      /* el terreno no gira: todo en las unidades de sus puntos */
    for (int j = 0; j < q->np; j++) {
        const u16 *v = (const u16 *)(B + P[j].v);
        for (u32 a = 0; a < P[j].nv; a++, v += 6, w++) {
            const s16 *z = (const s16 *)v + 3; const u32 c = v[2]; const float *N = dir[(v[0] & 7) | (v[1] & 7) << 3 | (c >> 5 & 1) << 6]; float h;
            if (fijo) h = N[0] * L[0] + N[1] * L[1] + N[2] * L[2];
            else { float x = L[0] - z[0], y = L[1] - z[1], t = L[2] - z[2]; h = N[0] * x + N[1] * y + N[2] * t; if (h > 0) { float s = sqrtf(x * x + y * y + t * t), g = 1 - s * kd; h = g > 0 ? h / s * g : 0; } }
            int u = h > 0 ? h * inv[(c & 31) * 2 + (c >> 5 & 62) + (c >> 11) * 2] : 0; w->u = u > 255 ? 255 : u; algo |= u; w->v = 0; w->p[0] = z[0]; w->p[1] = z[1]; w->p[2] = z[2];
        }
    }
    if (!algo) return n; lz_va += tam; lz[k].en[i] = en; sceKernelDcacheWritebackRange(w0, tam); return n;
}
static void lz_busca(int k, const float *p, float R)
{
    u32 n01 = C->nin[0] + C->nin[1]; float d2[LZ_PIEZAS]; int n = 0; memcpy(lz[k].p, p, 12); lz[k].r = R; R += 1;
    for (u32 i = 0; i < n01; i++) {
        const float *e = ew.esf[i]; float a = e[0] - p[0], b = e[1] - p[1], c = e[2] - p[2], s = a * a + b * b + c * c, t = R * .9f + e[3]; if (s > t * t) continue;
        s = sqrtf(s) - e[3]; if (n == LZ_PIEZAS && s >= d2[n - 1]) continue; int j = n < LZ_PIEZAS ? n++ : n - 1; for (; j && d2[j - 1] > s; j--) d2[j] = d2[j - 1], lz[k].q[j] = lz[k].q[j - 1]; d2[j] = s; lz[k].q[j] = i;
    }
    lz[k].n = n; memset(lz[k].en, 0, sizeof lz[k].en);
}
static void luces_suelo(void)
{
#ifdef PRUEBALUZ      /* prueba: una luz fija delante del héroe, unas imágenes sí y otras no */
    { static int pl; float *q = (float *)RF(LUCES) + 256 + 7 * 8; const float *h = RF(R32(0x1414d0) + 0x10); dib_luces = PRUEBALUZ > 1 || pl++ / 250 & 1; if (++pl % 400 == 0) anota("prueba: %d luces, %d piezas, %d puntos, pozo %u", dib_luz_n, dib_luz_p, dib_luz_v, (unsigned)lz_va); q[0] = 1; q[1] = .6f; q[2] = .25f; q[4] = h[0] + fx[0] * 4; q[5] = h[1] + fx[1] * 4; q[6] = h[2] + 1; q[7] = 8; }
#endif
    dib_luz_n = dib_luz_p = dib_luz_v = 0; if (!dib_luces) return; int puesto = 0; const u32 n0 = C->nin[0]; float det = dib_det < 0 ? 0 : dib_det > 1 ? 1 : dib_det;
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
            if (!lz_pozo) { lz_pozo = pide(64, LZ_POZO); lz_va = LZ_POZO; if (!lz_pozo) { dib_luces = 0; anota("luces del suelo: sin memoria"); return; } }
            if (!lz_im[1]) { for (int x = 0; x < 256; x++) lz_im[x] = x; sceKernelDcacheWritebackRange(lz_im, sizeof lz_im); }
            puesto = 1; sceGuDisable(GU_FOG); sceGuDisable(GU_ALPHA_TEST); sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, 0, GU_FIX, 0, 0xFFFFFF); sceGuEnable(GU_TEXTURE_2D); sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB); sceGuTexFilter(GU_LINEAR, GU_LINEAR); sceGuTexWrap(GU_CLAMP, GU_CLAMP); sceGuDepthMask(1);
            sceGuTexMapMode(GU_TEXTURE_COORDS, 0, 0); sceGuTexScale(.5f, .5f); sceGuTexOffset(.5f / 256, 0); sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0);
        }
        u32 *pal = (u32 *)(((u32)sceGuGetMemory(256 * 4 + 64) + 63) & ~63u); float e = 255 * f / LZ_CLARO; int g[3]; for (int i = 0; i < 3; i++) g[i] = q[i] > 0 ? q[i] * e : 0;
        for (int i = 0; i < 256; i++) { u32 v = 0xFF000000; for (int j = 0; j < 3; j++) { u32 x = g[j] * i >> 8; v |= (x > 255 ? 255 : x) << j * 8; } pal[i] = v; }
        sceGuClutLoad(32, pal); sceGuTexMode(GU_PSM_T8, 0, 0, 0); sceGuTexImage(0, 256, 1, 256, lz_im);
        for (int i = 0; i < lz[k].n && dib_luz_p < tope; i++) {
            const Inst *o = I + lz[k].q[i]; const float *s = o->e; float x = s[0] - ojo[0], y = s[1] - ojo[1], w = s[2] - ojo[2], d = x * fx[0] + y * fx[1] + w * fx[2]; if (d < -s[3] || d - s[3] > o->dist) continue;
            if (fabsf(x * fr[0] + y * fr[1]) * cx - d * sx > s[3] || fabsf(x * fu[0] + y * fu[1] + w * fu[2]) * cy_ - d * sy_ > s[3]) continue;
            float c0 = o->corte[0], c1 = o->corte[1], t = (c1 - c0) * det; c0 += t; if (lz[k].q[i] < n0) c1 = 1e9f; else c1 += t; int m = o->m[d < c0 ? 0 : d < c1 ? 1 : 2]; if (!M[m].np) continue;
            /* lo escrito hace mucho está por pisarse: se repite antes, para no tocar lo que el GE todavía lee */
            if (!lz[k].en[i] || lz[k].m[i] != m || lz[k].en[i] > 1 && lz_va - lz[k].en[i] > LZ_POZO / 2) { if (dib_luz_v >= LZ_POR_IMAGEN) { if (lz[k].m[i] != m || lz_va - lz[k].en[i] > LZ_POZO / 2) lz[k].en[i] = 0; continue; } dib_luz_v += lz_pieza(k, i, m); }
            if (lz[k].en[i] == 1) continue;
            sceGuCallList(lmat[lz[k].q[i]]); const Parte *P = (const Parte *)(B + M[m].partes); const LVert *pv = (const LVert *)((u8 *)lz_pozo + lz[k].en[i] % LZ_POZO);
            for (int j = 0; j < M[m].np; pv += P->nv, j++, P++) if (P->tex == 0xFFFF || !T[P->tex].alfa) { const u16 *nt = (const u16 *)(B + P->tiras); for (int t_ = 0; t_ < P->nt; t_++) sceGuDrawArray(GU_TRIANGLE_STRIP, t_ ? 0 : GU_TEXTURE_8BIT | GU_VERTEX_16BIT | GU_TRANSFORM_3D, nt[t_], 0, t_ ? 0 : pv); dib_luz_p++; }
        }
    }
    if (!puesto) return;
    sceGuTexOffset(0, 0); sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0); sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA); sceGuTexFilter(GU_LINEAR_MIPMAP_NEAREST, GU_LINEAR); sceGuTexWrap(GU_REPEAT, GU_REPEAT); sceGuDepthMask(0);
}
