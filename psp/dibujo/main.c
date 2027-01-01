/* Prueba de dibujo: recorre un nivel convertido con convierte.py y mide cada parte por separado.
 * Escribe medida.txt (resumen), vistas.csv (una fila por vista y parte) y capturas/ junto al EBOOT. */
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <psppower.h>
#include <pspctrl.h>
#include <pspdebug.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdarg.h>
#include <pspge.h>

#ifndef JUNTO
PSP_MODULE_INFO("ratchet_dibujo", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_MAIN_THREAD_STACK_SIZE_KB(256);
PSP_HEAP_SIZE_KB(-1024);
#endif

#include <malloc.h>
#ifdef JUNTO      /* todo lo grande va detrás de la memoria del juego */
static u8 *arena, *arena_fin;
#ifndef EXPLORA
/* Huecos: partes de la memoria de la PS2 con gráficos originales que la lógica no lee (nivel_N.h). Van ahí las texturas, las listas y lo que no entre en la arena. */
#include "../junto/junto.h"
#define RAM (32u << 20)
static const u32 HU[][2] = HUECOS; static u32 hu_pos[sizeof HU / 8];
static void *hueco(u32 al, u32 n) { for (u32 i = 0; i < sizeof HU / 8; i++) { u32 p = (HU[i][0] + 63 + hu_pos[i] + al - 1) & ~(al - 1); if (p + n + 64 > HU[i][1]) continue; hu_pos[i] = p + n - HU[i][0] - 63; return log_ram + p; } return 0; }
#undef RAM
#else
static void *hueco(u32 al, u32 n) { return 0; }
#endif
static void *pide(u32 al, u32 n) { u8 *p = (u8 *)(((u32)arena + al - 1) & ~(al - 1)); if (p + n > arena_fin) return hueco(al, n); arena = p + n; return p; }
#define memalign pide
#define calloc(a, b) memset(pide(16, (a) * (b)), 0, (a) * (b))
static u32 uso[6144], en_video[512][4], clut_video[512]; static int cielo_tarde;      /* veces que se dibujó cada malla; dirección de cada textura copiada a video */
#define USA(m) uso[m]++
#define PALETA(t) (clut_video[t] ? (void *)clut_video[t] : (void *)(B + T[t].clut))
#define PIX(t, i) (en_video[t][i] ? (void *)en_video[t][i] : (void *)(B + T[t].pix[i]))
#else
#define USA(m) (void)0
#define PALETA(t) (B + T[t].clut)
#define PIX(t, i) (B + T[t].pix[i])
enum { cielo_tarde = 0 };
#endif
typedef struct { u32 clut; u16 w, h, niv, alfa; u32 pix[4]; u16 bw[4]; } Tex;
typedef struct { u16 tex, nh; u32 v, tiras; u16 nt, cero; float R; u8 h[8]; u32 nv; } Parte;
typedef struct { u32 partes; u16 np, fmt; u32 nv, tri; float esc, c[3]; } Malla;
typedef struct { float e[4], dist; u16 oc, tipo, m[3]; short moby; float corte[2]; u32 col; float mat[12]; } Inst;
typedef struct { int id; u16 m[2]; float corte, escala, esc; u16 nj, nk; u32 j, k; float bs[4]; u16 metal, nada; } Clase;
typedef struct { int padre; float s[3], ib[12]; } Hueso;
typedef struct { float q[4], t[3], cero; } Clave;
typedef struct { char mag[4]; u32 tam, ntex, tex, nm, malla, nin[4], inst, ncl, clase, nest, est, nciel, cielo, rej, nivel, ratchet, pesada, tamrej, initex; } Cab;
typedef struct { float m[4][4]; } __attribute__((aligned(16))) M4;

#define ANCHO 512
static u8 *B; static Cab *C; static Tex *T; static Malla *M; static Inst *I; static Clase *K; static float (*E)[3];
static u32 **sub;              /* lista de cada malla; con piel, una por parte */
static u32 ***subp;
#ifdef EXPLORA
#define NLISTA (640 * 1024)      /* niveles sin medir: con 160 mil, Novalis desbordó la lista y pisó las variables */
#else
#define NLISTA (160 * 1024)
#endif
#if defined JUNTO && !defined EXPLORA
#undef NLISTA
#define NLISTA (320 * 1024)
static u32 *lista[2];
#else
static u32 lista[2][NLISTA] __attribute__((aligned(64)));
#endif
static char dir[200];
static u32 us(void) { return sceKernelGetSystemTimeLow(); }

/* ---- registro: cada línea se escribe y se cierra, para que quede aunque la consola se cuelgue ---- */
#ifdef RECORRE
extern char reg_dir[200];
#else
#define reg_dir dir
#endif
static void anota(const char *fmt, ...)
{
    char p[256], t[256]; va_list a; va_start(a, fmt); int n = vsnprintf(t, sizeof t - 1, fmt, a); va_end(a); if (n > (int)sizeof t - 2) n = sizeof t - 2; t[n++] = '\n';
    snprintf(p, sizeof p, "%spasos.txt", reg_dir); SceUID f = sceIoOpen(p, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777); if (f >= 0) { sceIoWrite(f, t, n); sceIoClose(f); }
}
static const char *en = "inicio"; static int en_vista = -1;
/* Espera al GE; si no termina en 4 s, lo dice en pantalla y en pasos.txt en vez de quedarse en negro. */
static void espera(void)
{
    u32 t = us(); while (sceGeDrawSync(1) != 0) if (us() - t > 4000000) {
        anota("GE COLGADO en '%s', vista %d", en, en_vista); pspDebugScreenInit(); pspDebugScreenPrintf("GE colgado en '%s', vista %d.\nQuedo anotado en pasos.txt\n", en, en_vista); sceKernelSleepThread(); }
    sceGuSync(0, 0);
}

/* ---- listas fijas ---- */
static const int VT[5] = {
    GU_TEXTURE_16BIT | GU_COLOR_5650 | GU_VERTEX_16BIT | GU_TRANSFORM_3D, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_3D,
    GU_TEXTURE_16BIT | GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_3D,
    GU_TEXTURE_16BIT | GU_NORMAL_8BIT | GU_VERTEX_16BIT | GU_TRANSFORM_3D | GU_WEIGHT_8BIT,
    GU_TEXTURE_16BIT | GU_NORMAL_8BIT | GU_VERTEX_16BIT | GU_TRANSFORM_3D };
/* cero, bit 0: parte de un personaje que sigue a un solo hueso, sin pesos en los vértices; bit 1: brilla con color propio */
static int tipo_vert(const Parte *p, int f) { return f != 3 ? VT[f] : p->cero & 1 ? VT[4] : VT[3] | GU_WEIGHTS(p->nh); }
/* capa del cielo sin nada translúcido: el fondo de color cubre toda la pantalla y mezclarlo obliga al GE a leer lo que tapa */
static int capa_opaca(const Parte *p) { if (p->tex != 0xFFFF && T[p->tex].alfa) return 0; const u8 *v = B + p->v + 7; for (u32 i = 0; i < p->nv; i++, v += 16) if (*v != 255) return 0; return 1; }
static void parte(const Parte *p, int fmt, const Parte *ant)      /* ant: la parte que se dibuja justo antes, si es de la misma malla */
{
    if (ant && ant->tex == p->tex && ant->R == p->R) ;
    else if (p->tex != 0xFFFF) {
        Tex *t = &T[p->tex];
        sceGuEnable(GU_TEXTURE_2D);
        sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0); sceGuClutLoad(32, PALETA(p->tex));
        sceGuTexMode(GU_PSM_T8, t->niv - 1, 0, 1);
        for (int i = 0; i < t->niv; i++) sceGuTexImage(i, t->w >> i, t->h >> i, t->bw[i], PIX(p->tex, i));
        sceGuTexScale(p->R, p->R);
        if (t->alfa) { sceGuEnable(GU_ALPHA_TEST); sceGuEnable(GU_BLEND); } else { sceGuDisable(GU_ALPHA_TEST); if (fmt != 2) sceGuDisable(GU_BLEND); }
    } else sceGuDisable(GU_TEXTURE_2D);
    if (fmt == 2) { if (capa_opaca(p)) sceGuDisable(GU_BLEND); else sceGuEnable(GU_BLEND); }
    const u16 *n = (u16 *)(B + p->tiras);
    int vt = tipo_vert(p, fmt);
    for (int i = 0; i < p->nt; i++) sceGuDrawArray(GU_TRIANGLE_STRIP, i ? 0 : vt, n[i], 0, i ? 0 : B + p->v);   /* el GE sigue desde el último vértice */
}
/* sceGuStart escribe la lista sin pasar por la caché: hay que leerla igual, o en la consola se copia basura. */
static u32 *cierra(u32 *buf) { int n = sceGuFinish(); u32 *r = memalign(64, (n + 63) & ~63); if (!r) { anota("sin memoria para listas"); sceKernelSleepThread(); } memcpy(r, (void *)((u32)buf | 0x40000000), n); return r; }
static int fijas;
static u32 tmp_listas[65536] __attribute__((aligned(64)));      /* donde se arma cada lista antes de copiarla; la comparten prepara y prepara_orden, que van una tras otra */
static void prepara(void)
{
    u32 *tmp = tmp_listas;
    sceKernelDcacheWritebackInvalidateAll();
    sub = calloc(C->nm, sizeof *sub); subp = calloc(C->nm, sizeof *subp);
    for (u32 i = 0; i < C->nm; i++) {
        Parte *p = (Parte *)(B + M[i].partes);
#if defined JUNTO && !defined MIDE      /* con el dibujo ordenado solo el cielo usa estas listas: las demás ocupaban cerca de 1 MB */
        if (M[i].fmt != 2) continue;
#endif
        if (M[i].fmt == 3) {
            subp[i] = calloc(M[i].np, sizeof(u32 *));
            for (int k = 0; k < M[i].np; k++) { sceGuStart(GU_CALL, tmp); parte(p + k, 3, k ? p + k - 1 : 0); subp[i][k] = cierra(tmp); }
        } else { sceGuStart(GU_CALL, tmp); for (int k = 0; k < M[i].np; k++) parte(p + k, M[i].fmt, k ? p + k - 1 : 0); sub[i] = cierra(tmp); }
        fijas += M[i].np;
    }
}

/* ---- cámara ---- */
static float ojo[3], fx[3], fr[3], fu[3];   /* adelante, derecha, arriba */
static M4 mv, mp;
static float TX = .84f, TY = .4725f;     /* tangente de medio ángulo: la vertical del juego (0.63 * 3/4) en 16:9. En las escenas cambia con la cámara */
static void ejes(void);
static void camara(const float *p, float yaw, float pitch)
{
    float cy = cosf(yaw), sy = sinf(yaw), cp = cosf(pitch), sp = sinf(pitch);
    memcpy(ojo, p, 12); fx[0] = cy * cp; fx[1] = sy * cp; fx[2] = sp; fr[0] = sy; fr[1] = -cy; fr[2] = 0;
    fu[0] = fr[1] * fx[2] - fr[2] * fx[1]; fu[1] = fr[2] * fx[0] - fr[0] * fx[2]; fu[2] = fr[0] * fx[1] - fr[1] * fx[0];
    ejes();
}
static void ejes(void)      /* matrices a partir de ojo, fx, fr y fu */
{
    const float *p = ojo;
#ifdef VECIELO      /* prueba: la cámara mira más arriba */
    { float c = cosf(VECIELO * .01f), e = sinf(VECIELO * .01f); for (int k = 0; k < 3; k++) { float f = fx[k], u = fu[k]; fx[k] = f * c + u * e; fu[k] = u * c - f * e; } }
#endif
    for (int i = 0; i < 3; i++) { mv.m[i][0] = fr[i]; mv.m[i][1] = fu[i]; mv.m[i][2] = -fx[i]; mv.m[i][3] = 0; }
    #define P(a) (a[0] * p[0] + a[1] * p[1] + a[2] * p[2])
    mv.m[3][0] = -P(fr); mv.m[3][1] = -P(fu); mv.m[3][2] = P(fx); mv.m[3][3] = 1;
    float n = .25f, f = 760; memset(&mp, 0, sizeof mp);
    mp.m[0][0] = 1 / TX; mp.m[1][1] = 1 / TY; mp.m[2][2] = -(f + n) / (f - n); mp.m[2][3] = -1; mp.m[3][2] = -2 * f * n / (f - n);
}
static u8 ve[128];
static int celda(void)
{
    u8 *g = B + C->rej; u16 *r = (u16 *)(g + 4); int x = ojo[0] / 4, y = ojo[1] / 4, z = ojo[2] / 4, i;
    i = z - r[0]; if (i < 0 || i >= r[1] || !r[i + 2]) goto no; r = (u16 *)(g + r[i + 2] * 4);
    i = y - r[0]; if (i < 0 || i >= r[1] || !r[i + 2]) goto no; r = (u16 *)(g + r[i + 2] * 4);
    i = x - r[0]; if (i < 0 || i >= r[1] || r[i + 2] == 0xFFFF) goto no;
    memcpy(ve, g + *(int *)g + r[i + 2] * 128, 128); return 1;
no: memset(ve, 255, 128); return 0;
}
/* Profundidad si la esfera entra en la vista; -1 si no. */
static float cx, sx, cy_, sy_;
static inline float entra(const float *e, float lejos)
{
    float a = e[0] - ojo[0], b = e[1] - ojo[1], c = e[2] - ojo[2], r = e[3];
    float z = a * fx[0] + b * fx[1] + c * fx[2]; if (z < -r || z - r > lejos) return -1;
    float x = fabsf(a * fr[0] + b * fr[1]); if (x * cx - z * sx > r) return -1;
    float y = fabsf(a * fu[0] + b * fu[1] + c * fu[2]); if (y * cy_ - z * sy_ > r) return -1;
    return z > 0 ? z : 0;
}

/* ---- personajes ---- */
static M4 pose[128] __attribute__((aligned(16))), hueso[128] __attribute__((aligned(16)));
static u32 t_pose, n_vert, n_obj, n_pose;
static inline void mul(M4 *r, const M4 *a, const M4 *b)   /* r = a * b, por columnas */
{
    __asm__ volatile("ulv.q C000,0(%1)\nulv.q C010,16(%1)\nulv.q C020,32(%1)\nulv.q C030,48(%1)\n"
        "ulv.q C100,0(%2)\nulv.q C110,16(%2)\nulv.q C120,32(%2)\nulv.q C130,48(%2)\nvmmul.q M200,M000,M100\n"
        "sv.q C200,0(%0)\nsv.q C210,16(%0)\nsv.q C220,32(%0)\nsv.q C230,48(%0)\n" :: "r"(r), "r"(a), "r"(b) : "memory");
}
static M4 *ibs[256];
static void posa(int c, float t)
{
    Clase *k = &K[c]; Hueso *h = (Hueso *)(B + k->j); Clave *q = (Clave *)(B + k->k); int n = k->nj;
    if (!ibs[c]) { ibs[c] = memalign(16, n * sizeof(M4)); for (int i = 0; i < n; i++) for (int a = 0; a < 4; a++) { memcpy(ibs[c][i].m[a], h[i].ib + a * 3, 12); ibs[c][i].m[a][3] = a == 3; } }
    int f = (int)t % k->nk, g = (f + 1) % k->nk; float u = t - (int)t, v = 1 - u; Clave *p0 = q + f * n, *p1 = q + g * n;
    for (int i = 0; i < n; i++, p0++, p1++) {
        float x = p0->q[0] * v + p1->q[0] * u, y = p0->q[1] * v + p1->q[1] * u, z = p0->q[2] * v + p1->q[2] * u, w = p0->q[3] * v + p1->q[3] * u;
        float s = 2 / (x * x + y * y + z * z + w * w), xs = x * s, ys = y * s, zs = z * s;
        float xx = x * xs, yy = y * ys, zz = z * zs, xy = x * ys, xz = x * zs, yz = y * zs, wx = w * xs, wy = w * ys, wz = w * zs; const float *e = h[i].s;
        M4 l = {{{(1 - yy - zz) * e[0], (xy + wz) * e[0], (xz - wy) * e[0], 0}, {(xy - wz) * e[1], (1 - xx - zz) * e[1], (yz + wx) * e[1], 0},
                 {(xz + wy) * e[2], (yz - wx) * e[2], (1 - xx - yy) * e[2], 0}, {p0->t[0] * v + p1->t[0] * u, p0->t[1] * v + p1->t[1] * u, p0->t[2] * v + p1->t[2] * u, 1}}};
        if (h[i].padre < 0) pose[i] = l; else mul(&pose[i], &pose[h[i].padre], &l);
        mul(&hueso[i], &pose[i], &ibs[c][i]);
    }
}
static void modelo(const float *a)
{
    ScePspFMatrix4 m; float *d = (float *)&m; for (int i = 0; i < 4; i++) { d[i * 4] = a[i * 3]; d[i * 4 + 1] = a[i * 3 + 1]; d[i * 4 + 2] = a[i * 3 + 2]; d[i * 4 + 3] = i == 3; }
    sceGuSetMatrix(GU_MODEL, &m);
}
static void personaje(int c, int m, const float *mat, float t)
{
    u32 a = us(); posa(c, t); modelo(mat);
    Parte *p = (Parte *)(B + M[m].partes);
    for (int i = 0; i < M[m].np; i++) { if (p[i].cero & 1) { M4 r, q = {{{mat[0], mat[1], mat[2], 0}, {mat[3], mat[4], mat[5], 0}, {mat[6], mat[7], mat[8], 0}, {mat[9], mat[10], mat[11], 1}}}; mul(&r, &q, &hueso[p[i].h[0]]); sceGuSetMatrix(GU_MODEL, (ScePspFMatrix4 *)&r); sceGuCallList(subp[m][i]); modelo(mat); continue; }
        for (int j = 0; j < p[i].nh; j++) sceGuBoneMatrix(j, (ScePspFMatrix4 *)&hueso[p[i].h[j]]); sceGuCallList(subp[m][i]); }
    n_vert += M[m].nv; n_obj++; n_pose++; t_pose += us() - a;
}
static void suelto(int c, float x, float y, float z, float giro, float d, float t)   /* un personaje puesto por la prueba */
{
    Clase *k = &K[c]; float s = k->escala, a = cosf(giro) * s, b = sinf(giro) * s; float m[12] = {a, b, 0, -b, a, 0, 0, 0, s, x, y, z};
    personaje(c, k->m[d >= k->corte], m, t);
}

/* ---- un cuadro ---- */
enum { TERR = 1, TIES = 2, SHRUB = 4, MOBY = 8, CIELO = 16, VEINTE = 32 };
static u16 tropa[8]; static int ntropa;
static void luces(int si)
{
    if (!si) { sceGuDisable(GU_LIGHTING); return; }
    static const ScePspFVector3 a = {.3f, .4f, .86f}, b = {-.6f, -.5f, .3f};
    sceGuEnable(GU_LIGHTING); sceGuEnable(GU_LIGHT0); sceGuEnable(GU_LIGHT1);
    sceGuLight(0, GU_DIRECTIONAL, GU_DIFFUSE, &a); sceGuLightColor(0, GU_DIFFUSE, 0xFFB0B0B0);
    sceGuLight(1, GU_DIRECTIONAL, GU_DIFFUSE, &b); sceGuLightColor(1, GU_DIFFUSE, 0xFF604838); sceGuAmbient(0xFF707070); sceGuColor(0xFFFFFFFF);
}
static void cielo(void)
{
        M4 v = mv; v.m[3][0] = v.m[3][1] = v.m[3][2] = 0; sceGuSetMatrix(GU_VIEW, (ScePspFMatrix4 *)&v);
        sceGuDepthMask(1); if (cielo_tarde) sceGuDepthRange(0, 0); else sceGuDisable(GU_DEPTH_TEST);      /* tarde: a la profundidad de fondo, solo donde no hay nada */
        sceGuDisable(GU_FOG); sceGuEnable(GU_BLEND);
        u16 *c = (u16 *)(B + C->cielo);
        for (u32 i = 0; i < C->nciel; i++) { if (c[i] == 0xFFFF) continue; Malla *m = &M[c[i]]; float s = m->esc * 8, a[12] = {s, 0, 0, 0, s, 0, 0, 0, s, 0, 0, 0}; modelo(a); sceGuCallList(sub[c[i]]); USA(c[i]); n_vert += m->nv; n_obj++; }
        sceGuDepthMask(0); if (cielo_tarde) sceGuDepthRange(65535, 0); else sceGuEnable(GU_DEPTH_TEST);
        sceGuEnable(GU_FOG); sceGuSetMatrix(GU_VIEW, (ScePspFMatrix4 *)&mv);
}
static void escena(int que, float t)
{
    n_vert = n_obj = n_pose = t_pose = 0;
    sceGuClearColor(0xFFC0A080); sceGuClearDepth(0); sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGuSetMatrix(GU_PROJECTION, (ScePspFMatrix4 *)&mp);
    sceGuDisable(GU_LIGHTING); sceGuEnable(GU_CLIP_PLANES);
    if ((que & CIELO) && !cielo_tarde) cielo();
    sceGuEnable(GU_FOG); sceGuSetMatrix(GU_VIEW, (ScePspFMatrix4 *)&mv);
    celda();
    const Inst *o = I;
    for (int tipo = 0; tipo < 4; tipo++) {
        const Inst *fin = o + C->nin[tipo];
        if (!(que >> tipo & 1)) { o = fin; continue; }
        if (tipo == 2 && cielo_tarde && (que & CIELO)) cielo();
        if (tipo == 3) luces(1);
        for (; o < fin; o++) {
            if (o->oc != 0xFFFF && !(ve[o->oc >> 3] >> (o->oc & 7) & 1)) continue;
            float d = entra(o->e, o->dist); if (d < 0) continue;
            int m = o->m[d < o->corte[0] ? 0 : d < o->corte[1] ? 1 : 2];
            if (!M[m].np) continue;
            if (M[m].fmt == 3) { personaje(o->moby, m, o->mat, t + (o - I) * .37f); continue; }
            if (tipo == 2) sceGuColor(o->col);
            modelo(o->mat); sceGuCallList(sub[m]); USA(m); n_vert += M[m].nv; n_obj++;
        }
    }
    if (que & (MOBY | VEINTE)) {
        luces(1); float gx = atan2f(fx[1], fx[0]);
        if (que & MOBY) suelto(C->ratchet, ojo[0] + fx[0] * 5, ojo[1] + fx[1] * 5, ojo[2] - 1.8f, gx, 5, t);
        if (que & VEINTE) for (int i = 0; i < 20 && ntropa; i++) {
            float d = 6 + (i / 5) * 5, l = (i % 5 - 2) * d * .3f;
            suelto(tropa[i % ntropa], ojo[0] + fx[0] * d + fr[0] * l, ojo[1] + fx[1] * d + fr[1] * l, ojo[2] - 1.8f, gx + 3.14f, d, t + i * 1.7f);
        }
        luces(0);
    }
}
static void inicio(void)
{
    static u32 l[4096] __attribute__((aligned(64)));
    sceGuInit(); sceGuStart(GU_DIRECT, l);
    sceGuDrawBuffer(GU_PSM_8888, (void *)0, ANCHO); sceGuDispBuffer(480, 272, (void *)0x88000, ANCHO); sceGuDepthBuffer((void *)0x110000, ANCHO);
    sceGuOffset(2048 - 240, 2048 - 136); sceGuViewport(2048, 2048, 480, 272); sceGuDepthRange(65535, 0);
    sceGuScissor(0, 0, 480, 272); sceGuEnable(GU_SCISSOR_TEST); sceGuDepthFunc(GU_GEQUAL); sceGuEnable(GU_DEPTH_TEST);
    sceGuDisable(GU_CULL_FACE); sceGuShadeModel(GU_SMOOTH); sceGuAlphaFunc(GU_GREATER, 32, 255);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0); sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuTexFilter(GU_LINEAR_MIPMAP_NEAREST, GU_LINEAR); sceGuTexWrap(GU_REPEAT, GU_REPEAT); sceGuTexLevelMode(GU_TEXTURE_AUTO, 0);
    sceGuFog(100, 720, 0xFFC0A080); sceGuFinish(); espera(); sceGuDisplay(1);
}

#ifdef JUNTO
#include "../junto/dibujo.h"
#else
/* ---- medir ---- */
typedef struct { float cpu, pose, ge, vert, obj, npose; } Med;
static const struct { const char *n; int q; } PR[] = { {"vacio", 0}, {"cielo", CIELO}, {"terreno", TERR}, {"objetos fijos", TIES}, {"plantas", SHRUB},
    {"mobys + Ratchet", MOBY}, {"20 personajes", VEINTE}, {"escenario", CIELO | TERR | TIES | SHRUB}, {"todo", 31}, {"todo + 20 personajes", 63} };
#define NP 10
#define NV 96
static Med r[NP][NV]; static float real[2][NV]; static int nvis;
static void mide(int p, int v, float t)
{
    Med a = {0}; en = PR[p].n; en_vista = v;
    for (int k = 0; k < 3; k++) {
        sceKernelDcacheWritebackInvalidateAll(); sceKernelIcacheInvalidateAll();
        u32 t0 = us(); sceGuStart(GU_SEND, lista[0]); escena(PR[p].q, t + k); sceGuFinish(); u32 t1 = us();
        sceKernelDcacheWritebackAll(); u32 t2 = us(); sceGuSendList(GU_TAIL, lista[0], 0); espera(); u32 t3 = us();
        if (!k) continue;    /* el primero calienta */
        a.cpu += t1 - t0; a.pose += t_pose; a.ge += t3 - t2; a.vert += n_vert; a.obj += n_obj; a.npose += n_pose;
    }
    float *d = (float *)&a, *s = (float *)&r[p][v]; for (int i = 0; i < 6; i++) s[i] = d[i] / 2;
    r[p][v].cpu /= 1000; r[p][v].pose /= 1000; r[p][v].ge /= 1000;
}
static float solapado(int que, float t)    /* la CPU arma un cuadro mientras el GE dibuja el anterior, como en el juego */
{
    u32 t0 = 0; en = "solapado";
    for (int k = 0; k < 6; k++) {
        if (k == 2) t0 = us();
        sceGuStart(GU_SEND, lista[k & 1]); escena(que, t + k); sceGuFinish(); sceKernelDcacheWritebackAll();
        espera(); sceGuSendList(GU_TAIL, lista[k & 1], 0);
    }
    u32 t1 = us(); espera(); return (t1 - t0) / 4000.f;
}
static int cmp(const void *a, const void *b) { float x = *(float *)a, y = *(float *)b; return (x > y) - (x < y); }
static void tres(float *v, float *o) { float s = 0; qsort(v, nvis, 4, cmp); for (int i = 0; i < nvis; i++) s += v[i]; o[0] = s / nvis; o[1] = v[nvis * 9 / 10]; o[2] = v[nvis - 1]; }
static void foto(int n)
{
    static u8 b[54 + 240 * 3 * 136]; char p[256]; u32 v[13] = {sizeof b, 0, 54, 40, 240, 136, 1 | 24 << 16, 0, sizeof b - 54, 2835, 2835, 0, 0};
    b[0] = 'B'; b[1] = 'M'; memcpy(b + 2, v, 52); u8 *o = b + 54;
    for (int y = 135; y >= 0; y--) for (int x = 0; x < 240; x++, o += 3) { u32 c = ((volatile u32 *)0x44000000)[y * 2 * ANCHO + x * 2]; o[0] = c >> 16; o[1] = c >> 8; o[2] = c; }
    snprintf(p, sizeof p, "%scapturas/n%lu_%02d.bmp", dir, C->nivel, n); FILE *f = fopen(p, "wb"); if (f) { fwrite(b, 1, sizeof b, f); fclose(f); }
}
static int salir(int a, int b, void *c) { sceKernelExitGame(); return 0; }
static int avisos(SceSize n, void *a) { sceKernelRegisterExitCallback(sceKernelCreateCallback("salir", salir, 0)); sceKernelSleepThreadCB(); return 0; }

int main(int argc, char **argv)
{
    char p[256]; strncpy(dir, argv[0], sizeof dir - 1); char *s = strrchr(dir, '/'); if (s) s[1] = 0;
    sceKernelStartThread(sceKernelCreateThread("avisos", avisos, 0x11, 0x1000, 0, 0), 0, 0);
    scePowerSetClockFrequency(333, 333, 166); pspDebugScreenInit(); pspDebugScreenPrintf("Cargando el nivel...\n");
    snprintf(p, sizeof p, "%snivel.bin", dir); FILE *f = fopen(p, "rb"); if (!f) { pspDebugScreenPrintf("Falta %s\n", p); sceKernelSleepThread(); }
    { char q[256]; snprintf(q, sizeof q, "%spasos.txt", dir); sceIoRemove(q); } anota("1 abre el nivel");
    fseek(f, 0, SEEK_END); u32 tam = ftell(f); rewind(f); B = memalign(64, tam); if (!B || fread(B, 1, tam, f) != tam) { pspDebugScreenPrintf("No se pudo leer\n"); sceKernelSleepThread(); } fclose(f);
    C = (Cab *)B; T = (Tex *)(B + C->tex); M = (Malla *)(B + C->malla); I = (Inst *)(B + C->inst); K = (Clase *)(B + C->clase); E = (void *)(B + C->est);
    for (u32 i = 0; i < C->ncl && ntropa < 8; i++) if (i != C->ratchet && K[i].nj >= 30 && K[i].nk >= 20) tropa[ntropa++] = i;
    cx = 1 / sqrtf(1 + TX * TX); sx = TX * cx; cy_ = 1 / sqrtf(1 + TY * TY); sy_ = TY * cy_;
    anota("2 nivel leido: %u KB", (unsigned)tam / 1024); inicio(); anota("3 GE listo"); prepara(); sceKernelDcacheWritebackAll(); anota("4 listas fijas: %d", fijas);
    snprintf(p, sizeof p, "%scapturas", dir); sceIoMkdir(p, 0777);
    u32 ini = us(); int cel = 0; SceCtrlData pad;
    for (u32 e = 0; e < C->nest; e++) for (int g = 0; g < 4 && nvis < NV; g++) {
        camara(E[e], g * 1.5708f + .4f, -.12f); cel += celda();
        for (int q = 0; q < NP; q++) mide(q, nvis, e * 3 + g);
        real[0][nvis] = solapado(31, e * 3); real[1][nvis] = solapado(63, e * 3); nvis++;
        anota("vista %d: escenario CPU %.1f GE %.1f | todo CPU %.1f GE %.1f vert %.0f | solapado %.1f | +20 %.1f", nvis - 1, r[7][nvis-1].cpu, r[7][nvis-1].ge, r[8][nvis-1].cpu, r[8][nvis-1].ge, r[8][nvis-1].vert, real[0][nvis-1], real[1][nvis-1]);
        /* foto y vista en pantalla: el último cuadro queda en el búfer de dibujo */
        if (g == 0) { sceGuStart(GU_DIRECT, lista[0]); escena(e & 1 ? 63 : 31, e * 3); sceGuFinish(); en = "foto"; espera(); foto(e); }
        sceDisplaySetFrameBuf((void *)0x44000000, ANCHO, PSP_DISPLAY_PIXEL_FORMAT_8888, 1);
    }
    float seg = (us() - ini) / 1e6f, o[3], q[3], x[NV];
    snprintf(p, sizeof p, "%svistas.csv", dir); f = fopen(p, "w");
    if (f) { fprintf(f, "vista;parte;cpu;pose;ge;vert;obj;poses;real;real20\n"); for (int v = 0; v < nvis; v++) for (int k = 0; k < NP; k++) { Med *m = &r[k][v]; fprintf(f, "%d;%s;%.2f;%.2f;%.2f;%.0f;%.0f;%.0f;%.2f;%.2f\n", v, PR[k].n, m->cpu, m->pose, m->ge, m->vert, m->obj, m->npose, real[0][v], real[1][v]); } fclose(f); }
    static char txt[8192]; int n = 0;
    #define S(...) n += snprintf(txt + n, sizeof txt - n, __VA_ARGS__)
    S("nivel %lu, %d vistas (%d con visibilidad), CPU %d MHz, bus %d, libre %u KB, listas %d, %.0f s\n", C->nivel, nvis, cel, scePowerGetCpuClockFrequencyInt(), scePowerGetBusClockFrequencyInt(), (unsigned)sceKernelTotalFreeMemSize() / 1024, fijas, seg);
    S("ms: media / peor 10%% / maximo\n%-22s %-19s %-19s %-8s %-8s %s\n", "parte", "CPU", "GE", "pose", "vertices", "objetos (poses)");
    for (int k = 0; k < NP; k++) {
        float po = 0, ve_ = 0, ob = 0, np = 0;
        for (int v = 0; v < nvis; v++) { po += r[k][v].pose; ve_ += r[k][v].vert; ob += r[k][v].obj; np += r[k][v].npose; }
        for (int v = 0; v < nvis; v++) x[v] = r[k][v].cpu; tres(x, o); for (int v = 0; v < nvis; v++) x[v] = r[k][v].ge; tres(x, q);
        S("%-22s %5.1f %5.1f %5.1f   %5.1f %5.1f %5.1f   %5.1f    %-8.0f %.0f (%.0f)\n", PR[k].n, o[0], o[1], o[2], q[0], q[1], q[2], po / nvis, ve_ / nvis, ob / nvis, np / nvis);
    }
    tres(real[0], o); tres(real[1], q);
    S("cuadro solapado, todo:               %5.1f %5.1f %5.1f\ncuadro solapado, + 20 personajes:    %5.1f %5.1f %5.1f\n", o[0], o[1], o[2], q[0], q[1], q[2]);
    snprintf(p, sizeof p, "%smedida.txt", dir); f = fopen(p, "w"); if (f) { fwrite(txt, 1, n, f); fclose(f); }
    anota("5 fin"); sceGuTerm(); pspDebugScreenInit(); pspDebugScreenPrintf("LISTO: medida.txt guardado. X para salir.\n\ncuadro completo: %.1f ms\ncon 20 personajes: %.1f ms\n", o[0], q[0]);
    do { sceCtrlReadBufferPositive(&pad, 1); sceDisplayWaitVblankStart(); } while (!(pad.Buttons & PSP_CTRL_CROSS));
    sceKernelExitGame(); return 0;
}
#endif
