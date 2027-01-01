/* Escenario ordenado por textura. Se incluye en dibujo.h, después de prepara_orden. Las piezas las elige esc_trab.c, en el segundo procesador si está libre: se le
 * encarga al empezar la imagen y mientras tanto la CPU arma los personajes. En la lista principal queda el lugar de cada grupo y al final se enlaza. */
#include "esc_trab.h"
#define SINC(p) ((__typeof__(p))((u32)(p) | 0x40000000))
int me_libre(void), me_encarga(void (*)(void *, unsigned char *, unsigned int, void (*)(void)), void *), me_termino(void);      /* snd_me.c */
u32 dib_binds, dib_piezas; float dib_det = .5f;      /* `dib_det` (0 a 1): en qué parte del tramo de deformación se cambia de modelo: 1 es donde la PS2 termina; main.c lo baja si el GE no llega */
int dib_seg; u32 dib_seg_t[3];      /* 0 CPU, 1 comparando, 2 segundo procesador, -1 descartado; imágenes, espera de la CPU y tiempo de la CPU cuando lo hace ella */
static EscW ew; static EscT et_ __attribute__((aligned(64))); static u32 cru_t, esc_sucia = 1, uso_m[6144] __attribute__((aligned(64))); static u32 *anc[5], *vuel[5]; static int esc_en;      /* esc_en: 0 nada, 1 hecho por la CPU, 2 encargado */
static u32 car_l[2][ESC_MAXCAR][20] __attribute__((aligned(64))); static int car_k; static EscMez esc_mz; static Trozo *tz; static Modelo *mo_;
#define ET SINC(&et_)
static inline void salto(u32 *l, u32 orden, const void *a) { *l++ = 16u << 24 | ((u32)a >> 8 & 15u << 16); *l = orden << 24 | ((u32)a & 0xFFFFFF); }
/* Poses que se repiten con la opción Rendimiento (dibujo.h) */
#define NPOSEG 10
#define HPOSEG 40
typedef struct { u32 m, im; int g, cero; M4 h[HPOSEG]; } PoseG; static PoseG *pg;
static void prepara_vista(void)      /* después de tener geo[] */
{
    static u32 carga; u32 ni = C->nin[0] + C->nin[1] + C->nin[2], np = 0; for (u32 i = 0; i < C->nm; i++) np += M[i].np;
    typedef char igual[sizeof(EscInst) == sizeof(Inst) ? 1 : -1]; (void)sizeof(igual); memset(&ew, 0, sizeof ew);
    tz = pide(16, np * sizeof *tz); mo_ = pide(16, C->nm * sizeof *mo_); ew.esf = pide(16, ni * 16); ew.oc = pide(16, ni * 2); ew.est = pide(16, ni * sizeof *ew.est); ew.cerca = pide(16, ni * 2); ew.pz = pide(16, ESC_MAXP * sizeof *ew.pz); pg = pide(16, NPOSEG * sizeof *pg); if (pg) for (int i = 0; i < NPOSEG; i++) pg[i].m = 0;
    if (!ew.pz || !pg || !tz || !mo_ || !ew.esf || !ew.oc || !ew.cerca || !ew.est) { anota("sin memoria para las tablas de la vista"); sceKernelSleepThread(); }
    for (u32 i = 0; i < C->nm; i++) { const Parte *p = (Parte *)(B + M[i].partes); mo_[i] = (Modelo){ p0[i], M[i].nv, M[i].np, 0, M[i].esc }; for (int k = 0; k < M[i].np; k++, p++) tz[p0[i] + k] = (Trozo){ geo[p0[i] + k], p->tex == 0xFFFF ? C->ntex : p->tex, p->tex != 0xFFFF && T[p->tex].alfa }; }
    memset(ew.est, 0, ni * sizeof *ew.est);
    for (u32 i = 0; i < ni; i++) { memcpy(ew.esf[i], I[i].e, 16); ew.oc[i] = I[i].oc; }
    et_ = (EscT){ .I = (EscInst *)I, .esf = (void *)ew.esf, .oc = ew.oc, .mo = mo_, .tz = tz, .lmat = lmat, .ltex = ltex, .n0 = C->nin[0], .n01 = C->nin[0] + C->nin[1], .ni = ni, .ntex = C->ntex, .carga = ++carga, .uso = uso_m };
    sceKernelDcacheWritebackInvalidateAll(); esc_sucia = 1; esc_en = 0; esc_mz.sal = 0; if (dib_seg > 0) dib_seg = 0;
}
#ifdef REVISA
int rev_modo; void rev_cam(int e) { anota("cam %d %.3f %.3f %.3f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f", e, ojo[0], ojo[1], ojo[2], fx[0], fx[1], fx[2], fr[0], fr[1], fr[2], fu[0], fu[1], fu[2]); }
#endif
static void junta_uso(void) { sceKernelDcacheWritebackInvalidateRange(uso_m, sizeof uso_m); for (int i = 0; i < 6144; i++) uso[i] += uso_m[i], uso_m[i] = 0; sceKernelDcacheWritebackInvalidateRange(uso_m, sizeof uso_m); }
/* La CPU hace el encargo y lo deja en la memoria, sin nada suyo en la caché. */
static void esc_cpu(void)
{
    u32 a = us(); sceKernelDcacheInvalidateRange(&et_, sizeof et_); esc_trabaja(&et_, &ew, 0); sceKernelDcacheWritebackInvalidateRange(et_.sal, (u32)(et_.a[4] + 2) - (u32)et_.sal); if (et_.ncar) sceKernelDcacheWritebackInvalidateRange(et_.car, et_.ncar * 80); sceKernelDcacheWritebackInvalidateRange(uso_m, sizeof uso_m); if (et_.mz.sal) sceKernelDcacheWritebackInvalidateRange(et_.mz.sal, 8192); sceKernelDcacheWritebackInvalidateRange(&et_, sizeof et_); dib_seg_t[2] += us() - a;
}
static u32 esc_suma(void) { u32 h = 0; EscT *t = ET; for (int g = 0; g < 5; g++) { h = h * 31 + t->ngr[g]; for (u32 *p = SINC(t->de[g]), *f = SINC(t->a[g]); p < f; p++) h = (h ^ *p) * 16777619u; } return h * 31 + t->n_vert * 7 + t->n_obj; }
#ifdef VETABLAS      /* prueba: ¿alguien escribe encima de las tablas fijas del dibujo? */
static u32 vt_s[8]; static u32 vt_suma(const void *p, u32 n) { u32 h = 0; const u32 *q = p; for (n /= 4; n--; q++) h = h * 31 + *q; return h; }
static void vt_mira(int pone)
{
    u32 ni = et_.ni, np = 0; for (u32 i = 0; i < C->nm; i++) np += mo_[i].np; struct { const char *n; const void *p; u32 t; } v[8] = { { "esf", ew.esf, ni * 16 }, { "oc", ew.oc, ni * 2 & ~3 }, { "tz", tz, np * sizeof *tz }, { "mo", mo_, C->nm * sizeof *mo_ }, { "I", I, ni * sizeof *I }, { "lmat", lmat, ni * 4 }, { "ltex", ltex, C->ntex * 4 }, { "geo", geo, np * 4 } };
#ifdef ME_HILO      /* la memoria del que hace de segundo procesador: la copia de las esferas no debe cambiar */
    { extern unsigned char *me_local; static int im, av; im++; const EscW *w = (EscW *)(me_local + 0x60000); if (av < 12 && w->carga == et_.carga) {
        const u8 *lo = me_local + 0x60000, *hi = lo + 0x70000; const void *P[5] = { w->pz, w->est, w->cerca, w->oc, w->esf }; int mal = 0; for (int i = 0; i < 5; i++) if ((u8 *)P[i] < lo || (u8 *)P[i] >= hi) mal |= 1 << i;
        if (mal) { av++; anota("imagen %d: punteros propios pisados %x: %08x %08x %08x %08x %08x", im, mal, (unsigned)w->pz, (unsigned)w->est, (unsigned)w->cerca, (unsigned)w->oc, (unsigned)w->esf); }
        else { const u32 *a = (u32 *)w->esf, *b = (u32 *)ew.esf; u32 n = ni * 4, de = 0, c = 0; for (u32 i = 0; i < n; i++) if (a[i] != b[i]) { if (!c++) de = i; } if (c) { av++; anota("imagen %d: %u palabras propias pisadas desde %08x: %08x %08x %08x %08x", im, (unsigned)c, (unsigned)(a + de), (unsigned)a[de], (unsigned)a[de + 1], (unsigned)a[de + 2], (unsigned)a[de + 3]); } } } }
#endif
    static int k; if (!pone && ++k % 10) return; for (int i = 0; i < 8; i++) { u32 h = vt_suma(v[i].p, v[i].t); if (pone) { vt_s[i] = h; anota("tabla %s en %08x, %u bytes", v[i].n, (unsigned)v[i].p, (unsigned)v[i].t); } else if (h != vt_s[i]) { anota("TABLA CAMBIADA %s en la imagen %d (juego en %08x)", v[i].n, k, (unsigned)log_ram); vt_s[i] = h; } }
}
#endif
static void esc_arranca(void)
{
#ifdef VETABLAS
    { static u32 c; if (c != (et_.carga & 0xFFFF)) c = et_.carga & 0xFFFF, vt_mira(1); else vt_mira(0); }
#endif
    EscT *t = ET; car_k ^= 1; celda(); const u32 h = us(), dt = h - cru_t; cru_t = h; float det = dib_det; if (det < 0) det = 0; if (det > 1) det = 1;
#ifdef REVISA
    t->rev = rev_modo; if (rev_modo == 1) memset(ve, 255, 128);
#endif
    if (esc_sucia) { sceKernelDcacheWritebackInvalidateAll(); esc_sucia = 0; }
    t->X = ojo[0]; t->Y = ojo[1]; t->Z = ojo[2]; for (int i = 0; i < 3; i++) t->f[i] = fx[i], t->r[i] = fr[i], t->u[i] = fu[i]; t->cx = cx; t->sx = sx; t->cy = cy_; t->sy = sy_; t->ini = niebla_ini; t->det = det; t->paso = dt > 100000 ? 90 : dt * 255 / 330000 + 1;
    memcpy(t->ve, ve, 128); t->sal = lista[car_k] + NLISTA - ESC_SAL; t->sal = (u32 *)((u32)t->sal & ~(1u << 30)); t->car = car_l[car_k]; t->falta = 0; t->mz = esc_mz; esc_mz.sal = 0; __asm__ volatile("sync");
    /* Los dos empiezan sin cambios de detalle a medias, para que den lo mismo. */
#ifndef SIN_SEG      /* para medir sin el segundo procesador */
    if (dib_seg == 0 && me_libre()) { dib_seg = 1; dib_seg_t[0] = dib_seg_t[1] = dib_seg_t[2] = 0; memset(ew.est, 0, t->ni * sizeof *ew.est); ew.im_v = 0; ew.cerca_ok = 0; t->carga += 0x10000; __asm__ volatile("sync"); }
#endif
    esc_en = dib_seg > 0 && me_encarga(esc_trabaja_me, &et_) ? 2 : 1; if (esc_en == 1) { if (dib_seg > 0) dib_seg = 0; esc_cpu(); }
}
static void esc_lugar(int g) { u32 *p = sceGuGetMemory(0); anc[g] = p - 2; vuel[g] = p; }
static void grupo(int g) { if (g == 1 || g == 2) sceGuEnable(GU_FOG); else sceGuDisable(GU_FOG); esc_lugar(g); }
/* Lo que se está desvaneciendo: va al final, sobre lo opaco */
static void fundidos(void)
{
    sceGuEnable(GU_FOG); sceGuDepthMask(1); esc_lugar(4);
    sceGuDepthMask(0); sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, 0, 0); sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0); sceGuAlphaFunc(GU_GREATER, 32, 255);
}
/* Antes de terminar la lista: espera el encargo y enlaza los grupos. */
#define ESC_COTEJO 60
static void escena_une(void)
{
    if (!esc_en) return; EscT *t = ET;
    if (esc_en == 2) {
        u32 a = us(); int r; while (!(r = me_termino()) && us() - a < 100000) sceKernelDelayThread(50); dib_seg_t[1] += us() - a; dib_seg_t[0]++;
        if (r != 1 || t->falta < 0) { anota("escenario: el segundo procesador no terminó (%d, %d); sigue la CPU", r, t->falta); dib_seg = r < 0 ? 0 : -1; esc_cpu(); }      /* r < 0: la consola se durmió y se vuelve a empezar */
        else if (dib_seg == 1) {
            u32 h = esc_suma(); const int n = t->npz, q[7] = { t->ngr[0], t->ngr[1], t->ngr[2], t->ngr[3], t->ngr[4], t->ncru, t->n_obj }; esc_cpu(); u32 k = esc_suma();
            if (h != k) { anota("escenario: el segundo procesador no da lo mismo (%08x y %08x, %d y %d piezas); sigue la CPU", (unsigned)h, (unsigned)k, n, t->npz); anota("  imagen %u: grupos %d %d %d %d %d, cruces %d, objetos %d; CPU %d %d %d %d %d, %d, %d; paso %d", (unsigned)dib_seg_t[0], q[0], q[1], q[2], q[3], q[4], q[5], q[6], t->ngr[0], t->ngr[1], t->ngr[2], t->ngr[3], t->ngr[4], t->ncru, t->n_obj, t->paso); dib_seg = -1; }
            else if (dib_seg_t[0] == ESC_COTEJO) { anota("escenario: %d imagenes iguales (%d piezas); lo elige el segundo procesador. CPU %.2f ms", ESC_COTEJO, n, dib_seg_t[2] / 1000.f / ESC_COTEJO); dib_seg = 2; dib_seg_t[0] = dib_seg_t[1] = dib_seg_t[2] = 0; }
        }
    }
    if (t->falta > 0) { static int v; if (v++ < 5) anota("escenario: no cupieron las listas (%d piezas)", t->npz); }
    for (int g = 0; g < 5; g++) if (t->ngr[g]) { salto(SINC(t->a[g]), 8, vuel[g]); salto(anc[g], 8, t->de[g]); }
    dib_piezas = t->npz; dib_binds += t->binds; n_vert += t->n_vert; n_obj += t->n_obj; esc_en = 0;
}
