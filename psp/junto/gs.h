/* Menús originales: el código del juego (traducido) arma sus paquetes de dibujo como en la PS2 y aquí se leen y se pasan al GE.
 * Un paquete es una cadena de etiquetas DMA con códigos VIF; los DIRECT llevan órdenes GIF para los registros del GS.
 * Se incluye en dibujo.h. Marcas propias (MARCA en la palabra 2 de una etiqueta): 1 objeto en 3D, 2 imagen del juego de fondo. */
typedef struct { float u, v; u32 c; float x, y, z; } VG;
typedef struct { u8 que, prim, tme, mezcla, borde; u32 a0, a1; u64 tex0; u32 prueba, fix; s16 rec[4], st, sp; int v0, nv; u32 obj; } Orden;      /* que: 0 dibujo, 1 objeto, 2 fondo */
typedef struct { u32 bp, src; u16 w, h; u8 psm; } Subida;
#define MAXSUB 512
#define MAXORD 1500
#define MAXVG 22000
#define MARCA 0x4D4F4259u
static Subida *sb; static int nsb; static Orden *od; static VG *vg;      /* donde el juego guardaría la imagen de fondo: 896 KB */
static int max_ord = MAXORD, max_vg = MAXVG; static int nod, nvg, tod0; static u32 gsr[128][2], pend_z; static u64 gs_tex0; static struct { float x, y, u, v; u32 c; } cola[3]; static int ncola; static float gs_s, gs_t, gs_q; static int gs_uv[2];
static u32 marco, marco_grande = ~0u; static u16 *fondo_m; static int fondo_ok, fondo_copia = -1; static u32 av_gs;
static u32 captura_bp(void) { return (gsr[0x4c][0] & 0x1ff) << 5; }
/* El juego reutiliza los mismos lugares de la memoria de video dentro de una imagen: cada subida es una entrada nueva y cada orden recuerda la suya. */
static int busca_subida(u32 bp) { for (int i = nsb - 1; i >= 0; i--) if (sb[i].bp == bp) return i; return -1; }
/* El banco 0 del marcador (vida, cifras, iconos fijos) vive siempre en la memoria de video de la PS2 y su lugar en la memoria normal se reutiliza: hay una copia propia (banco.bin, tools/banco.py). */
static u8 *banco0; static u32 banco0_n;
static int residente(u32 bp)
{
    int i = busca_subida(bp); if (i >= 0 && sb[i].psm == 0x1b) return i; u32 h = R32(0x17e5d8 + 0x18), im = R32(0x17e5d8 + 0x24), a = h ? R32(h + 0x74) : 0; if (!banco0_n || !a) return i;
    for (u32 k = 0, n = R32(h + 0x34); k < n; k++) { u32 f = im + k * 8; if (*(u16 *)&R8(f + 4) != bp) continue; u32 o = R32(f) - a; if (o >= banco0_n) return i; if (nsb == MAXSUB) nsb--; sb[nsb] = (Subida){ bp, (u32)(banco0 + o) - (u32)log_ram, 1 << R8(f + 6), 1 << R8(f + 7), 0x1b }; return nsb++; }
    return i;
}
static void limpia_subidas(void) { int n = 0; for (int i = 0; i < nsb; i++) if (busca_subida(sb[i].bp) == i) sb[MAXSUB - 1 - n++] = sb[i]; for (int i = 0; i < n; i++) { Subida t = sb[MAXSUB - n + i]; sb[i] = t; } nsb = n; }
static void sube(u32 src)
{
    u32 bp = gsr[0x50][1] & 0x3fff, psm = gsr[0x50][1] >> 24 & 63, w = gsr[0x52][0] & 0xfff, h = gsr[0x52][1] & 0xfff; if (nsb && sb[nsb - 1].bp == bp && sb[nsb - 1].src == src) return;
    if (nsb == MAXSUB) { if (av_gs++ < 40) anota("menu: demasiadas subidas"); nsb--; } sb[nsb++] = (Subida){ bp, src, w, h, psm };
#ifdef VESUB
    { static int c; if (c++ < 90) anota("sube %04x de %06x %d x %d tipo %02x", (unsigned)bp, (unsigned)src, w, h, (int)psm); }
#endif
}
/* ---- salida al GE: la transformación permite dibujar lo que el juego hace en una textura aparte directamente en su panel ---- */
typedef struct { float ax, bx, ay, by; int rx0, ry0, rx1, ry1; } Vista2;
static u32 ge_tex_a, ge_tex_b; static float ge_tw, ge_th, ge_u, ge_v; static int ge_tme;
static struct { int s; u32 psm; u32 *p; } palc[48]; static int npalc;
static u32 color_gs(u32 c) { u32 a = (c >> 24) * 2; if (a > 255) a = 255; return (c & 0xFFFFFF) | a << 24; }
static u32 *paleta(int is, u32 psm)
{
    for (int i = 0; i < npalc; i++) if (palc[i].s == is && palc[i].psm == psm) return palc[i].p;
    if (is < 0) return 0; Subida *s = &sb[is]; int n = psm == 0x14 ? 16 : 256; const u32 *c = (u32 *)(log_ram + s->src); u32 *p = (u32 *)(((u32)sceGuGetMemory(n * 4 + 16) + 15) & ~15);
    for (int i = 0; i < n; i++) { int j = n == 256 ? (i & 0xE7) | (i & 8) << 1 | (i & 16) >> 1 : i; p[i] = color_gs(c[j]); }
    if (npalc < 48) { palc[npalc].s = is; palc[npalc].psm = psm; palc[npalc++].p = p; } return p;
}
/* Deja puesta la textura; 0 si no la conoce. */
static int es_efecto(u64 t) { return ((u32)t >> 20 & 63) == 0x3f; }      /* formato que no existe en la PS2: la marca de sust_001f9618 */
static int ge_st, ge_sp;
static int textura_gs(u64 t, int is, int ip)
{
    u32 a = t, b = t >> 32, bp = a & 0x3fff; if (a == ge_tex_a && b == ge_tex_b && is == ge_st && ip == ge_sp) return ge_tme; ge_st = is; ge_sp = ip; ge_tex_a = a; ge_tex_b = b; ge_u = ge_v = 1; ge_tme = 0; int tcc = b >> 2 & 1, tfx = b >> 3 & 3;
    if (es_efecto(t)) {      /* textura de efectos (letras, brillos): número propio, ver sust_001f9618 */
        int i = nep + (bp & 0xff); if (!te || i >= nep + nee) return 0; TexE *e = &te[i]; u32 d = 0x16d280 + (bp & 0xff) * 16; ge_u = e->w / (float)(1 << *(u16 *)&R8(d + 12)); ge_v = e->h / (float)(1 << *(u16 *)&R8(d + 14));
        sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0); sceGuClutLoad(32, ef + e->pal); sceGuTexMode(GU_PSM_T8, 0, 0, 1); sceGuTexImage(0, e->w, e->h, e->w, ef + e->img); ge_tw = e->w; ge_th = e->h; ge_tme = 1; tcc = 1; tfx = 0;
    } else {
        Subida *s = is < 0 ? 0 : &sb[is]; if (!s) { if (av_gs++ < 40) anota("menu: textura sin subir %x paleta %x", (unsigned)bp, (unsigned)(b >> 5 & 0x3fff)); return 0; }
        u32 psm = a >> 20 & 63; int w = 1 << (a >> 26 & 15), h = 1 << ((a >> 30 & 3) | (b & 3) << 2), bw = s->w; const void *p = log_ram + s->src;
        if (psm == 0x1b) psm = 0x13; if (psm == 0x13 || psm == 0x14) { u32 *c = paleta(ip, psm); if (!c) { if (av_gs++ < 40) anota("menu: paleta sin subir %x", (unsigned)(b >> 5 & 0x3fff)); return 0; } sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0); sceGuClutLoad(psm == 0x14 ? 2 : 32, c); sceGuTexMode(psm == 0x14 ? GU_PSM_T4 : GU_PSM_T8, 0, 0, 0); }
        else if (psm == 0) sceGuTexMode(GU_PSM_8888, 0, 0, 0); else { if (av_gs++ < 40) anota("menu: formato %x", (unsigned)psm); return 0; }
        if ((u32)p & 15 && av_gs++ < 40) anota("menu: textura sin alinear %p", p); if (w > 512) w = 512; if (h > 512) h = 512; sceGuTexImage(0, w, h, bw, p); ge_tw = w; ge_th = h; ge_tme = 1;
    }
    sceGuTexFunc(tfx == 1 ? GU_TFX_REPLACE : GU_TFX_MODULATE, tcc ? GU_TCC_RGBA : GU_TCC_RGB); sceGuTexSync(); return 1;
}
/* En la PS2 128 es el color entero: el GE dobla el resultado después de la textura. */
static void dobla(int si) { if (si) sceGuEnable(GU_FRAGMENT_2X); else sceGuDisable(GU_FRAGMENT_2X); }
static void corte(const Vista2 *v, const s16 *r) { int x0 = r[0] * v->ax + v->bx + .5f, x1 = (r[1] + 1) * v->ax + v->bx + .5f, y0 = r[2] * v->ay + v->by + .5f, y1 = (r[3] + 1) * v->ay + v->by + .5f; if (x0 < v->rx0) x0 = v->rx0; if (y0 < v->ry0) y0 = v->ry0; if (x1 > v->rx1) x1 = v->rx1; if (y1 > v->ry1) y1 = v->ry1; if (x1 < x0) x1 = x0; if (y1 < y0) y1 = y0; sceGuScissor(x0, y0, x1 - x0, y1 - y0); }
/* Objeto en 3D del menú (panel, Ratchet, armas) con el dibujante propio. La cámara y el tamaño del lienzo se guardaron al pedirlo. */
/* Los objetos del menú van con la luz 14: un solo foco amarillento y un ambiente gris (set_moby_light 0x202020). */
static void luz_menu(void)
{
    ScePspFVector3 a = { -.715f, -.537f, .447f }; const float *lz = RF(0x180350); u32 col = 0xFF99E6E6;      /* la tienda pone otra según hacia dónde mira; el color va justo antes de la dirección */
    if (R32(0x15f6a8) == 5) { float n = sqrtf(lz[0] * lz[0] + lz[1] * lz[1] + lz[2] * lz[2]); if (n > .1f && n < 10) { a.x = -lz[0] / n; a.y = -lz[1] / n; a.z = -lz[2] / n; col = 0xFF000000; for (int i = 0; i < 3; i++) { float t = lz[i - 4] * (lz[-4] > 1.5f || lz[-3] > 1.5f || lz[-2] > 1.5f ? 1 : 255); col |= (u32)(t < 0 ? 0 : t > 255 ? 255 : t) << i * 8; } }
        static int av; if (av++ < 2) anota("luz de la tienda: %.3f %.3f %.3f color %.3f %.3f %.3f", lz[0], lz[1], lz[2], lz[-4], lz[-3], lz[-2]); }
    sceGuEnable(GU_LIGHTING); sceGuEnable(GU_LIGHT0); sceGuDisable(GU_LIGHT1); sceGuLight(0, GU_DIRECTIONAL, GU_DIFFUSE, &a); sceGuLightColor(0, GU_DIFFUSE, col); sceGuAmbient(0xFF404040); sceGuColor(0xFFFFFFFF);
}
static void objeto_gs(const Vista2 *v, u32 q, const s16 *rec)
{
    u32 m = R32(q); int W = R32(q + 4), H = R32(q + 8); float tx = *RF(q + 12), ty = *RF(q + 16); int cl = m ? *(s16 *)&R8(m + 0xa6) : 0, c = cl >= 0 && cl < 4096 ? clase_de[cl] : -1; if (c < 0) { static u8 av[4096]; if (cl >= 0 && cl < 4096 && !av[cl]) { av[cl] = 1; anota("menu: sin modelo para la clase %d", cl); } return; }
    if (m && (R8(m + 0x20) >= 0x80 || !R32(m + 0x24))) return;
    if (m && cl != 1138) { static u32 vi[40]; static int nv; int j = 0; while (j < nv && vi[j] != m) j++; if (j == nv && nv < 40) { vi[nv++] = m; const float *p = RF(m + 0x10), *o = RF(q + 32); Clase *k = &K[c]; anota("menu: objeto %06x clase %d escala %.3f (%.3f) en %.2f %.2f %.2f ojo %.2f %.2f %.2f lienzo %d %d tan %.3f %.3f huesos %d eje %.2f %.2f %.2f", (unsigned)m, cl, *RF(m + 0x2c), k->esc, p[0], p[1], p[2], o[0], o[1], o[2], W, H, tx, ty, k->nj, o[4], o[5], o[6]);
        { Malla *z = &M[k->m[0]]; Parte *P = (Parte *)(B + z->partes); for (int i = 0; i < z->np && i < 12; i++) { int t = P[i].tex; if (t == 0xFFFF) { anota("  parte %d sin textura", i); continue; } u8 *cl_ = (u8 *)(B + T[t].clut); int mn = 255, mx = 0; for (int j = 0; j < 256; j++) { if (cl_[j * 4 + 3] < mn) mn = cl_[j * 4 + 3]; if (cl_[j * 4 + 3] > mx) mx = cl_[j * 4 + 3]; } anota("  parte %d textura %d %dx%d translucida %d alfa %d..%d R %.2f", i, t, T[t].w, T[t].h, T[t].alfa, mn, mx, P[i].R); } } } }
#ifdef VEMARCO
    { static int nm; if (cl == 1138) { nm++; if (nm > 1200 && nm < 1214) { float *a = RF(R32(m + 0x78)); anota("marco %06x: pant %.0f %.0f a %.0f %.0f tam %.3f %.3f anim %d cuadro %.2f", (unsigned)m, 240 - (a[1] - 256) / 6 / tx * 240, 136 - (a[2] - 64) / 6 / ty * 136, 240 - (a[13] - 256) / 6 / tx * 240, 136 - (a[14] - 64) / 6 / ty * 136, a[16], a[17], R8(m + 0x56), *RF(m + 0x50)); } } }
#endif
    memcpy(ojo, RF(q + 32), 12); for (int i = 0; i < 3; i++) { fx[i] = RF(q + 48)[i]; fr[i] = -RF(q + 64)[i]; fu[i] = RF(q + 80)[i]; } ejes(); M4 p = mp; p.m[0][0] = 512 / .63f / W; p.m[1][1] = 448 / .47628f / H;    /* el programa de los objetos no cambia de escala con el recuadro: siempre la de la pantalla entera */
   
    float x0 = v->bx, y0 = v->by, w = W * v->ax, h = H * v->ay; sceGuViewport(2048 + (int)(x0 + w / 2 - 240), 2048 + (int)(y0 + h / 2 - 136), w, h); corte(v, rec); sceGuEnable(GU_CLIP_PLANES);
    sceGuSetMatrix(GU_PROJECTION, (ScePspFMatrix4 *)&p); sceGuSetMatrix(GU_VIEW, (ScePspFMatrix4 *)&mv); sceGuEnable(GU_DEPTH_TEST); sceGuDepthMask(0); sceGuDepthFunc(GU_GEQUAL); sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA); sceGuTexScale(1, 1); sceGuTexOffset(0, 0); sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0); sceGuAlphaFunc(GU_GREATER, 8, 0xff)      /* bajo: las sombras y brillos de los objetos se desvanecen */; sceGuTexWrap(GU_REPEAT, GU_REPEAT);
    if (!m) {      /* rectángulo en el mundo: el cono de luz y el vidrio de la tienda */
        const Cuadro *u = (const Cuadro *)&R8(q + 96); ncj = 0; memset(cab_e, -1, sizeof cab_e); Caja *x = cj ? caja_n(nep + u->tex, u->mez) : 0; if (x) { x->fijo = u->fijo; for (int j = 0; j < 4; j++) x->v[j] = (VE){ u->uv[j][0], u->uv[j][1], alfa2(u->c[j], 1), u->p[j][0], u->p[j][1], u->p[j][2] }; sceGuDisable(GU_CULL_FACE); suelta_efectos(); }
    } else { dobla(0); ult_tex = -1; luz_menu(); const float *P = RF(m + 0x10); float d = hondo(P); u8 tr = R8(m + 0x23); u16 fl = *(u16 *)&R8(m + 0x34); *(u16 *)&R8(m + 0x34) = fl & ~0x400; float ni = niebla_ini; niebla_ini = 1e9f; niebla = 0; sceGuDisable(GU_FOG); un_movil(m, c, d, 1, tr && tr < 0x80); niebla_ini = ni; *(u16 *)&R8(m + 0x34) = fl; luces(0); }
    sceGuViewport(2048, 2048, 480, 272); sceGuDisable(GU_CLIP_PLANES); sceGuDisable(GU_DEPTH_TEST); ge_tex_a = ge_tex_b = ~0u; ult_tex = -1; sceGuDisable(GU_CULL_FACE); sceGuTexWrap(GU_CLAMP, GU_CLAMP);
}
static void sale_ordenes(int a, int b, const Vista2 *v)
{
    int ult_obj = 0; for (int i = a; i < b; i++) {
        Orden *o = &od[i];
#ifdef VEORD
        { static int c; if (++c > 1500 && c < 1540) { VG *z = &vg[o->v0]; anota(" ord %d/%d que %d prim %d mezcla %d a0 %02x fix %x prueba %x borde %d st %d tex %08x%08x n %d col %08x uv %.1f %.1f, %.1f %.1f xy %.0f %.0f", i, b, o->que, o->prim, o->mezcla, o->a0, (unsigned)o->fix, (unsigned)o->prueba, o->borde, o->st, (unsigned)(o->tex0 >> 32), (unsigned)o->tex0, o->nv, (unsigned)z[0].c, z[0].u, z[0].v, z[1].u, z[1].v, z->x, z->y); } }
#endif
        if (o->que == 1 || o->que == 3) { if (!ult_obj) { corte(v, o->rec); sceGuClearDepth(0); sceGuClear(GU_DEPTH_BUFFER_BIT); } ult_obj = 1; objeto_gs(v, o->obj, o->rec); continue; }
#ifdef VEMARCO
        if (o->que != 1 && o->que != 3) continue;
#endif
        if (o->que == 2) { if (!fondo_ok) continue; dobla(0); sceGuScissor(0, 0, 480, 272); sceGuDisable(GU_BLEND); sceGuDisable(GU_ALPHA_TEST); sceGuEnable(GU_TEXTURE_2D); sceGuTexMode(GU_PSM_5650, 0, 0, 0); sceGuTexImage(0, 512, 512, 512, fondo_m); sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB); sceGuTexFilter(GU_NEAREST, GU_NEAREST);
            for (int x = 0; x < 480; x += 32) { VG *q = sceGuGetMemory(2 * sizeof *q); q[0] = (VG){ x, 0, -1, x, 0, 0 }; q[1] = (VG){ x + 32, 272, -1, x + 32, 272, 0 }; sceGuDrawArray(GU_SPRITES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D, 2, 0, q); } sceGuTexFilter(GU_LINEAR, GU_LINEAR); ge_tex_a = ge_tex_b = ~0u; continue; }
        if (o->mezcla && (o->a0 & 3) == (o->a0 >> 2 & 3) && (o->a0 >> 6 & 3) == 1) continue;      /* 0 x alfa + lo que había: en la PS2 solo cambia el alfa o la profundidad */
        ult_obj = 0; int tx = o->tme && textura_gs(o->tex0, o->st, o->sp); if (o->tme && !tx) continue; if (tx) sceGuEnable(GU_TEXTURE_2D); else sceGuDisable(GU_TEXTURE_2D); dobla(tx && !((o->tex0 >> 35) & 3)); corte(v, o->rec); if (tx) { sceGuTexWrap(o->borde & 3 ? GU_CLAMP : GU_REPEAT, o->borde >> 2 & 3 ? GU_CLAMP : GU_REPEAT); }
        int mz = o->mezcla; u32 f = o->fix & 255; if (mz) { u32 k = f >= 128 ? 255 : f * 2; k *= 0x10101; int A = o->a0 & 3, Bb = o->a0 >> 2 & 3, C_ = o->a0 >> 4 & 3, D_ = o->a0 >> 6 & 3;
            int s = C_ == 2 ? GU_FIX : GU_SRC_ALPHA, d = GU_FIX; u32 fd = 0xFFFFFF; if (A == 0 && Bb == 1 && D_ == 1) { if (C_ == 2) fd = 0xFFFFFF - k; else d = GU_ONE_MINUS_SRC_ALPHA; } else if (A == 0 && Bb == 2 && D_ == 2) fd = 0; else if (A == 0 && Bb == 2) ; else if (A == 2 && Bb == 0) { sceGuBlendFunc(GU_REVERSE_SUBTRACT, s, GU_FIX, k, 0xFFFFFF); goto listo; } else if (av_gs++ < 40) anota("menu: mezcla %02x", (unsigned)o->a0);
            sceGuBlendFunc(GU_ADD, s, d, k, fd); listo: sceGuEnable(GU_BLEND); } else sceGuDisable(GU_BLEND);
        u32 t = o->prueba; if (t & 1 && (t >> 1 & 7) >= 5 && !(t >> 12 & 1)) { int r = (t >> 4 & 255) * 2; if ((t >> 1 & 7) == 5) r--; sceGuEnable(GU_ALPHA_TEST); sceGuAlphaFunc(GU_GREATER, r < 0 ? 0 : r > 254 ? 254 : r, 0xff); } else sceGuDisable(GU_ALPHA_TEST);
        VG *q = sceGuGetMemory(o->nv * sizeof *q); for (int k = 0; k < o->nv; k++) { VG z = vg[o->v0 + k]; z.x = z.x * v->ax + v->bx; z.y = z.y * v->ay + v->by; if (tx) { z.u *= ge_u; z.v *= ge_v; z.c = color_gs(z.c); } else z.c = color_gs(z.c); q[k] = z; }
        sceGuDrawArray(o->prim == 6 ? GU_SPRITES : o->prim == 1 ? GU_LINES : GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D, o->nv, 0, q);
    }
}
static const Vista2 TODA = { 480 / 512.f, 0, 272 / 448.f, 0, 0, 0, 480, 272 };
static int en_marco_grande(void) { return log_dia || (gsr[0x4c][0] & 0x1ff) == marco_grande; }
static void pide_orden(int prim)
{
    s16 r[4] = { gsr[0x40][0] & 0x7ff, gsr[0x40][0] >> 16 & 0x7ff, gsr[0x40][1] & 0x7ff, gsr[0x40][1] >> 16 & 0x7ff }; int pr = gsr[0][0], tme = pr >> 4 & 1, ab = pr >> 6 & 1, cl = prim >= 3 && prim < 6 ? 3 : prim == 2 ? 1 : prim; Orden *o = nod > tod0 ? &od[nod - 1] : 0; int st = -1, sp = -1; if (tme && !es_efecto(gs_tex0)) { u32 bt = (u32)gs_tex0 & 0x3fff; int f = (u32)gs_tex0 >> 20 & 63; st = f == 0x1b ? residente(bt) : busca_subida(bt); if (f == 0x13 || f == 0x14 || f == 0x1b) sp = busca_subida(gs_tex0 >> 37 & 0x3fff); }
    if (o && !o->que && o->prim == cl && o->tme == tme && o->mezcla == ab && o->tex0 == gs_tex0 && o->st == st && o->sp == sp && o->a0 == gsr[0x42][0] && o->fix == gsr[0x42][1] && o->borde == (gsr[8][0] & 15) && o->prueba == gsr[0x47][0] && !memcmp(o->rec, r, 8)) return;
    if (nod >= max_ord) { if (av_gs++ < 40) anota("menu: demasiadas ordenes"); nod--; } o = &od[nod++]; memset(o, 0, sizeof *o); o->prim = cl; o->tme = tme; o->mezcla = ab; o->borde = gsr[8][0] & 15; o->tex0 = gs_tex0; o->st = st; o->sp = sp; o->a0 = gsr[0x42][0]; o->fix = gsr[0x42][1]; o->prueba = gsr[0x47][0]; memcpy(o->rec, r, 8); o->v0 = nvg;
}
static void pon_vg(int i) { if (nvg < max_vg) { vg[nvg++] = (VG){ cola[i].u, cola[i].v, cola[i].c, cola[i].x, cola[i].y, 0 }; od[nod - 1].nv++; } }
/* Un rectángulo con la imagen que se acaba de dibujar aparte: en su lugar se repiten las órdenes, ya puestas en su sitio. */
static int es_captura; static int ncap0, ncap1; static float cap_w, cap_h;
static void repite(void)
{
    Orden *o = &od[nod - 1]; float u0 = 1e9f, v0 = 1e9f, u1 = -1e9f, v1 = -1e9f, x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f; for (int i = o->v0; i < o->v0 + o->nv; i++) { VG *z = &vg[i]; if (z->u < u0) u0 = z->u; if (z->u > u1) u1 = z->u; if (z->v < v0) v0 = z->v; if (z->v > v1) v1 = z->v; if (z->x < x0) x0 = z->x; if (z->x > x1) x1 = z->x; if (z->y < y0) y0 = z->y; if (z->y > y1) y1 = z->y; }
    int n = nod - 1; if (n > tod0) sale_ordenes(tod0, n, &TODA); if (u1 > u0 && v1 > v0) { Vista2 v; v.ax = (x1 - x0) / (u1 - u0) * TODA.ax; v.ay = (y1 - y0) / (v1 - v0) * TODA.ay; v.bx = x0 * TODA.ax - u0 * v.ax; v.by = y0 * TODA.ay - v0 * v.ay; v.rx0 = x0 * TODA.ax + .5f; v.rx1 = x1 * TODA.ax + .5f; v.ry0 = y0 * TODA.ay + .5f; v.ry1 = y1 * TODA.ay + .5f; if (v.rx0 < 0) v.rx0 = 0; if (v.ry0 < 0) v.ry0 = 0; if (v.rx1 > 480) v.rx1 = 480; if (v.ry1 > 272) v.ry1 = 272; 
#ifdef VEREP
        { static int t; if (t++ >= 600 && t < 604) { anota("rep: x %.1f..%.1f y %.1f..%.1f u %.1f..%.1f v %.1f..%.1f rect %d..%d %d..%d", x0, x1, y0, y1, u0, u1, v0, v1, v.rx0, v.rx1, v.ry0, v.ry1);
            for (int i = 0; i < nod; i++) { Orden *q = &od[i]; float a = 1e9f, b = -1e9f, c = 1e9f, d = -1e9f; for (int j = q->v0; j < q->v0 + q->nv; j++) { VG *z = &vg[j]; if (z->x < a) a = z->x; if (z->x > b) b = z->x; if (z->y < c) c = z->y; if (z->y > d) d = z->y; } anota(" %s que %d prim %d tme %d mezcla %d a0 %02x fix %x prueba %x col %08x n %d x %.0f..%.0f y %.0f..%.0f rec %d %d %d %d tex %x", i >= ncap0 && i < ncap1 ? "cap" : "pan", o == q ? 9 : q->que, q->prim, q->tme, q->mezcla, q->a0, (unsigned)q->fix, (unsigned)q->prueba, (unsigned)vg[q->v0].c, q->nv, a, b, c, d, q->rec[0], q->rec[1], q->rec[2], q->rec[3], (unsigned)q->tex0 & 0x3fff); } } }
#endif
        if (v.rx1 > v.rx0 && v.ry1 > v.ry0) sale_ordenes(ncap0, ncap1, &v); }
    nod = tod0 = ncap1;
}
static void cierra_prim(void) { if (es_captura) { es_captura = 0; repite(); } }
static void vertice(u32 lo, int dibuja)
{
    int prim = gsr[0][0] & 7, uv = gsr[0][0] >> 8 & 1; float ox = (gsr[0x18][0] & 0xffff) / 16.f, oy = (gsr[0x18][1] & 0xffff) / 16.f; if (ncola == 3) { cola[0] = cola[1]; cola[1] = cola[2]; ncola = 2; }
    int i = ncola++; cola[i].x = (lo & 0xffff) / 16.f - ox + .5f; cola[i].y = (lo >> 16) / 16.f - oy + .5f; cola[i].c = gsr[1][0]; if (uv) { cola[i].u = gs_uv[0] / 16.f; cola[i].v = gs_uv[1] / 16.f; } else { float q = gs_q ? 1 / gs_q : 1; cola[i].u = gs_s * q * (1 << ((u32)gs_tex0 >> 26 & 15)); cola[i].v = gs_t * q * (1 << (gs_tex0 >> 30 & 15)); }
    static const u8 N[8] = { 1, 2, 2, 3, 3, 3, 2, 1 }; if (ncola < N[prim]) return;
    if (dibuja) {
        int cap = (gsr[0][0] >> 4 & 1) && en_marco_grande() && ncap1 > ncap0 && ((u32)gs_tex0 & 0x3fff) == marco; if (cap && !es_captura) { es_captura = 1; if (nod >= max_ord) nod--; Orden *o = &od[nod++]; memset(o, 0, sizeof *o); o->v0 = nvg; o->que = 9; } else if (!cap) { cierra_prim(); if (prim && prim != 7) pide_orden(prim); }
        if (prim == 6) { cola[0].c = cola[1].c;
#define CAMBIA(e) { float z_ = cola[0].e; cola[0].e = cola[1].e; cola[1].e = z_; }
            if (cola[0].x > cola[1].x) { CAMBIA(x) CAMBIA(u) } if (cola[0].y > cola[1].y) { CAMBIA(y) CAMBIA(v) }      /* dibujado al revés (el mapa de los niveles en espejo), la PSP gira la textura en vez de voltearla */
            pon_vg(0); pon_vg(1); } else if (prim == 1 || prim == 2) { pon_vg(0); pon_vg(1); } else if (prim >= 3 && prim < 6) { pon_vg(0); pon_vg(1); pon_vg(2); }
    }
    if (prim == 3 || prim == 1 || prim == 6 || !prim) ncola = 0; else if (prim == 2) { cola[0] = cola[1]; ncola = 1; } else if (prim == 5) { cola[1] = cola[2]; ncola = 2; }
}
static void registro_gs(int r, u32 lo, u32 hi)
{
    switch (r) {
    case 0: cierra_prim(); gsr[0][0] = lo; ncola = 0; return;
    case 1: gsr[1][0] = lo; memcpy(&gs_q, &hi, 4); return;
    case 2: memcpy(&gs_s, &lo, 4); memcpy(&gs_t, &hi, 4); return;
    case 3: gs_uv[0] = lo & 0x3fff; gs_uv[1] = lo >> 16 & 0x3fff; return;
    case 4: case 5: vertice(lo, 1); return; case 12: case 13: vertice(lo, 0); return;
    case 6: gs_tex0 = lo | (u64)hi << 32; return;
    case 0x4c: { cierra_prim(); u32 a = gsr[0x4c][0] & 0x1ff, b = lo & 0x1ff; gsr[r][0] = lo; gsr[r][1] = hi; if (marco_grande == ~0u) marco_grande = b; if (a == b) return;
        if (b != marco_grande) { if (nod > tod0 && a == marco_grande) sale_ordenes(tod0, nod, &TODA); marco = captura_bp(); nod = nvg = ncap0 = ncap1 = tod0 = 0; } else { ncap1 = nod; tod0 = nod; } return; }
    }
    if (r < 0x60) { gsr[r][0] = lo; gsr[r][1] = hi; }
}
static u32 gif_n, gif_regs[2], gif_nreg, gif_flg; static int gif_i;
static void gif(const u32 *p, u32 qw, u32 dir)
{
    while (qw) {
        if (!gif_n) { gif_n = p[0] & 0x7fff; gif_flg = p[1] >> 26 & 3; gif_nreg = p[1] >> 28; if (!gif_nreg) gif_nreg = 16; gif_regs[0] = p[2]; gif_regs[1] = p[3]; if (gif_n && p[1] >> 14 & 1 && gif_flg == 0) registro_gs(0, p[1] >> 15 & 0x7ff, 0); gif_i = 0; if (gif_flg == 0 || gif_flg == 1) gif_n *= gif_nreg; else if (gif_n && qw > 1) sube(dir + 16); else if (gif_n) gif_flg = 4; p += 4; dir += 16; qw--; continue; }
        if (gif_flg >= 2) { if (gif_flg == 4) { sube(dir); gif_flg = 2; } u32 n = gif_n < qw ? gif_n : qw; gif_n -= n; qw -= n; p += n * 4; dir += n * 16; continue; }
        if (gif_flg == 0) { int r = gif_regs[gif_i >> 3] >> (gif_i & 7) * 4 & 15; if (++gif_i == (int)gif_nreg) gif_i = 0; gif_n--;
            if (r == 14) registro_gs(p[2] & 127, p[0], p[1]); else if (r == 0) registro_gs(0, p[0] & 0x7ff, 0); else if (r == 1) gsr[1][0] = (p[0] & 255) | (p[1] & 255) << 8 | (p[2] & 255) << 16 | p[3] << 24; else if (r == 2) { memcpy(&gs_s, p, 4); memcpy(&gs_t, p + 1, 4); memcpy(&gs_q, p + 2, 4); } else if (r == 3) { gs_uv[0] = p[0] & 0x3fff; gs_uv[1] = p[1] & 0x3fff; }
            else if (r == 4 || r == 5 || r == 12 || r == 13) vertice((p[0] & 0xffff) | p[1] << 16, r < 12 && !(p[3] >> 15 & 1)); else if (r == 6) registro_gs(6, p[0], p[1]); p += 4; dir += 16; qw--; continue; }
        for (int k = 0; k < 2 && gif_n; k++) { int r = gif_regs[gif_i >> 3] >> (gif_i & 7) * 4 & 15; if (++gif_i == (int)gif_nreg) gif_i = 0; gif_n--; if (r != 15 && r != 14) registro_gs(r, p[k * 2], p[k * 2 + 1]); } p += 4; dir += 16; qw--;
    }
}
static u32 vif_d;      /* cuartetos que faltan de un DIRECT */
static void vif(const u32 *w, u32 n, u32 dir)
{
    while (n) { if (vif_d) { u32 q = n / 4 < vif_d ? n / 4 : vif_d; if (!q) return; gif(w, q, dir); vif_d -= q; w += q * 4; n -= q * 4; dir += q * 16; continue; } u32 c = *w++; n--; dir += 4; u32 k = c >> 24 & 127; if (k == 0x50 || k == 0x51) vif_d = c & 0xffff ? c & 0xffff : 65536;
        else if (k == 0x20) { w++; n--; dir += 4; } else if (k == 0x30 || k == 0x31) { if (n < 4) return; w += 4; n -= 4; dir += 16; } else if (k >= 0x60 || k == 0x4a) return; }
}
/* Marcador grande: la PS2 lo pensó para un televisor. Cada cosa crece desde su orilla (esquinas de arriba, o el borde de abajo para los mensajes), así no se sale de la pantalla.
 * Los mensajes crecen sobre todo a lo alto: al pasar de 448 a 272 líneas las letras quedaban aplastadas. */
static int hud_crece;
typedef struct { float x0, x1, y0, y1; } Grupo;
static int hud_pieza(const Orden *o, int k, int m, Grupo *g)
{
    const VG *v = vg + o->v0 + k; *g = (Grupo){ v[0].x, v[0].x, v[0].y, v[0].y }; for (int j = 1; j < m; j++) { if (v[j].x < g->x0) g->x0 = v[j].x; if (v[j].x > g->x1) g->x1 = v[j].x; if (v[j].y < g->y0) g->y0 = v[j].y; if (v[j].y > g->y1) g->y1 = v[j].y; }
    return g->x1 - g->x0 <= 480;
}
static int hud_toca(const Grupo *a, const Grupo *b) { return a->x0 < b->x1 + 20 && b->x0 < a->x1 + 20 && a->y0 < b->y1 + 8 && b->y0 < a->y1 + 8; }
static void hud_une(Grupo *a, const Grupo *b) { if (b->x0 < a->x0) a->x0 = b->x0; if (b->x1 > a->x1) a->x1 = b->x1; if (b->y0 < a->y0) a->y0 = b->y0; if (b->y1 > a->y1) a->y1 = b->y1; }
/* Las piezas que se tocan (las letras de un aviso con su icono) forman un grupo y crecen juntas. Cuando cada letra elegía su orilla, un texto que
 * cruzaba el límite quedaba partido y encimado. */
static void hud_escala(void)
{
    enum { NG = 24 }; Grupo G[NG], g; int ng = 0;
    for (int paso = 0; paso < 2; paso++) {
        for (int i = tod0; i < nod; i++) { Orden *o = &od[i]; if (o->que || (o->rec[1] - o->rec[0] < 400 && o->rec[1])) continue; if (paso && o->rec[1] && o->rec[1] - o->rec[0] < 500) { o->rec[0] = 0; o->rec[1] = 511; } /* el texto de la ayuda trae su ventana (44 a 468): crece con su cuadro */ int m = o->prim == 6 || o->prim == 1 || o->prim == 2 ? 2 : 3;
            for (int k = 0; k + m <= o->nv; k += m) { if (!hud_pieza(o, k, m, &g)) continue; int q = 0;
                if (!paso) { while (q < ng && !hud_toca(G + q, &g)) q++; if (q < ng) hud_une(G + q, &g); else if (ng < NG) G[ng++] = g; else hud_une(G + NG - 1, &g); continue; }
                while (q < ng - 1 && !(g.x0 >= G[q].x0 && g.x1 <= G[q].x1 && g.y0 >= G[q].y0 && g.y1 <= G[q].y1)) q++;
                const Grupo *a = G + q; float px, py, sx = 1.25f, sy = 1.25f; if ((a->y0 + a->y1) / 2 < 134) { py = 0; px = a->x1 <= 240 ? 0 : a->x0 >= 272 ? 512 : 256; } else { py = (a->y0 + a->y1) / 2 > 250 ? 440 : 224; px = 256; } if (px == 256) sx = 1.04f;
                VG *v = vg + o->v0 + k; for (int j = 0; j < m; j++) { v[j].x = px + (v[j].x - px) * sx; v[j].y = py + (v[j].y - py) * sy; } } }
        if (!paso) for (int a = 0; a < ng; a++) for (int b = a + 1; b < ng; b++) if (hud_toca(G + a, G + b)) { hud_une(G + a, G + b); G[b] = G[--ng]; a = -1; break; }
    }
#ifdef VEGRUPOS
    { static int t; if (++t % 30 == 0) for (int a = 0; a < ng; a++) anota("grupo %d: x %.0f a %.0f, y %.0f a %.0f", a, G[a].x0, G[a].x1, G[a].y0, G[a].y1); }
#endif
}
/* Subtítulos (Accesibilidad). En las escenas crecen desde el borde de abajo hasta donde entren a lo ancho; "Con fondo" además deja negro y sólido su cuadro, también en los avisos del juego. */
static void subt_escala(int escena)
{
    Grupo T = { 512, 0, 448, 0 }, g; for (int paso = 0; paso < 2; paso++) { float sx = 1, sy = 1; if (paso) { if (T.x0 >= T.x1 || !escena) return; float a = 256 - T.x0, b = T.x1 - 256; if (b > a) a = b; sx = 246 / a; if (sx > 1.25f) sx = 1.25f; if (sx < 1) sx = 1; sy = 1.35f; }
        for (int i = tod0; i < nod; i++) { Orden *o = &od[i]; if (o->que) continue; int m = o->prim == 6 || o->prim == 1 || o->prim == 2 ? 2 : 3, mio = 0;
            for (int k = 0; k + m <= o->nv; k += m) { if (!hud_pieza(o, k, m, &g) || (g.y0 + g.y1) / 2 < 250) continue; mio = 1; VG *v = vg + o->v0 + k;
                if (!paso) { hud_une(&T, &g); if (dib_subt == 2 && !o->tme && g.y1 - g.y0 > 12 && g.x1 - g.x0 > 60) for (int j = 0; j < m; j++) v[j].c = 0xFF000000; continue; }
                for (int j = 0; j < m; j++) { v[j].x = 256 + (v[j].x - 256) * sx; v[j].y = 432 + (v[j].y - 432) * sy; } }
            if (paso && mio) { o->rec[0] = o->rec[2] = 0; o->rec[1] = 511; o->rec[3] = 447; } } }
}
static int lee_cadena(u32 ini, u32 fin)
{
    u32 p = ini, pila[2]; int np = 0, n = 0;
    for (; n < 40000; n++) {
        if (p == fin && !np) break;      /* lo que sigue puede ser otro tramo de la misma lista: no se escribe nada ahí */
        if (p >= 0x1fffff0 || p & 15) { anota("menu: cadena mala en %x", (unsigned)p); break; } const u32 *t = (u32 *)&R8(p); u32 q = t[0] & 0xffff, id = t[0] >> 28 & 7, a = t[1] & 0x1ffffff, dat = p + 16, sig = p + 16 + q * 16;
        if (t[2] == MARCA) { cierra_prim(); int que = t[3]; if (nod >= max_ord) nod--; Orden *o = &od[nod++]; memset(o, 0, sizeof *o); o->que = que; o->obj = p + 16; s16 r[4] = { gsr[0x40][0] & 0x7ff, gsr[0x40][0] >> 16 & 0x7ff, gsr[0x40][1] & 0x7ff, gsr[0x40][1] >> 16 & 0x7ff }; memcpy(o->rec, r, 8); p = sig; continue; }
        if (id == 0 || id == 3 || id == 4) { dat = a; sig = p + 16; } else if (id == 2) sig = a; else if (id == 5) { if (np < 2) pila[np++] = sig; sig = a; } else if (id == 6) { if (!np) id = 7; else sig = pila[--np]; }
        vif(t + 2, 2, p + 8); if (q && dat + q * 16 <= 0x2000000) vif((u32 *)&R8(dat), q * 4, dat); if (id == 7 || id == 0) break; p = sig;
    }
    cierra_prim();
    if (hud_crece & 8) for (int i = tod0; i < nod; i++) for (int j = 0; j < od[i].nv; j++) { VG *v = vg + od[i].v0 + j; v->x = 256 + (v->x - 256) * .75f; }      /* miras y destellos van sobre el mundo, que aquí se ve 4/3 más ancho que en la PS2 */
    if (hud_crece & 2) subt_escala(hud_crece & 4); if (hud_crece & 1) hud_escala(); if (nod > tod0 && en_marco_grande()) sale_ordenes(tod0, nod, &TODA); return n;
}
/* Guarda la imagen que se ve (fondo del menú) y prepara la memoria de trabajo. */
static void menu_abre(int k)
{
    od = (Orden *)(((u32)log_ram + log_fondo + 63) & ~63); vg = (VG *)(od + MAXORD); sb = (Subida *)(vg + MAXVG); fondo_m = (u16 *)(((u32)(sb + MAXSUB) + 63) & ~63); nsb = 0;
    memset(gsr, 0, sizeof gsr); marco_grande = ~0u; gsr[0x40][0] = 511 << 16; gsr[0x40][1] = 447 << 16; gsr[0x18][0] = 28672; gsr[0x18][1] = 29184; fondo_ok = psm == GU_PSM_5650; fondo_copia = k; av_gs = 0;
}
/* Limpia el lector para una imagen nueva. */
static void gs_empieza(void)
{
    sceGuEnable(GU_SCISSOR_TEST); sceGuDisable(GU_FOG); sceGuDisable(GU_LIGHTING); sceGuDisable(GU_DEPTH_TEST); sceGuDisable(GU_CULL_FACE); sceGuDisable(GU_CLIP_PLANES); sceGuTexFilter(GU_LINEAR, GU_LINEAR); sceGuTexWrap(GU_CLAMP, GU_CLAMP); sceGuTexScale(1, 1); sceGuTexOffset(0, 0);
    nod = nvg = tod0 = ncap0 = ncap1 = ncola = npalc = es_captura = 0; vif_d = gif_n = 0; limpia_subidas(); ge_tex_a = ge_tex_b = ~0u;
}
static void gs_deja(void)
{
    /* deja todo como lo pone el arranque del dibujo: la escena no lo vuelve a fijar */
    dobla(0); sceGuScissor(0, 0, 480, 272); sceGuViewport(2048, 2048, 480, 272); sceGuDisable(GU_CULL_FACE); sceGuDisable(GU_BLEND); sceGuDisable(GU_LIGHTING); sceGuDisable(GU_CLIP_PLANES); sceGuEnable(GU_LIGHT1); sceGuEnable(GU_TEXTURE_2D); sceGuEnable(GU_ALPHA_TEST);
    sceGuEnable(GU_DEPTH_TEST); sceGuDepthFunc(GU_GEQUAL); sceGuDepthMask(0); sceGuAlphaFunc(GU_GREATER, 32, 255); sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0); sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA); sceGuTexFilter(GU_LINEAR_MIPMAP_NEAREST, GU_LINEAR); sceGuTexWrap(GU_REPEAT, GU_REPEAT); sceGuTexScale(1, 1); sceGuTexOffset(0, 0); 
}
/* El marcador original (vida, tornillos, munición, avisos y conversaciones), encima de la escena. Tiene su propia memoria de trabajo, más chica que la del menú. */
static u8 *hud_m;
static void hud_gs(void)
{
#ifdef VEGRANDE      /* prueba: marcador grande sin pasar por los ajustes */
    dib_grande = VEGRANDE;
#endif
#ifdef SINCORTE
    log_hud_corte[0] = log_hud_corte[1] = 0;
#endif
    enum { HO = 500, HV = 5000 }; if (!hud_m || log_hud[0] == log_hud[1]) return;
    Orden *o0 = od; VG *v0 = vg; Subida *s0 = sb; int n0 = nsb; static int hn; od = (Orden *)hud_m; vg = (VG *)(od + HO); sb = (Subida *)(vg + HV); max_ord = HO; max_vg = HV; nsb = hn; static u32 reg[128][2]; static int ya; u32 mg = marco_grande;
    if (!ya) { ya = 1; reg[0x40][0] = 511 << 16; reg[0x40][1] = 447 << 16; reg[0x18][0] = 28672; reg[0x18][1] = 29184; } memcpy(gsr, reg, sizeof gsr); marco_grande = 0; gs_empieza(); { int md = log_modo(), es = md == 2 || md == 6; hud_crece = log_dia ? 0 : es ? dib_subt ? 6 : 0 : (dib_grande ? 1 : 0) | (dib_subt == 2 ? 2 : 0); } int cr = hud_crece; hud_crece = 0; int n = 0; if (log_hud_corte[0]) { n = lee_cadena(log_hud[0], log_hud_corte[2]); tod0 = nod; hud_crece = 8; n += lee_cadena(log_hud_corte[2], log_hud_corte[0]); } 
#ifdef VEMARCA
    { static int c; extern u32 log_marca_n; if (c++ % 40 == 0 && nvg && log_marca_n) { const float *p = RF(0x169140); float e[3] = { p[0] - ojo[0], p[1] - ojo[1], p[2] - ojo[2] }, d = e[0] * fx[0] + e[1] * fx[1] + e[2] * fx[2], X = 0, Y = 0; int k = od[tod0].nv, k0 = od[tod0].v0; for (int i = tod0; i < nod; i++) for (int j = 0; j < od[i].nv; j++) { VG *v = vg + od[i].v0 + j; X += v->x; Y += v->y; } X /= nvg; Y /= nvg; (void)k; (void)k0;
        anota("[marca] juego %.0f %.0f, port %.0f %.0f, hondo %.1f", X * 480 / 512, Y * 272 / 448, 240 + 240 * (e[0] * fr[0] + e[1] * fr[1] + e[2] * fr[2]) / (d * TX), 136 - 136 * (e[0] * fu[0] + e[1] * fu[1] + e[2] * fu[2]) / (d * TY), d); } }
#endif
    tod0 = nod; hud_crece = cr; n += lee_cadena(log_hud_corte[0] ? log_hud_corte[0] : log_hud[0], log_hud_corte[1] ? log_hud_corte[1] : log_hud[1]); hud_crece = 0; tod0 = nod; if (log_hud_corte[1]) n += lee_cadena(log_hud_corte[1], log_hud[1]);
#ifdef VEGRANDE
    { static int c; if (c++ % 100 == 50) { anota("[grande] crece %d, modo %d, tramo desde %d de %d", cr, log_modo(), tod0, nod); for (int i = 0; i < nod && i < 12; i++) anota("  ord %d que %d prim %d n %d rec %d %d, x %.0f %.0f y %.0f", i, od[i].que, od[i].prim, od[i].nv, od[i].rec[0], od[i].rec[1], vg[od[i].v0].x, vg[od[i].v0 + od[i].nv - 1].x, vg[od[i].v0].y); } }
#endif
    { static int c; if (c++ % 300 == 0) anota("marcador: %d etiquetas, %d ordenes, %d vertices, %d subidas", n, nod, nvg, nsb); }
#if defined VEHUD || defined VEDIA
    { static int t; if ((log_dia || n > 60) && ++t == (log_dia ? 500 : 20)) for (int i = 0; i < nod; i++) { Orden *q = &od[i]; anota(" ord %d prim %d tme %d mezcla %d a0 %02x fix %x prueba %x col %08x n %d xy %.0f %.0f %.0f %.0f uv %.1f %.1f tex %08x%08x st %d sp %d", i, q->prim, q->tme, q->mezcla, q->a0, (unsigned)q->fix, (unsigned)q->prueba, (unsigned)vg[q->v0].c, q->nv, vg[q->v0].x, vg[q->v0].y, vg[q->v0 + 1].x, vg[q->v0 + 1].y, vg[q->v0 + 1].u, vg[q->v0 + 1].v, (unsigned)(q->tex0 >> 32), (unsigned)q->tex0, q->st, q->sp); } }
#endif
    hn = nsb; od = o0; vg = v0; sb = s0; nsb = n0; max_ord = MAXORD; max_vg = MAXVG; marco_grande = mg; gs_deja();
}
void dib_hud_memoria(void) { { char p[256]; snprintf(p, sizeof p, "%sbanco.bin", dir); SceUID f = sceIoOpen(p, PSP_O_RDONLY, 0); if (f < 0) anota("falta banco.bin"); else { banco0_n = sceIoLseek32(f, 0, PSP_SEEK_END); sceIoLseek32(f, 0, PSP_SEEK_SET); banco0 = dib_aparta(banco0_n); if (sceIoRead(f, banco0, banco0_n) != (int)banco0_n) banco0_n = 0; sceIoClose(f); } }
    hud_m = dib_aparta(500 * sizeof(Orden) + 5000 * sizeof(VG) + MAXSUB * sizeof(Subida)); hud_ps2 = hud_gs; }
/* Créditos: la imagen de 512 x 448 que el juego tiene en memoria y encima sus textos */
void dib_arma_dia(int k)
{
    sceGuStart(GU_SEND, lista[k]); sceGuDrawBufferList(psm, (void *)PANT[k], ANCHO); sceGuEnable(GU_SCISSOR_TEST); sceGuScissor(0, 0, 480, 272); sceGuClearColor(0xFF000000); sceGuClearDepth(0); sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGuDisable(GU_FOG); sceGuDisable(GU_LIGHTING); sceGuDisable(GU_DEPTH_TEST); sceGuDisable(GU_CULL_FACE); sceGuDisable(GU_CLIP_PLANES); sceGuDisable(GU_BLEND); sceGuDisable(GU_ALPHA_TEST); sceGuTexScale(1, 1); sceGuTexOffset(0, 0);
    if (log_dia) {
        sceKernelDcacheWritebackInvalidateRange(&R8(log_dia), 512 * 448 * 4); sceGuEnable(GU_TEXTURE_2D); sceGuTexMode(GU_PSM_8888, 0, 0, 0); sceGuTexImage(0, 512, 512, 512, &R8(log_dia)); sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB); sceGuTexFilter(GU_LINEAR, GU_LINEAR); sceGuTexWrap(GU_CLAMP, GU_CLAMP);
        for (int x = 0; x < 480; x += 60) { typedef struct { float u, v, x, y, z; } P; P *q = sceGuGetMemory(2 * sizeof *q); q[0] = (P){ x * (512 / 480.f), 0, x, 0, 0 }; q[1] = (P){ (x + 60) * (512 / 480.f), 448, x + 60, 272, 0 }; sceGuDrawArray(GU_SPRITES, GU_TEXTURE_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_2D, 2, 0, q); }
    }
    ge_tex_a = ge_tex_b = ~0u; hud_gs(); gs_deja(); sceGuFinish(); sceKernelDcacheWritebackAll();
}
void dib_arma_menu(int k)
{
    if (log_fondo_pide) { log_fondo_pide = log_fondo_falta = 0; menu_abre(k ^ 1); }
    if (log_fondo_falta || !od) {      /* el juego todavía no guardó el fondo: se repite la última imagen (la memoria de trabajo tampoco está lista) */
        sceGuStart(GU_SEND, lista[k]); sceGuCopyImage(psm, 0, 0, 480, 272, ANCHO, (void *)(0x04000000 + PANT[k ^ 1]), 0, 0, ANCHO, (void *)(0x04000000 + PANT[k])); sceGuTexSync(); sceGuFinish(); sceKernelDcacheWritebackAll(); return; }
    sceGuStart(GU_SEND, lista[k]); sceGuDrawBufferList(psm, (void *)PANT[k], ANCHO); 
    if (fondo_copia >= 0) { if (fondo_ok) { sceKernelDcacheWritebackInvalidateRange(fondo_m, ANCHO * 272 * 2); sceGuCopyImage(GU_PSM_5650, 0, 0, 480, 272, ANCHO, (void *)(0x04000000 + PANT[fondo_copia]), 0, 0, ANCHO, fondo_m); sceGuTexSync(); } fondo_copia = -1; }      /* la copia la hace el chip gráfico */
    sceGuEnable(GU_SCISSOR_TEST); sceGuScissor(0, 0, 480, 272); sceGuClearColor(0xFF000000); sceGuClearDepth(0); sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGuDisable(GU_FOG); sceGuDisable(GU_LIGHTING); sceGuDisable(GU_DEPTH_TEST); sceGuDisable(GU_CULL_FACE); sceGuDisable(GU_CLIP_PLANES); sceGuTexFilter(GU_LINEAR, GU_LINEAR); sceGuTexWrap(GU_CLAMP, GU_CLAMP); sceGuTexScale(1, 1); sceGuTexOffset(0, 0);
    nod = nvg = tod0 = ncap0 = ncap1 = ncola = npalc = es_captura = 0; vif_d = gif_n = 0; limpia_subidas(); ge_tex_a = ge_tex_b = ~0u; niebla = 0; niebla_ini = 1e9f; int n = lee_cadena(log_cadena[0], log_cadena[1]);
#ifdef VEFIN
    { static int t; if (++t == VEFIN + 0) for (int i = 0; i < nod; i++) { Orden *q = &od[i]; anota(" fin que %d prim %d tme %d mezcla %d a0 %02x fix %x prueba %x col %08x n %d xy %.0f %.0f %.0f %.0f uv %.1f %.1f %.1f %.1f tex %08x%08x st %d", q->que, q->prim, q->tme, q->mezcla, q->a0, (unsigned)q->fix, (unsigned)q->prueba, (unsigned)vg[q->v0].c, q->nv, vg[q->v0].x, vg[q->v0].y, vg[q->v0 + q->nv - 1].x, vg[q->v0 + q->nv - 1].y, vg[q->v0].u, vg[q->v0].v, vg[q->v0 + q->nv - 1].u, vg[q->v0 + q->nv - 1].v, (unsigned)(q->tex0 >> 32), (unsigned)q->tex0, q->st); } }
#endif

    { static int c; if (c++ % 100 == 1) anota("menu: %d etiquetas, %d ordenes, %d vertices, %d subidas, lista %d", n, nod, nvg, nsb, sceGuCheckList() / 4); }
    gs_deja(); sceGuFinish(); sceKernelDcacheWritebackAll();
}
