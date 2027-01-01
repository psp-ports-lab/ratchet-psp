/* Se incluye en dibujo/main.c: dibuja lo que la lógica tiene en la memoria del juego. */
#include "junto.h"
volatile u32 dib_t_fin; u32 dib_poses, dib_objetos, dib_vert, dib_t_poses, dib_moviles;
static short clase_de[4096]; int dib_tiene(int cl) { return cl >= 0 && cl < 4096 && clase_de[cl] >= 0; }
static u32 PANT[2] = { 0, 0x88000 };
#define R8(a) (log_ram[a])
#define R32(a) (*(u32 *)(log_ram + (a)))
#define RF(a) ((float *)(log_ram + (a)))
static void ge_termina(int id) { dib_t_fin = us(); }

/* Pose de un personaje desde los dos cuadros de animación que mezcla el juego. Encima van, como en el original (0x252018): las animaciones
 * parciales de +0x60 (un brazo que apunta mientras las piernas corren) y los giros de +0x64 (la mirada, las torretas, las cabezas grandes). */
#ifndef POSAVIEJA
/* Huesos que hacen falta para dibujar la malla g de la clase c: los de sus partes y los que los sostienen. El modelo lejano usa bastantes menos. */
static u32 so_lista(u32 m, int *filas); static u32 so_video; static int so_k;
static u8 *hace_falta(int c, int g, int n, const Hueso *h, u32 mo)
{
    static u8 *hf[512]; static const void *de; if (de != B) { memset(hf, 0, sizeof hf); de = B; } u32 q = c * 2 + (g != K[c].m[0]); if (q >= 512) return 0; if (hf[q]) return hf[q];
    u8 *u = malloc(n); if (!u) return 0; memset(u, 0, n); for (int z = 0; z < 2; z++) { int g2 = z ? K[c].metal : g; if (g2 == 0xFFFF) break; const Parte *p = (Parte *)(B + M[g2].partes); for (int i = 0; i < M[g2].np; i++, p++) for (int j = 0; j < (p->cero & 1 ? 1 : p->nh); j++) for (int b = p->h[j]; b >= 0 && b < n && !u[b]; b = h[b].padre) u[b] = 1; }      /* los del modelo y los del metal */
    { int fi = 0; u32 q_ = so_lista(mo, &fi); for (int k = 0; q_ && k < fi;) { const u8 *z = &R8(q_ + k * 16); int j0 = *z ? *(u16 *)(z + 4) : *(int *)(z + 4), j1 = *z ? *(u16 *)(z + 6) : j0; if (*z > 1) break; for (int t = 0; t < 2; t++) for (int b = t ? j1 : j0; b >= 0 && b < n && !u[b]; b = h[b].padre) u[b] = 1; if (z[1]) break; k += *z ? 3 : 2; } }      /* y los de la sombra */
    return hf[q] = u;
}
#endif
static int dib_metal;      /* objetos con metal en la imagen */
static int posa_viva(int c, u32 mo, int g)
{
    static float tr[128][4] __attribute__((aligned(16))), es[128][4] __attribute__((aligned(16))), ep[128][4] __attribute__((aligned(16))); static u8 hay[128];
    Clase *k = &K[c]; Hueso *h = (Hueso *)(B + k->j); int n = k->nj; u32 f[2] = { R32(mo + 0x68), R32(mo + 0x6c) }, pc = R32(mo + 0x24);
    if (f[1] - 1 >= 0x1ff0000 || (f[1] & 15) || *(u16 *)&R8(f[1] + 8) != n * 8) f[1] = f[0];
#ifdef VESUB
    if (*(s16 *)&R8(mo + 0xa6) == 12) { static int z; if (z++ % 60 == 0) { float *w = RF(f[0]); anota("posa tendero: %06x huesos %d, cuadro %08x %08x %08x %08x", (unsigned)f[0], n, (unsigned)R32(f[0]), (unsigned)R32(f[0] + 4), (unsigned)R32(f[0] + 8), (unsigned)R32(f[0] + 12)); (void)w; } }
#endif
    if (f[0] - 1 >= 0x1ff0000 || (f[0] & 15) || *(u16 *)&R8(f[0] + 8) != n * 8) return 0;
    if (!ibs[c]) { ibs[c] = memalign(16, n * sizeof(M4)); for (int i = 0; i < n; i++) for (int a = 0; a < 4; a++) { memcpy(ibs[c][i].m[a], h[i].ib + a * 3, 12); ibs[c][i].m[a][3] = a == 3; } }
    float u = *RF(mo + 0x54), w2[2]; if (!(u >= 0 && u <= 1)) u = 0; if (f[0] == f[1]) u = 0; w2[0] = 1 - u; w2[1] = u;
    const float *re = RF(R32(pc + 0x18)); memset(hay, 0, n);
#ifndef POSAVIEJA
    const u8 *hf = hace_falta(c, g, n, h, mo); static const float cte[4] __attribute__((aligned(16))) = { 1 / 1024.f, 1 / 1024.f, 1 / 1024.f, 0 };
    __asm__ volatile("lv.q C530,0(%0)\n" :: "r"(cte)); for (int i = 0; i < n; i++) __asm__ volatile("ulv.q C500,0(%1)\nvmul.q C500,C500,C530\nvmov.q C500,C500[X,Y,Z,1]\nsv.q C500,0(%0)\n" :: "r"(tr[i]), "r"(re + i * 4) : "memory");
#else
    for (int i = 0; i < n; i++) { tr[i][0] = re[i * 4] * (1 / 1024.f); tr[i][1] = re[i * 4 + 1] * (1 / 1024.f); tr[i][2] = re[i * 4 + 2] * (1 / 1024.f); }
#endif
    for (int q = 0; q < 2; q++) {
        float w = w2[q]; if (w == 0) continue; const u16 *cab = (u16 *)&R8(f[q]); const u8 *d = &R8(f[q] + 16);
        const u16 *s = (u16 *)(d + n * 8);
        for (int i = 0; i < cab[5]; i++, s += 4) { int j = s[3] & 255, m = s[3] >> 15 ? 1 : 2; if (j >= n) continue; float (*o)[4] = m == 1 ? es : ep; if (!(hay[j] & m)) { hay[j] |= m; o[j][0] = o[j][1] = o[j][2] = 1; } for (int a = 0; a < 3; a++) o[j][a] += (s[a] * (1 / 4096.f) - 1) * w; }
        const s16 *t = (s16 *)(d + cab[6]);
        for (int i = 0; i < cab[7]; i++, t += 4) { int j = t[3] & 255; if (j < n) for (int a = 0; a < 3; a++) tr[j][a] += (t[a] - re[j * 4 + a]) * (1 / 1024.f) * w; }
    }
#if !defined(POSAVIEJA) && !defined(SINGIROS)
    /* hay & 4: el giro de ese hueso ya está en qx. Las direcciones que guarda el juego son de la memoria rápida de la PS2: 64 bytes por hueso */
    static float qx[128][4] __attribute__((aligned(16))); const s16 *c0 = (s16 *)&R8(f[0] + 16), *c1 = (s16 *)&R8(f[1] + 16);
#define GIRO_BASE(j) if (!(hay[j] & 4)) { hay[j] |= 4; const s16 *a_ = c0 + (j) * 4, *b_ = c1 + (j) * 4; float d_ = 0, l_ = 0, *q_ = qx[j]; for (int i = 0; i < 4; i++) q_[i] = a_[i] * (1 / 32768.f); \
        if (u != 0) { for (int i = 0; i < 4; i++) d_ += q_[i] * b_[i]; float e_ = (d_ < 0 ? -u : u) * (1 / 32768.f); for (int i = 0; i < 4; i++) q_[i] = q_[i] * (1 - u) + b_[i] * e_; } \
        for (int i = 0; i < 4; i++) l_ += q_[i] * q_[i]; l_ = l_ > 0 ? 1 / sqrtf(l_) : 0; for (int i = 0; i < 4; i++) q_[i] *= l_; }
#define ESCALA_BASE(j) if (!(hay[j] & 1)) { hay[j] |= 1; es[j][0] = es[j][1] = es[j][2] = 1; }
#define RAPIDA(a) ((a) >> 14 == 0x70000000 >> 14 || (a) >> 14 == 0x02000000 >> 14)      /* en el port vive detrás de la RAM */
#define VALE(a) ((a) >= 0x1000 && (a) < 0x1fff000 && !((a) & 3))
    /* mezcla con peso w: giro (por el lado corto), escala si `se`, lugar */
#define MEZCLA(j, q, e, t, w, se) { float *o = qx[j], k_ = 1 - (w), d_ = 0, l_ = 0; for (int i = 0; i < 4; i++) d_ += o[i] * (q)[i]; float e_ = d_ * k_ * (w) < 0 ? -(w) : (w); for (int i = 0; i < 4; i++) o[i] = o[i] * k_ + (q)[i] * e_, l_ += o[i] * o[i]; \
        l_ = l_ > 0 ? 1 / sqrtf(l_) : 0; for (int i = 0; i < 4; i++) o[i] *= l_; if (se) ESCALA_BASE(j) if (hay[j] & 1) for (int i = 0; i < 3; i++) es[j][i] = es[j][i] * k_ + (e)[i] * (w); for (int i = 0; i < 3; i++) tr[j][i] = tr[j][i] * k_ + (t)[i] * (1 / 1024.f) * (w); }
    { int vu = 0; for (u32 s = R32(mo + 0x60); VALE(s) && vu < 16; s = R32(s + 0x1c), vu++) { int m = *(u16 *)&R8(s + 2); float w = *RF(s + 8); u32 e = R32(s + 0x10); if (!(w > 0 && w <= 1) || m > 128 || !VALE(e)) continue;
        for (; m--; e += 48) { int j = R32(e + 0x2c) >> 6 & 127; if (j >= n || !RAPIDA(R32(e + 0x2c)) || (hf && !hf[j])) continue; const float *q = RF(e); GIRO_BASE(j) MEZCLA(j, q, q + 4, q + 8, w, R32(e + 0x1c)) } } }
    { int vu = 0; for (u32 s = R32(mo + 0x64); VALE(s) && vu < 64; s = R32(s + 8), vu++) { int j = R32(s + 4) >> 6 & 127; if (j >= n || !RAPIDA(R32(s + 4)) || (hf && !hf[j])) continue; const float *b = RF(s + 16), *e = b + 4, *t = b + 8; GIRO_BASE(j)
        if (R8(s + 3)) { float w = *RF(s + 12); MEZCLA(j, b, e, t, w, 1) continue; }
        float *o = qx[j], a[4]; memcpy(a, o, 16); o[0] = b[0] * a[3] + a[0] * b[3] + a[1] * b[2] - b[1] * a[2]; o[1] = b[1] * a[3] + a[1] * b[3] + a[2] * b[0] - b[2] * a[0]; o[2] = b[2] * a[3] + a[2] * b[3] + a[0] * b[1] - b[0] * a[1]; o[3] = b[3] * a[3] - (a[0] * b[0] + a[1] * b[1] + a[2] * b[2]);
        ESCALA_BASE(j) for (int i = 0; i < 3; i++) es[j][i] *= e[i], tr[j][i] += t[i] * (1 / 1024.f); } }
#ifdef VEGIROS
    { static u32 nv, ns, nm; static u8 av[4096]; nv++; int cl = *(s16 *)&R8(mo + 0xa6); if (R32(mo + 0x60)) ns++; if (R32(mo + 0x64)) nm++; if ((R32(mo + 0x60) || R32(mo + 0x64)) && cl >= 0 && cl < 4096 && !av[cl]) { av[cl] = 1; char l[200] = ""; for (int j = 0; j < n; j++) if (hay[j] & 4 && strlen(l) < 180) snprintf(l + strlen(l), 12, " %d", j); anota("[giros] clase %d: parcial %x giros %x, huesos%s", cl, (unsigned)R32(mo + 0x60), (unsigned)R32(mo + 0x64), l); } if (nv % 20000 == 0) anota("[giros] %u poses, %u con parcial, %u con giros", (unsigned)nv, (unsigned)ns, (unsigned)nm); }
#endif
#endif
#ifndef POSAVIEJA
    /* Lo mismo que la versión en C de abajo, con el VFPU: mezcla de los dos giros, giro normalizado a matriz (producto de sus dos matrices de 4x4),
     * escala propia, unión al padre, escala que no se hereda y paso a la posición de reposo. */
    const u8 *p0 = &R8(f[0] + 16), *p1 = &R8(f[1] + 16); const M4 *ib = ibs[c]; float w3[4] __attribute__((aligned(16))) = { 1 - u, u, -u, 0 };
    __asm__ volatile("lv.q C530,0(%0)\n" :: "r"(w3));
    for (int i = 0; i < n; i++, p0 += 8, p1 += 8) {
        if (hf && !hf[i]) continue;
#ifndef SINGIROS
        if (hay[i] & 4) __asm__ volatile("lv.q C500,0(%0)\n" :: "r"(qx[i])); else
#endif
        __asm__ volatile("lv.s S520,0(%0)\nlv.s S521,4(%0)\nvs2i.p C500,C520\nvi2f.q C500,C500,0\n" :: "r"(p0));
        if (u != 0 && !(hay[i] & 4)) __asm__ volatile("lv.s S520,0(%0)\nlv.s S521,4(%0)\nvs2i.p C510,C520\nvi2f.q C510,C510,0\nvdot.q S520,C500,C510\nvmov.s S521,S531\nvcmp.s LT,S520,S533\nvcmovt.s S521,S532,0\n"
            "vscl.q C500,C500,S530\nvscl.q C510,C510,S521\nvadd.q C500,C500,C510\n" :: "r"(p1));
        __asm__ volatile("vdot.q S520,C500,C500\nvrsq.s S520,S520\nvscl.q C500,C500,S520\n"
            "vmov.q C000,C500[W,-Z,Y,X]\nvmov.q C010,C500[Z,W,-X,Y]\nvmov.q C020,C500[-Y,X,W,Z]\nvmov.q C030,C500[-X,-Y,-Z,W]\n"
            "vmov.q C100,C500[W,-Z,Y,-X]\nvmov.q C110,C500[Z,W,-X,-Y]\nvmov.q C120,C500[-Y,X,W,-Z]\nvmov.q C130,C500\nvmmul.q M200,M000,M100\nlv.q C230,0(%0)\n" :: "r"(tr[i]));
        if (hay[i] & 1) __asm__ volatile("lv.q C520,0(%0)\nvscl.t C200,C200,S520\nvscl.t C210,C210,S521\nvscl.t C220,C220,S522\n" :: "r"(es[i]));
        if (h[i].padre < 0) __asm__ volatile("vmmov.q M000,M200\n"); else __asm__ volatile("lv.q C100,0(%0)\nlv.q C110,16(%0)\nlv.q C120,32(%0)\nlv.q C130,48(%0)\nvmmul.q M000,M100,M200\n" :: "r"(&pose[h[i].padre]));
        __asm__ volatile("sv.q C000,0(%0)\nsv.q C010,16(%0)\nsv.q C020,32(%0)\nsv.q C030,48(%0)\n" :: "r"(&pose[i]) : "memory");
        if (hay[i] & 2) __asm__ volatile("lv.q C520,0(%0)\nvscl.t C000,C000,S520\nvscl.t C010,C010,S521\nvscl.t C020,C020,S522\n" :: "r"(ep[i]));
        __asm__ volatile("lv.q C100,0(%1)\nlv.q C110,16(%1)\nlv.q C120,32(%1)\nlv.q C130,48(%1)\nvmmul.q M200,M000,M100\nsv.q C200,0(%0)\nsv.q C210,16(%0)\nsv.q C220,32(%0)\nsv.q C230,48(%0)\n" :: "r"(&hueso[i]), "r"(&ib[i]) : "memory");
    }
#else
    const s16 *p0 = (s16 *)&R8(f[0] + 16), *p1 = (s16 *)&R8(f[1] + 16);
    for (int i = 0; i < n; i++, p0 += 4, p1 += 4) {
        float x, y, z, w;
        if (u == 0) x = p0[0], y = p0[1], z = p0[2], w = p0[3];
        else { float a = 1 - u, b = p0[0] * p1[0] + p0[1] * p1[1] + p0[2] * p1[2] + p0[3] * p1[3] < 0 ? -u : u; x = p0[0] * a + p1[0] * b; y = p0[1] * a + p1[1] * b; z = p0[2] * a + p1[2] * b; w = p0[3] * a + p1[3] * b; }
        w = -w;      /* el juego guarda el giro inverso */
        float s = 2 / (x * x + y * y + z * z + w * w), xs = x * s, ys = y * s, zs = z * s;
        float xx = x * xs, yy = y * ys, zz = z * zs, xy = x * ys, xz = x * zs, yz = y * zs, wx = w * xs, wy = w * ys, wz = w * zs;
        M4 l = {{{1 - yy - zz, xy + wz, xz - wy, 0}, {xy - wz, 1 - xx - zz, yz + wx, 0}, {xz + wy, yz - wx, 1 - xx - yy, 0}, {tr[i][0], tr[i][1], tr[i][2], 1}}};
        if (hay[i] & 1) for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) l.m[a][b] *= es[i][a];
        if (h[i].padre < 0) pose[i] = l; else mul(&pose[i], &pose[h[i].padre], &l);
        if (hay[i] & 2) { M4 q = pose[i]; for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) q.m[a][b] *= ep[i][a]; mul(&hueso[i], &q, &ibs[c][i]); }
        else mul(&hueso[i], &pose[i], &ibs[c][i]);
    }
#endif
#ifdef VEGIROS
    { extern void log_hueso(u32, int, float *); extern void reg_vacia(void); static u32 cu, com, mal; static float peor; if (R32(mo + 0x64) && ++cu % 7 == 0) { int j = -1, G = 0, z = cu / 7 % 8; for (u32 q = R32(mo + 0x64); VALE(q); q = R32(q + 8)) { int b = R32(q + 4) >> 6 & 127; if (b < n && (!hf || hf[b])) { j = b; G = R8(q); if (!z--) break; } }
        if (j >= 0) { float o[16], e = 0, l = 0; log_hueso(mo, G, o); for (int a = 0; a < 4; a++) for (int b = 0; b < 3; b++) { float x = pose[j].m[a][b] * (a == 3 ? 1024 : 1), d = fabsf(x - o[a * 4 + b]) / (a == 3 ? 1024 : 1); if (d > e) e = d; l += fabsf(o[a * 4 + b]); } com++; char md[120] = ""; for (u32 q = R32(mo + 0x64); VALE(q) && strlen(md) < 90; q = R32(q + 8)) snprintf(md + strlen(md), 24, "%d:%d:%.2f ", (int)(R32(q + 4) >> 6 & 127), R8(q + 3), *RF(q + 12)); if (e > .01f || e != e) { if (mal++ < 12) anota("[giros] distinto: u %.3f parcial %x modos %s clase %d hueso %d, %.3f (giro propio %d) nuestro %.2f %.2f %.2f juego %.2f %.2f %.2f", u, (unsigned)R32(mo + 0x60), md, *(s16 *)&R8(mo + 0xa6), j, e, hay[j], pose[j].m[0][0], pose[j].m[1][1], pose[j].m[3][0], o[0], o[5], o[12] / 1024), reg_vacia(); } else if (e > peor) peor = e;
            if (com % 1000 == 0 || com == 20 || com == 200) anota("[giros] comparados %u huesos, %u distintos, peor de los iguales %.5f", (unsigned)com, (unsigned)mal, peor), reg_vacia(); } } }
    /* lo mismo con las parciales: la tabla de la clase (+0x1c) dice qué articulación llega a cada hueso (el último de su cadena) */
    { static u32 cp, mp, vv; static float pp; extern void log_hueso(u32, int, float *); u32 q = R32(mo + 0x60), T = R32(R32(mo + 0x24) + 0x1c); if (q && VALE(T)) { int N = R32(T); float pw = *RF(q + 8); for (int v = 0; v < 2 && N > 0 && N < 200; v++) { int G = vv++ % N; u32 ca = R32(T + 4 + G * 4); if (!VALE(ca)) continue; int j = R8(ca + 3 + *(u16 *)&R8(ca)); if (j >= n || (hf && !hf[j])) continue; int toca = 0; for (int k = j; k >= 0; k = h[k].padre) toca |= hay[k] & 4; if (!toca) continue;
        float o[16], d = 0; log_hueso(mo, G, o); for (int a = 0; a < 4; a++) for (int k = 0; k < 3; k++) { float x = fabsf(pose[j].m[a][k] - o[a * 4 + k] * (a == 3 ? 1 / 1024.f : 1)); if (x > d) d = x; }
        if (d > .01f) { if (mp++ < 12) anota("[giros] parcial distinta: clase %d hueso %d (propio %d), %.3f, u %.2f peso %.2f", *(s16 *)&R8(mo + 0xa6), j, hay[j], d, u, pw); } else if (d > pp) pp = d; if (++cp % 50 == 0) anota("[giros] parciales: %u comparadas, %u distintas, peor de las iguales %.5f", (unsigned)cp, (unsigned)mp, pp); } } }
#endif
#ifdef VEPANEL
    { static int v; if (R32(mo + 0x24) && *(s16 *)&R8(mo + 0xa6) == VEPANEL && v < 3) { v++; u32 pv = R32(mo + 0x78); anota("panel %06x: huesos %d u %.2f cuadros %06x %06x", (unsigned)mo, n, u, (unsigned)f[0], (unsigned)f[1]); for (int i = 0; i < n; i++) anota("  %d padre %d tr %.3f %.3f %.3f hay %d es %.3f %.3f %.3f ep %.3f %.3f %.3f pose %.3f %.3f %.3f ib %.3f %.3f %.3f | %.3f %.3f %.3f", i, h[i].padre, tr[i][0], tr[i][1], tr[i][2], hay[i], es[i][0], es[i][1], es[i][2], ep[i][0], ep[i][1], ep[i][2], pose[i].m[3][0], pose[i].m[3][1], pose[i].m[3][2], h[i].ib[9], h[i].ib[10], h[i].ib[11], h[i].ib[0], h[i].ib[4], h[i].ib[8]);
        for (int i = 0; i < 6 && pv < 0x2000000; i++) { float *q = RF(pv + i * 16); anota("  pv %d: %.3f %.3f %.3f %.3f", i, q[0], q[1], q[2], q[3]); } } }
#endif
    return 1;
}

#ifdef COMPARAPOSA
#include "posa_vieja.h"
#endif
/* ---- dibujo ordenado: cada cambio de textura vacía la caché del GE (unos 7 us en la consola), así que se junta todo lo que usa la misma.
 * Grupos: opaco cerca, opaco lejos, cielo, transparente lejos, transparente cerca. Cerca no hay niebla que se note, y apagarla ahorra relleno. */
static int ordenado; static u32 **geo, **lmat, *ltex[513]; static u16 *p0; static void prepara_vista(void);
static u32 *corta_lista(u32 *buf) { int n = sceGuFinish(); u32 *r = pide(16, n); if (!r) { anota("sin memoria para listas"); sceKernelSleepThread(); } memcpy(r, (void *)((u32)buf | 0x40000000), n); return r; }
static void prepara_orden(void)
{
    u32 *tmp = tmp_listas, np = 0; sceKernelDcacheWritebackInvalidateAll();
    /* Lo translúcido de cada modelo va después de lo opaco; si no, su profundidad tapa lo que tiene detrás. */
    { int cam = 0; for (u32 i = 0; i < C->nm; i++) { Parte *P = (Parte *)(B + M[i].partes); int n = M[i].np; for (int a = 1; a < n; a++) { Parte x = P[a]; int fx_ = x.tex != 0xFFFF && T[x.tex].alfa, j = a; while (j && !fx_ && P[j - 1].tex != 0xFFFF && T[P[j - 1].tex].alfa) { P[j] = P[j - 1]; j--; } if (j != a) { P[j] = x; cam++; } } } anota("partes adelantadas por ser opacas: %d", cam); }
    p0 = calloc(C->nm, 2); for (u32 i = 0; i < C->nm; i++) { p0[i] = np; np += M[i].np; } geo = calloc(np, sizeof *geo);
    for (u32 i = 0; i < C->nm; i++) for (int k = 0; k < M[i].np; k++) {
        Parte *p = (Parte *)(B + M[i].partes) + k; const u16 *n = (u16 *)(B + p->tiras); int vt = tipo_vert(p, M[i].fmt);
        sceGuStart(GU_CALL, tmp); sceGuTexScale(p->R, p->R); for (int q = 0; q < p->nt; q++) sceGuDrawArray(GU_TRIANGLE_STRIP, q ? 0 : vt, n[q], 0, q ? 0 : B + p->v); geo[p0[i] + k] = corta_lista(tmp);
    }
    for (u32 t = 0; t <= C->ntex; t++) {
        sceGuStart(GU_CALL, tmp);
        if (t == C->ntex) { sceGuDisable(GU_TEXTURE_2D); sceGuDisable(GU_ALPHA_TEST); sceGuDisable(GU_BLEND); }
        else { sceGuEnable(GU_TEXTURE_2D); sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0); sceGuClutLoad(32, PALETA(t)); sceGuTexMode(GU_PSM_T8, T[t].niv - 1, 0, 1); for (int i = 0; i < T[t].niv; i++) sceGuTexImage(i, T[t].w >> i, T[t].h >> i, T[t].bw[i], PIX(t, i));
            if (T[t].alfa) { sceGuEnable(GU_ALPHA_TEST); sceGuEnable(GU_BLEND); } else { sceGuDisable(GU_ALPHA_TEST); sceGuDisable(GU_BLEND); } }
        ltex[t] = corta_lista(tmp);
    }
    u32 ni = C->nin[0] + C->nin[1] + C->nin[2]; lmat = calloc(ni, sizeof *lmat);
    for (u32 i = 0; i < ni; i++) { sceGuStart(GU_CALL, tmp); modelo(I[i].mat); if (i >= C->nin[0] + C->nin[1]) sceGuColor(I[i].col); lmat[i] = corta_lista(tmp); }
    prepara_vista();
}
static void abertura(float t) { TY = t * .75f; TX = TY * 16 / 9; cx = 1 / sqrtf(1 + TX * TX); sx = TX * cx; cy_ = 1 / sqrtf(1 + TY * TY); sy_ = TY * cy_; }
/* Niebla y fondo del nivel (la vista del juego): la intensidad a una distancia es base + pendiente * distancia; 255 es sin niebla */
static float niebla_ini = 100;
static void dib_pon_niebla(void)
{
    u32 V = 0x16cb40; float pen = *RF(V + 0x220), base = *RF(V + 0x224), lejos = *RF(V + 0x21c) / 1024, il = *RF(V + 0x22c); const u32 *c = (u32 *)&R8(V + 0x230);
    if (pen > -.01f || (lejos < 100 && il > 200)) { niebla_ini = 1e9f; sceGuFog(60000, 65000, 0); return; }
    niebla_ini = (255 - base) / pen; if (niebla_ini < 0) niebla_ini = 0; sceGuFog(niebla_ini, -base / pen, 0xFF000000 | (c[0] & 255) | (c[1] & 255) << 8 | (c[2] & 255) << 16);
}
static u32 fondo(void) { const u32 *c = (u32 *)&R8(0x16cb40 + 0x23c); return 0xFF000000 | (c[0] & 255) | (c[1] & 255) << 8 | (c[2] & 255) << 16; }
#include "escena.h"
#include "cielo.h"
#define LUCES 0x17ffc0      /* 16 filas de color, dirección, color, dirección; detrás, 8 luces de punto: color, posición y radio */
#include "luces.h"
static void escena_ordenada(void)
{
    n_vert = n_obj = n_pose = t_pose = dib_binds = 0; esc_arranca();
    dib_pon_niebla(); sceGuClearColor(fondo()); sceGuClearDepth(0); sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT); sceGuSetMatrix(GU_PROJECTION, (ScePspFMatrix4 *)&mp); sceGuDisable(GU_LIGHTING); sceGuEnable(GU_CLIP_PLANES);
    if (!cielo_tarde) cielo_juego(); sceGuSetMatrix(GU_VIEW, (ScePspFMatrix4 *)&mv); grupo(0); grupo(1); luces_suelo(); if (cielo_tarde) cielo_juego(); fundidos(); grupo(2); grupo(3); sceGuEnable(GU_FOG);
}
static int ult_tex; static void pon_tex(int t) { if (t == 0xFFFF) t = C->ntex; if (t != ult_tex) { sceGuCallList(ltex[t]); ult_tex = t; dib_binds++; } }

static void sombra_de(u32 m, int n); static int nso, so_nv, so_np, so_gr, so_ch;
/* Dibuja un objeto móvil. `tras`: su transparencia (+0x23) es menor que 0x80: la estela de la llave, lo que se desvanece. Van al final. */
static int niebla;
static float orig[3];      /* los móviles se ponen respecto a la cámara: el GE guarda 16 bits de precisión y a 260 metros del origen eran saltos de 4 mm */
/* La luz de cada objeto móvil, como el original: su color de ambiente (+0x3c), dos luces direccionales de la tabla del nivel (+0x38: fila, otra fila y cuánto
 * pesa la segunda, de 256) y las luces de punto que lo alcancen, sumadas en una sola. En la tabla 1 es el color de la textura y la PSP llega hasta ahí: las
 * luces van a la mitad y el GE duplica al final. La dirección guardada es hacia donde va la luz. */
static u32 luz_a, luz_b, luz_c[4]; static int luz_p, dobla2, brillo; static u32 brillo_c;
static u32 medio(const float *c, float k) { u32 v = 0; for (int i = 0; i < 3; i++) { int x = c[i] * k * 127.5f + .5f; v |= (x < 0 ? 0 : x > 255 ? 255 : x) << i * 8; } return 0xFF000000 | v; }
static void pon_luz(int n, const float *d, u32 c) { luz_c[n] = c & 0xFFFFFF; if (!(c & 0xFFFFFF)) { sceGuDisable(GU_LIGHT0 + n); return; } ScePspFVector3 v = { -d[0], -d[1], -d[2] }; sceGuEnable(GU_LIGHT0 + n); sceGuLight(n, GU_DIRECTIONAL, GU_DIFFUSE, &v); sceGuLightColor(n, GU_DIFFUSE, c); }
static void luz_de(u32 m, u32 alfa)
{
    u32 a = R32(m + 0x38) & 0xFFFFFF, b = R32(m + 0x3c) & 0xFFFFFF; const float *p = RF(m), *L = RF(LUCES);
    if (a != luz_a) {
        luz_a = a; const float *x = L + (a & 15) * 16, *y = L + (a >> 8 & 15) * 16; float w = (a >> 16) / 256.f, f[16];
        for (int i = 0; i < 16; i++) f[i] = w ? x[i] * (1 - w) + y[i] * w : x[i];
        if (w) for (int i = 4; i < 16; i += 8) { float n = f[i] * f[i] + f[i + 1] * f[i + 1] + f[i + 2] * f[i + 2]; n = n > 0 ? 1 / sqrtf(n) : 0; f[i] *= n; f[i + 1] *= n; f[i + 2] *= n; }
        pon_luz(0, f + 4, medio(f, 1)); pon_luz(1, f + 12, medio(f + 8, 1));
        /* El cuarto valor del color, negativo, es lo que esa luz rebota por detrás: el original usa max(d, d * ese valor). Aquí es una luz más, al revés */
        int t = (f[0] + f[1] + f[2]) * -f[3] >= (f[8] + f[9] + f[10]) * -f[11] ? 0 : 8; const float at[3] = { -f[t + 4], -f[t + 5], -f[t + 6] }; pon_luz(3, at, f[t + 3] < 0 ? medio(f + t, -f[t + 3]) : 0);
    }
    if (b != luz_b) { luz_b = b; sceGuAmbient(0xFF000000 | b); }
    float c[3] = { 0, 0, 0 }, d[3] = { 0, 0, 0 }; int n = 0;
    for (const float *q = L + 256; q < L + 320; q += 8) { if (!q[4] && !q[5]) continue; float e[3], s = 0; for (int i = 0; i < 3; i++) e[i] = p[i] * (1 / 1024.f) - q[4 + i], s += e[i] * e[i]; if (s >= q[7] * q[7] || s <= 0) continue; s = sqrtf(s); float k = 1 - s / q[7]; for (int i = 0; i < 3; i++) c[i] += q[i] * k, d[i] += e[i] / s * k; n++; }
    if (n) { float s = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]); if (s > 0) for (int i = 0; i < 3; i++) d[i] /= s; pon_luz(2, d, medio(c, 1)); luz_p = 1; } else if (luz_p) sceGuDisable(GU_LIGHT2), luz_p = luz_c[2] = 0;
#ifdef VELUZ
    { static int v[4096]; int cl = *(s16 *)&R8(m + 0xa6); if (cl >= 0 && cl < 4096 && !v[cl]) { v[cl] = 1; anota("luz clase %d: a %06x amb %06x n %d c %.2f %.2f %.2f | sol %.2f %.2f %.2f  %.2f %.2f %.2f | %.2f %.2f %.2f", cl, (unsigned)a, (unsigned)b, n, c[0], c[1], c[2], L[(a & 15) * 16], L[(a & 15) * 16 + 1], L[(a & 15) * 16 + 2], L[(a & 15) * 16 + 4], L[(a & 15) * 16 + 5], L[(a & 15) * 16 + 6], L[(a & 15) * 16 + 8], L[(a & 15) * 16 + 9], L[(a & 15) * 16 + 10]); } }
#endif
    if (brillo) sceGuEnable(GU_LIGHTING); sceGuColor(alfa << 24 | 0xFFFFFF); brillo = 0; brillo_c = R32(m + 0x34) & 0x10 ? (R32(m + 0x90) & 0xFFFFFF) | alfa << 24 : 0;
}
static void luces_moviles(int si) { if (si) { sceGuEnable(GU_LIGHTING); luz_a = luz_b = 0xFFFFFFFF; luz_p = 1; dobla2 = -1; return; } sceGuDisable(GU_LIGHTING); sceGuDisable(GU_LIGHT2); sceGuDisable(GU_LIGHT3); sceGuDisable(GU_FRAGMENT_2X); sceGuColor(0xFFFFFFFF); }
/* Desde cierto paquete en adelante, el modelo no recibe luz: va del color de brillo del objeto (focos, ojos, botones). Sin textura el original usa un gris
 * de la mitad, así que ahí no se duplica. */
static void parte_movil(const Parte *P, u32 *l, int tras)
{
    int b = P->cero >> 1 && brillo_c, d = P->tex != 0xFFFF; if (b != brillo) { brillo = b; if (b) { sceGuDisable(GU_LIGHTING); sceGuColor(brillo_c); } else { sceGuEnable(GU_LIGHTING); sceGuColor((brillo_c & 0xFF000000) | 0xFFFFFF); } }
    if (d != dobla2) { dobla2 = d; if (d) sceGuEnable(GU_FRAGMENT_2X); else sceGuDisable(GU_FRAGMENT_2X); }
    pon_tex(P->tex); if (tras) sceGuEnable(GU_BLEND); sceGuCallList(l);
}
/* Partes de un personaje. Las que siguen a un solo hueso vienen sin pesos: el hueso va en la matriz del modelo y el GE no mezcla nada (0,055 us por
 * vértice y peso, medido). Los huesos que ya están puestos en su lugar no se mandan otra vez. */
static void partes_piel(int g, const float *mat, int tras)
{
    M4 mm, r; for (int i = 0; i < 4; i++) { mm.m[i][0] = mat[i * 3]; mm.m[i][1] = mat[i * 3 + 1]; mm.m[i][2] = mat[i * 3 + 2]; mm.m[i][3] = i == 3; }
    const Parte *P = (Parte *)(B + M[g].partes); int puesta = -2; u8 en_[8]; memset(en_, 255, 8);      /* puesta: -1 la del objeto, 0 en adelante la de ese hueso */
    for (int i = 0; i < M[g].np; i++, P++) {
        int h = P->cero & 1 ? P->h[0] : -1; if (h != puesta) { if (h < 0) sceGuSetMatrix(GU_MODEL, (ScePspFMatrix4 *)&mm); else { mul(&r, &mm, &hueso[h]); sceGuSetMatrix(GU_MODEL, (ScePspFMatrix4 *)&r); } puesta = h; }
        if (h < 0) for (int j = 0; j < P->nh; j++) if (en_[j] != P->h[j]) { en_[j] = P->h[j]; sceGuBoneMatrix(j, (ScePspFMatrix4 *)&hueso[P->h[j]]); }
        parte_movil(P, geo[p0[g] + i], tras);
    }
}
/* Rendimiento: los personajes a más de 25 metros usan la misma pose dos imágenes seguidas; unos cambian en las pares y otros en las impares. */
static u32 pg_im; static int pg_sig;
static int pose_guardada(u32 m, int g, float d, int n) { if (!dib_rend || d < 25 || n > HPOSEG) return 0; for (int i = 0; i < NPOSEG; i++) if (pg[i].m == m && pg[i].g == g && pg[i].im + 1 == pg_im) { memcpy(hueso, pg[i].h, n * sizeof(M4)); pg[i].m = 0; return 1; } return 0; }
static void guarda_pose(u32 m, int g, float d, int n) { if (!dib_rend || d < 25 || n > HPOSEG || (m >> 8 ^ pg_im) & 1 || (pg[pg_sig].m && pg[pg_sig].im == pg_im)) return; pg[pg_sig].m = m; pg[pg_sig].g = g; pg[pg_sig].im = pg_im; memcpy(pg[pg_sig].h, hueso, n * sizeof(M4)); pg_sig = (pg_sig + 1) % NPOSEG; }
/* El metal: una pasada más con la textura de reflejo del nivel. El original gira la normal hasta que la dirección de la cámara al objeto sea el eje de
 * profundidad y usa (1 + x) / 2 y (1 + y) / 2. Es lo que calcula el mapa de entorno de la PSP con las direcciones de dos luces: la 3, que está libre, y la
 * que menos alumbre de las otras. Solo se ve cerca (+0x73) y aparece de a poco. */
static void metal(u32 m, int c, const float *mat, float d)
{
    int al = (R8(m + 0x73) - d) * 8, g = K[c].metal;
#ifdef SINMETAL
    return;
#endif
    if (al <= 0 || g == 0xFFFF) return; if (al > 128) al = 128;
    float o[3] = { mat[9], mat[10], mat[11] }, l = o[0] * o[0] + o[1] * o[1] + o[2] * o[2]; if (l < 1e-6f) return; l = 1 / sqrtf(l);
    /* ejes de la cámara: x a la derecha, y hacia abajo, z al frente */
    float x = (o[0] * fr[0] + o[1] * fr[1] + o[2] * fr[2]) * l, y = -(o[0] * fu[0] + o[1] * fu[1] + o[2] * fu[2]) * l, z = (o[0] * fx[0] + o[1] * fx[1] + o[2] * fx[2]) * l; ScePspFVector3 a, b; float *A = &a.x, *B_ = &b.x;
    for (int i = 0; i < 3; i++) { A[i] = fr[i] * z + fu[i] * x * y - fx[i] * x * z; B_[i] = -fu[i] * z - fx[i] * y; }
    int k = 0; u32 me = ~0u; for (int i = 0; i < 3; i++) { u32 q = luz_c[i], s = (q & 255) + (q >> 8 & 255) + (q >> 16 & 255); if (s < me) me = s, k = i; }
    sceGuDisable(GU_LIGHT0 + k); sceGuDisable(GU_LIGHT3); sceGuLight(k, GU_DIRECTIONAL, GU_DIFFUSE, &a); sceGuLight(3, GU_DIRECTIONAL, GU_DIFFUSE, &b); if (brillo) { brillo = 0; sceGuEnable(GU_LIGHTING); } u32 bc = brillo_c; brillo_c = 0;
    sceGuColor((u32)(al > 127 ? 255 : al * 2) << 24 | 0xFFFFFF); sceGuTexMapMode(GU_ENVIRONMENT_MAP, k, 3); sceGuAlphaFunc(GU_GREATER, 0, 255); sceGuDepthMask(1); sceGuSendCommandf(0x47, 32767.5f + 12);      /* 12 pasos más cerca: con otros pesos en los huesos la profundidad no sale idéntica */
   
#ifdef VEMETAL
    sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, 0xFFFFFF, 0);
#endif
    if (!K[c].nj) { modelo(mat); const Parte *P = (Parte *)(B + M[g].partes); for (int i = 0; i < M[g].np; i++) parte_movil(P + i, geo[p0[g] + i], 0); } else partes_piel(g, mat, 0);
    sceGuSendCommandf(0x47, 32767.5f); sceGuDepthMask(0); sceGuAlphaFunc(GU_GREATER, 32, 255); sceGuTexMapMode(GU_TEXTURE_COORDS, 0, 0);
#ifdef VEMETAL
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
#endif
    sceGuColor(0xFFFFFFFF); brillo_c = bc; dib_metal++;
    if (k == 2) luz_p = 1, luz_c[2] = 0; luz_a = 0xFFFFFFFF;      /* la luz prestada se vuelve a poner con el próximo objeto */
}
static void un_movil(u32 m, int c, float d, float radio, int tras)
{
        u16 fl = *(u16 *)&R8(m + 0x34); Clase *k = &K[c]; const float *R = RF(m + 0xc0), *p = RF(m + 0x10); float s = *RF(m + 0x2c), e = k->nj ? s : s * k->esc, sy = fl & 0x8000 ? -e : e;
        float mat[12] = { R[0] * e, R[1] * e, R[2] * e, R[4] * sy, R[5] * sy, R[6] * sy, R[8] * e, R[9] * e, R[10] * e, p[0] - orig[0], p[1] - orig[1], p[2] - orig[2] };
        int g = k->m[d - radio > R8(m + 0x72) && k->corte < 255]; Malla *q = &M[g]; if (!q->np) return;
        if (ordenado) { int f = d + radio > niebla_ini; if (f != niebla) { if (f) sceGuEnable(GU_FOG); else sceGuDisable(GU_FOG); niebla = f; } }
        dib_moviles++; n_vert += q->nv; n_obj++;
        luz_de(m, tras ? tras * 2 - 1 : 255); if (tras) { if (fl & 0x200) sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_FIX, 0, 0xFFFFFF); else sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0); }
        if (!k->nj) { if (fl & 0x400 && d < 40) { static const M4 U = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}}; pose[0] = U; sombra_de(m, 1); } modelo(mat); if (ordenado) { const Parte *P = (Parte *)(B + q->partes); for (int i = 0; i < q->np; i++) parte_movil(P + i, geo[p0[g] + i], tras); if (!tras) metal(m, c, mat, d - radio); } else sceGuCallList(sub[g]); USA(g); return; }
#ifdef COMPARAPOSA
        compara_posa(c, m, g);
#endif
        u32 t = us(); if (pose_guardada(m, g, d, k->nj)) ; else if (!posa_viva(c, m, g)) { t_pose += us() - t; return; } else { guarda_pose(m, g, d, k->nj); if (fl & 0x400 && d < 40) sombra_de(m, k->nj); }
        t_pose += us() - t; n_pose++; USA(g); if (ordenado) { partes_piel(g, mat, tras); if (!tras) metal(m, c, mat, d - radio); return; } modelo(mat); Parte *P = (Parte *)(B + q->partes);
        for (int i = 0; i < q->np; i++) { for (int j = 0; j < P[i].nh; j++) sceGuBoneMatrix(j, (ScePspFMatrix4 *)&hueso[P[i].h[j]]); sceGuCallList(subp[g][i]); }
}
static void moviles(void)
{
    pg_im++; nso = so_nv = so_np = so_gr = so_ch = 0; { M4 v = mv; v.m[3][0] = v.m[3][1] = v.m[3][2] = 0; sceGuSetMatrix(GU_VIEW, (ScePspFMatrix4 *)&v); memcpy(orig, ojo, 12); }
    u32 a = R32(0x160098), fin = R32(0x1600a0); dib_moviles = 0; ult_tex = -1; niebla = 1; static struct { u32 m; int c, al; float d, r; } tr[96]; int nt = 0; luces_moviles(1);
    /* primero los objetos fijos del nivel y, desde *0x16009c, los que crea el juego: llave, tornillos, pedazos, disparos. El estado 255 cierra la lista. */
    for (u32 m = a; m < fin && m < 0x2000000; m += 0x100) {
        u8 st = R8(m + 0x20); if (st == 255) break; if (st >= 0x80 || !R32(m + 0x24)) continue;
        u16 fl = *(u16 *)&R8(m + 0x34), oc = *(u16 *)&R8(m + 0x36);
        const float *q0 = RF(m); float esf[4] = { q0[0] * (1 / 1024.f), q0[1] * (1 / 1024.f), q0[2] * (1 / 1024.f), q0[3] * (1 / 1024.f) };
        float d = (fl & 0x81) || (oc != 0x7f80 && !(ve[(oc >> 8) & 127] & oc & 255)) ? -1 : entra(esf, *(s16 *)&R8(m + 0x32)), resta = (*(s16 *)&R8(m + 0x32) < 500 ? *(s16 *)&R8(m + 0x32) : 500) - d; if (resta < 0) d = -1;
#ifdef NAVE      /* prueba: la nave guardada fuera del mapa, siempre a la vista */
        if (*(s16 *)&R8(m + 0xa6) == 531) d = 1;
#else
        if (d >= 0 && fabsf(*RF(m + 0x10) - 20) < 1 && fabsf(*RF(m + 0x14) - 20) < 1 && *(s16 *)&R8(m + 0xa6) == 531) d = -1;      /* está fuera del mapa y no se dibuja: que el juego no gaste tiempo en moverla */
#endif
        R8(m + 0x31) = d >= 0;       /* el juego usa este dato para decidir a quién actualiza */
        if (!*(s16 *)&R8(m + 0x32)) continue;      /* distancia 0: muros invisibles, solo chocan */
        if (d < 0) continue;
        int cl = *(s16 *)&R8(m + 0xa6), c = cl >= 0 && cl < 4096 ? clase_de[cl] : -1;      /* la clase está en otra línea de la caché: solo se lee la de los que se ven */
        if (c < 0 && cl >= 0 && cl < 4096) { static u8 av[4096]; if (!av[cl]) { av[cl] = 1; const float *w = RF(m + 0x10); anota("sin modelo: clase %d, modelo %06x, en %.0f %.0f %.0f", cl, (unsigned)R32(m + 0x24), w[0], w[1], w[2]); } }
        if (c < 0) continue;
        /* los últimos 16 metros antes de su distancia límite se va desvaneciendo */
        int al = resta < 16 ? resta * 8 : 128; al = al * R8(m + 0x23) >> 7; if (!al) continue;
        if (al < 128 || fl & 0x200) { PIDE("transparentes", nt + 1, 96); if (nt < 96) { tr[nt].m = m; tr[nt].c = c; tr[nt].d = d; tr[nt].al = al > 128 ? 128 : al; tr[nt++].r = esf[3]; continue; } if (R8(m + 0x23) < 128 || fl & 0x200) continue; }
        un_movil(m, c, d, esf[3], 0);
    }
    if (nt) { sceGuAlphaFunc(GU_GREATER, 15, 255); for (int i = 0; i < nt; i++) un_movil(tr[i].m, tr[i].c, tr[i].d, tr[i].r, tr[i].al); sceGuAlphaFunc(GU_GREATER, 32, 255); sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0); ult_tex = -1; }
    luces_moviles(0); memset(orig, 0, 12); sceGuSetMatrix(GU_VIEW, (ScePspFMatrix4 *)&mv);
}
u32 dib_t[3];      /* microsegundos acumulados: escenario, móviles, efectos y agua */
#define MB2 (2u << 20)      /* escrito así: reubica.py movería 0x200000 como si fuera una dirección del juego */
static u8 *arena0, *arena1; static int psm = GU_PSM_8888; static u32 video_ini = 0x154000, video_fin = MB2; int kuKernelLoadModule(const char *, int, void *);
/* La PSP-2000 tiene 4 MB de video pero arranca con 2: psp/video pide el resto. Se comprueba que la mitad alta sea memoria aparte. */
static void abre_video(void)
{
    static int res[16] __attribute__((aligned(64))); char p[256]; volatile int *x = (volatile int *)((u32)res | 0x40000000); sceKernelDcacheWritebackInvalidateRange(res, sizeof res); x[0] = -1; x[1] = 0;
    snprintf(p, sizeof p, "%sratchet_video.prx", dir); int *arg = (int *)x, st = 0; SceUID m = kuKernelLoadModule(p, 0, 0); if (m >= 0) sceKernelStartModule(m, sizeof arg, &arg, &st, 0);
    if (x[1] && x[0] >= 0) { volatile u32 *lo = (volatile u32 *)(0x44000000 + 0x154000), *hi = lo + MB2 / 4; *hi = 0x5AA51234; *lo = 0xC33C8765; if (*hi == 0x5AA51234 && *lo == 0xC33C8765) video_fin = 0x400000; }
    anota("video: %u MB (modulo %08x, funcion %d, resultado %08x)", (unsigned)(video_fin >> 20), m, x[1], x[0]);
}
#ifndef EXPLORA
static u32 hu_pos1[sizeof HU / 8];
#endif
static void rehace(void) {
#ifndef EXPLORA
    memcpy(hu_pos, hu_pos1, sizeof hu_pos);
#endif
    lz_olvida(); arena = arena1; memset(ibs, 0, sizeof ibs); fijas = 0; prepara(); prepara_orden(); sceKernelDcacheWritebackAll(); }
#include "marcador.h"
#include "efectos.h"
#ifdef VERT_VIDEO
static int nvv;
#endif
/* Lee un nivel convertido y prepara sus listas. Reemplaza al anterior. */
int dib_nivel(const char *nombre)
{
    char p[256]; arena = arena0;
#ifndef EXPLORA
    static u32 hu0[sizeof HU / 8]; static int ya; if (!ya++) memcpy(hu0, hu_pos, sizeof hu0); memcpy(hu_pos, hu0, sizeof hu0);
#endif
    memset(en_video, 0, sizeof en_video); memset(clut_video, 0, sizeof clut_video); memset(uso, 0, sizeof uso);
#ifdef VERT_VIDEO
    nvv = 0;
#endif
    snprintf(p, sizeof p, "%s%s", dir, nombre); SceUID f = sceIoOpen(p, PSP_O_RDONLY, 0); int tam = f < 0 ? -1 : sceIoLseek32(f, 0, PSP_SEEK_END); if (f >= 0) sceIoLseek32(f, 0, PSP_SEEK_SET);
    u32 it = tam; Cab ca; int entero = 1;
#ifndef EXPLORA
    if (tam > 0) { sceIoRead(f, &ca, sizeof ca); sceIoLseek32(f, 0, PSP_SEEK_SET); if (ca.initex > 256 && ca.initex < (u32)tam) it = ca.initex, entero = 0; }
#endif
    if (tam <= 0 || !(B = memalign(64, it)) || sceIoRead(f, B, it) != (int)it) { anota("no se pudo leer %s (%d)", nombre, tam); if (f >= 0) sceIoClose(f); return 0; }
    /* Texturas: cada una (mipmaps y paleta) va seguida en el archivo; se reparten por los huecos y se corrige su posición. */
    if (!entero) { Tex *t = (Tex *)(B + ((Cab *)B)->tex); u32 nt = ((Cab *)B)->ntex, en = 0; for (u32 i = 0; i < nt; i++) { u32 a = t[i].pix[0], b = i + 1 < nt ? t[i + 1].pix[0] : (u32)tam; u8 *d = hueco(64, b - a + 64); if (!d) d = memalign(64, b - a + 64); if (!d) { anota("no caben las texturas (%d de %d)", (int)i, (int)nt); sceIoClose(f); return 0; }
        d += a & 63; sceIoRead(f, d, b - a); en += b - a; u32 c = (u32)d - (u32)B - a; t[i].clut += c; for (int k = 0; k < t[i].niv; k++) t[i].pix[k] += c; } anota("texturas en los huecos: %u KB", (unsigned)en >> 10); }
    sceIoClose(f); arena1 = arena;
#ifndef EXPLORA
    memcpy(hu_pos1, hu_pos, sizeof hu_pos);
#endif
    C = (Cab *)B; T = (Tex *)(B + C->tex); M = (Malla *)(B + C->malla); I = (Inst *)(B + C->inst); K = (Clase *)(B + C->clase);
    if (C->nm > 6144 || C->ntex > 512 || C->ncl > 256) { anota("nivel demasiado grande"); return 0; }
    memset(clase_de, -1, sizeof clase_de); for (u32 i = 0; i < C->ncl; i++) if (K[i].id >= 0 && K[i].id < 4096) clase_de[K[i].id] = i;
    rehace(); anota("%s: %d KB, partes %d, memoria usada %u KB de %u", nombre, tam / 1024, fijas, (unsigned)(arena - arena0) / 1024, (unsigned)(arena_fin - arena0) / 1024); return 1;
}
void dib_inicia(const char *d)
{
    char p[256]; strncpy(dir, d, sizeof dir - 1); snprintf(p, sizeof p, "%spasos.txt", reg_dir); sceIoRemove(p);
    u32 libre = sceKernelMaxFreeMemSize() - 128 * 1024, emu = 0; sceIoDevctl("kemulator:", 3, 0, 0, &emu, 4); if (emu) libre -= 5 << 20;      /* el emulador tiene 5 MB más libres que la PSP-2000: que falte igual */
    SceUID b = sceKernelAllocPartitionMemory(2, "dibujo", PSP_SMEM_High, libre, 0);
    if (b < 0) { anota("sin memoria para el dibujo %08x", b); sceKernelSleepThread(); } arena0 = arena = sceKernelGetBlockHeadAddr(b); arena_fin = arena + libre;
    abertura(.63f);
    inicio(); sceGuSetCallback(GU_CALLBACK_FINISH, ge_termina); abre_video(); lee_marcador(); lee_efectos(); arena0 = arena;
#ifndef EXPLORA
    for (int i = 0; i < 2; i++) if (!(lista[i] = hueco(64, NLISTA * 4))) { anota("sin lugar para las listas"); sceKernelSleepThread(); }
#endif
}
/* Cuánto se usó cada malla: medirlo toma un rato, así que se guarda en uso.bin y la siguiente vez se lee. */
int dib_uso(int guarda) { junta_uso(); char p[256]; snprintf(p, sizeof p, "%suso.bin", dir); u32 c[2] = { C->nm, C->ntex }, l[2]; SceUID f = sceIoOpen(p, guarda ? PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC : PSP_O_RDONLY, 0777); if (f < 0) return 0; int ok = 0; if (guarda) ok = sceIoWrite(f, c, 8) == 8 && sceIoWrite(f, uso, sizeof uso) == sizeof uso; else { ok = sceIoRead(f, l, 8) == 8 && l[0] == c[0] && l[1] == c[1] && sceIoRead(f, uso, sizeof uso) == sizeof uso; if (!ok) memset(uso, 0, sizeof uso); } sceIoClose(f); return ok; }
void dib_uso_parejo(void) { for (u32 i = 0; i < C->nm; i++) uso[i] = 1; }
/* Presta la memoria de una lista de dibujo para un video. El GE tiene que estar quieto. */
static int muestra_f = -1;      /* formato que tiene la pantalla; el video la deja en 32 bits */
u8 *dib_presta(u32 *tam) { muestra_f = -1; esc_sucia = 1; *tam = NLISTA * 4; return (u8 *)lista[0]; } /* La última imagen de un video pasa a ser la del juego. */
void dib_pon(const u16 *m) { for (int k = 0; k < 2; k++) memcpy((void *)(0x44000000 + PANT[k]), m, 512 * 272 * 2); }
u8 *dib_otra(void) { return (u8 *)lista[1]; }
/* calor.bin (tools/calor.py): bytes que el GE lee por imagen de cada textura y de cada paleta, contados en la PC sobre todo el nivel. */
static int lee_calor(float *pb, float *pc)
{
    static u32 b[1024]; char p[256]; u32 l[2]; snprintf(p, sizeof p, "%scalor.bin", dir); SceUID f = sceIoOpen(p, PSP_O_RDONLY, 0); if (f < 0) return 0; int n = C->ntex * 8;
    int ok = sceIoRead(f, l, 8) == 8 && l[0] == C->nm && l[1] == C->ntex && sceIoRead(f, b, n) == n; sceIoClose(f); if (ok) for (u32 t = 0; t < C->ntex; t++) pb[t] = b[t * 2], pc[t] = b[t * 2 + 1]; return ok;
}
#ifdef VERT_VIDEO      /* prueba: KB de video para los vértices de las mallas que más se repiten. Libera la memoria principal, pero el GE puede leerlos más lento: solo si gana en la consola */
static struct { Parte *p; u32 orig, vid, n; } vv[4096];
static u32 bytes_vert(const Parte *p, int fmt) { static const u8 st[5] = { 12, 10, 16, 0, 14 }; return p->nv * (fmt == 3 ? (p->cero & 1 ? 0 : (p->nh + 1) & ~1) + 14 : st[fmt]); }
static u32 pon_vertices(u32 v, u32 fin)
{
    static u8 ya[6144]; memset(ya, 0, sizeof ya); u32 ini = v;
    for (;;) {      /* una malla se lee entera cada vez que se dibuja, así que solo importa cuántas veces se dibuja */
        int m = -1; u32 mu = 0; for (u32 i = 0; i < C->nm; i++) if (!ya[i] && uso[i] > mu) mu = uso[i], m = i; if (m < 0) break; ya[m] = 1;
        Parte *p = (Parte *)(B + M[m].partes); u32 z = 0; for (int k = 0; k < M[m].np; k++) z += (bytes_vert(p + k, M[m].fmt) + 63) & ~63; if (v + z > fin || nvv + M[m].np > 4096) continue;
        for (int k = 0; k < M[m].np; k++, p++) { u32 n = bytes_vert(p, M[m].fmt); memcpy((void *)(0x44000000 + v), B + p->v, n); vv[nvv].p = p; vv[nvv].orig = p->v; vv[nvv].vid = v; vv[nvv++].n = n; p->v = 0x04000000 + v - (u32)B; v += (n + 63) & ~63; }
    }
    anota("vertices en video: %d partes, %u KB", nvv, (unsigned)(v - ini) / 1024); return v;
}
#endif
/* Copia a video las paletas y texturas que más lecturas le ahorran a la memoria principal por byte ocupado, hasta llenar lo libre. 0: las saca todas.
 * Contar veces dibujada en vez de bytes leídos dejaba fuera el cielo y el piso: se dibujan pocas veces, pero llenan la pantalla. */
void dib_texturas(int si)
{
    static float pb[512], pc[512]; static u32 pes[512]; u32 v = video_ini, n = 0, np = 0; float tot = 0, den = 0;
    memset(en_video, 0, sizeof en_video); memset(clut_video, 0, sizeof clut_video); memset(pb, 0, sizeof pb); memset(pc, 0, sizeof pc);
#ifdef VERT_VIDEO
    while (nvv) nvv--, vv[nvv].p->v = vv[nvv].orig;
    if (si) v = pon_vertices(v, v + VERT_VIDEO * 1024);
#endif
    for (u32 t = 0; t < C->ntex; t++) { pes[t] = 0; for (int i = 0; i < T[t].niv; i++) { u32 h = T[t].h >> i; pes[t] += (T[t].bw[i] * (h < 8 ? 8 : h) + 63) & ~63; } }
    int calor = si && lee_calor(pb, pc);
    junta_uso(); if (!calor) for (u32 i = 0; i < C->nm; i++) if (uso[i]) { Parte *p = (Parte *)(B + M[i].partes); for (int k = 0; k < M[i].np; k++) if (p[k].tex != 0xFFFF && (!k || p[k].tex != p[k - 1].tex)) pb[p[k].tex] += uso[i], pc[p[k].tex] += uso[i]; }
    for (u32 t = 0; t < C->ntex; t++) tot += pb[t] + pc[t];
    while (si) {
        int m = -1, pal = 0; float mp_ = 0; for (u32 t = 0; t < C->ntex; t++) {
            if (pb[t] > 0 && v + pes[t] <= video_fin && pb[t] / pes[t] > mp_) mp_ = pb[t] / pes[t], m = t, pal = 0;
            if (pc[t] > 0 && v + 1024 <= video_fin && pc[t] / 1024 > mp_) mp_ = pc[t] / 1024, m = t, pal = 1;
        }
        if (m < 0) break;
        if (pal) {      /* las paletas iguales comparten lugar */
            den += pc[m]; pc[m] = 0; np++; for (u32 t = 0; t < C->ntex && !clut_video[m]; t++) if (clut_video[t] && !memcmp(B + T[t].clut, B + T[m].clut, 1024)) clut_video[m] = clut_video[t];
            if (!clut_video[m]) { memcpy((void *)(0x44000000 + v), B + T[m].clut, 1024); clut_video[m] = 0x04000000 + v; v += 1024; }
            continue;
        }
        den += pb[m]; pb[m] = 0; n++;
        for (int i = 0; i < T[m].niv; i++) { u32 h = T[m].h >> i, z = T[m].bw[i] * (h < 8 ? 8 : h); memcpy((void *)(0x44000000 + v), B + T[m].pix[i], z); en_video[m][i] = 0x04000000 + v; v += (z + 63) & ~63; }
    }
    rehace(); anota("texturas en video: %u y %u paletas, %u KB, %.0f%% de %s", (unsigned)n, (unsigned)np, (unsigned)(v - video_ini) / 1024, tot ? 100 * den / tot : 0, calor ? "los bytes leidos" : "los usos");
}
/* Compara cada cierto tiempo un pedazo de cada textura copiada a video con su original. Si no coinciden (la consola se suspendió y perdió
 * los 2 MB extra, por ejemplo), vuelve a pedir la memoria y a copiarlas todas: sin esto el piso muestra la propia pantalla. */
static int daniada(u32 t) { const u32 *a = (u32 *)(0x44000000 + en_video[t][0] - 0x04000000), *b = (u32 *)(B + T[t].pix[0]); u32 n = T[t].bw[0] * T[t].h / 4; for (int i = 0; i < 4; i++) { u32 k = n / 4 * i; if (a[k] != b[k] || a[k + 1] != b[k + 1]) return 1; } return 0; }
void dib_repara(int forzar)
{
    static u32 q; static int veces; u32 mal = 0, n = 0, prim = 0; if (!C) return; if (!forzar) { int ok = 1; for (int i = 0; i < 4 && ok; i++) { q = (q + 1) % C->ntex; if (en_video[q][0] && daniada(q)) ok = 0; } if (ok) return; }
    dib_espera(); for (u32 t = 0; t < C->ntex; t++) if (en_video[t][0]) { n++; if (daniada(t)) { if (!mal++) prim = en_video[t][0]; } }
    if (!mal && !forzar) return; u32 antes = video_fin; video_fin = MB2; abre_video(); if (veces++ < 20) anota("video danado: %u de %u texturas, la primera en %08x; despues del pedido quedan %u MB%s", (unsigned)mal, (unsigned)n, (unsigned)prim, (unsigned)(video_fin >> 20), forzar ? " (al despertar)" : "");
    if (video_fin < antes) { dib_texturas(1); return; }
    for (u32 t = 0; t < C->ntex; t++) for (int i = 0; i < 4 && en_video[t][i]; i++) { u32 h = T[t].h >> i; memcpy((void *)(0x44000000 + en_video[t][i] - 0x04000000), B + T[t].pix[i], T[t].bw[i] * (h < 8 ? 8 : h)); }
    for (u32 t = 0; t < C->ntex; t++) if (clut_video[t]) memcpy((void *)(0x44000000 + clut_video[t] - 0x04000000), B + T[t].clut, 1024);
#ifdef VERT_VIDEO
    for (int i = 0; i < nvv; i++) memcpy((void *)(0x44000000 + vv[i].vid), B + vv[i].orig, vv[i].n);
#endif
}
#ifdef ROMPE
void dib_rompe(void) { memset((void *)(0x44000000 + video_ini), 0x5A, MB2 - video_ini); }
#endif
void dib_orden(int si) { ordenado = si; }
void dib_cielo(int tarde) { cielo_tarde = tarde; }
/* Color de 16 bits con tramado: menos memoria por píxel y 544 KB más para texturas. Hay que volver a poner las texturas. */
void dib_color(int bits)
{
    static u32 l[256] __attribute__((aligned(64))); static const ScePspIMatrix4 D = { { -4, 0, -3, 1 }, { 2, -2, 3, -1 }, { -3, 1, -4, 0 }, { 3, -1, 2, -2 } };
    int c = bits == 16; psm = c ? GU_PSM_5650 : GU_PSM_8888; PANT[1] = c ? 0x44000 : 0x88000; video_ini = c ? 0xCC000 : 0x154000; so_video = video_ini; video_ini += 0x10000;
    sceGuStart(GU_DIRECT, l); sceGuDrawBufferList(psm, 0, ANCHO); sceGuDepthBuffer((void *)(c ? 0x88000 : 0x110000), ANCHO); if (c) { sceGuSetDither(&D); sceGuEnable(GU_DITHER); } else sceGuDisable(GU_DITHER); sceGuFinish(); en = "color"; espera();
}
/* Texto encima de la imagen k, ya terminada. */
void dib_texto(int k, const char *t) { pspDebugScreenSetColorMode(psm == GU_PSM_5650 ? PSP_DISPLAY_PIXEL_FORMAT_565 : PSP_DISPLAY_PIXEL_FORMAT_8888); pspDebugScreenSetOffset(PANT[k]); pspDebugScreenSetXY(0, 0); pspDebugScreenPuts(t); }
u32 dib_lista; static void (*hud_ps2)(void);
/* Arma la lista k con la cámara y los personajes que hay ahora en la memoria del juego. */
void dib_arma(int k)
{
    { static float ab = .63f; float v = *RF(0x16cbf0); if (!(v > .02f && v < 3)) v = .63f;
#ifdef ZOOM
      v = ZOOM;
#endif
      if (v != ab) abertura(ab = v); }
    const float *m = RF(0x1670d0); memcpy(ojo, RF(0x166ec0), 12); for (int i = 0; i < 3; i++) { fx[i] = m[i]; fr[i] = -m[4 + i]; fu[i] = m[8 + i]; }
#ifdef ZOOM      /* prueba: mira de cerca al personaje */
    for (int i = 0; i < 3; i++) { float f = fx[i], u = fu[i]; fx[i] = f * .985f - u * .17f; fu[i] = u * .985f + f * .17f; }
#endif
    ejes();
    so_k = k; sceGuStart(GU_SEND, lista[k]); sceGuDrawBufferList(psm, (void *)PANT[k], ANCHO); pon_nitidez(); u32 t0 = us(); if (ordenado) escena_ordenada(); else { escena(CIELO | TERR | TIES | SHRUB, 0); dib_binds = dib_piezas = 0; } u32 t1 = us(); moviles(); u32 t2 = us(); efectos(); u32 t3 = us(); dib_t[0] += t1 - t0; dib_t[1] += t2 - t1; dib_t[2] += t3 - t2; if (hud_ps2) hud_ps2(); marcador(k); escena_une(); { int n = sceGuFinish() / 4; if (n > (int)dib_lista) dib_lista = n; if (n > NLISTA - ESC_SAL) { anota("LISTA DESBORDADA %d", n); sceKernelSleepThread(); } } sceKernelDcacheWritebackAll();
    dib_poses = n_pose; dib_objetos = n_obj; dib_vert = n_vert; dib_t_poses = t_pose;
}
#ifdef MENU
#include "gs.h"
/* La escena del título: sin efectos ni marcador. `logo` (32 bits) y `letra` (8 bits con su paleta) son de 256 x 128; las medidas son las del juego, sobre 512 x 448. */
static void cartel_titulo(const void *im, const void *pal, float x, float y, float w, float h, int al)
{
    if (al <= 0) return; if (al > 255) al = 255; typedef struct { float u, v; u32 c; float x, y, z; } P; if (pal) { sceGuClutMode(GU_PSM_8888, 0, 255, 0); sceGuClutLoad(32, pal); } sceGuTexMode(pal ? GU_PSM_T8 : GU_PSM_8888, 0, 0, 0); sceGuTexImage(0, 256, 128, 256, im);
    const float a = 480 / 512.f, b = 272 / 448.f; P *q = sceGuGetMemory(2 * sizeof *q); q[0] = (P){ 0, 0, (u32)al << 24 | 0xFFFFFF, x * a, y * b, 0 }; q[1] = (P){ 256, 128, (u32)al << 24 | 0xFFFFFF, (x + w) * a, (y + h) * b, 0 }; sceGuDrawArray(GU_SPRITES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D, 2, 0, q);
}
void dib_arma_titulo(int k, int actores, const void *logo, int al, const void *letra, const void *pal, int al2, int negro)
{
    static float ab; float v = *RF(0x16cbf0); if (v != ab) abertura(ab = v); const float *m = RF(0x1670d0); memcpy(ojo, RF(0x166ec0), 12); for (int i = 0; i < 3; i++) { fx[i] = m[i]; fr[i] = -m[4 + i]; fu[i] = m[8 + i]; } ejes();
    so_k = k; sceGuStart(GU_SEND, lista[k]); sceGuDrawBufferList(psm, (void *)PANT[k], ANCHO); pon_nitidez(); escena_ordenada(); if (actores) moviles();
    sceGuDisable(GU_FOG); sceGuDisable(GU_LIGHTING); sceGuDisable(GU_DEPTH_TEST); sceGuDisable(GU_CULL_FACE); sceGuDisable(GU_CLIP_PLANES); sceGuDisable(GU_ALPHA_TEST); sceGuDisable(GU_FRAGMENT_2X); sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGuEnable(GU_TEXTURE_2D); sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA); sceGuTexFilter(GU_LINEAR, GU_LINEAR); sceGuTexWrap(GU_CLAMP, GU_CLAMP); sceGuTexScale(1, 1); sceGuTexOffset(0, 0);
    cartel_titulo(logo, 0, 236, 16, 256, 128, al); cartel_titulo(letra, pal, 160, 368, 192, 96, al2);
    if (negro > 0) { typedef struct { u32 c; float x, y, z; } P; P *q = sceGuGetMemory(2 * sizeof *q); q[0] = (P){ (u32)(negro > 255 ? 255 : negro) << 24, 0, 0, 0 }; q[1] = (P){ q[0].c, 480, 272, 0 }; sceGuDisable(GU_TEXTURE_2D); sceGuDrawArray(GU_SPRITES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D, 2, 0, q); }
    gs_deja(); escena_une(); sceGuFinish(); sceKernelDcacheWritebackAll();
}
#endif
#ifdef EXPLORA
void dib_camara(const float *p, float yaw, float pitch) { camara(p, yaw, pitch); }
int dib_estaciones(int e, float *p) { if (p) memcpy(p, B + C->est + e * 12, 12); return C->nest; }
/* Sin lógica: los personajes en su sitio, con la animación que trae el nivel convertido. */
void dib_arma_quieto(int k, float t)
{
    so_k = k; sceGuStart(GU_SEND, lista[k]); sceGuDrawBufferList(psm, (void *)PANT[k], ANCHO); escena_ordenada(); luces(1); ult_tex = -1;
    const Inst *o = I + C->nin[0] + C->nin[1] + C->nin[2], *fin = o + C->nin[3];
    for (; o < fin; o++) {
        if (o->oc != 0xFFFF && !(ve[o->oc >> 3] >> (o->oc & 7) & 1)) continue; float d = entra(o->e, o->dist); if (d < 0) continue;
        int m = o->m[d < o->corte[0] ? 0 : 1], piel = M[m].fmt == 3; if (!M[m].np) continue; Parte *q = (Parte *)(B + M[m].partes);
        if (piel) { u32 a = us(); posa(o->moby, t + (o - I) * .37f); t_pose += us() - a; n_pose++; } n_vert += M[m].nv; n_obj++; USA(m); if (piel) { partes_piel(m, o->mat, 0); continue; } modelo(o->mat);
        for (int i = 0; i < M[m].np; i++) { pon_tex(q[i].tex); sceGuCallList(geo[p0[m] + i]); }
    }
    luces(0); escena_une(); { int n = sceGuFinish() / 4; if (n > (int)dib_lista) dib_lista = n; if (n > NLISTA - ESC_SAL) { anota("LISTA DESBORDADA %d", n); sceKernelSleepThread(); } } sceKernelDcacheWritebackAll(); dib_poses = n_pose; dib_objetos = n_obj; dib_vert = n_vert; dib_t_poses = t_pose;
}
#endif
void dib_manda(int k) { dib_t_fin = 0; sceGuSendList(GU_TAIL, lista[k], 0); }
void dib_espera(void) { en = "junto"; espera(); }
/* El firmware rechaza un cambio inmediato si también cambia el formato: ese va en el siguiente refresco, y se espera a que ocurra.
 * Sin esto la consola sigue leyendo 32 bits de una imagen de 16 (colores morados), aunque la memoria tenga la imagen correcta. */
void dib_muestra(int k)
{
    int f = psm == GU_PSM_5650 ? PSP_DISPLAY_PIXEL_FORMAT_565 : PSP_DISPLAY_PIXEL_FORMAT_8888; void *v = (void *)(0x44000000 + PANT[k]); int r;
    if (f != muestra_f) {
        r = sceDisplaySetFrameBuf(v, ANCHO, f, 0); int r1 = sceDisplaySetFrameBuf(v, ANCHO, f, 1); sceDisplayWaitVblankStart(); sceDisplayWaitVblankStart();
        void *q = 0; int w = 0, g = -1; sceDisplayGetFrameBuf(&q, &w, &g, 0); anota("pantalla: formato %d, inmediato %08x, en el refresco %08x; quedo %p ancho %d formato %d", f, r, r1, q, w, g); if (!r1) muestra_f = f;
    } else if ((r = sceDisplaySetFrameBuf(v, ANCHO, f, 0)) < 0) { static int av; if (!av++) anota("pantalla: cambio rechazado %08x", r); }
}
void dib_foto(const char *nombre, int k)
{
    const u32 tam = 54 + 480 * 3 * 272; u8 b[480 * 3]; char p[256]; u32 v[13] = {tam, 0, 54, 40, 480, 272, 1 | 24 << 16, 0, tam - 54, 2835, 2835, 0, 0};      /* por filas: entera ocupaba 390 KB */
    snprintf(p, sizeof p, "%s%s.bmp", strchr(nombre, ':') ? "" : dir, nombre); SceUID f = sceIoOpen(p, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777); if (f < 0) return;
    b[0] = 'B'; b[1] = 'M'; memcpy(b + 2, v, 52); sceIoWrite(f, b, 54);
    for (int y = 271; y >= 0; y--) { u8 *o = b; for (int x = 0; x < 480; x++, o += 3) { u32 c, i = y * ANCHO + x; if (psm == GU_PSM_5650) { c = ((volatile u16 *)(0x44000000 + PANT[k]))[i]; c = (c & 31) << 3 | (c >> 5 & 63) << 10 | (c >> 11) << 19; } else c = ((volatile u32 *)(0x44000000 + PANT[k]))[i]; o[0] = c >> 16; o[1] = c >> 8; o[2] = c; } sceIoWrite(f, b, sizeof b); }
    sceIoClose(f);
}
