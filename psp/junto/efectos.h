/* Partículas, efectos, brillos y sombras. Se incluye en dibujo.h; las texturas las prepara tools/efectos.py.
 * Todo se dibuja después de los personajes, sin escribir profundidad: primero lo que tapa y luego lo que suma luz. */
typedef struct { u32 pal, img; u16 w, h; } TexE; typedef struct { float u, v; u32 c; float x, y, z; } VE; typedef struct { VE v[4]; u8 tex, mez, fijo; short sig; } Caja;
#define MAXE 1300
static u8 *ef; static TexE *te; static int nep, nee; static Caja *cj; static int ncj; static short cab_e[3][192]; u32 dib_efectos, dib_clase; int dib_agua;
static void lee_efectos(void)
{
    char p[256]; snprintf(p, sizeof p, "%sefectos.bin", dir); SceUID f = sceIoOpen(p, PSP_O_RDONLY, 0); if (f < 0) { anota("falta efectos.bin"); return; } int n = sceIoLseek32(f, 0, PSP_SEEK_END); sceIoLseek32(f, 0, PSP_SEEK_SET);
    ef = dib_aparta(n); if (ef && sceIoRead(f, ef, n) == n) { const u32 *c = (u32 *)ef; nep = c[1]; nee = c[2]; te = (TexE *)(ef + 24); nay = c[4]; ay = (void *)(ef + c[5]); ay0 = ef; cj = memalign(16, MAXE * sizeof *cj); if (!cj || nep + nee > 192) te = 0; } sceIoClose(f);
}
static u32 alfa2(u32 c, float f) { int a = (c >> 24) * 2 * f; return (c & 0xFFFFFF) | (u32)(a > 255 ? 255 : a < 0 ? 0 : a) << 24; }      /* 128 es opaco en la PS2 */
static Caja *caja_n(int tex, int mez) { if (ncj >= MAXE || tex >= nep + nee) return 0; Caja *c = cj + ncj; c->tex = tex; c->mez = mez; c->fijo = 1; c->sig = cab_e[mez][tex]; cab_e[mez][tex] = ncj++; return c; }
static float hondo(const float *p) { return (p[0] - ojo[0]) * fx[0] + (p[1] - ojo[1]) * fx[1] + (p[2] - ojo[2]) * fx[2]; }
/* líneas de un punto de grosor, sin textura (los disparos de Kerwan y las estelas de Kalebo III) */
typedef struct { u32 c; float x, y, z; } VL; static VL ln_[64][2]; static int nln;
/* rectángulo de centro p y medios lados a, b */
static void rect(int tex, int mez, u32 col, const float *p, const float *a, const float *b)
{
    Caja *c = caja_n(tex, mez); if (!c) return;
    for (int i = 0; i < 4; i++) { float s = i & 1 ? 1 : -1, t = i & 2 ? 1 : -1; c->v[i] = (VE){ i & 1, i >> 1, col, p[0] + a[0] * s + b[0] * t, p[1] + a[1] * s + b[1] * t, p[2] + a[2] * s + b[2] * t }; }
}
static void de_frente(int tex, int mez, u32 col, const float *p, float r, float giro)
{
    float a[3], b[3], c = r, s = 0; if (giro) c = cosf(giro) * r, s = sinf(giro) * r; for (int k = 0; k < 3; k++) { a[k] = fr[k] * c - fu[k] * s; b[k] = -fr[k] * s - fu[k] * c; } rect(tex, mez, col, p, a, b);
}
static void particulas(void)
{
    u32 pool = R32(0x16022c); if (pool - 1 >= 0x1fe0000) return;
    for (int g = 0; g < 256; g++) {      /* un byte por cada ocho: casi siempre están vacíos */
        u32 bits = R8(0x1b1c00 + g); if (!bits) continue;
        for (int j = 0; j < 8; j++) {
            const u8 *q = &R8(pool + (g * 8 + j) * 64); if (!(bits >> j & 1) || q[1] & 128) continue; const float *p = (const float *)(q + 16), *p2 = (const float *)(q + 32);
            int forma = q[1] & 3, mez = q[3] == 72; float d = hondo(p); if (dib_rend && j & 1 && (d > 25 || d < -8) && (q[0] == 4 || q[0] == 6 || q[0] == 22) && *(s16 *)(q + 10) > 1) { *(s16 *)(q + 10) = 1; continue; }      /* Rendimiento: la mitad de las chispas y el humo lejanos termina antes; las quita el propio juego */
            if (forma == 2) {
                PIDE("lineas", nln + 1, 64); if (nln < 64 && d > .1f && hondo(p2) > .1f) { VL *x = ln_[nln++]; x[0] = (VL){ alfa2(*(u32 *)(q + 4), 1), p[0], p[1], p[2] }; x[1] = (VL){ alfa2(*(u32 *)(q + 12), 1), p2[0], p2[1], p2[2] }; }
                continue;
            }
            float n = (q[9] & 15) * .25f, l = (q[9] >> 4) * 32.f, f = d - n, h = (l - d) * (1 / 16.f); if (q[2] >= nep) continue;
            if (h < f) f = h; if (f <= 0) continue; if (f > 1) f = 1; u32 c = alfa2(*(u32 *)(q + 4), f); if (!(c >> 24)) continue;
            if (forma < 2) {
                float r = *(float *)(q + 12) * (.5f / 210000), e[4] = { p[0], p[1], p[2], r }; if (entra(e, 1e4f) < 0) continue; float w = q[8] * (6.2831853f / 256);
                if (!forma) de_frente(q[2], mez, c, p, r, w); else { float co = cosf(w) * r, s = sinf(w) * r, a[3] = { co, s, 0 }, b[3] = { -s, co, 0 }; rect(q[2], mez, c, p, a, b); }
            } else {      /* cinta entre dos lugares: el cuarto número del primero es el medio ancho y el del segundo, cuánto de ese ancho queda en la otra punta (lluvia 0,015 y 1; chispas 0,09 y 0,5) */
                float v[3], o[3], a[3], m; for (int k = 0; k < 3; k++) v[k] = p2[k] - p[k], o[k] = p[k] - ojo[k]; a[0] = v[1] * o[2] - v[2] * o[1]; a[1] = v[2] * o[0] - v[0] * o[2]; a[2] = v[0] * o[1] - v[1] * o[0];
                m = a[0] * a[0] + a[1] * a[1] + a[2] * a[2]; if (m < 1e-9f || m != m || hondo(p2) < .1f) continue; m = p[3] / sqrtf(m); Caja *x = caja_n(q[2], mez); if (!x) return; u32 c2 = alfa2(*(u32 *)(q + 12), f);
                for (int i = 0; i < 4; i++) { const float *z = i & 2 ? p2 : p; float s = (i & 1 ? m : -m) * (i & 2 ? p2[3] : 1); x->v[i] = (VE){ i & 1, i >> 1, i & 2 ? c2 : c, z[0] + a[0] * s, z[1] + a[1] * s, z[2] + a[2] * s }; }
            }
        }
    }
}
/* Sombra redonda en el suelo que el juego buscó debajo de cada personaje (height_min + 0.2): más chica y clara cuanto más alto está. */
static struct { float p[3], r; u32 c; } som[48];
static void sombra_de(u32 m, float radio, float d)
{
    float lo = *RF(m + 0x84), hi = *RF(m + 0x88); const float *p = RF(m + 0x10); if (hi <= lo || d > 40) return; PIDE("sombras", nsom + 1, 48); if (nsom >= 48) return;
    float z = m == R32(0x1414d0) ? lo + .12f : lo + .2f, h = p[2] - z; if (h < -.6f || h > 16) return; if (h < 0) h = 0; float f = 1 - h / 8; if (f < .25f) f = .25f; if (radio > 1.5f) radio = 1.5f;
    som[nsom].p[0] = p[0]; som[nsom].p[1] = p[1]; som[nsom].p[2] = z + .04f; som[nsom].r = radio * .75f * f; som[nsom++].c = (u32)(150 * f) << 24 | 0x808080;
}
/* Recorte por CPU de triángulos grandes: la PSP descarta entero el que, partido por el plano cercano, se sale de su espacio de 4096 puntos (el agua
 * junto a la cámara desaparecía). Cinco planos: por delante de la cámara y a menos de 4 veces la profundidad hacia cada lado; lo visible llega a menos de 1. */
static float re_b[5][4];      /* cada plano: normal y constante */
static void re_mira(void)      /* con los ejes de la cámara del cuadro: adelante, derecha y arriba */
{
    for (int i = 0; i < 3; i++) { re_b[0][i] = fx[i]; re_b[1][i] = 4 * fx[i] - fr[i]; re_b[2][i] = 4 * fx[i] + fr[i]; re_b[3][i] = 4 * fx[i] - fu[i]; re_b[4][i] = 4 * fx[i] + fu[i]; }
    for (int p = 0; p < 5; p++) re_b[p][3] = -(re_b[p][0] * ojo[0] + re_b[p][1] * ojo[1] + re_b[p][2] * ojo[2]) - (p ? 0 : .3f);
}
static int re_fuera(const float *v, float *b) { int m = 0; for (int p = 0; p < 5; p++) { b[p] = re_b[p][0] * v[0] + re_b[p][1] * v[1] + re_b[p][2] * v[2] + re_b[p][3]; if (b[p] < 0) m |= 1 << p; } return m; }
/* n vértices de 24 bytes (u, v, color, x, y, z), con índices o sin ellos, en tira. Devuelve 0 si se puede dibujar tal cual; si no, la dibuja recortada. */
/* Una caja alrededor de la malla: 0 = toda dentro, 1 = hay que recortar, 2 = no se ve. */
static int re_caja(const VTira *v, int nv)
{
    float a[3] = { v->x, v->y, v->z }, b[3] = { v->x, v->y, v->z }; for (int i = 1; i < nv; i++) { const float *q = &v[i].x; for (int k = 0; k < 3; k++) { float x = q[k]; if (x < a[k]) a[k] = x; if (x > b[k]) b[k] = x; } }
    int corta = 0; for (int p = 0; p < 5; p++) { const float *n = re_b[p]; float d = n[3], e = 0; for (int k = 0; k < 3; k++) { d += n[k] * (a[k] + b[k]) * .5f; e += fabsf(n[k]) * (b[k] - a[k]) * .5f; } if (d + e < 0) return 2; if (d - e < 0) corta = 1; } return corta;
}
/* `v` tiene que estar en memoria con caché: la que da sceGuGetMemory se lee sin caché, muy lento en la consola. `doble`: el alfa se duplica al copiar. */
static int re_tira(const VTira *v, int nv, const u16 *ix, int n, int doble)
{
    int ca = nv > 0 ? re_caja(v, nv) : 1;      /* nv 0: quien llama ya miró la caja */
    if (ca != 1) return ca >> 1;
    static u8 m[1000]; static float b[1000][5]; int al = 0; if (n > 1000) return 0; for (int i = 0; i < n; i++) al |= m[i] = re_fuera(&v[ix ? ix[i] : i].x, b[i]); if (!al) return 0;
    static VTira s[3 * 256]; int ns = 0; const int F = GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D;
#define RE_SUELTA() do { if (ns) { VTira *w = sceGuGetMemory(ns * sizeof *w); memcpy(w, s, ns * sizeof *w); sceGuDrawArray(GU_TRIANGLES, F, ns, 0, w); ns = 0; } } while (0)
    for (int i = 0; i + 2 < n; i++) {
        if (m[i] & m[i + 1] & m[i + 2]) continue; const VTira *q[3]; for (int k = 0; k < 3; k++) q[k] = v + (ix ? ix[i + k] : i + k); if (q[0] == q[1] || q[1] == q[2] || q[0] == q[2]) continue;
        if (ns > 3 * 256 - 24) RE_SUELTA(); int pl = m[i] | m[i + 1] | m[i + 2]; if (!pl) { for (int k = 0; k < 3; k++) s[ns] = *q[k], s[ns].c = doble ? alfa2(q[k]->c, 1) : q[k]->c, ns++; continue; }
        float t[2][10][14]; int c = 0, nn = 3; for (int k = 0; k < 3; k++) { float *o = t[0][k]; u32 co = doble ? alfa2(q[k]->c, 1) : q[k]->c; o[0] = q[k]->u; o[1] = q[k]->v; o[2] = q[k]->x; o[3] = q[k]->y; o[4] = q[k]->z; for (int j = 0; j < 4; j++) o[5 + j] = co >> j * 8 & 255; memcpy(o + 9, b[i + k], 20); }
        for (int p = 0; p < 5 && nn > 2; p++) { if (!(pl >> p & 1)) continue; int h = 0; for (int k = 0; k < nn; k++) { const float *x = t[c][k], *y = t[c][k + 1 < nn ? k + 1 : 0]; float d = x[9 + p], e = y[9 + p];
                if (d >= 0) memcpy(t[!c][h++], x, sizeof t[0][0]); if ((d < 0) != (e < 0)) { float g = d / (d - e); for (int j = 0; j < 14; j++) t[!c][h][j] = x[j] + (y[j] - x[j]) * g; h++; } } nn = h; c = !c; }
        for (int k = 1; k + 1 < nn; k++) for (int j = 0; j < 3; j++) { const float *o = t[c][j ? k + j - 1 : 0]; s[ns++] = (VTira){ .u = o[0], .v = o[1], .x = o[2], .y = o[3], .z = o[4], .c = (u32)o[5] | (u32)o[6] << 8 | (u32)o[7] << 16 | (u32)o[8] << 24 }; }
    }
    RE_SUELTA(); return 1;
}
#ifdef AGUA
#include AGUA
#endif
/* Con 16 bits el GE suma el tramado en cada pasada: con diez chispas encimadas quedaba un tablero de ajedrez en vez de fuego. */
static void tramado(int si) { if (psm == GU_PSM_8888) return; if (si) sceGuEnable(GU_DITHER); else sceGuDisable(GU_DITHER); }
static void suelta_efectos(void)
{
    static const float ID[12] = { 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0 }; modelo(ID); sceGuDisable(GU_FOG); sceGuDisable(GU_ALPHA_TEST); sceGuEnable(GU_BLEND); sceGuEnable(GU_TEXTURE_2D); sceGuDepthMask(1); sceGuEnable(GU_FRAGMENT_2X); sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
#ifdef PROFU      /* prueba: qué rango de profundidad recuerda la biblioteca para esta lista */
    { extern int gu_curr_context; extern int gu_contexts[][23]; static int av; if (av++ < 2) { u32 *l0 = sceGuGetMemory(0); sceGuDepthOffset(24); anota("profundidad: contexto %d, cerca %d, lejos %d, escala %08x, centro %08x, minimo %08x, maximo %08x", gu_curr_context, gu_contexts[gu_curr_context][8], gu_contexts[gu_curr_context][9], l0[0], l0[1], l0[2], l0[3]); } }
#endif
    
    sceGuTexFilter(GU_LINEAR, GU_LINEAR); sceGuTexScale(1, 1); sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0); sceGuTexMode(GU_PSM_T8, 0, 0, 1);
    if (nln) {
        VL *v = sceGuGetMemory(nln * 2 * sizeof *v); memcpy(v, ln_, nln * 2 * sizeof *v); sceGuDisable(GU_TEXTURE_2D); sceGuDisable(GU_FRAGMENT_2X); sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
        sceGuDrawArray(GU_LINES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, nln * 2, 0, v); sceGuEnable(GU_TEXTURE_2D); sceGuEnable(GU_FRAGMENT_2X); nln = 0;
    }
    for (int z = 0; z < 3; z++) {
        int puesto = 0;
        for (int t = 0; t < nep + nee; t++) {
            int i = cab_e[z][t], n = 0; if (i < 0) continue; for (int j = i; j >= 0; j = cj[j].sig) n++;
            if (!puesto) { puesto = 1; if (z == 0) sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0); else sceGuBlendFunc(z == 1 ? GU_ADD : GU_REVERSE_SUBTRACT, GU_SRC_ALPHA, GU_FIX, 0, 0xFFFFFF); }
            sceGuClutLoad(32, ef + te[t].pal); sceGuTexImage(0, te[t].w, te[t].h, te[t].w, ef + te[t].img); sceGuTexWrap(cj[i].fijo ? GU_CLAMP : GU_REPEAT, cj[i].fijo ? GU_CLAMP : GU_REPEAT);
            /* si la lista está por llenarse, lo que falta no se dibuja: pasarse la desborda */
            int cabe = ((NLISTA - ESC_SAL) * 4 - sceGuCheckList()) / (4 * (int)sizeof(VE) + 12) - 200; if (cabe <= 0) continue; if (n > cabe) n = cabe;
            VE *v = sceGuGetMemory(n * 4 * sizeof *v), *o = v; u16 *ix = sceGuGetMemory(n * 12), *w = ix; for (int k = 0; k < n * 4; k += 4, i = cj[i].sig) { memcpy(o, cj[i].v, 4 * sizeof *o); o += 4; *w++ = k; *w++ = k + 1; *w++ = k + 2; *w++ = k + 2; *w++ = k + 1; *w++ = k + 3; }
            sceGuDrawArray(GU_TRIANGLES, GU_INDEX_16BIT | GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, n * 6, ix, v);
        }
    }
    sceGuDisable(GU_FRAGMENT_2X); sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA); sceGuDepthMask(0); sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0); sceGuTexWrap(GU_REPEAT, GU_REPEAT); sceGuTexFilter(GU_LINEAR_MIPMAP_NEAREST, GU_LINEAR); sceGuEnable(GU_FOG);
}
/* Las tiras que pidieron los efectos, en su orden. Con niebla, como en la PS2 (PRIM 0x7C) */
static void tiras(void)
{
    static int av; if (log_ti_falta && !av++) anota("efectos: no entraron %d tiras", log_ti_falta); if (!log_nti) return;
    VTira *v = sceGuGetMemory(log_ntv * sizeof *v); for (int i = 0; i < log_ntv; i++) { VTira q = log_tv[i]; q.c = alfa2(q.c, 1); v[i] = q; }
    static const float ID[12] = { 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0 }; modelo(ID); sceGuEnable(GU_FOG); sceGuDisable(GU_ALPHA_TEST); sceGuDisable(GU_CULL_FACE); sceGuEnable(GU_BLEND); sceGuEnable(GU_TEXTURE_2D); sceGuDepthMask(1); sceGuEnable(GU_FRAGMENT_2X); sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuTexFilter(GU_LINEAR, GU_LINEAR); sceGuTexScale(1, 1); sceGuTexOffset(0, 0); sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0); sceGuTexMode(GU_PSM_T8, 0, 0, 1);
    for (int i = 0, pu = -1, me = -1; i < log_nti; i++) {
        const Tira *q = log_ti + i; int t = nep + q->tex; if (t >= nep + nee) continue; if (q->mez != me) { me = q->mez; if (!me) sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0); else sceGuBlendFunc(me == 1 ? GU_ADD : GU_REVERSE_SUBTRACT, GU_SRC_ALPHA, GU_FIX, 0, 0xFFFFFF); }
        if (t != pu) { pu = t; sceGuClutLoad(32, ef + te[t].pal); sceGuTexImage(0, te[t].w, te[t].h, te[t].w, ef + te[t].img); } sceGuTexWrap(q->fijo ? GU_CLAMP : GU_REPEAT, q->fijo ? GU_CLAMP : GU_REPEAT);
        if (!re_tira(log_tv + q->ini, q->n, 0, q->n, 1)) sceGuDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, q->n, 0, v + q->ini);
    }
    sceGuDisable(GU_FRAGMENT_2X); sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA); sceGuDepthMask(0); sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0); sceGuTexWrap(GU_REPEAT, GU_REPEAT); sceGuTexFilter(GU_LINEAR_MIPMAP_NEAREST, GU_LINEAR); sceGuEnable(GU_FOG);
}
static void efectos(void)
{
    if (!te) return; re_mira();
#ifdef AGUA
#ifdef AG_MAR
#ifdef AG_TIRAS
    coladas();
#endif
    mar();
#endif
    agua();
#endif
    ncj = nln = 0; memset(cab_e, -1, sizeof cab_e); static const float X[3] = { 1, 0, 0 };
    for (int i = 0; i < nsom; i++) { float a[3] = { som[i].r, 0, 0 }, b[3] = { 0, som[i].r, 0 }; rect(nep, 0, som[i].c, som[i].p, a, b); } int n0 = ncj;
    int ns = R32(0x15f534); for (int i = 0; i < ns && i < 32; i++) { const float *s = RF(0x16e180 + i * 32); float a[3] = { s[3], 0, 0 }, b[3] = { 0, s[3], 0 }; rect(nep, 0, 0x96808080, s, a, b); }
    particulas(); int n1 = ncj;
    for (int i = 0; i < log_ncuadros; i++) { const Cuadro *q = log_cuadros + i; Caja *c = caja_n(nep + q->tex, q->mez); if (!c) break; c->fijo = q->fijo; for (int j = 0; j < 4; j++) c->v[j] = (VE){ q->uv[j][0], q->uv[j][1], alfa2(q->c[j], 1), q->p[j][0], q->p[j][1], q->p[j][2] }; }
    for (int i = 0; i < 16; i++) {      /* brillos de los tornillos: su tamaño es en puntos de la pantalla */
        u32 a = 0x16eb40 + i * 32; const float *g = RF(a); if (*(s16 *)&R8(a + 16) <= 0) continue; float d = hondo(g), dd = d < 2 ? 2 : d > 18 ? 18 : d; if (d < .3f) continue; int al = *(s16 *)&R8(a + 18);
        de_frente(nep + 19, 1, alfa2((u32)al << 24 | 0x808080, 1), g, g[7] * (al + 16) * (1 / 64.f) * (24 - dd) * .7071f * (480 / 512.f) * d * TX / 240, g[6] + .7853982f);
    }
    dib_efectos = ncj; if (!ncj) { tramado(0); tiras(); tramado(1); return; }
#ifdef ROBOT
    /* prueba: qué clase de efecto hay en esta imagen, para fotografiar cada una */
    dib_clase = 0; if (n1 - n0 > 30) dib_clase |= 1; for (int z = 0; z < 3; z++) { if (cab_e[z][nep + 20] >= 0 || cab_e[z][nep + 12] >= 0) dib_clase |= 2; if (cab_e[z][nep + 14] >= 0 || cab_e[z][nep + 23] >= 0) dib_clase |= 4; if (cab_e[z][nep + 11] >= 0) dib_clase |= 8; } if (cab_e[1][nep + 19] >= 0) dib_clase |= 16; if (cab_e[1][nep + 21] >= 0 || cab_e[0][nep + 21] >= 0) dib_clase |= 32;
    for (int i = 0; i < log_ncuadros; i++) { static u8 av[64]; const Cuadro *q = log_cuadros + i; if (!av[q->tex]) { av[q->tex] = 1; anota("cuadro: textura %d, mezcla %d, color %08x", q->tex, q->mez, (unsigned)q->c[0]); } }
#endif
    tramado(0); suelta_efectos(); tiras(); tramado(1);
}
