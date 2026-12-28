/* La pantalla de título en vivo: la escena del disco (tools/titulo3d.py) con sus cinco actores, el logo y «Press Start». La cámara no se mueve.
 * Los actores se dejan en la memoria del juego como si fueran sus objetos, así los dibuja `moviles` sin cambios; al abrir el menú todo vuelve a su lugar. */
typedef struct { char m[4]; s32 tam, poses, na, ajustes, luces, fichas, objetos, logo, letras, cero[6]; } Vuelo;
typedef struct { s32 clase, nj; float esc, radio; s32 reposo, pos, cuadros, metal; } Actor;
typedef struct { float ojo[3], ejes[3][3], ab; s32 fondo[3], niebla[3]; float lejos, pen, base, il; } Ajustes;
static u8 *vuelo; static u32 vuelo_a;      /* dónde quedó, y lo mismo como dirección del juego */
static void saca_foto(int k);
#define VU_(o) ((void *)(vuelo + (o)))
void dib_arma_titulo(int k, int actores, const void *logo, int al, const void *letra, const void *pal, int al2, int negro);
/* Antes de leer los modelos: tiene que caer en un hueco de la memoria del juego, porque las poses se leen con sus direcciones. */
static int vuelo_lee(void)
{
    char r[256]; snprintf(r, sizeof r, "%stitulo3d.bin", dir); SceIoStat st; if (sceIoGetstat(r, &st) < 0) return 0; snprintf(r, sizeof r, "%svuelo.bin", dir); if (sceIoGetstat(r, &st) < 0 || st.st_size < 64) return 0;
    int n = st.st_size; u8 *b = dib_aparta(n + 256); if (!b) return 0; b = (u8 *)(((u32)b - (u32)log_ram + 255 & ~255) + (u32)log_ram); vuelo_a = b - (u8 *)log_ram;
    if (b < (u8 *)log_ram || vuelo_a + n > 0x1ff0000 || !lee_todo(r, b, n) || memcmp(b, "VUE1", 4) || ((Vuelo *)b)->tam != n) { apunta("titulo: no se pudo leer la escena (%d en %08x)", n, (unsigned)vuelo_a); return 0; }
    vuelo = b; Vuelo *v = VU_(0); const Actor *a = VU_(v->fichas); u8 *o = VU_(v->objetos), *cl = o + 256 * (v->na + 1);
    for (int i = 0; i < v->na; i++, a++, o += 256, cl += 32) {
        *(u32 *)(cl + 0x18) = vuelo_a + a->reposo; o[0x23] = 128; *(u32 *)(o + 0x24) = vuelo_a + (cl - vuelo); *(float *)(o + 0x2c) = a->esc; o[0x30] = 255; *(s16 *)(o + 0x32) = 511; *(u16 *)(o + 0x36) = 0x7f80;
        *(u32 *)(o + 0x3c) = 0x383838; o[0x72] = 255; o[0x73] = a->metal; *(s16 *)(o + 0xa6) = a->clase; for (int q = 0; q < 3; q++) *(float *)(o + 0xc0 + q * 20) = 1;
    }
    o[0x20] = 255; apunta("titulo: escena leida, %d KB, %d actores", n / 1024, v->na); return 1;
}
static void vuelo_mueve(u32 t)      /* t: cuadro de 50 por segundo; las poses son una cada dos */
{
    Vuelo *v = VU_(0); int p = t / 2 % v->poses, q = p + 1 < v->poses ? p + 1 : p; float u = q != p && t & 1 ? .5f : 0; const Actor *a = VU_(v->fichas); u8 *o = VU_(v->objetos);
    for (int i = 0; i < v->na; i++, a++, o += 256) {
        const float *x = (float *)VU_(a->pos) + p * 4, *y = (float *)VU_(a->pos) + q * 4; const u32 *c = VU_(a->cuadros); float *e = (float *)o; for (int j = 0; j < 3; j++) e[4 + j] = x[j] * (1 - u) + y[j] * u, e[j] = e[4 + j] * 1024; e[3] = a->radio * 1024;
        *(u32 *)(o + 0x68) = vuelo_a + c[p]; *(u32 *)(o + 0x6c) = vuelo_a + c[q]; *(float *)(o + 0x54) = u;
    }
}
/* Lo que la escena ocupa de la memoria del juego: lista de objetos, cámara, abertura, niebla y luces */
static const struct { u32 a, n; } VZ[] = { { 0x160098, 12 }, { 0x1670d0, 48 }, { 0x166ec0, 12 }, { 0x16cbf0, 4 }, { 0x16cb40 + 0x21c, 44 }, { 0x17ffc0, 1280 } };
static u8 vz[1400];
static void vuelo_pone(void)
{
    u8 *d = vz; for (u32 i = 0; i < sizeof VZ / sizeof *VZ; i++) memcpy(d, log_ram + VZ[i].a, VZ[i].n), d += VZ[i].n;
    Vuelo *v = VU_(0); const Ajustes *a = VU_(v->ajustes); E_(0x160098) = E_(0x16009c) = vuelo_a + v->objetos; E_(0x1600a0) = vuelo_a + v->objetos + 256 * (v->na + 1); memcpy(log_ram + 0x166ec0, a->ojo, 12); for (int i = 0; i < 3; i++) memcpy(log_ram + 0x1670d0 + i * 16, a->ejes[i], 12);
    *(float *)(log_ram + 0x16cbf0) = .63f; float *f = (float *)(log_ram + 0x16cb40 + 0x21c); f[0] = a->lejos; f[1] = a->pen; f[2] = a->base; f[4] = a->il; memcpy(f + 5, a->niebla, 12); memcpy(f + 8, a->fondo, 12); memset(log_ram + 0x17ffc0, 0, 1280); memcpy(log_ram + 0x17ffc0, VU_(v->luces), 1024);
}
static void vuelo_quita(void) { const u8 *d = vz; for (u32 i = 0; i < sizeof VZ / sizeof *VZ; i++) memcpy(log_ram + VZ[i].a, d, VZ[i].n), d += VZ[i].n; }
/* Hasta que se pulse Start o X. A los 25 segundos pasa un avance y la escena empieza de nuevo. */
static void titulo_vivo(void)
{
    static int av, k; Vuelo *v = VU_(0); const s32 *le = VU_(v->letras); int l = log_idioma() - 1; if (l < 0 || l > 4) l = 0; snd_calla(); u32 ant_ = ~0u, ini = us(), n = 0, tc = 0; int visto = 0; vuelo_pone(); apunta("titulo en vivo");
    for (;;) {
        u32 t = (us() - ini) / 20000; if (t >= 1500) {
            vuelo_quita(); titulo_calla(); char r[256]; u32 tam; strcpy(r, ruta_de("videos/v%02d.vid", 85 + av)); av = (av + 1) % 3; dib_espera(); u8 *m = dib_presta(&tam); snd_pausa(1); cine_idioma = log_idioma(); cine(r, m, tam); snd_pausa(0); dib_repara(1); vuelo_pone(); ini = us(); n = tc = 0; ant_ = ~0u; visto = 0; continue; }
        if (desperto) { desperto = 0; dib_espera(); dib_repara(1); } else dib_repara(0);
        titulo_musica(); SceCtrlData p; sceCtrlPeekBufferPositive(&p, 1); u32 nu = p.Buttons & ~ant_; ant_ = p.Buttons; if (nu & (PSP_CTRL_START | PSP_CTRL_CROSS)) break;
        if (nu & PSP_CTRL_SELECT && p.Buttons & PSP_CTRL_LTRIGGER) saca_foto(k ^ 1);
        int al = t > 30 ? t - 30 : 0, al2 = t > 120 ? cosf(((t - 120) % 60 * 6 - 180) * 3.14159265f / 180) * 32 + 96 : 0, ne = 255 - (int)t * 16; if (al > 64) al = 64;
        u32 c = us(); vuelo_mueve(t % (v->poses * 2)); dib_arma_titulo(k, 1, VU_(v->logo), al * 4, VU_(le[l * 2 + 1]), VU_(le[l * 2]), al2 * 2, ne); tc += us() - c; dib_manda(k); dib_espera(); sceDisplayWaitVblankStart(); dib_muestra(k); k ^= 1; n++;
        if (!visto && t > 250) { visto = 1; apunta("titulo: %.1f imagenes por segundo, armar %.1f ms", n * 1e6f / (us() - ini), tc / 1000.f / n); }
    }
    for (int i = 0; i < 2; i++) { dib_arma_titulo(k, 0, 0, 0, 0, 0, 0, 0); dib_manda(k); dib_espera(); sceDisplayWaitVblankStart(); dib_muestra(k); k ^= 1; }      /* detrás del menú queda el lugar, sin los actores */
    vuelo_quita();
}
