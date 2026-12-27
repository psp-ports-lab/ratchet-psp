/* Marcador, menús y letras: se dibujan al final de cada lista, con una sola imagen de 256x256 (tools/marcador.py). */
typedef struct { u16 u, v; u32 c; s16 x, y, z, w; } V2;
Marcador dib_m; int dib_nit, dib_rend; static u8 *hud; static V2 *vh, *vh0; static int uh;
static void sprite(int x, int y, int w, int h, int tx, int ty, int tw, int th, u32 c) { V2 *v = vh; vh += 2; v[0] = (V2){ tx, ty, c, x, y, 0, 0 }; v[1] = (V2){ tx + tw, ty + th, c, x + w, y + h, 0, 0 }; }
static void icono(int n, int x, int y, int t, u32 c) { sprite(x, y, t, t, n % 8 * 32, n / 8 * 32, 32, 32, c); }
/* Letras: ASCII y las del español (el fuente está en UTF-8). Devuelve el ancho; con c = 0 solo mide. */
static float tl = 1;      /* tamaño de la letra */
static int letras(const char *s, int x, int y, u32 c)
{
    static const u8 X[] = { 0xe1, 0xe9, 0xed, 0xf3, 0xfa, 0xf1, 0xa1, 0xbf }; float x0 = x, xx = x;
    for (; *s; s++) { int q = (u8)*s; if (q < 32) continue; if (q == 0xc3 || q == 0xc2) q = ((u8)*++s & 63) | (q == 0xc3 ? 0xc0 : 0x80); int n = 31; if (q >= 32 && q < 127) n = q - 32; else for (int i = 0; i < 8; i++) if (X[i] == q) n = 95 + i;
        if (c && n) sprite(xx + .5f, y, 16 * tl + .5f, 20 * tl + .5f, n % 16 * 16, 96 + n / 16 * 20, 16, 20, c); xx += hud[4 + n] * tl; }
    return xx - x0 + .5f;
}
static void centra(const char *s, int y, u32 c) { letras(s, 240 - letras(s, 0, 0, 0) / 2, y, c); }
static void suelta(int textura) { if (vh > vh0) { if (textura) sceGuEnable(GU_TEXTURE_2D); else sceGuDisable(GU_TEXTURE_2D); sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, vh - vh0, 0, vh0); } vh0 = vh; }
static void velo(u32 c) { suelta(1); sprite(0, 0, 480, 272, 0, 0, 0, 0, c); suelta(0); }
/* Mensajes de ayuda en español (efectos.bin). La lógica del juego decide cuál y cuándo; aquí solo se dibuja la ventana. */
static struct { s32 fila; u32 texto; } *ay; static int nay; int ayuda_v; static u8 *ay0;
static void linea(char *s, int y, u32 a) { int x = 240, q = 0; static u32 col = 0xFFFFFF; char *p = s; for (; *p; p++) ; { char t[160]; int n = 0; for (p = s; *p; p++) if (*p != 12 && *p != 8 && n < 159) t[n++] = *p; t[n] = 0; x -= letras(t, 0, 0, 0) / 2; }
    if (!a) { col = 0xFFFFFF; return; } while (*s) { char t[160]; int n = 0; while (*s && *s != 12 && *s != 8 && n < 159) t[n++] = *s++; t[n] = 0; x += letras(t, x, y, a << 24 | col); if (*s) col = *s++ == 12 ? 0x40D0FF : 0xFFFFFF; } }
const char *dib_txt(u32 id) { for (int i = 0; ay && i < nay; i++) if (ay[i].fila == (s32)id) return (char *)ay0 + ay[i].texto; return 0; }
Menu dib_menu;
static void menu_cosas(void)
{
    Menu *q = &dib_menu; char t[96]; velo(0xB0201008); centra(q->modo == 1 ? "Tienda Gadgetrón" : "Armas y aparatos", 14, 0xFF40D0FF); int a = q->sel - 3; if (a > q->n - 7) a = q->n - 7; if (a < 0) a = 0;
    if (!q->n) centra("No hay nada por ahora", 120, -1);
    for (int i = a; i < q->n && i < a + 7; i++) { Fila *f = q->f + i; int y = 48 + (i - a) * 25; u32 c = i == q->sel ? 0xFFFFFFFF : 0xFF909090; const char *s = dib_txt(log_nombre(f->item)); if (i == q->sel) icono(21, 20, y - 1, 20, c); snprintf(t, sizeof t, "%s%s", f->bala ? "Munición: " : "", s ? s : "?"); letras(t, 46, y, c);
        if (q->modo == 1) { if (f->bala) { snprintf(t, sizeof t, "%d/%d", f->hay, f->max); letras(t, 380 - letras(t, 0, 0, 0), y, c); } snprintf(t, sizeof t, "%d", f->precio); int an = letras(t, 0, 0, 0); letras(t, 456 - an, y, c); } else if (f->max) { snprintf(t, sizeof t, "%d/%d", f->hay, f->max); letras(t, 456 - letras(t, 0, 0, 0), y, c); } }
    centra(q->dice ? q->dice : q->modo == 1 ? "X: comprar    círculo: salir" : "X: usar    círculo: volver", 236, 0xFFC0C0C0);
}
static void ayuda(void)
{
    static const char *t; int e = R32(0x179510), f = R32(0x179530), va = e >= 3 && e <= 5; if (!ay) return; if (va) { t = 0; for (int i = 0; i < nay; i++) if (ay[i].fila == f) t = (char *)ay0 + ay[i].texto; static int av = -1; if (av != f) { av = f; anota("ayuda: fila %d%s", f, t ? "" : ", sin texto"); } }
    if (!va && log_dialogo) { va = 1; t = dib_txt(log_dialogo); }
    ayuda_v += va ? 24 : -24; if (ayuda_v > 255) ayuda_v = 255; if (ayuda_v < 0) ayuda_v = 0; if (e == 2) { centra("Triángulo: ayuda", 236, -1); return; } if (!ayuda_v || !t) return;
    tl = .8f; char l[8][160]; int n = 0, k = 0; const char *p = t; while (*p && n < 8) { int c = 0, u = 0; const char *q = p, *up = 0; while (*q && *q != 1 && c < 158) { if (*q == ' ') up = q, u = c; l[n][c++] = *q++; l[n][c] = 0; if (letras(l[n], 0, 0, 0) > 404) { if (up) q = up, c = u; break; } } l[n][c] = 0; n++; p = *q ? q + (*q == ' ' || *q == 1) : q; }
    int y = 264 - n * 16; suelta(1); sprite(26, y - 6, 428, n * 16 + 10, 0, 0, 0, 0, (u32)(ayuda_v * 170 / 255) << 24 | 0x301808); suelta(0); linea(l[0], 0, 0); for (k = 0; k < n; k++) linea(l[k], y + k * 16, ayuda_v); suelta(1); tl = 1;
}
#ifdef MENU
#define MENUPS2 1
#else
#define MENUPS2 0
#endif
/* Qué copia de cada textura usa el GE. La consola elige sola unos dos tamaños de menos (medida de otros); el emulador no. En Opciones > PSP: nítidas, medias, suaves. */
#ifndef SESGO0
#define SESGO0 -2.5f
#endif
static void pon_nitidez(void) { static const float s[3] = { SESGO0, SESGO0 / 2, 0 }; sceGuTexLevelMode(GU_TEXTURE_AUTO, s[dib_nit]); }
int dib_pila = -1, dib_nota_t; char dib_nota[64];      /* batería (-1: no se sabe) y un aviso corto del port */
static void marcador(int k)
{
    static V2 mem[2][1000] __attribute__((aligned(64))); if (!hud) return; Marcador *m = &dib_m; vh = vh0 = mem[k]; uh++; char t[64];
    sceGuDisable(GU_DEPTH_TEST); sceGuDisable(GU_FOG); sceGuDisable(GU_LIGHTING); sceGuDisable(GU_CLIP_PLANES); sceGuDisable(GU_ALPHA_TEST); sceGuEnable(GU_BLEND);
    sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0); sceGuClutLoad(32, hud + 128); sceGuTexMode(GU_PSM_T8, 0, 0, 1); sceGuTexImage(0, 256, 256, 256, hud + 1152); sceGuTexFilter(GU_LINEAR, GU_LINEAR);
    if (!m->fin && !MENUPS2) {
        for (int i = 0; i < m->vida_max && i < 8; i++) icono(i < m->vida ? (uh / 3 + i * 3) % 10 : 10, 8 + i * 26, 6, 28, 0xFFFFFFFF);
        snprintf(t, sizeof t, "%d", m->tornillos); int a = letras(t, 0, 0, 0), g = m->tornillos != m->antes ? 12 : m->gira > 0 ? m->gira - 1 : 0; m->antes = m->tornillos; m->gira = g; letras(t, 470 - a, 10, 0xFFFFFFFF); icono(11 + (g ? uh / 2 % 10 : 0), 440 - a, 6, 28, 0xFFFFFFFF);
        if (m->bombas >= 0) { snprintf(t, sizeof t, "%d/%d", m->bombas, m->balas); a = letras(t, 0, 0, 0); letras(t, 470 - a, 40, m->bombas ? 0xFFFFFFFF : 0xFF4040FF); if (m->arma == 10) sprite(438 - a, 36, 28, 28, 128, 222, 32, 32, 0xFFFFFFFF); }
        if (m->aviso_t > 0) { m->aviso_t--; centra(m->aviso, ayuda_v > 0 ? 44 : 236, (m->aviso_t < 15 ? m->aviso_t * 17u : 255u) << 24 | 0xFFFFFF); }
    }
    if (!MENUPS2 && !m->fin && !m->pausa && !dib_menu.modo) ayuda();
    if (m->fps || dib_ver) { int v = dib_ver | !!m->fps, l = 0; t[0] = 0; if (v & 1) l = snprintf(t, sizeof t, "%.0f FPS", m->fps_v); if (v & 2 && dib_pila >= 0) snprintf(t + l, sizeof t - l, "%s%d%%", l ? "   " : "", dib_pila); tl = .75f; letras(t, 7, 254, 0xC0000000); letras(t, 6, 253, dib_pila >= 0 && dib_pila <= 15 && v & 2 ? 0xFF6060FF : 0xFFC0FFC0); tl = 1; }
    if (dib_nota_t > 0) { dib_nota_t--; u32 a = (dib_nota_t < 15 ? dib_nota_t * 17u : 255u) << 24; tl = .85f; centra(dib_nota, 57, a & 0xC0000000); centra(dib_nota, 56, a | 0xFFFFFF); tl = 1; }
    if (dib_menu.modo) menu_cosas();
    else if (m->pausa) { static const char *O[] = { "Continuar", "Armas y aparatos", "Volver al punto de control", "Empezar de nuevo", "Salir" }; if (m->integrado) { O[3] = "Empezar el nivel de nuevo"; O[4] = "Guardar y salir"; } velo(0xA0201008); centra("PAUSA", 62, 0xFF40D0FF); for (int i = 0; i < 5; i++) { u32 c = i == m->opcion ? 0xFFFFFFFF : 0xFF909090; int y = 96 + i * 25; centra(O[i], y, c); if (i == m->opcion) icono(21, 240 - letras(O[i], 0, 0, 0) / 2 - 28, y - 1, 20, c); } }
    if (m->fin) { velo(0xB0201008); centra("¡Veldin completado!", 70, 0xFF40D0FF); snprintf(t, sizeof t, "Tornillos: %d", m->tornillos); centra(t, 108, -1); snprintf(t, sizeof t, "Tiempo: %d:%02d", m->tiempo / 60, m->tiempo % 60); centra(t, 132, -1); snprintf(t, sizeof t, "Muertes: %d", m->muertes); centra(t, 156, -1); centra("X: jugar otra vez", 200, 0xFFC0C0C0); }
    if (m->negro > 0) velo((u32)(m->negro > 255 ? 255 : m->negro) << 24); suelta(1);
    sceGuTexFilter(GU_LINEAR_MIPMAP_NEAREST, GU_LINEAR); sceGuEnable(GU_DEPTH_TEST); sceGuEnable(GU_CLIP_PLANES); sceGuEnable(GU_TEXTURE_2D);
}
static void lee_marcador(void)
{
    char p[256]; snprintf(p, sizeof p, "%smarcador.bin", dir); SceUID f = sceIoOpen(p, PSP_O_RDONLY, 0); if (f < 0) { anota("falta marcador.bin"); return; } int n = 1152 + 65536; hud = memalign(64, n); if (sceIoRead(f, hud, n) != n) hud = 0; sceIoClose(f);
}
void *dib_aparta(u32 n) { u8 *p = hueco(64, n); if (!p) p = memalign(64, n); arena0 = arena; return p; }      /* memoria fija: pedirla antes de leer el nivel */
