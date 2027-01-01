/* Sombras con la forma del personaje. Cada clase trae antes de su esqueleto (+0x14) una lista de esferas y cápsulas pegadas a sus huesos (+0xf: cuántas
 * filas de 16 bytes). La PS2 las estira a lo largo de la luz (0x1aef00, fila +0xbd: la 1 es la de Ratchet) y cuenta caras en el alfa de la pantalla para
 * oscurecer un 25 % lo que queda dentro, entre las alturas +0x84 y +0x88. Aquí la silueta se dibuja en una textura y se pone sobre el suelo. */
static void tramado(int si);
#ifndef SO_ALZA
#define SO_ALZA .04f
#endif
#ifndef SO_TONO
#define SO_TONO 0xFF404040      /* 32 de 128 */
#endif
#define SO_AN 256
#define SO_AL 128
#define SO_MAX 20      /* 4 grandes (64 puntos) y 16 chicas (32) */
#define SO_VERT 3000   /* fijos: en Quartu y el Veldin final malloc ya no tiene de dónde */
#define SO_PIEZAS 360
/* so_video: lugar de la textura en la memoria de video, lo aparta dib_color */
static struct { float d[2], lz, lx, ly, x0, y0, t, h, n[3], pz[2]; short pi, np; u8 ran, pl; } so[SO_MAX];
static short so_v[SO_VERT][2];      /* primero en 1/1024 de metro, luego en 1/64 de punto */ static struct { short i, n; } so_p[SO_PIEZAS];
/* El suelo bajo cada uno (altura e inclinación). Aquí se pide y la lógica lo busca con rayos: Ratchet en cada imagen y los demás por turnos. */
Suelo log_suelos[SUELOS]; u32 log_suelo_im;
static const Suelo *so_suelo(u32 m, const float *p, float lo, float hi)
{
    Suelo *v = log_suelos; for (int i = 0; i < SUELOS; i++) { Suelo *q = log_suelos + i; if (q->m == m) { v = q; break; } if (q->im < v->im) v = q; } if (v->m != m) v->m = m, v->vale = 0; v->im = log_suelo_im; if (!v->vale) return 0;
    float z = v->z - ((p[0] - v->x) * v->n[0] + (p[1] - v->y) * v->n[1]) / v->n[2]; if (fabsf(p[0] - v->x) + fabsf(p[1] - v->y) > 1.5f || z < lo - .1f || z > hi + .1f) return 0; return v;
}
static void so_arco(float x, float y, float r, float a, float da, int n) { for (int i = 0; i <= n && so_nv < SO_VERT; i++) { float u = (x + cosf(a + da * i) * r) * 1024, w = (y + sinf(a + da * i) * r) * 1024; short *v = so_v[so_nv++]; v[0] = u < -32767 ? -32767 : u > 32767 ? 32767 : u; v[1] = w < -32767 ? -32767 : w > 32767 ? 32767 : w; } }
static u32 so_lista(u32 m, int *filas) { u32 pc = R32(m + 0x24); if (pc < 0x100000 || pc > 0x1ffff00) return 0; int s = R8(pc + 15); u32 q = R32(pc + 0x14) - s * 16; *filas = s; return s && q >= 0x100000 && q < 0x1ffff00 && !(q & 3) ? q : 0; }
/* la silueta de `m` con la pose que se acaba de calcular; n: sus huesos */
static void sombra_de(u32 m, int n)
{
    float lo = *RF(m + 0x84), hi = *RF(m + 0x88); u16 fl = *(u16 *)&R8(m + 0x34); int filas; 
#ifdef VESOMBRA      /* prueba: cada cuánto se queda Ratchet sin sombra y por qué */
    if (m == R32(0x1414d0)) { static u32 v, su, ba; v++; if (hi <= 0 || hi <= lo) su++; if (fl & 0x800) ba++; if (v % 200 == 0) anota("[sombra] Ratchet: %u imagenes, sin suelo %u, apagada %u; en %.1f %.1f %.1f, suelo %.2f a %.2f", (unsigned)v, (unsigned)su, (unsigned)ba, RF(m + 0x10)[0], RF(m + 0x10)[1], RF(m + 0x10)[2], lo, hi); }
#endif
    if (hi <= 0 || hi <= lo || fl & 0x800) return; u32 q = so_lista(m, &filas);
#ifdef VESOMBRA
    if (m == R32(0x1414d0)) { static int v; if (!v++) { u32 c_ = R32(m + 0x24); anota("[sombra] R clase %d en %x, filas %d, huesos en %x: lista %x", *(u16 *)&R8(m + 0xa6), (unsigned)c_, R8(c_ + 15), (unsigned)R32(c_ + 0x14), (unsigned)q); } }
#endif
    if (!q) return;
    int heroe = m == R32(0x1414d0); PIDE("sombras", nso + 1, SO_MAX); if (nso >= SO_MAX) return;
    float L[3], e = *RF(m + 0x2c) * (1 / 1024.f); { const float *l = RF(0x1aef00 + (R8(m + 0xbd) & 3) * 16); float s = l[0] * l[0] + l[1] * l[1] + l[2] * l[2]; if (s > .5f && l[2] < -.2f) { s = 1 / sqrtf(s); for (int i = 0; i < 3; i++) L[i] = l[i] * s; } else L[0] = L[1] = 0, L[2] = -1; }
    /* se achica en los últimos 8 metros de su alcance (+0x7f) */
    { const float *b = RF(m); float z = b[2] * (1 / 1024.f), t = ((lo + hi) * .5f - z) / L[2], c[3] = { b[0] * (1 / 1024.f) + L[0] * t, b[1] * (1 / 1024.f) + L[1] * t, z + L[2] * t }, f = (R8(m + 0x7f) - hondo(c)) / 8;
#ifdef VESOMBRA
      if (heroe) { static int q; if (q++ % 60 == 0) anota("[sombra] R alcance %d, hondo %.2f, f %.2f, luz fila %d, filas %d", R8(m + 0x7f), hondo(c), f, R8(m + 0xbd), filas); }
#endif
      if (f <= 0) return; if (f < 1) e *= f; }
    const float *R = RF(m + 0xc0), *p = RF(m + 0x10); float sy = fl & 0x8000 ? -e : e, D[2] = { 1, 0 }, l = sqrtf(L[0] * L[0] + L[1] * L[1]); if (l > .001f) D[0] = L[0] / l, D[1] = L[1] / l;
    float h = hi - .25f, lz = -L[2]; if (hi - lo > 3.99f) h = lo + .25f; __typeof__(so[0]) *o = so + nso; const Suelo *su_ = so_suelo(m, p, lo, hi); o->pl = su_ != 0; if (su_) { h = su_->z - ((p[0] - su_->x) * su_->n[0] + (p[1] - su_->y) * su_->n[1]) / su_->n[2]; memcpy(o->n, su_->n, 12); }
    /* plano de la silueta: a lo largo de la luz (achicado por su inclinación, para que una esfera sea un círculo) y de través */
    int v0 = so_nv, p0 = so_np; float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
#define SO_LUGAR(j, v, x, y) { const M4 *w = &pose[j]; float a_[3], b_[3]; for (int i = 0; i < 3; i++) a_[i] = (w->m[0][i] * (v)[0] + w->m[1][i] * (v)[1] + w->m[2][i] * (v)[2]) + w->m[3][i] * 1024; \
        a_[0] *= e; a_[1] *= sy; a_[2] *= e; for (int i = 0; i < 3; i++) b_[i] = p[i] + R[i] * a_[0] + R[4 + i] * a_[1] + R[8 + i] * a_[2]; float t_ = (h - b_[2]) / L[2], gx_ = b_[0] + L[0] * t_ - p[0], gy_ = b_[1] + L[1] * t_ - p[1]; x = (gx_ * D[0] + gy_ * D[1]) * lz; y = gy_ * D[0] - gx_ * D[1]; }
#define SO_CABE(x, y, r) { if (x - r < x0) x0 = x - r; if (x + r > x1) x1 = x + r; if (y - r < y0) y0 = y - r; if (y + r > y1) y1 = y + r; }
    for (int k = 0; k < filas && so_np < SO_PIEZAS;) {
        const u8 *z = &R8(q + k * 16); int fin = z[1], i0 = so_nv;
        if (z[0] == 0) {
            u32 j = *(u32 *)(z + 4); int c = *(int *)(z + 8); const float *v = (float *)(z + 16); k += 2; if (j >= (u32)n || c < 3 || c > 32) break; float x, y, r = v[3] * e; SO_LUGAR(j, v, x, y) SO_CABE(x, y, r) so_arco(x, y, r, 0, 6.2832f / c, c - 1);
        } else if (z[0] == 1) {
            int ja = *(u16 *)(z + 4), jb = *(u16 *)(z + 6), na = *(int *)(z + 8), nb = *(int *)(z + 12); const float *a = (float *)(z + 16), *b = a + 4; k += 3; if (ja >= n || jb >= n || na > 32 || nb > 32) break;
            float x, y, ax, ay, bx, by, ra = a[3] * e, rb = b[3] * e; SO_LUGAR(ja, a, x, y) ax = x; ay = y; SO_LUGAR(jb, b, x, y) bx = x; by = y;
            /* número negativo: punta recta, estirada en tantos 256avos */
            if (na < 0) { float s = na * (-1 / 256.f); ax += (ax - bx) * s; ay += (ay - by) * s; na = 0; } if (nb < 0) { float s = nb * (-1 / 256.f); bx += (bx - ax) * s; by += (by - ay) * s; nb = 0; }
            SO_CABE(ax, ay, ra) SO_CABE(bx, by, rb) float dx = bx - ax, dy = by - ay, l = sqrtf(dx * dx + dy * dy);
            if (l + rb <= ra || l < 1e-4f) so_arco(ax, ay, ra, 0, 6.2832f / (na > 2 ? na : 6), (na > 2 ? na : 6) - 1); else if (l + ra <= rb) so_arco(bx, by, rb, 0, 6.2832f / (nb > 2 ? nb : 6), (nb > 2 ? nb : 6) - 1);
            else { float t = atan2f(dy, dx), f = acosf((ra - rb) / l); if (na) so_arco(ax, ay, ra, t + f, (6.2832f - 2 * f) / na, na); else so_arco(ax, ay, ra, t + 1.5708f, 3.1416f, 1); if (nb) so_arco(bx, by, rb, t - f, 2 * f / nb, nb); else so_arco(bx, by, rb, t - 1.5708f, 3.1416f, 1); }
        } else break;
        so_p[so_np].i = i0; so_p[so_np++].n = so_nv - i0; if (fin) break;
    }
    if (so_np == p0 || so_nv >= SO_VERT) { so_nv = v0; so_np = p0; return; }
    int gr = (heroe || hondo(p) < 8) && so_gr < 4; if (!gr && so_ch >= 16) { if (so_gr >= 4) { so_nv = v0; so_np = p0; return; } gr = 1; } o->ran = gr ? so_gr++ : 4 + so_ch++; int tam = gr ? 64 : 32;
    int ox = gr ? (o->ran & 1) * 64 : 128 + (o->ran - 4) % 4 * 32, oy = gr ? (o->ran >> 1) * 64 : (o->ran - 4) / 4 * 32; float w = x1 - x0 > y1 - y0 ? x1 - x0 : y1 - y0, s = (tam - 4) / w; o->t = w * tam / (tam - 4); o->x0 = (x0 + x1 - o->t) * .5f; o->y0 = (y0 + y1 - o->t) * .5f;
    for (int i = v0; i < so_nv; i++) { so_v[i][0] = (ox + (so_v[i][0] * (1 / 1024.f) - o->x0) * s) * 64; so_v[i][1] = (oy + (so_v[i][1] * (1 / 1024.f) - o->y0) * s) * 64; }
#ifdef VESOMBRA
    if (heroe) { static int q; if (q++ % 60 == 0) anota("[sombra] R puesta: luz %.2f %.2f %.2f, h %.2f (pie %.2f), lado %.2f, desde %.2f %.2f, piezas %d, suelo %d, sitio %d, e %.5f", L[0], L[1], L[2], h, p[2], o->t, o->x0, o->y0, so_np - p0, o->pl, o->ran, e); }
#endif
    o->d[0] = D[0]; o->d[1] = D[1]; o->lz = lz; o->lx = L[0]; o->ly = L[1]; o->h = h; memcpy(o->pz, p, 8); o->pi = p0; o->np = so_np - p0; nso++;
}
static void so_dibuja(void)
{
    if (!nso || !so_video) return; typedef struct { float u, v, x, y, z; } VS; static const float ID[12] = { 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0 };
    if ((NLISTA - ESC_SAL) * 4 - sceGuCheckList() < so_nv * 12 + 24000) return;
    sceGuDisable(GU_FOG); sceGuDisable(GU_LIGHTING); sceGuDisable(GU_CULL_FACE); sceGuDisable(GU_ALPHA_TEST); sceGuDisable(GU_BLEND); sceGuDisable(GU_TEXTURE_2D); sceGuDisable(GU_DEPTH_TEST); sceGuDisable(GU_CLIP_PLANES); sceGuDisable(GU_FRAGMENT_2X); sceGuDepthMask(1); tramado(0);
    sceGuDrawBufferList(GU_PSM_5650, (void *)so_video, SO_AN); sceGuEnable(GU_SCISSOR_TEST); sceGuScissor(0, 0, SO_AN, SO_AL);
    float *q = sceGuGetMemory(24); q[0] = q[1] = q[2] = q[5] = 0; q[3] = SO_AN; q[4] = SO_AL; sceGuColor(0xFF000000); sceGuDrawArray(GU_SPRITES, GU_VERTEX_32BITF | GU_TRANSFORM_2D, 2, 0, q);
    float *v = sceGuGetMemory(so_nv * 12); PIDE("puntos de sombras", so_nv, SO_VERT); PIDE("piezas de sombras", so_np, SO_PIEZAS); for (int i = 0; i < so_nv; i++) v[i * 3] = so_v[i][0] * (1 / 64.f), v[i * 3 + 1] = so_v[i][1] * (1 / 64.f), v[i * 3 + 2] = 0; sceGuColor(0xFFFFFFFF); for (int i = 0; i < so_np; i++) sceGuDrawArray(GU_TRIANGLE_FAN, GU_VERTEX_32BITF | GU_TRANSFORM_2D, so_p[i].n, 0, v + so_p[i].i * 3);
    sceGuDrawBufferList(psm, (void *)PANT[so_k], ANCHO); sceGuScissor(0, 0, 480, 272);
    modelo(ID); sceGuEnable(GU_DEPTH_TEST); sceGuEnable(GU_CLIP_PLANES); sceGuEnable(GU_TEXTURE_2D); sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_FIX, GU_ONE_MINUS_SRC_COLOR, 0, 0); sceGuTexMode(GU_PSM_5650, 0, 0, 0); sceGuTexFlush(); sceGuTexImage(0, SO_AN, SO_AL, SO_AN, (void *)(0x04000000 + so_video));
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGB); sceGuTexFilter(GU_LINEAR, GU_LINEAR); sceGuTexWrap(GU_CLAMP, GU_CLAMP); sceGuTexScale(1, 1); sceGuTexOffset(0, 0); sceGuColor(SO_TONO);
    VS *w = sceGuGetMemory(nso * 6 * sizeof *w), *z = w;
    for (int i = 0; i < nso; i++) {
        __typeof__(so[0]) *o = so + i; int gr = o->ran < 4, tam = gr ? 64 : 32, ox = gr ? (o->ran & 1) * 64 : 128 + (o->ran - 4) % 4 * 32, oy = gr ? (o->ran >> 1) * 64 : (o->ran - 4) / 4 * 32; VS c[4];
        for (int j = 0; j < 4; j++) {
            float a = (o->x0 + (j & 1) * o->t) / o->lz, b = o->y0 + (j >> 1) * o->t, x = o->pz[0] + a * o->d[0] - b * o->d[1], y = o->pz[1] + a * o->d[1] + b * o->d[0], h = o->h;
            if (o->pl) { float t = ((o->pz[0] - x) * o->n[0] + (o->pz[1] - y) * o->n[1]) / (o->lx * o->n[0] + o->ly * o->n[1] - o->lz * o->n[2]); x += o->lx * t; y += o->ly * t; h -= o->lz * t; }
            c[j] = (VS){ (ox + (j & 1) * tam) / (float)SO_AN, (oy + (j >> 1) * tam) / (float)SO_AL, x, y, h + SO_ALZA };
        }
        *z++ = c[0]; *z++ = c[1]; *z++ = c[2]; *z++ = c[2]; *z++ = c[1]; *z++ = c[3];
    }
    sceGuDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, nso * 6, 0, w);
    sceGuColor(0xFFFFFFFF); sceGuDepthMask(0); sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0); sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA); sceGuTexWrap(GU_REPEAT, GU_REPEAT); sceGuTexFilter(GU_LINEAR_MIPMAP_NEAREST, GU_LINEAR); sceGuEnable(GU_FOG); tramado(1); ult_tex = -1;
}
