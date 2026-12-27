/* Escenario ordenado por textura. Se incluye en dibujo.h, después de prepara_orden. Escribe la lista del GE a mano y con caché: con sceGu cada pieza
 * eran dos llamadas y cuatro escrituras sin caché, y cada imagen leía las fichas de todos los objetos del nivel (7.096 en Kerwan, 650 KB). */
typedef struct { u32 *mat, *geo; int sig; u32 modo; } Pieza;      /* modo: 0 opaca; 1..255 mezcla fija; 256 + n: alfa de la planta */
#define MAXP 8192
static Pieza *pz; static int npz, ngr[5]; static short cab[5][513]; u32 dib_binds, dib_piezas;
typedef struct { u32 *geo; u16 tex, tr; } Trozo;      /* lo que se necesita de cada parte: su lista, su textura y si es translúcida */
typedef struct { u32 de, nv; u16 np, cero; } Modelo;
static Trozo *tz; static Modelo *mo_; static float (*esf)[4]; static u16 *oc_, *cerca; static int ncerca, cerca_ok; static u8 ve_ant[128];
/* Cambios de detalle y desvanecidos. La PS2 deforma cada modelo hasta que coincide con el siguiente; el GE no puede sin duplicar los vértices, así que los dos
 * modelos se cruzan durante un tercio de segundo: primero entra el nuevo sobre el viejo y después sale el viejo sobre el nuevo.
 * `dib_det` (0 a 1) dice en qué parte del tramo de deformación se cambia: 1 es donde la PS2 termina; main.c lo baja si el GE no llega. */
typedef struct { u8 niv, viejo, fase; u8 cero; u16 vista; } Est; static Est *est; static u16 im_v; static int ncru; float dib_det = .5f; static u32 cru_t;
#define MAXCRU 48
#define MAXCAR 256
/* Poses que se repiten con la opción Rendimiento (dibujo.h) */
#define NPOSEG 10
#define HPOSEG 40
typedef struct { u32 m, im; int g, cero; M4 h[HPOSEG]; } PoseG; static PoseG *pg;
static void prepara_vista(void)      /* después de tener geo[] */
{
    u32 ni = C->nin[0] + C->nin[1] + C->nin[2], np = 0; for (u32 i = 0; i < C->nm; i++) np += M[i].np;
    tz = pide(16, np * sizeof *tz); mo_ = pide(16, C->nm * sizeof *mo_); esf = pide(16, ni * 16); oc_ = pide(16, ni * 2); est = pide(16, ni * sizeof *est); cerca = pide(16, ni * 2); cerca_ok = 0; pz = pide(16, MAXP * sizeof *pz); pg = pide(16, NPOSEG * sizeof *pg); if (pg) for (int i = 0; i < NPOSEG; i++) pg[i].m = 0;
    if (!pz || !pg || !tz || !mo_ || !esf || !oc_ || !cerca || !est) { anota("sin memoria para las tablas de la vista"); sceKernelSleepThread(); }
    for (u32 i = 0; i < C->nm; i++) { const Parte *p = (Parte *)(B + M[i].partes); mo_[i] = (Modelo){ p0[i], M[i].nv, M[i].np, 0 }; for (int k = 0; k < M[i].np; k++, p++) tz[p0[i] + k] = (Trozo){ geo[p0[i] + k], p->tex == 0xFFFF ? C->ntex : p->tex, p->tex != 0xFFFF && T[p->tex].alfa }; }
    memset(est, 0, ni * sizeof *est);
    for (u32 i = 0; i < ni; i++) { memcpy(esf[i], I[i].e, 16); oc_[i] = I[i].oc; }
}
/* Tramo de la lista escrito con caché. sceGuGetMemory deja un salto por encima de lo que reserva: se borra para que el GE entre, y el tramo termina con
 * su propio salto. Ocupa líneas de caché enteras, así no se cruza con lo que sceGu escribe sin caché justo antes y después. */
static u32 *bl, *bl_fin, *bl_ini;
static inline void salto(u32 orden, const void *a) { *bl++ = 16u << 24 | ((u32)a >> 8 & 15u << 16); *bl++ = orden << 24 | ((u32)a & 0xFFFFFF); }
static void tramo_abre(u32 n) { n += 32; u32 *p = sceGuGetMemory(n * 4); bl_fin = p + n; p[-2] = p[-1] = 0; while ((u32)p & 63) *p++ = 0; bl_ini = bl = (u32 *)((u32)p & ~(1u << 30)); }
static void tramo_cierra(void) { salto(8, bl_fin); while ((u32)bl & 63) *bl++ = 0; sceKernelDcacheWritebackInvalidateRange(bl_ini, (u32)bl - (u32)bl_ini); }
static void suelta_grupo(int g)
{
    if (!ngr[g]) return; if (g == 1 || g == 2) sceGuEnable(GU_FOG); else sceGuDisable(GU_FOG);
    int nt = ngr[g] < (int)C->ntex + 1 ? ngr[g] : (int)C->ntex + 1; tramo_abre(ngr[g] * 4 + nt * 2);
    for (u32 t = 0; t <= C->ntex; t++) { int i = cab[g][t]; if (i < 0) continue; salto(10, ltex[t]); dib_binds++; u32 *um = 0;
        for (; i >= 0; i = pz[i].sig) { if (pz[i].mat != um) um = pz[i].mat, salto(10, um); salto(10, pz[i].geo); } }
    tramo_cierra();
}
static inline void pon_modelo(int m, u32 *mat, int lejos, u32 modo)
{
    const Modelo *mm = mo_ + m; const Trozo *t = tz + mm->de;
    for (int k = mm->np; k && npz < MAXP; k--, t++) { int g = modo ? 4 : t->tr ? 3 - lejos : lejos; Pieza *p = pz + npz; p->mat = mat; p->geo = t->geo; p->modo = modo; p->sig = cab[g][t->tex]; cab[g][t->tex] = npz++; ngr[g]++; }
    n_vert += mm->nv; n_obj++; USA(m);
}
/* El cartel gira sobre su eje para mirar a la cámara. Su matriz se escribe en la lista: cambia en cada imagen. */
static int ncar; static u32 car_l[2][MAXCAR][20] __attribute__((aligned(64))); static int car_k;
static inline u32 fl24(float f) { union { float f; u32 u; } c = { f }; return c.u >> 8; }
static void cartel(const Inst *o, u32 *mat, int A, float z)
{
    if (ncar >= MAXCAR) return; const Malla *q = &M[o->m[1]]; const float *a = o->mat; float e = M[o->m[0]].esc, x = sqrtf(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]) / e * q->esc, y = sqrtf(a[6] * a[6] + a[7] * a[7] + a[8] * a[8]) / e * q->esc;
    float h = sqrtf(fr[0] * fr[0] + fr[1] * fr[1]); if (h < .01f) return; float c = fr[0] / h, s = fr[1] / h; const float n[12] = { c * x, s * x, 0, -s * x, c * x, 0, a[6] / e * q->esc, a[7] / e * q->esc, a[8] / e * q->esc, a[9], a[10], a[11] }; (void)y;
    u32 *l = car_l[car_k][ncar++], *l0 = l; *l++ = 0x3A000000; for (int i = 0; i < 12; i++) *l++ = 0x3B000000 | fl24(n[i]); *l++ = 0x55000000 | (o->col & 0xFFFFFF); *l++ = 0x0B000000; (void)z;
    const Modelo *mm = mo_ + o->m[1]; const Trozo *t = tz + mm->de; if (!mm->np) return; Pieza *p = pz + npz; p->mat = l0; p->geo = t->geo; p->modo = 256 + (A > 255 ? 255 : A); p->sig = cab[4][t->tex]; cab[4][t->tex] = npz++; ngr[4]++; n_vert += mm->nv; n_obj++; USA(o->m[1]);
}
/* Lo que se está desvaneciendo: va al final, sobre lo opaco */
static void suelta_fundidos(void)
{
    if (!ngr[4]) return; sceGuEnable(GU_FOG); sceGuDepthMask(1); tramo_abre(ngr[4] * 9 + ngr[4] * 2 + 8);
    for (u32 t = 0; t <= C->ntex; t++) { int i = cab[4][t]; if (i < 0) continue; salto(10, ltex[t]); dib_binds++; *bl++ = 0x21000001;
        for (; i >= 0; i = pz[i].sig) { int a = pz[i].modo & 255; salto(10, pz[i].mat);
            if (pz[i].modo > 255) { *bl++ = 0xDF000000 | 2 | 3 << 4; *bl++ = 0x58000000 | a; *bl++ = 0xDB000000 | 6 | (32 * a >> 8) << 8 | 255 << 16; }
            else { *bl++ = 0xDF000000 | 10 | 10 << 4; *bl++ = 0xE0000000 | a * 0x10101; *bl++ = 0xE1000000 | (255 - a) * 0x10101; *bl++ = 0xDB000000 | 6 | 32 << 8 | 255 << 16; }
            salto(10, pz[i].geo); } }
    *bl++ = 0x580000FF; tramo_cierra(); sceGuDepthMask(0); sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, 0, 0); sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0); sceGuAlphaFunc(GU_GREATER, 32, 255);
}
#ifdef REVISA
int rev_modo; void rev_cam(int e) { anota("cam %d %.3f %.3f %.3f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f", e, ojo[0], ojo[1], ojo[2], fx[0], fx[1], fx[2], fr[0], fr[1], fr[2], fu[0], fu[1], fu[2]); }
#endif
static void junta_piezas(void)
{
    npz = 0; memset(cab, -1, sizeof cab); memset(ngr, 0, sizeof ngr); celda(); ncru = ncar = 0; car_k ^= 1;
    const u16 im_ant = im_v++; const u32 n0 = C->nin[0], n01 = n0 + C->nin[1], h = us(), dt = h - cru_t; cru_t = h; const int paso = dt > 100000 ? 90 : dt * 255 / 330000 + 1; float det = dib_det; if (det < 0) det = 0; if (det > 1) det = 1;
#ifdef REVISA      /* 1: sin visibilidad por celdas, 2: sin distancia de dibujo, 3: siempre el modelo detallado */
    if (rev_modo == 1) memset(ve, 255, 128);
#define REV(n, a, b) (rev_modo == n ? (a) : (b))
#else
#define REV(n, a, b) (b)
#endif
    /* Lo que admite la celda de la cámara solo cambia al pasar de una celda a otra, cada 4 metros. */
    if (!cerca_ok || memcmp(ve, ve_ant, 128)) { u32 ni = C->nin[0] + C->nin[1] + C->nin[2]; ncerca = 0; for (u32 i = 0; i < ni; i++) if (oc_[i] == 0xFFFF || ve[oc_[i] >> 3] >> (oc_[i] & 7) & 1) cerca[ncerca++] = i; memcpy(ve_ant, ve, 128); cerca_ok = 1; }
    const float X = ojo[0], Y = ojo[1], Z = ojo[2], f0 = fx[0], f1 = fx[1], f2 = fx[2], r0 = fr[0], r1 = fr[1], u0 = fu[0], u1 = fu[1], u2 = fu[2], cx_ = cx, sx_ = sx, cy = cy_, sy = sy_, ini = niebla_ini;
    for (const u16 *q = cerca, *fin = q + ncerca; q < fin; q++) {
        const float *e = esf[*q]; float a = e[0] - X, b = e[1] - Y, c = e[2] - Z, r = e[3], z = a * f0 + b * f1 + c * f2; if (z < -r) continue;
        if (REV(4, 0, 1)) if (fabsf(a * r0 + b * r1) * cx_ - z * sx_ > r || fabsf(a * u0 + b * u1 + c * u2) * cy - z * sy > r) continue;
        const Inst *o = I + *q; if (z - r > REV(2, 1e9f, o->dist)) continue; float d = z > 0 ? z : 0; int lejos = d + r > ini; u32 *mat = lmat[*q];
        if (*q >= n01) {      /* plantas: se desvanecen en sus últimos 8 metros, y las que tienen cartel se cambian por él */
            float a = (o->dist + r - z) * 32, p = (z - o->corte[0]) * 32; int A = a > 255 ? 256 : a; if (A < 1) continue;
            if (p > 0) { if (npz < MAXP) cartel(o, mat, p < A ? p : A, z); if ((p = 256 - p) < 1) continue; if (p < A) A = p; }
            pon_modelo(o->m[0], mat, lejos, A > 255 ? 0 : 256 + A); continue;
        }
        Est *s = est + *q; float c0 = o->corte[0], c1 = o->corte[1]; if (*q < n0) c0 += (c1 - c0) * det, c1 = 1e9f; else { float t = (c1 - c0) * det; c0 += t; c1 += t; }
        #define NIV(d) ((d) < c0 ? 0 : (d) < c1 ? 1 : 2)
        int n = REV(3, 0, REV(5, 1, REV(6, 2, NIV(d)))); if (s->vista != im_ant || REV(3, 1, REV(5, 1, REV(6, 1, 0)))) s->niv = n, s->fase = 0;
        else if (n != s->niv && !s->fase && ncru < MAXCRU && NIV(d * .97f) != s->niv && NIV(d * 1.03f) != s->niv) { s->viejo = s->niv; s->niv = n; if (o->m[s->viejo] != o->m[n]) s->fase = 255; }
        s->vista = im_v; int m = o->m[s->niv];
        if (s->fase) { ncru++; int f = s->fase, v = o->m[s->viejo]; if (f > 128) { pon_modelo(m, mat, 0, (256 - f) * 2 - 1); m = v; } else pon_modelo(v, mat, 0, f * 2 - 1); s->fase = f > paso ? f - paso : 0; }
        pon_modelo(m, mat, lejos, 0);
    }
}
