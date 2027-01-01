/* Escenario ordenado por textura: elige lo que se ve y escribe las listas del GE a mano y con caché: con sceGu cada pieza eran dos llamadas y cuatro
 * escrituras sin caché, y cada imagen leía las fichas de todos los objetos del nivel (7.096 en Kerwan, 650 KB).
 *
 * Reglas de este archivo: puede correr en el segundo procesador, así que nada de llamadas al sistema, de variables globales ni de VFPU. Todo llega en EscT. */
#include <string.h>
#include "esc_trab.h"
#define fabsf __builtin_fabsf
#define sqrtf __builtin_sqrtf
typedef struct { EscT *t; EscW *w; Pieza *pz; int npz; int ngr[5]; int n_vert, n_obj, ncar; } Ctx;
static inline eu32 *salto(eu32 *l, eu32 orden, const void *a) { *l++ = 16u << 24 | ((eu32)a >> 8 & 15u << 16); *l++ = orden << 24 | ((eu32)a & 0xFFFFFF); return l; }
static inline eu32 fl24(float f) { union { float f; eu32 u; } c = { f }; return c.u >> 8; }
static inline void pon_modelo(Ctx *c, int m, eu32 *mat, int lejos, eu32 modo)
{
    const Modelo *mm = c->t->mo + m; const Trozo *t = c->t->tz + mm->de; int n = c->npz;
    for (int k = mm->np; k && n < ESC_MAXP; k--, t++) { int g = modo ? 4 : t->tr ? 3 - lejos : lejos; Pieza *p = c->pz + n; p->mat = mat; p->geo = t->geo; p->modo = modo; p->sig = c->w->cab[g][t->tex]; c->w->cab[g][t->tex] = n++; c->ngr[g]++; }
    c->npz = n; c->n_vert += mm->nv; c->n_obj++; c->t->uso[m]++;
}
/* El cartel gira sobre su eje para mirar a la cámara. Su matriz se escribe en una lista aparte: cambia en cada imagen. */
static void cartel(Ctx *c, const EscInst *o, int A)
{
    const EscT *t = c->t; if (c->ncar >= ESC_MAXCAR || c->npz >= ESC_MAXP) return; const Modelo *q = t->mo + o->m[1]; const float *a = o->mat; float e = t->mo[o->m[0]].esc, x = sqrtf(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]) / e * q->esc;
    float h = sqrtf(t->r[0] * t->r[0] + t->r[1] * t->r[1]); if (h < .01f) return; float co = t->r[0] / h, s = t->r[1] / h; const float n[12] = { co * x, s * x, 0, -s * x, co * x, 0, a[6] / e * q->esc, a[7] / e * q->esc, a[8] / e * q->esc, a[9], a[10], a[11] };
    eu32 *l = t->car[c->ncar++], *l0 = l; *l++ = 0x3A000000; for (int i = 0; i < 12; i++) *l++ = 0x3B000000 | fl24(n[i]); *l++ = 0x55000000 | (o->col & 0xFFFFFF); *l++ = 0x0B000000;
    if (!q->np) return; const Trozo *z = t->tz + q->de; Pieza *p = c->pz + c->npz; p->mat = l0; p->geo = z->geo; p->modo = 256 + (A > 255 ? 255 : A); p->sig = c->w->cab[4][z->tex]; c->w->cab[4][z->tex] = c->npz++; c->ngr[4]++; c->n_vert += q->nv; c->n_obj++; t->uso[o->m[1]]++;
}
void esc_mezcla(const EscMez *z)
{
    eu16 pa[256], pb[256]; const eu32 *qa = z->qa, *qb = z->qb; const eu8 *a = z->a, *b = z->b; eu16 *l = z->sal; const int m = z->m;
    for (int i = 0; i < 256; i++) { eu32 c = qa[i], d = qb[i]; pa[i] = (c >> 3 & 31) | (c >> 10 & 63) << 5 | (c >> 19 & 31) << 11; pb[i] = (d >> 3 & 31) | (d >> 10 & 63) << 5 | (d >> 19 & 31) << 11; }
    for (int s = 0; s < 4096; s++) {      /* las de 8 bits van en bloques de 16 x 8 y las de 16 bits en bloques de 8 x 8 */
        eu32 x = pa[a[s]], y = pb[b[s]]; x = (x | x << 16) & 0x07E0F81F; y = (y | y << 16) & 0x07E0F81F; x = ((x * (32 - m) + y * m) >> 5) & 0x07E0F81F;
        l[(s & ~127) + ((s & 8) << 3) + ((s & 0x70) >> 1) + (s & 7)] = x | x >> 16;
    }
}
void esc_trabaja(EscT *t, EscW *w, void (*cede)(void))
{
    Ctx c = { t, w, w->pz, 0, { 0 }, 0, 0, 0 }; const eu32 n0 = t->n0, n01 = t->n01, nt = t->ntex; int ncru = 0; const int paso = t->paso, rev = t->rev; const float det = t->det;
    memset(w->cab, -1, sizeof w->cab); const eu16 im_ant = w->im_v++;
#ifdef REVISA      /* 1: sin visibilidad por celdas, 2: sin distancia de dibujo, 3: siempre el modelo detallado */
#define REV(n, a, b) (rev == n ? (a) : (b))
#else
#define REV(n, a, b) (b)
#endif
    (void)rev;
    /* Lo que admite la celda de la cámara solo cambia al pasar de una celda a otra, cada 4 metros. */
    if (!w->cerca_ok || memcmp(t->ve, w->ve_ant, 128)) { eu32 n = 0; for (eu32 i = 0; i < t->ni; i++) { eu32 o = w->oc[i]; if (o == 0xFFFF || t->ve[o >> 3] >> (o & 7) & 1) w->cerca[n++] = i; } w->ncerca = n; memcpy(w->ve_ant, t->ve, 128); w->cerca_ok = 1; }
    const float X = t->X, Y = t->Y, Z = t->Z, f0 = t->f[0], f1 = t->f[1], f2 = t->f[2], r0 = t->r[0], r1 = t->r[1], u0 = t->u[0], u1 = t->u[1], u2 = t->u[2], cx = t->cx, sx = t->sx, cy = t->cy, sy = t->sy, ini = t->ini; int cuenta = 0;
    for (const eu16 *q = w->cerca, *fin = q + w->ncerca; q < fin; q++) {
        if (cede && !(++cuenta & 127)) cede();
        const float *e = w->esf[*q]; float a = e[0] - X, b = e[1] - Y, d_ = e[2] - Z, r = e[3], z = a * f0 + b * f1 + d_ * f2; if (z < -r) continue;
        if (REV(4, 0, 1)) if (fabsf(a * r0 + b * r1) * cx - z * sx > r || fabsf(a * u0 + b * u1 + d_ * u2) * cy - z * sy > r) continue;
        const EscInst *o = t->I + *q; if (z - r > REV(2, 1e9f, o->dist)) continue; float d = z > 0 ? z : 0; int lejos = d + r > ini; eu32 *mat = t->lmat[*q];
        if (*q >= n01) {      /* plantas: se desvanecen en sus últimos 8 metros, y las que tienen cartel se cambian por él */
            float a = (o->dist + r - z) * 32, p = (z - o->corte[0]) * 32; int A = a > 255 ? 256 : a; if (A < 1) continue;
            if (p > 0) { cartel(&c, o, p < A ? p : A); if ((p = 256 - p) < 1) continue; if (p < A) A = p; }
            pon_modelo(&c, o->m[0], mat, lejos, A > 255 ? 0 : 256 + A); continue;
        }
        Est *s = w->est + *q; float c0 = o->corte[0], c1 = o->corte[1]; if (*q < n0) c0 += (c1 - c0) * det, c1 = 1e9f; else { float t = (c1 - c0) * det; c0 += t; c1 += t; }
        #define NIV(d) ((d) < c0 ? 0 : (d) < c1 ? 1 : 2)
        int n = REV(3, 0, REV(5, 1, REV(6, 2, NIV(d)))); if (s->vista != im_ant || REV(3, 1, REV(5, 1, REV(6, 1, 0)))) s->niv = n, s->fase = 0;
        else if (n != s->niv && !s->fase && ncru < 48 && NIV(d * .97f) != s->niv && NIV(d * 1.03f) != s->niv) { s->viejo = s->niv; s->niv = n; if (o->m[s->viejo] != o->m[n]) s->fase = 255; }
        s->vista = w->im_v; int m = o->m[s->niv];
        if (s->fase) { ncru++; int f = s->fase, v = o->m[s->viejo]; if (f > 128) { pon_modelo(&c, m, mat, 0, (256 - f) * 2 - 1); m = v; } else pon_modelo(&c, v, mat, 0, f * 2 - 1); s->fase = f > paso ? f - paso : 0; }
        pon_modelo(&c, m, mat, lejos, 0);
    }
    /* Las listas: una por grupo. El salto de vuelta lo pone la CPU en a[g], así que cada una empieza en su propia línea de caché. */
    eu32 *l = t->sal, *tope = l + ESC_SAL - 64; const Pieza *pz = c.pz; int binds = 0, falta = 0;
    for (int g = 0; g < 5; g++) {
        while ((eu32)l & 63) l++;
        t->de[g] = l; if (c.ngr[g]) for (eu32 x = 0; x <= nt; x++) {
            int i = w->cab[g][x]; if (i < 0) continue; if (l + 8 > tope) { falta++; break; }
            l = salto(l, 10, t->ltex[x]); binds++; if (cede && !(x & 31)) cede();
            if (g < 4) { eu32 *um = 0; for (; i >= 0; i = pz[i].sig) { if (l + 4 > tope) { falta++; break; } if (pz[i].mat != um) um = pz[i].mat, l = salto(l, 10, um); l = salto(l, 10, pz[i].geo); } continue; }
            *l++ = 0x21000001;      /* lo que se desvanece */
            for (; i >= 0; i = pz[i].sig) { if (l + 9 > tope) { falta++; break; } int a = pz[i].modo & 255; l = salto(l, 10, pz[i].mat);
                if (pz[i].modo > 255) { *l++ = 0xDF000000 | 2 | 3 << 4; *l++ = 0x58000000 | a; *l++ = 0xDB000000 | 6 | (32 * a >> 8) << 8 | 255 << 16; }
                else { *l++ = 0xDF000000 | 10 | 10 << 4; *l++ = 0xE0000000 | a * 0x10101; *l++ = 0xE1000000 | (255 - a) * 0x10101; *l++ = 0xDB000000 | 6 | 32 << 8 | 255 << 16; }
                l = salto(l, 10, pz[i].geo); }
        }
        if (g == 4 && c.ngr[4]) *l++ = 0x580000FF;
        t->a[g] = l; t->ngr[g] = c.ngr[g]; l += 2;
    }
    if (t->mz.sal) { if (cede) cede(); esc_mezcla(&t->mz); }
    t->npz = c.npz; t->ncru = ncru; t->ncar = c.ncar; t->n_vert = c.n_vert; t->n_obj = c.n_obj; t->binds = binds; t->falta = falta;
}
/* En el segundo procesador: la primera vez de cada nivel (o al volver de reposo) copia a su memoria lo que recorre en cada imagen. */
void esc_trabaja_me(void *v, unsigned char *mem, unsigned int tam, void (*cede)(void))
{
    EscT *t = v; EscW *w = (EscW *)mem;
#ifdef FALLA_ESC      /* prueba: a la imagen FALLA_ESC deja de contestar */
    { extern int sceKernelDelayThread(unsigned int); static int n; if (++n == FALLA_ESC) for (;;) sceKernelDelayThread(1000000); }
#endif
    if (w->carga != t->carga) {
        memset(w, 0, sizeof *w); unsigned char *p = mem + ((sizeof *w + 63) & ~63u); eu32 ni = t->ni;
        w->pz = (Pieza *)p; p += ESC_MAXP * sizeof(Pieza); w->esf = (void *)p; p += ni * 16; w->est = (Est *)p; p += (ni * sizeof(Est) + 63) & ~63u; w->cerca = (eu16 *)p; p += (ni * 2 + 63) & ~63u; w->oc = (eu16 *)p; p += (ni * 2 + 63) & ~63u;
        if ((unsigned int)(p - mem) > tam) { t->falta = -1; return; }
        memcpy(w->esf, t->esf, ni * 16); if (cede) cede(); memcpy(w->oc, t->oc, ni * 2); memset(w->est, 0, ni * sizeof(Est)); w->carga = t->carga;
    }
    esc_trabaja(t, w, cede);
}
