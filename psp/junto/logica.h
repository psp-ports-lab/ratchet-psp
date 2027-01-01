/* Se incluye al final de logica/main.c: la lógica del juego para el programa conjunto. */
#include "junto.h"
extern int log_en_menu;
u8 *const log_ram = (u8 *)BASE;
void log_anota(const char *fmt, ...) { char t[256]; va_list a; va_start(a, fmt); vsnprintf(t, sizeof t, fmt, a); va_end(a); anota("%s", t); }
void log_inicia(const char *d)
{
    char q[256]; strncpy(dir, d, sizeof dir - 1); snprintf(q, sizeof q, "%slogica.txt", reg_dir); reg_guarda(q); carga_caja();
    SceUID m = sceKernelAllocPartitionMemory(2, "ps2", PSP_SMEM_Addr, RAM + 0x4000 + 0x4000, (void*)(BASE - 0x4000)); if (m < 0) alto("memoria", m);
}
#include "textos.h"
static u32 espacio[2], espacio_punto[2];      /* modelo comprimido que hay en cada espacio, ahora y en el punto de control */
int log_carga(const char *e)
{
#ifdef VIGIA      /* con MIGA=2 al traducir, anota cada tanto la última función en que entró */
    static int v; if (!v) { v = sceKernelCreateThread("vigia", vigia, 0x10, 0x2000, PSP_THREAD_ATTR_USER, 0); anota("vigia %08x %08x", v, sceKernelStartThread(v, 0, 0)); }
#endif
    anota("== %s", e); int ok = carga(e); espacio[0] = espacio[1] = 0;
#ifndef INFVIEJO
    /* Velocidad "infinita" con la que advance_hero_animation salta de cuadro al atrapar la llave. La PS2 la usa como un número enorme; en la PSP infinito / infinito
     * da NaN y Ratchet quedaba trabado, corriendo en el sitio. Con 1e30 la cuenta da lo mismo que en la PS2. */
    if (ok && E32(0x15f7e8) == 0x7f800000) E32(0x15f7e8) = 0x7149f2ca;
#endif
    for (u32 k = 0; ok && k < E32(0x1600c8); k++) { u32 p = E32(0x197680 + 4 * ram[0x197f40 + E32(0x1aff40 + 4 * k)]), b = E32(0x173f10); if (p == b) espacio[0] = E32(0x1affa0 + 4 * k); else if (p == b + 0x18000) espacio[1] = E32(0x1affa0 + 4 * k); }
    if (ok) tx_pone(1);
    return ok;
}
void log_mando(float x, float y, float rx, float ry, u32 bot, int primero) {
#ifdef LADOS      /* prueba: palanca a la derecha y a la izquierda; anota hacia qué lado de la cámara se mueve Ratchet (con niveles en espejo, al revés) */
    { static int t; static float h0[2], d[2]; const float *h = &EF(HEROE), *c = &EF(0x166ec0); int f = t++ % 60; if (f == 0) { h0[0] = h[0]; h0[1] = h[1]; float X = h[0] - c[0], Y = h[1] - c[1], l = hypotf(X, Y); d[0] = Y / l; d[1] = -X / l; }
      int s = t / 60 & 1 ? -1 : 1; x = f < 25 ? s : 0; y = rx = ry = 0; bot = 0; if (f == 24 && t / 60 < 12) anota("[lados] espejo %d, palanca %s: se mueve %.2f m a la derecha de la cámara", ram[0x15eeb4], s > 0 ? "derecha" : "izquierda", (h[0] - h0[0]) * d[0] + (h[1] - h0[1]) * d[1]); }
#endif
    mando(x, y, bot, primero); EF(MANDO + 0x100) = ram[0x15eeb4] ? -rx : rx; EF(MANDO + 0x140) = rx; EF(MANDO + 0x104) = EF(MANDO + 0x144) = ry; }
void log_prueba(int i) { entrada(i); }
/* Efectos: el juego apunta en dos listas las funciones que dibujan cada uno (estela de la llave, rayos, orbes, fuego). Se corren una vez por
 * imagen y sus rectángulos, que terminan todos en draw_world_quad, quedan en `log_cuadros`. */
Cuadro log_cuadros[MAXC]; int log_ncuadros;
#ifdef VETOPE
int log_pide;
#endif
int log_en_menu, log_escena; u32 sust_001f9618(u32 textura) { return log_en_menu ? 0x3F03800 | textura | (u32)*(unsigned short *)(ram + 0x16d28c + textura * 16) << 26 : textura; }
#ifndef MENU
u32 sust_002a1e38(void) { return 0; }
#endif
 u32 sust_001fc6f0(void) { return 0; }
/* draw_env_overlay_mesh(cuántos, puntos, colores, texturas): el quinto argumento (recortar) no hace falta. La textura y la mezcla son los últimos
 * registros que el efecto mandó a la gráfica: están justo antes del cursor de la lista, en paquetes de 48 bytes. */
VTira log_tv[MAXTV]; Tira log_ti[MAXTI]; int log_nti, log_ntv, log_ti_falta;
/* una esfera alrededor de la tira contra el cono que encierra la pantalla */
static int tira_fuera(u32 n, u32 p)
{
    float a[4] __attribute__((aligned(16))), b[4] __attribute__((aligned(16))), ra = 0, d = 0, l = 0; const float *q = &EF(p), *o = &EF(0x166ec0), *f = &EF(0x1670d0);
    /* la caja que encierra los puntos, los tres ejes a la vez. Solo pisa C700, C710 y C720, los de paso del código traducido */
    __asm__ volatile(".set push\n.set noreorder\n lv.s S700, 0(%0)\n lv.s S701, 4(%0)\n lv.s S702, 8(%0)\n addiu %1, %1, -1\n vmov.t C710, C700\n"
        "1: lv.s S720, 12(%0)\n lv.s S721, 16(%0)\n lv.s S722, 20(%0)\n addiu %1, %1, -1\n vmin.t C700, C700, C720\n vmax.t C710, C710, C720\n bgtz %1, 1b\n addiu %0, %0, 12\n"
        " sv.q C700, %2\n sv.q C710, %3\n .set pop" : "+r"(q), "+r"(n), "=m"(a), "=m"(b) : : "memory");
    for (int k = 0; k < 3; k++) { float c = (a[k] + b[k]) * .5f - o[k], e = (b[k] - a[k]) * .5f; ra += e * e; d += c * f[k]; l += c * c; }
    ra = sqrtf(ra); if (d < -ra) return 1; l -= d * d; l = l > 0 ? sqrtf(l) : 0; return l - d * .95f > ra * 1.3794f;
}
u32 sust_001fde48(u32 n, u32 p, u32 col, u32 uv)
{
    static u32 tex, mz = 0x44, fi, cl = 5; u32 vi = 0; if (n < 3 || n > 1000 || tira_fuera(n, p)) return 0; PIDE("tiras", log_nti + 1, MAXTI); PIDE("puntos de tiras", log_ntv + n, MAXTV); if (log_nti >= MAXTI || log_ntv + n > MAXTV) { log_ti_falta++; return 0; }
    for (u32 k = 0, q = E32(0x161280) - 48; k < 24 && q - 0x100000 < 0x1e00000 && E32(q + 12) == 0x50000002 && E32(q + 20) == 0x10000000; k++, q -= 48) { u32 r_ = E32(q + 40); if (r_ > 127) break; u32 b = r_ == 6 ? 1 : r_ == 0x42 ? 2 : r_ == 8 ? 4 : 0; if (!b || vi & b) continue; vi |= b; if (b == 1) tex = E32(q + 32); else if (b == 2) mz = E32(q + 32), fi = E32(q + 36); else cl = E32(q + 32); }
#ifdef VETIRA
    { static u32 vv[60]; static int nv; u32 h = tex << 16 ^ mz << 8 ^ n; int k = 0; while (k < nv && vv[k] != h) k++; if (k == nv && nv < 60) { vv[nv++] = h; anota("tira: %d puntos, textura %d, mezcla %02x fija %d, borde %x, vistos %d, color %08x, en %.1f %.1f %.1f", (int)n, (int)tex, (unsigned)mz, (int)fi, (unsigned)cl, (int)vi, (unsigned)E32(col), EF(p), EF(p + 4), EF(p + 8)); } }
#endif
    Tira *t = &log_ti[log_nti++]; t->ini = log_ntv; t->n = n; t->tex = tex; t->mez = (mz & 15) == 8 ? 1 : (mz & 15) == 2 ? 2 : 0; t->fijo = cl & 1; u32 af = (mz >> 4 & 3) == 2 ? (fi & 255) << 24 | 1 : 0;
    VTira *v = log_tv + log_ntv; log_ntv += n; for (; n--; v++, p += 12, col += 4, uv += 8) { v->x = EF(p); v->y = EF(p + 4); v->z = EF(p + 8); v->u = EF(uv); v->v = EF(uv + 4); u32 c = E32(col); v->c = af ? (c & 0xFFFFFF) | (af & 0xFF000000) : c; }
    return 0;
}
/* Zona de luz en la que está un punto (env_zone_grid_lookup): rejilla de 64 x 64 cuadros de 16. Con una posición fuera del mapa la PS2 lee un espejo
 * de su memoria; la PSP se cae, así que aquí se responde que no hay zona. */
u32 sust_00257f4c(u32 p, u32 sale)
{
    float x = EF(p), y = EF(p + 4); if (!(x >= 0 && x < 1024 && y >= 0 && y < 1024)) return 0;
    u32 g = E32(0x15fc80), l = E32(g + (((int)y >> 4) * 64 + ((int)x >> 4)) * 4), z = E32(0x15fc40); if (!l) return 0; l += g;
    for (int n = E32(l); n > 0; n--) { l += 4; u32 e = z + E32(l) * 32; float a = x - EF(e), b = y - EF(e + 4), d = a * a + b * b; if (d < EF(e + 12)) { EF(sale) = d; return e; } }
    return 0;
}
#ifdef AGUA
#define AGUA_LOGICA
#include AGUA
#undef AGUA_LOGICA
#endif
static u32 *marca_cuadro(int tam);
/* ¿El cuadro puede verse? Con 2 m de margen: la cámara se mueve un poco entre este paso y la imagen */
static int cuadro_ve(const float *e, const float *M)
{
    float a[3], b[3]; const float *z = e + 12; for (int k = 0; k < 3; k++) { a[k] = M ? M[k] * e[0] + M[4 + k] * e[1] + M[8 + k] * e[2] + M[12 + k] * e[3] : e[k]; b[k] = M ? M[k] * z[0] + M[4 + k] * z[1] + M[8 + k] * z[2] + M[12 + k] * z[3] : z[k]; }
    const float *f = &EF(0x1670d0), *o = &EF(0x166ec0); float rd = 2, c[3], h = 0, l = 0, t = EF(0x16cbf0) * 4 / 3; for (int k = 0; k < 3; k++) rd += fabsf(a[k] - b[k]), c[k] = (a[k] + b[k]) * .5f - o[k], h += c[k] * f[k], l += c[k] * f[4 + k];
    return h > -rd && fabsf(l) < (h > 0 ? h * t : 0) + rd * (1 + t);
}
#ifdef VENAVE
static void mira_nave(void);
#endif
u32 sust_001fd1d8(u32 q, u32 m)
{
    Cuadro *c;
#ifdef MENU
    if (log_en_menu) { c = (Cuadro *)marca_cuadro(sizeof *c); } else
#endif
#ifdef VETOPE      /* prueba: cuántos pide el juego por imagen */
    { extern int log_pide; log_pide++; }
#endif
    { if (log_ncuadros >= MAXC || !cuadro_ve(&EF(q), m ? &EF(m) : 0)) return 0; c = &log_cuadros[log_ncuadros++]; } const float *e = &EF(q), *M = m ? &EF(m) : 0; u32 a = E32(q + 0x88) & 255, af = (a >> 4 & 3) == 2 ? (E32(q + 0x8c) & 255) << 24 : 0; c->tex = E32(q + 0x78); c->mez = (a & 15) == 8 ? 1 : (a & 15) == 2 ? 2 : 0; c->fijo = E32(q + 0x70) & 1;
    for (int i = 0; i < 4; i++, e += 4) { for (int k = 0; k < 3; k++) c->p[i][k] = M ? M[k] * e[0] + M[4 + k] * e[1] + M[8 + k] * e[2] + M[12 + k] * e[3] : e[k]; c->c[i] = E32(q + 0x40 + i * 4); if (af) c->c[i] = (c->c[i] & 0xFFFFFF) | af; c->uv[i][0] = EF(q + 0x50 + i * 8); c->uv[i][1] = EF(q + 0x54 + i * 8); }
    return 0;
}
/* Lo que Ratchet tiene en la mano (hero.items[0]). Anota cada cambio: para encontrar cuándo se pierde la llave. */
u32 sust_0024e908(u32 de, u32 a);
#ifdef MATA
void log_pierde(void) { espacio[1] = 1; memset(ram + E32(0x173f10) + 0x18000, 0x5A, 0x18000); }      /* prueba: borra el espacio de la llave para obligar a recargarla */
#endif
u32 log_tiempo(void) { return E32(E32(0x13f450 + 0x2080) + 0x54); }      /* avance entre dos cuadros de la animación de Ratchet */
int log_bombas(void) { int i = E32(0x13f450 + 0x1090 + 0x28); dib_m.balas = 0; if (i <= 0 || i > 36) return -1; dib_m.balas = *(u16 *)(ram + 0x001c43b0 + i * 24 + 14); dib_m.arma = i; return dib_m.balas ? (int)E32(0x13d530 + i * 4) : -1; }      /* munición del arma en la mano; -1 si no usa */
void log_lleva(const float *d) { u32 z = E32(0x13f450 + 0x2080) + 0x10; for (int i = 0; i < 3; i++) EF(HEROE + i * 4) = EF(z + i * 4) = d[i] + (i == 2 ? .3f : 0); }      /* prueba */
/* Anota si Ratchet se mueve sin que nadie toque el mando: un segundo sin botones ni palanca y aún avanza. Con eso se sabe si es la palanca o el juego. */
void log_solo(int lx, int ly, u32 botones)
{
    static int n, av; static float x, y; static u32 e; float a = EF(HEROE), b = EF(HEROE + 4); u32 s = E32(0x13f450 + 0x2084);
    { static int antes_, n, paso_; paso_++; int b = E32(0x167114) != 0; if (b != antes_) { antes_ = b; if (n++ < 60) anota("camara %s del agua, paso %d, altura %.2f", b ? "dentro" : "fuera", paso_, EF(0x167040 + 8)); } }      /* bajo el agua el juego baja una octava los sonidos y pone la musica a 3/5 */
#ifdef MUSICA     /* prueba: pide otra canción como lo hacen las zonas (Music_QueueTrack) y luego vuelve a la primera; anota cada cambio del estado */
    { static int v; static u32 an[4]; v++; if (v == 500 || v == 1300) { ram[0x1517f2] = v == 500 ? 2 : 0; ram[0x1517f3] = v == 500 ? 6 : 8; }
        u32 e[4] = { E32(0x1517f0), E32(0x151804), E32(0x151808), E32(0x15183c) }; if (memcmp(e, an, 16)) { memcpy(an, e, 16); anota("musica %d: fundido %08x, canal %08x %08x, puente %08x", v, e[0], e[1], e[2], e[3]); } }
#endif
#ifdef LLEVA      /* prueba: a los 100 pasos lleva a Ratchet a un punto */
    { static int v; static const float D[3] = { LLEVA }; if (++v == 100) { u32 z = E32(0x13f450 + 0x2080) + 0x10; for (int i = 0; i < 3; i++) EF(HEROE + i * 4) = EF(z + i * 4) = D[i] + (i == 2 ? .5f : 0); anota("llevado"); } }
#endif
#ifdef VEPAL
    { static int v; if (++v % 25 == 0) anota("pal %d %d da %.2f %.2f heroe %.2f %.2f vel %.3f estado %02x cuadro %d dado %08x", lx, ly, EF(MANDO + 0x108), EF(MANDO + 0x10c), a, b, hypotf(EF(0x13f450 + 0xe0), EF(0x13f450 + 0xe4)), (unsigned)s, (int)E32(0x13f450 + 0x2088), (unsigned)E32(MANDO + 0x1a0)); }
#endif
    /* y al revés: un segundo empujando la palanca sin que avance (pared, diálogo o algo trabado: el estado lo dice) */
    { static int m, av2; static float mx, my; float px = EF(MANDO + 0x108), py = EF(MANDO + 0x10c); if (px * px + py * py < .2f) m = 0; else if (!m++) mx = a, my = b; else if (m > 50) { m = 0; if (hypotf(a - mx, b - my) < .3f && av2++ < 60) anota("empuja y no avanza: %.1f %.1f %.1f, estado %02x modo %d, palanca %d %d da %.2f %.2f, botones %04x", a, b, EF(HEROE + 8), (unsigned)s, (int)E32(0x13f450 + 0x208c), lx, ly, px, py, (unsigned)botones); } }
    if (E32(MANDO + 0x1a0)) { n = 0; return; }
#ifdef DETALLE
    { static float w[3]; float c = EF(HEROE + 8); if (n && (fabsf(a - w[0]) > .002f || fabsf(b - w[1]) > .002f)) anota("paso libre %d: %.3f %.3f %.3f (%.3f %.3f) estado %02x cuadro %d moby %.3f, giro %.2f", n, a, b, c, a - w[0], b - w[1], (unsigned)s, (int)E32(0x13f450 + 0x2084 + 4), EF(E32(0x13f450 + 0x2080) + 16), EF(HEROE + 0x18)); w[0] = a; w[1] = b; w[2] = c; }
#endif
    if (++n < 50) { x = a; y = b; e = s; return; }
    if (n % 50 == 0) { float d = hypotf(a - x, b - y); if (d > .15f && av++ < 60) { anota("se mueve solo: %.2f en un segundo, de %.1f %.1f %.1f, estado %02x antes %02x modo %d, palanca %d %d, botones %04x, objeto %d", d, x, y, EF(HEROE + 8), (unsigned)s, (unsigned)e, (int)E32(0x13f450 + 0x208c), lx, ly, (unsigned)botones, (int)E32(0x13f450 + 0x1090 + 0x28));
            u32 h = 0x13f450, g = E32(h + 0x2fc), q = E32(h + 0x360); anota("  suelo clase %d (%.1f %.1f %.1f), sobre %d, atado %06x, velocidad %.3f %.3f, plataforma %.3f %.3f lleva %.3f %.3f, impulso %.3f %.3f, resuelta %.3f %.3f | pared %d %.2f desliza %d cargado %d camino %d, tipo de suelo %d, no pisar %d", g ? *(s16 *)(ram + g + 0xa6) : -1, g ? EF(g + 16) : 0, g ? EF(g + 20) : 0, g ? EF(g + 24) : 0, *(s16 *)(ram + h + 0x30a), (unsigned)q,
                EF(h + 0xe0), EF(h + 0xe4), EF(h + 0xf0), EF(h + 0xf4), EF(h + 0x140), EF(h + 0x144), EF(h + 0x150), EF(h + 0x154), EF(h + 0x110), EF(h + 0x114), *(s16 *)(ram + h + 0x1ea), EF(h + 0x244), *(s16 *)(ram + h + 0x1e0), *(s16 *)(ram + h + 0x1f4), *(s16 *)(ram + h + 0x1f6), ram[h + 0x12e3], *(s16 *)(ram + h + 0x30a)); 
            
#ifdef ROBOT
            if (av < 3) { char q[256]; snprintf(q, sizeof q, "%ssolo%d.bin", dir, av); SceUID f = sceIoOpen(q, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777); sceIoWrite(f, ram + 0x12f000, 0x1e8000 - 0x12f000); sceIoClose(f); }
#endif
            u32 t = E32(h + 0x23c); anota("  toca %06x clase %d", (unsigned)t, t && t < RAM - 256 ? *(s16 *)(ram + t + 0xa6) : -1);
            for (u32 m = E32(0x160098); m < E32(0x1600a0) && ram[m + 0x20] != 255; m += 0x100) { float w = hypotf(EF(m + 16) - a, EF(m + 20) - b); if (ram[m + 0x20] < 128 && w < 3 && fabsf(EF(m + 24) - EF(HEROE + 8)) < 4) anota("  cerca: %06x clase %d estado %d a %.2f, en %.1f %.1f %.1f, objetivo %06x", (unsigned)m, *(s16 *)(ram + m + 0xa6), ram[m + 0x20], w, EF(m + 16), EF(m + 20), EF(m + 24), (unsigned)E32(m + 0x74)); } }
        x = a; y = b; e = s; }
}
#ifdef VEANIM      /* si el paso se queda colgado, dice qué objetos tienen una animación que apunta fuera de la memoria (con "ignorar lecturas malas" en el emulador) */
static volatile int ve_paso; u32 mira[16];
static int ve_hilo(SceSize n_, void *p_)
{
    int ant = -1, quieto = 0;
    for (;;) { sceKernelDelayThread(200000); if (ve_paso != ant) { ant = ve_paso; quieto = 0; continue; } if (++quieto != 8) continue;
        anota("colgado en el paso %d", ant); int av = 0; { char l[300]; int o = 0; for (int k = 0; k < 24; k++) { o += snprintf(l + o, sizeof l - o, " %06x", (unsigned)*(u32 *)(BASE - 0x28DC)); sceKernelDelayThread(1370); } anota("bloques:%s", l); }
        for (u32 m = E32(0x160098), k = 0; m < E32(0x1600a0) && ram[m + 0x20] != 255; m += 0x100) { u32 v = 0; for (int q = 0x54; q <= 0x5c; q += 4) if ((E32(m + q) & 0x7fffffff) > 0x43000000) v = 1; if (v && k++ < 8) anota("ritmo raro: moby %06x clase %d estado %d anim %d %d fase %08x %08x %08x actualiza %06x, propias %08x %08x %08x %08x", (unsigned)m, *(s16 *)(ram + m + 0xa6), ram[m + 0x20], ram[m + 0x52], ram[m + 0x53], (unsigned)E32(m + 0x54), (unsigned)E32(m + 0x58), (unsigned)E32(m + 0x5c), (unsigned)E32(m + 0x74), (unsigned)E32(E32(m + 0x78)), (unsigned)E32(E32(m + 0x78) + 4), (unsigned)E32(E32(m + 0x78) + 8), (unsigned)E32(E32(m + 0x78) + 12)); } { u32 m = mira[8], t = mira[10]; if (m) { anota("no estaba en su celda: moby %06x clase %d estado %d indice %u (+ac %u) celdas %08x nuevas %08x, celda %06x fila %u: bloque %u cuenta %d cupo %d", (unsigned)m, *(s16 *)(ram + m + 0xa6), ram[m + 0x20], (unsigned)mira[11], (unsigned)E32(m + 0xac), (unsigned)E32(m + 0xa0), (unsigned)mira[9], (unsigned)t, (unsigned)mira[12], *(u16 *)(ram + t), ram[t + 2], ram[t + 3]);
          char l[300]; int o = 0; u32 g = mira[13] - ram[t + 2] * 2; for (int k = 0; k < 40; k++) o += snprintf(l + o, sizeof l - o, "%d ", *(u16 *)(ram + g + k * 2)); anota("%s", l); } } { u32 m = mira[7]; if (m) anota("dañó s0: moby %06x clase %d estado %d funcion %06x", (unsigned)m, *(s16 *)(ram + m + 0xa6), ram[m + 0x20], (unsigned)E32(m + 0x74)); else anota("s0 llega sano"); } { u32 m = E32(0x160098 + 12), p = 0; int k = 0, z = 0; char l[300]; int o = 0; l[0] = 0; for (; k < 3000 && m; k++) { if (m < E32(0x160098) || m >= E32(0x1600a0) || (m - E32(0x160098)) & 255) { z = 1; break; } p = m; m = E32(m + 0x28); if (ram[p + 0x20] >= 128 && o < 250) o += snprintf(l + o, sizeof l - o, " %x:%d", (unsigned)p, ram[p + 0x20]); }
          anota("lista de visibles: %d objetos, mal %d; el anterior %06x clase %d estado %d orden %d zona %d modo %04x sigue %08x | muertos%s", k, z, (unsigned)p, p ? *(s16 *)(ram + p + 0xa6) : 0, ram[p + 0x20], ram[p + 0x22], ram[p + 0x21], *(u16 *)(ram + p + 0x34), (unsigned)m, l); } { u32 m = mira[0]; anota("mira: moby %08x desde %08x", (unsigned)m, (unsigned)mira[1]); if (m && m < RAM - 256) { char l[400]; int o = 0; for (int k = 0; k < 48; k++) o += snprintf(l + o, sizeof l - o, "%x ", (unsigned)E32(m + k * 4)); anota("%s", l); } } { u32 m = E32(RAM + 0x3700); anota("en choque: moby %08x clase %d estado %d cab %08x", (unsigned)m, m < RAM - 256 ? *(s16 *)(ram + m + 0xa6) : 0, m < RAM - 256 ? ram[m + 0x20] : 0, m < RAM - 256 ? (unsigned)E32(m + 0x24) : 0); }
        for (u32 m = E32(0x160098); m < E32(0x1600a0); m += 0x100) { u32 c = E32(m + 0x24); if (c && (c < 0x100000 || c >= RAM || c & 15) && av++ < 40) anota("cabecera rara: moby %06x clase %d estado %d cab %08x modo %04x", (unsigned)m, *(s16 *)(ram + m + 0xa6), ram[m + 0x20], (unsigned)c, *(u16 *)(ram + m + 0x34)); }
        anota("mobys %06x a %06x, tope %06x", (unsigned)E32(0x160098), (unsigned)E32(0x1600a0), (unsigned)E32(0x16009c)); { SceKernelThreadInfo t; t.size = sizeof t; static SceUID id[32]; int k = 0; sceKernelGetThreadmanIdList(SCE_KERNEL_TMID_Thread, id, 32, &k); while (k--) { t.size = sizeof t; sceKernelReferThreadStatus(id[k], &t); anota("hilo %s estado %x espera %x id %x prio %x", t.name, t.status, t.waitType, t.waitId, t.currentPriority); if (!strcmp(t.name, "user_main")) { u32 *p = t.stack, *fin = (u32 *)((u32)t.stack + t.stackSize); while (p < fin && *p == 0xFFFFFFFF) p++; char l[300]; int o = 0, z = 0; anota("pila usada %d de %d", (int)((fin - p) * 4), t.stackSize);
            for (; p < fin && z < 300; p++) { u32 x = *p; if (x < 0x08804008 || x >= 0x08a80000 || x & 3) continue; u32 w = *(u32 *)(x - 8); if (w >> 26 != 3 && (w & 0xfc00003f) != 9) continue; o += snprintf(l + o, sizeof l - o, " %x", (unsigned)x); z++; if (o > 220) { anota("pila:%s", l); o = 0; } } if (o) anota("pila:%s", l); } } }
        for (u32 m = E32(0x160098); m < E32(0x1600a0) && ram[m + 0x20] != 255; m += 0x100) { u32 c = E32(m + 0x24); if (ram[m + 0x20] >= 128) continue; if (c < 0x100000 || c >= RAM - 512) { if (!(ram[m + 0x34] & 4) && av++ < 60) anota("sin cabecera: moby %06x clase %d estado %d cab %08x, dibujo %08x, mando %08x, modo %04x", (unsigned)m, *(s16 *)(ram + m + 0xa6), ram[m + 0x20], (unsigned)c, (unsigned)E32(m + 0x74), (unsigned)E32(m + 0x64), *(u16 *)(ram + m + 0x34)); continue; }
            for (int k = 0; k < 2; k++) { u32 q = ram[m + 0x52 + k], x = E32(c + 0x48 + q * 4); if (q != 255 && (x < 0x100000 || x >= RAM || q >= ram[c + 12]) && av++ < 60) anota("anim mala: moby %06x clase %d estado %d cab %06x anim %d y %d de %d: %08x", (unsigned)m, *(s16 *)(ram + m + 0xa6), ram[m + 0x20], (unsigned)c, ram[m + 0x52], ram[m + 0x53], ram[c + 12], (unsigned)x); } }
        reg_vacia(); }
    return 0;
}
#endif
void log_mano(int paso)
{
#ifdef PRUEBAWAD      /* compara el descompresor con el de las herramientas del disco (work/wadsuma.py) */
    if (paso == 1) for (u32 i = 0; i < E32(0x1600c8); i++) { u32 b = 0x6d8000, n = sust_0024e908(E32(0x1affa0 + i * 4), b), h = 0; for (u32 k = 0; k < n; k++) h = h * 31 + ram[b + k]; anota("wad %d %u %08x", (int)E32(0x1aff40 + i * 4), (unsigned)n, (unsigned)h); }
#endif
#ifdef VEANIM
    { static u32 antes[1024]; static int roto; u32 p = E32(0x160098), i = 0, G = 0x19bb60; if (!roto) for (u32 m = p; m < E32(0x1600a0) && ram[m + 0x20] != 255 && i < 1024; m += 0x100, i++) { u32 c = E32(m + 0xa0); if (ram[m + 0x20] >= 128 || c >> 31) continue;
        for (int y = ram[m + 0xa1]; y <= ram[m + 0xa3]; y++) for (int x = ram[m + 0xa0]; x <= ram[m + 0xa2]; x++) { u32 t = G + y * 256 + x * 4, q = G + 0x4000 + *(u16 *)(ram + t) * 32; int k = 0; while (k < ram[t + 2] && *(u16 *)(ram + q + k * 2) != *(u16 *)(ram + m + 0xac)) k++;
            if (k == ram[t + 2] && roto++ < 6) { anota("rejilla rota en el paso %d: moby %06x indice %d clase %d celdas %08x (antes %08x), falta en %d,%d: bloque %d cuenta %d cupo %d", paso, (unsigned)m, *(u16 *)(ram + m + 0xac), *(s16 *)(ram + m + 0xa6), (unsigned)c, (unsigned)antes[i], x, y, *(u16 *)(ram + t), ram[t + 2], ram[t + 3]);
                char l[200]; int o = 0; l[0] = 0; for (k = 0; k < 32; k++) o += snprintf(l + o, sizeof l - o, "%d ", *(u16 *)(ram + q + k * 2)); anota("  lista %s", l); } } }
      if (roto) { static int v; if (!v++) { i = 0; int z = 0; for (u32 m = p; m < E32(0x1600a0) && ram[m + 0x20] != 255 && i < 1024; m += 0x100, i++) if (E32(m + 0xa0) != antes[i] && z++ < 24) anota("  cambio: %06x indice %d clase %d estado %d de %08x a %08x", (unsigned)m, *(u16 *)(ram + m + 0xac), *(s16 *)(ram + m + 0xa6), ram[m + 0x20], (unsigned)antes[i], (unsigned)E32(m + 0xa0)); } }
      i = 0; for (u32 m = p; m < E32(0x1600a0) && ram[m + 0x20] != 255 && i < 1024; m += 0x100, i++) antes[i] = ram[m + 0x20] < 128 ? E32(m + 0xa0) : 0xffffffff; }
    ve_paso = paso; { static int h; if (!h) { h = sceKernelCreateThread("ve", ve_hilo, 0x11, 0x2000, PSP_THREAD_ATTR_USER, 0); sceKernelStartThread(h, 0, 0); } }
#endif
#ifdef ROBOT      /* cuántas llaves hay; recorre todos los objetos en cada paso, así que solo en pruebas */
    { static int ant = -1; int n71 = 0; char t[200]; int o = 0; t[0] = 0; for (u32 m = E32(0x160098); m < E32(0x1600a0) && ram[m + 0x20] != 255; m += 0x100) if (*(s16 *)(ram + m + 0xa6) == 71 && ram[m + 0x20] < 253) { n71++; if (o < 150) o += snprintf(t + o, sizeof t - o, " %06x estado %d (%.1f %.1f %.1f)", (unsigned)m, ram[m + 0x20], EF(m + 16), EF(m + 20), EF(m + 24)); }
      if (n71 != ant) { ant = n71; static int av; if (av++ < 60) anota("llaves en el nivel: %d en el paso %d:%s", n71, paso, t); } }
#endif
    static u32 a[4]; static int n; u32 s = 0x13f450 + 0x1090, m = E32(s), v[4] = { E32(s + 0x28), E32(s + 0x18), m ? *(u16 *)(ram + m + 0xa6) | (u32)ram[m + 0x20] << 16 : 0, 0 }; if (!memcmp(a, v, 16) || n > 400) return; memcpy(a, v, 16); n++;
    anota("mano %d: objeto %d, estado %08x, moby %06x clase %d estado %d, animacion %d, modo %d", paso, (int)v[0], (unsigned)v[1], (unsigned)m, (int)(v[2] & 0xffff), (int)(v[2] >> 16), m ? ram[m + 0x53] : -1, (int)E32(0x13f450 + 0x20ac));
    { u32 h = 0x13f450; anota("  botones %04x apretados %04x | heroe estado %02x modo %d, antes %02x | elegido %d pendiente %d guardado %d repone %d | fuerza %d sinelegir %d sinuso %d esconde %d %d", (unsigned)E32(MANDO + 0x1a0), (unsigned)E32(MANDO + 0x1a4), (unsigned)E32(h + 0x2084), (int)E32(h + 0x208c), (unsigned)E32(h + 0x2090), (int)E32(h + 0x20d4), (int)E32(h + 0x20b8), (int)E32(h + 0x20f0), (int)E32(h + 0x210c), ram[h + 0x20a6], ram[h + 0x20a7], ram[h + 0x20ac], ram[h + 0x20ae], ram[h + 0x20af]); }
}
#ifdef VEMIRA
static int vm_pide, vm_hud;
#define VM_PASO() { if (E32(0x169200)) vm_pide++; static int z_; if (++z_ % 300 == 0) anota("[mira] pasos con mira %d, marcadores %d, modo %d; pedido: textura %d, color %08x, objeto %06x, llamada desde %08x, cuenta %d", vm_pide, vm_hud, (int)E32(0x15f6a8), (int)E32(0x169140 + 24), (unsigned)E32(0x169140 + 20), (unsigned)E32(0x169140 + 32), (unsigned)E32(0x169140 + 204), (int)E32(0x169140 + 192)); }
#else
#define VM_PASO()
#endif
static void limpia_listas(void) { VM_PASO() E32(0x169200) = 0;      /* miras de las armas: las de este paso */
    E32(0x15f524) = E32(0x15f528) = E32(0x15f52c) = E32(0x15f530) = E32(0x15f534) = 0; }
/* El suelo bajo quien tiene sombra, para inclinarla (junto/sombras.h): un rayo hacia abajo con los mismos filtros que usa el juego. Ratchet en cada imagen; de los demás, uno por turno. */
static void juego(u32 f, u32 a, u32 b);
static void log_rayo_suelo(Suelo *s)
{
    u32 m = s->m; const u32 L = 0x110100, C = 0x173f40; s->vale = 0; if (m < E32(0x160098) || m >= E32(0x1600a0) || ram[m + 0x20] >= 128 || !(EF(m + 0x88) > 0)) return;
    for (int i = 0; i < 3; i++) EF(L + i * 4) = EF(L + 16 + i * 4) = i < 2 ? EF(m + 0x10 + i * 4) : EF(m + 8) * (1 / 1024.f); EF(L + 24) -= 8; E32(L + 12) = E32(L + 28) = 0; EF(C + 0x28) = -1e9f; arg_ps2[0] = 34; juego(0x1efff0, L, L + 16); arg_ps2[0] = 0;
    float n[3], l = 0, z = EF(C + 0x28); for (int i = 0; i < 3; i++) n[i] = EF(C + 0x40 + i * 4), l += n[i] * n[i]; l = l > 0 ? 1 / sqrtf(l) : 0; if (n[2] < 0) l = -l; for (int i = 0; i < 3; i++) n[i] *= l;
    s->x = EF(m + 0x10); s->y = EF(m + 0x14); if (n[2] > .5f && n[2] < 1.01f && z > EF(m + 0x84) - 1 && z < EF(m + 0x88) + 1) { s->vale = 1; s->z = z; memcpy(s->n, n, 12); }
}
static void log_mira_suelo(void)
{
    static int va; const u32 L = 0x110100, C = 0x173f40; u32 h = E32(0x1414d0), an = E32(0x161280); u8 g[32], c[96]; memcpy(g, ram + L, 32); memcpy(c, ram + C, 96); int otro = 0;
    for (int i = 0; i < SUELOS; i++) if (log_suelos[i].m == h) log_rayo_suelo(log_suelos + i);
    for (int i = 0; i < SUELOS && !otro; i++) { va = (va + 1) % SUELOS; Suelo *s = log_suelos + va; if (!s->m || s->m == h || s->im != log_suelo_im) continue; float x = s->x - EF(s->m + 0x10), y = s->y - EF(s->m + 0x14); if (s->vale && x * x + y * y < .09f) continue; log_rayo_suelo(s); otro = 1; }
    log_suelo_im++; E32(0x161280) = an; memcpy(ram + L, g, 32); memcpy(ram + C, c, 96);
#ifdef VESOMBRA
    { static int q; if (q++ % 100 == 0) { int v = 0, k = 0; float in = 1; for (int i = 0; i < SUELOS; i++) if (log_suelos[i].m && log_suelos[i].im + 1 == log_suelo_im) { k++; if (log_suelos[i].vale) { v++; if (log_suelos[i].n[2] < in) in = log_suelos[i].n[2]; } } anota("[sombra] a la vista %d, con suelo %d, el mas inclinado %.3f", k, v, in); reg_vacia(); } }
#endif
}
void log_efectos(void)
{
    log_mira_suelo();
#ifdef AGUA
    ag_inicia();
#ifdef AG_MAR
    ag_nmar = 0;
#endif
#ifdef AG_TIRAS
    ag_ntir = 0;
#endif
#ifdef AG_PARCHES
    ag_npar = 0;
#endif
#endif
#ifdef VELISTA      /* prueba: cada función distinta que el nivel pide dibujar */
    { static u32 vi[80]; static int nv; for (int l = 0; l < 4; l++) for (u32 i = 0; i < E32(0x15f524 + l * 4) && i < 64; i++) { u32 f = E32(0x16d980 + l * 0x200 + i * 4); int k = 0; while (k < nv && vi[k] != f) k++; if (k == nv && nv < 80) { vi[nv++] = f; anota("lista %d pide %06x clase %d", l, (unsigned)f, *(s16 *)(ram + (E32(0x16d980 + l * 0x200 + 0x100 + i * 4) & 0x1ffffff) + 0xa6)); } } }
#endif
    log_nti = log_ntv = 0; u32 cur = E32(0x161280); E32(0x161280) = E32(0x173f04);
#ifdef VENAVE
    mira_nave();
#endif
#ifdef VETOPE
    { static int mx; extern int log_pide; if (log_pide > mx) { mx = log_pide; anota("[tope] el juego pide %d cuadros en una imagen (tope %d)", mx, MAXC); } log_pide = 0; static int mv; if (log_ncuadros > mv) { mv = log_ncuadros; anota("[tope] quedan %d tras descartar", mv); } }
#endif
    log_ncuadros = 0; for (int li = 0; li < 4; li++) { int l = li ^ 2;      /* listas 2 y 3: antes de las plantas y de los personajes */
        u32 n = E32(0x15f524 + l * 4), f = 0x16d980 + l * 0x200; for (u32 i = 0; i < n && i < 64; i++) { u32 ob = E32(f + 0x100 + i * 4);
#ifdef NAVE      /* prueba: qué función pide la nave guardada fuera del mapa y si su esqueleto quedó con punteros de la PS2 */
        static int av; if (ob - 0x100000 < 0x1e00000 && *(s16 *)(ram + ob + 0xa6) == 531 && av++ < 3) { u32 c = E32(ob + 0x24), s = E32(c + 0x14); int ma = 0; for (int k = 3; k < ram[c + 8] * 16; k += 4) ma += E32(s + k * 4) >> 16 == 0x7000; anota("nave: dibuja %06x, punteros malos %d", (unsigned)E32(f + i * 4), ma); }
#else
        if (ob - 0x100000 < 0x1e00000 && *(s16 *)(ram + ob + 0xa6) == 531) continue;      /* la nave de viaje está fuera del mapa */
#endif
        if (E32(f + i * 4) == 0x2d2e60) { const float *n = &EF(E32(f + 0x100 + i * 4) + 16), *h = &EF(HEROE); if ((n[0] - h[0]) * (n[0] - h[0]) + (n[1] - h[1]) * (n[1] - h[1]) > 1600) continue; const float *o = &EF(0x166ec0), *v = &EF(0x1670d0); if ((n[0] - o[0]) * v[0] + (n[1] - o[1]) * v[1] + (n[2] - o[2]) * v[2] < -4) continue; }      /* reflejo de la nave: 74 cuadros que de lejos o detrás de la cámara no se ven */
        memset(r, 0, 512); if (!setjmp(vuelta)) llama_ps2(E32(f + i * 4), E32(f + 0x100 + i * 4), 0); } } mira_salto(); E32(0x161280) = cur;
#if defined VELISTA && defined AG_MAR
    { static int an = -1; if (an != ag_nmar) anota("mares %d", an = ag_nmar); }
#endif
}
/* Descomprime un modelo de los que el nivel guarda aparte: la llave, las armas y otros (21 en Veldin). La rutina del juego (0x24e908) trae el
 * origen por DMA en trozos de 8 KB y en la PSP esperaría para siempre. De paso convierte los punteros a la memoria rápida de los esqueletos. */
static int arregla_huesos(u8 *d0, u32 n) { int nc = 0;
#ifdef SINARREGLO      /* prueba: la falla de la versión anterior */
    if (log_en_menu || n == 0x30000) return 0;
#endif
    for (u32 k = 12; k < n; k += 16) { u32 *q = (u32 *)(d0 + k); if (*q >= 0x70000000 && *q < 0x70004000 && !(*q & 63)) *q = *q - 0x70000000 + RAM, nc++; } return nc; }
u32 sust_0024e908(u32 de, u32 a)
{
#ifdef VESUB
    anota("abre %06x en %06x", (unsigned)de, (unsigned)a);
#endif

    const u8 *s = ram + de, *p = s + 16, *fin; u8 *d = ram + a, *d0 = d; u32 n; memcpy(&n, s + 3, 4); fin = s + n; int lit = 0;
    if (s[0] != 'W' || s[1] != 'A' || s[2] != 'D') { anota("modelo comprimido: origen malo %08x", (unsigned)de); return 0; }
    if (*p > 17) { lit = *p++ - 17; while (lit--) *d++ = *p++; }
    while (p < fin) {
        int t = *p++, c, dis;
        if (t < 16) { c = t ? t + 3 : *p++ + 18; while (c--) *d++ = *p++; continue; }
        if (t >= 64) { dis = 1 + (t >> 2 & 7) + (*p++ << 3); c = (t >> 5) + 1; }
        else if (t >= 32) { c = t & 31; if (!c) c = *p++ + 31; c += 2; dis = 1 + (p[0] >> 2) + (p[1] << 6); p += 2; }
        else {
            c = t & 7; if (!c) c = *p++ + 7; dis = ((t & 8) << 11) + (p[0] >> 2) + (p[1] << 6); p += 2;
            if (!dis) { if (c != 1) { p = s + 16 + ((p - s - 16 + 0x1fff) & ~0x1fff); continue; } c = 0; } else { dis += 0x4000; c += 2; }
        }
        if (d - d0 > (log_en_menu || log_escena ? 0xC0000 : 96 * 1024 - 300)) { anota("modelo comprimido: %08x no cabe", (unsigned)de); break; }
        for (const u8 *q = d - dis; c > 0; c--) *d++ = *q++;
        for (c = p[-2] & 3; c > 0; c--) *d++ = *p++;
    }
    { u32 b = E32(0x173f10); if (a == b) espacio[0] = de; else if (a == b + 0x18000) espacio[1] = de; }
    n = d - d0; { u32 b = E32(0x173f10); if (log_en_menu && (a < b || a >= b + 0x30000)) return n; } int nc = arregla_huesos(d0, n);      /* los dos espacios de armas se arreglan siempre: la tienda y los menús vuelven a cargar ahí el arma de la mano */
    static int av; if (av++ < 40) anota("modelo %d: %u bytes, %d punteros", av, (unsigned)n, nc); return n;
}
/* 0x15f4f8 es rendered_frame_count: en el PS2 lo avanza la parte que dibuja. Sin él, lo que Ratchet guarda no se vuelve a crear y se queda sin llave. */
#ifdef LUGAR
void log_lugar(int paso)
{
    static const float P[3] = { LUGAR }; if (paso == 40) for (int q = 0; q < 2; q++) { u32 a = q ? E32(0x13f450 + 0x2080) + 0x10 : HEROE; memcpy(ram + a, P, 12); }
#ifdef SINVIDA
    if (paso % SINVIDA == SINVIDA - 1) E32(0x13f450 + 0x22a8) = 0;
#endif
}
#endif
/* Si la posición de Ratchet deja de ser un número, anota qué partes de su ficha están mal, las limpia y lo devuelve al último lugar bueno. */
/* traduce.py deja aquí el personaje cuya animación tenía una fracción imposible y volvió a cero */
static void mira_animacion(void)
{
    static int av; u32 m = *(u32 *)(BASE - 0x2904); if (!m) return; *(u32 *)(BASE - 0x2904) = 0; if (av++ < 8 && m < 0x1fe0000)
    anota("ANIMACION IMPOSIBLE: moby %x clase %d, secuencia %d de cuadro %d a %d, velocidad %08x, del cuadro %08x", (unsigned)m, (int)(E32(m + 0xa4) >> 16), (int)(E32(m + 0x50) >> 16 & 255), (int)(E32(m + 0x50) & 255), (int)(E32(m + 0x50) >> 8 & 255), (unsigned)E32(m + 0x58), (unsigned)E32(m + 0x5c));
}
static void mira_heroe(void)
{
    static int av; static float an[3]; const float *h = &EF(HEROE); if (h[0] - h[0] == 0 && h[1] - h[1] == 0 && h[2] - h[2] == 0) { memcpy(an, h, 12); return; } av++; if (av < 4)
    anota("HEROE SIN LUGAR: %08x %08x %08x, antes %.2f %.2f %.2f, estado %x modo %x, botones %04x", (unsigned)E32(HEROE), (unsigned)E32(HEROE + 4), (unsigned)E32(HEROE + 8), an[0], an[1], an[2], (unsigned)E32(0x13f450 + 0x2084), (unsigned)E32(0x13f450 + 0x20a0), (unsigned)E32(MANDO + 0x1a0));
    char t[200]; int k = 0; t[0] = 0; for (u32 a = 0x13f450; a < 0x13f450 + 0x2300; a += 4) { u32 v = E32(a); if ((v & 0x7F800000) != 0x7F800000 || (v | 0x80000000) == ~0u) continue; if (k < 180) k += snprintf(t + k, sizeof t - k, " %x", (unsigned)(a - 0x13f450)); E32(a) = 0; }
    memcpy(ram + HEROE, an, 12); u32 m = E32(0x13f450 + 0x2080); if (m - 0x100000 < 0x1f00000) memcpy(ram + m + 0x10, an, 12); if (av < 4) anota("  sin valor:%s", t);
}
/* Tienda. El juego abre la suya (open_vendor_menu); aquí se anota y el programa muestra una lista propia con los mismos precios y existencias. */
u32 log_tienda;
#ifndef MENU
u32 sust_0029ba20(u32 m) { log_tienda = m ? m : 1; anota("abre la tienda %x", (unsigned)m); return 0; }
#endif

#define EU16(a) (*(u16 *)(ram + (a)))
#define PRECIO(i) (0x001c43b0 + (i) * 24)
#define COSA(i) (0x00179bc0 + (i) * 0x4c)
static void juego(u32 f, u32 a, u32 b) { memset(r, 0, 512); if (!setjmp(vuelta)) llama_ps2(f, a, b); }
u32 log_nombre(int i) { return E32(COSA(i)); }
int log_filas(Fila *f, int todo)      /* todo = 0: lo que vende la tienda; 1: lo que Ratchet lleva */
{
    int n = 0; if (todo) { for (int i = 1; i < 36 && n < 40; i++) if (ram[0x13d5c8 + i] && E32(COSA(i) + 8) != ~0u) { f[n] = (Fila){ i, 0, 0, E32(0x13d530 + i * 4), EU16(PRECIO(i) + 14) }; n++; } return n; }
    memset(ram + 0x001ca7c0, 0, 0x220); E32(0x001ca7c0 + 0x40) = log_tienda == 1; juego(0x0029b770, log_tienda == 1, 0); int k = E32(0x001ca7c0 + 0x210); if (k > 16) k = 16;
    for (; n < k; n++) { u32 p = 0x001ca7c0 + 0xd0 + n * 20; int i = E32(p), b = E32(p + 4) == 1; f[n] = (Fila){ i, b, b ? EU16(PRECIO(i) + (log_tienda == 1 ? 10 : 8)) : E32(PRECIO(i) + (ram[0x13d5eb] ? 4 : 0)), E32(0x13d530 + i * 4), EU16(PRECIO(i) + 14) }; } return n;
}
void log_elige(int i) { int h = E32(COSA(i) + 8); if (h >= 0 && h < 7) E32(0x13f450 + 0x20b8 + h * 4) = i; anota("elige el objeto %d (%d)", i, h); }
int log_compra(const Fila *f)      /* 1 comprado, 0 no alcanza, -1 lleno */
{
    int t = E32(0x15ee98); if (f->bala && (int)E32(0x13d530 + f->item * 4) >= f->max) return -1; if (t < f->precio) return 0; E32(0x15ee98) = t - f->precio;
    if (f->bala) { E32(0x13d530 + f->item * 4)++; E32(0x13de78 + f->item * 4)++; } else { juego(0x002618d8, f->item, 1); if (f->item == 24) ram[0x13f450 + 0x1ff5] = 1; else log_elige(f->item); } anota("compra %d %d por %d", f->item, f->bala, f->precio); return 1;
}
void log_cierra_tienda(void) { if (log_tienda > 1) ram[log_tienda + 0x20] = 1; log_tienda = 0; }
/* Lo que dicen los personajes, y lo que sigue después de una escena o un video: el original lo hace al terminar la escena, que aquí se salta. */
u32 log_dialogo; static void sigue_dialogo(void) { u32 m = E32(0x00179200 + 8), d = E32(0x00179200 + 12); if (!m) return; E32(0x00179200 + 8) = E32(0x00179200 + 12) = 0; if (m >= RAM || d >= RAM || !d) return; anota("sigue el dialogo de %x", (unsigned)m); arg_ps2[0] = 1; juego(0x002677b8, m, d); arg_ps2[0] = 0; }
#ifdef ENSAYO
void log_da(int i) { juego(0x002618d8, i, 1); }
#endif
int log_nuevo(void) { static u8 a[37]; static int ya; int q = 0; for (int i = 1; i < 37; i++) { u8 t = ram[0x13d5c8 + i]; if (ya && t && !a[i]) q = i; a[i] = t; } ya = 1; return q; }
#ifdef MENU
/* Escenas hechas con el motor. Las lee y las mueve el juego (start_scene y update_cutscene_playback): actores, cámara, voces y textos salen de escenas.bin, por partes de 80 cuadros. */
extern int log_viaje_a; static u32 cd_antes[4]; static void juego(u32 f, u32 a, u32 b);
/* start_scene (modo 2), tienda (5), nave (6): los tres llaman a la misma lectura */
static void escena_empieza(void)
{
    u32 f = esc_f, t = sceKernelGetSystemTimeLow(); esc_f = 0; if (!log_escena) memcpy(cd_antes, ram + 0x1517d0, 16); E32(0x1517d8) = 0; log_escena = 1;
    if (f == 0x28ffb0 || f == 0x290030 || f == 0x2901a8) { u8 *v = ram + 0x13de48; *(s16 *)(ram + 0x13e130 + 0x26) = v[14] ? 2 : v[8] ? 1 : 0; }      /* qué nave tiene (DoSpaceTransition): roja, y desde Batalia y Oltanis las otras */
    reg_vacia(); juego(f, esc_a, esc_b); u32 md = E32(0x15f6a8); anota("escena %06x %d: modo %d, %d cuadros, %d actores, lista en %u ms", (unsigned)f, (int)esc_a, (int)md, *(s16 *)(ram + 0x16c960 + 0x40), *(s16 *)(ram + 0x16c960 + 0x44), (unsigned)(sceKernelGetSystemTimeLow() - t) / 1000);
    for (int k = 0; k < *(s16 *)(ram + 0x16c960 + 0x44) && k < 16; k++) { u32 m = E32(0x16c960 + 0x178 + k * 4); if (m) { int cl = *(s16 *)(ram + m + 0xa6); if (!dib_tiene(cl)) anota("  actor %d sin modelo: clase %d, cabecera %06x", k, cl, (unsigned)E32(m + 0x24)); } }
    if (md != 2 && md != 6 && md != 7) { log_escena = 0; E32(0x1517d8) = cd_antes[2]; }
}
int log_fundido_escena(void) { float g = EF(0x15f4fc); return g <= 0 ? 0 : g >= 1 ? 255 : (int)(g * 255); }
extern void log_nave(void);
void log_prueba_f(int q) { if (q >= 10) { ram[0x13de48 + 8] = 1; if (q >= 20) ram[0x13de48 + 14] = 1; log_nave(); q %= 10; } if (q == 4) { extern void log_prueba_tienda(int); log_prueba_tienda(0); } 
#ifdef LUGAR
    if (q == 7) { static const float L_[3] = { LUGAR }; float *h = &EF(HEROE); u32 hm = E32(0x13f450 + 0x2080); for (int i = 0; i < 3; i++) h[i] = EF(hm + 0x10 + i * 4) = L_[i]; }
#endif
#ifdef FINALJ      /* prueba del final del juego: el robot de Drek (clase 1422) ya vencido, en la fase FINALJ */
    if (q == 9) { u32 m = E32(0x160098); while (*(s16 *)(ram + m + 0xa6) != 1422) m += 0x100; ram[m + 0x20] = 27; E32(E32(m + 0x78) + 0x34c) = FINALJ; anota("robot en %06x", (unsigned)m); }
#endif
#ifdef MODOR
    if (q == 9) { memset(ram + 0x13d510, 1, 30); memset(ram + 0x13e620, 1, 35); E32(MODOR) = 1; }      /* extras abiertos (-DMODOR=dirección de challenge_mode) */
#endif
#ifdef REGALO
    if (q == 6) { u32 m = E32(0x160098); while (*(s16 *)(ram + m + 0xa6) != 11) m += 0x100; esc_pide(REGALO, m, 16); }
#endif
    if (q == 5) { extern void log_prueba_tienda(int); log_prueba_tienda(1); } if (q == 8) esc_pide(0x29add8, 0, 0); if (q == 1) esc_pide(0x28ffb0, 0, 0); if (q == 2) esc_pide(0x2901a8, 0, 0); if (q == 3) esc_pide(0x290030, NIVEL, 0); anota("prueba %d: nave %06x", q, (unsigned)E32(0x13e130)); }
int log_escena_prueba(int n) { if (n > 14 || !E32(0x137c80 + 0x2afc + n * 592 + 0x11c)) return 0; esc_pide(0x299b68, n, 0); return 1; }
static void escena_fin(void) { log_escena = 0; E32(0x1517d8) = cd_antes[2]; anota("escena terminada en el cuadro %d", (int)E32(0x16c960 + 0x34)); }
#endif
/* Choques con el escenario ya calculados (parches_log.py, tramo V): 128 entradas de 48 palabras. choque_pend: la entrada que falta llenar */
u32 choque_mem[128 * 48] __attribute__((aligned(64))); u32 choque_pend;
/* El cielo (cielo.h): corre la función del planeta y anota cada capa con su giro. La cabecera es propia: la del juego estaba entre los gráficos que la lógica no lee. */
typedef struct { int capa; float m[9]; } CapaC; extern CapaC dib_capa[12]; extern int dib_ncapa, dib_nestrella; extern const u8 *dib_estrella; int dib_capas(void);
#define CSUST_(a) sust_##a
#define CSUST(a) CSUST_(a)
u32 CSUST(CIELO_CAPA)(u32 i) { if (dib_ncapa < 12) { CapaC *c = dib_capa + dib_ncapa++; c->capa = i; for (int k = 0; k < 9; k++) c->m[k] = EF(0x1bdb70 + k / 3 * 16 + k % 3 * 4); } return 0; }
u32 CSUST(CIELO_ABRE)(void) { return 0; } u32 CSUST(CIELO_CIERRA)(void) { return 0; }
#ifdef CIELO_ESTRELLAS
u32 CSUST(CIELO_ESTRELLAS)(void) { if (dib_ncapa < 12) dib_capa[dib_ncapa++].capa = -1; return 0; }
#endif
void log_cielo(void)
{
#ifdef CIELO_ESTRELLAS
    static u8 cab[32 + 256 * 32] __attribute__((aligned(16)));
#else
    static u8 cab[32] __attribute__((aligned(16)));
#endif
    static u8 lista[512] __attribute__((aligned(16))); *(s16 *)(cab + 6) = dib_capas(); *(s16 *)(cab + 10) = 256; *(u32 *)(cab + 28) = cab + 32 - ram; E32(0x1605dc) = cab - ram; dib_ncapa = 0; u32 an = E32(0x161280), tc = sceKernelGetSystemTimeLow(); E32(0x161280) = lista - ram; juego(CIELO_F, 0, 0); tc = sceKernelGetSystemTimeLow() - tc; E32(0x161280) = an;      /* lista propia: en la del juego ya está el marcador de esta imagen */
    dib_estrella = cab + 32; dib_nestrella = *(s16 *)(cab + 8);
#ifdef VECIELO      /* prueba: qué capas pide el juego, con qué giro, y cuántas estrellas se ven */
    static int vc; if (vc++ % 300 == 20) { anota("[cielo] capas %d, estrellas %d, %u us", dib_ncapa, dib_nestrella, (unsigned)tc); for (int i = 0; i < dib_ncapa; i++) anota("[cielo]   %d: %.3f %.3f %.3f | %.3f %.3f %.3f", dib_capa[i].capa, dib_capa[i].m[0], dib_capa[i].m[1], dib_capa[i].m[2], dib_capa[i].m[6], dib_capa[i].m[7], dib_capa[i].m[8]); for (int i = 0; i < dib_nestrella; i += 64) { const u8 *e = dib_estrella + i * 32; const float *f = (const float *)e; anota("[cielo]   estrella %d: tipo %d tex %d mez %d color %08x lugar %.1f %.1f %.1f tam %.2f", i, e[0], e[2], e[3], *(const u32 *)(e + 4), f[4], f[5], f[6], f[7]); } }
#endif
}
#ifdef VEOBJ      /* prueba de los tramos O y Q de parches_log.py: el objeto que elige el bucle corto contra el que deja pasar el original */
u32 oq_n[2], oq_esp = ~0u;
#endif
#ifdef VECHOQUE      /* prueba: compara cada acierto con el cálculo entero. choque_ve: [0] comparados, [1] entrada, [2] distintos, [3] el último distinto; desde la 16, lo recién calculado */
u32 choque_ve[64] __attribute__((aligned(64))); __asm__(".text\n.set push\n.set noreorder\n.set noat\n.globl choque_compara_asm\nchoque_compara_asm:\n lui $3, %hi(choque_ve)\n addiu $3, $3, %lo(choque_ve)\n lui $2, %hi(choque_mem)\n addiu $2, $2, %lo(choque_mem)\n addiu $1, $3, 64\n lw $5, 104($3)\n beq $5, $0, 9f\n lw $2, 4($3)\n"
    " beq $2, $0, 9f\n lw $4, 0($3)\n addiu $4, $4, 1\n sw $4, 0($3)\n lw $4, 40($2)\n bne $4, $5, 8f\n lw $4, 32($2)\n lw $15, 32($1)\n bne $4, $15, 8f\n lw $15, 36($1)\n lw $25, 36($2)\n bne $25, $15, 8f\n nop\n beq $4, $0, 3f\n addiu $4, $0, 48\n"
    "1: addu $15, $1, $4\n addu $25, $2, $4\n lw $15, 0($15)\n lw $25, 0($25)\n bne $15, $25, 8f\n addiu $4, $4, 4\n slti $15, $4, 108\n bne $15, $0, 1b\n nop\n3: addiu $1, $1, 4\n addiu $2, $2, 4\n lw $15, 104($1)\n lw $25, 104($2)\n bne $15, $25, 8f\n addiu $5, $5, -1\n bne $5, $0, 3b\n nop\n9: jr $31\n sw $0, 4($3)\n"
    "8: lw $4, 8($3)\n addiu $4, $4, 1\n sw $4, 8($3)\n lw $4, 4($3)\n sw $4, 12($3)\n jr $31\n sw $0, 4($3)\n.set pop");
static void mira_choques(void) { static int p; static u32 a; if (choque_ve[2] != a) { static int k; const u32 *e = (u32 *)choque_ve[3]; if (k++ < 40) anota("CHOQUE distinto (%u): opciones %x, cara %d, lista %d, modo %d", (unsigned)(choque_ve[2] - a), (unsigned)e[6], (int)e[8], (int)e[10], (int)E32(0x15f6a8)); a = choque_ve[2]; }
    if (++p % 500 == 0) anota("CHOQUES: %u repetidos, %u DISTINTOS", (unsigned)choque_ve[0], (unsigned)choque_ve[2]); }
#else
#define mira_choques()
#endif
/* Huesos ya calculados (parches_log.py, tramo H): clave de seis palabras, clase otra vez y la matriz desde el byte 64. hueso_pend: la entrada que falta llenar y de dónde */
u32 hueso_mem[128 * 32] __attribute__((aligned(64))); u32 hueso_pend[4] __attribute__((aligned(16)));
#ifdef VEHUESOS      /* prueba: compara cada acierto con el cálculo entero. Solo pisa registros de paso */
u32 hueso_n[4]; __asm__(".text\n.set push\n.set noreorder\n.set noat\n.globl hueso_compara_asm\nhueso_compara_asm:\n lw $8, 8($2)\n lui $9, %hi(hueso_n)\n addiu $9, $9, %lo(hueso_n)\n sll $8, $8, 2\n addu $8, $8, $9\n lw $10, 0($8)\n addiu $10, $10, 1\n sw $10, 0($8)\n"
    " lw $8, 8($2)\n beq $8, $0, 2f\n addiu $11, $0, 0\n1: addu $12, $1, $11\n addu $13, $3, $11\n lw $12, 64($12)\n lw $13, 0($13)\n bne $12, $13, 3f\n addiu $11, $11, 4\n slti $12, $11, 64\n bne $12, $0, 1b\n nop\n2: jr $31\n nop\n3: lw $10, 8($9)\n addiu $10, $10, 1\n sw $10, 8($9)\n jr $31\n sw $1, 12($9)\n.set pop");
static void mira_huesos(void) { static int p, a; if (hueso_n[2] != a) { const u32 *e = (u32 *)hueso_n[3]; static int k; if (k++ < 40) anota("HUESO distinto (%d): clase y hueso %08x, cuadros %06x %06x, mezcla %08x, orden %08x, modo %d, paso %u", (int)(hueso_n[2] - a), (unsigned)e[5], (unsigned)e[1], (unsigned)e[2], (unsigned)e[3], (unsigned)e[4], (int)E32(0x15f6a8), (unsigned)E32(0x15f4f8)); a = hueso_n[2]; }
    if (++p % 500 == 0) anota("HUESOS: %u calculados, %u repetidos, %u DISTINTOS", (unsigned)hueso_n[0], (unsigned)hueso_n[1], (unsigned)hueso_n[2]); }
#else
#define mira_huesos()
#endif
/* Puertas de Quartu (parches_log.py, tramo U): los objetos activos que pueden ser blanco (marca 0x20 y ficha en sus variables) se buscan una vez por paso.
 * Devuelve abre | cierra << 1; si algo abre, el juego descarta lo de cerrar, así que ahí se corta */
u32 puerta_n[4];
static inline int en_cubo(const float *p, s32 i) {
    if (i == -1) return 0; const float *c = &EF(E32(0x1601ac) + i * 128); float x = p[0] - c[12], y = p[1] - c[13], z = p[2] - c[14], a = x * c[16] + y * c[20] + z * c[24]; if (!(a >= -1 && a <= 1)) return 0;
    a = x * c[17] + y * c[21] + z * c[25]; if (!(a >= -1 && a <= 1)) return 0; a = x * c[18] + y * c[22] + z * c[26]; return a >= -1 && a <= 1; }
#define BLANCO(o) (*(u16 *)(ram + (o) + 0x34) & 0x20 && E32(E32((o) + 0x78)))
u32 puerta_mira(u32 m, u32 abre, u32 cierra, u32 v) {
    static u32 l[256], n, paso = ~0u, de; if (v & 1) return 1;
    if (paso != E32(0x15f4f8) || de != m) { paso = E32(0x15f4f8); de = m; n = 0; for (u32 o = m; o; o = E32(o + 0x28)) if (BLANCO(o) && n < 256) l[n++] = o; }
    for (u32 i = 0; i < n; i++) { u32 o = l[i]; if (!BLANCO(o)) continue; const float *p = &EF(o + 16); if (en_cubo(p, abre)) return 1; if (!(v & 2) && !en_cubo(p, cierra)) v |= 2; }
    return v; }
#ifdef VEPUERTA      /* prueba: el juego hace también su recorrido y se comparan */
static void mira_puertas(void) { static int p; if (++p % 500 == 0) anota("PUERTAS: %u miradas, %u DISTINTAS, %u abren", (unsigned)puerta_n[1], (unsigned)puerta_n[2], (unsigned)puerta_n[3]); }
#else
#define mira_puertas()
#endif
#ifdef VIGILATOPE      /* prueba: ¿alguien usa el final de la memoria? */
static void mira_tope(void) { static u8 *c; static int av, k; if (++k % 25 || av > 7) return; u32 d = 0x1fe8000, n = 0x8000; if (!c) { c = memalign(64, n); memset(ram + d, 0xA5, n - 0x2000); } for (u32 i = 0; i < n - 0x2000; i += 4) if (E32(d + i) != 0xA5A5A5A5) { av++; anota("TOPE: %x tiene %08x, modo %d", (unsigned)(d + i), (unsigned)E32(d + i), (int)E32(0x15f6a8)); memset(ram + d, 0xA5, n - 0x2000); break; } }
#else
#define mira_tope()
#endif
#ifdef VIGILASEC      /* prueba: objetos con una animación que su modelo no tiene */
static void mira_sec(void) { static int av; if (av > 12) return; for (u32 m = E32(0x160098), z = E32(0x1600a0); m < z; m += 0x100) { if (ram[m + 0x20] >= 128) continue; u32 v = E32(m + 0x24); if (!v) continue; int q = -1; u32 p = 0; if (v < RAM && !(v & 15)) { for (int k = 0; k < 2; k++) { q = ram[m + 0x52 + k]; if (q == 255) continue; p = E32(v + 0x48 + q * 4); if (p >= RAM || p & 15) break; q = -1; } if (q < 0) continue; }
    av++; anota("SEC: %x clase %d id %d estado %d act %x modelo %x tiene %d, pide %d = %08x, banderas %04x %04x, modo %d", (unsigned)m, *(s16 *)(ram + m + 0xa6), *(s16 *)(ram + m + 0xb2), ram[m + 0x20], (unsigned)E32(m + 0x74), (unsigned)v, v < RAM ? ram[v + 12] : 0, q, (unsigned)p, *(u16 *)(ram + m + 0x34), *(u16 *)(ram + m + 0x36), (int)E32(0x15f6a8)); reg_vacia(); } }
#else
#define mira_sec()
#endif
/* La cámara con la que el juego pregunta si algo se ve (FastBSphereCheck, 0x200290). La ponía al empezar a dibujar (0x1f71c8), y ese dibujo aquí no corre:
 * se quedaba congelada, y las cajas que vuelven «donde nadie mira» volvían encima del héroe. Filas: derecha, abajo y adelante por columnas; posición por 1024. */
static void pon_vista(void)
{
    float *v = &EF(0x16cdc0); const float *e = &EF(0x1670d0), *o = &EF(0x166ec0);
#ifdef VEVISTA
    { static int n, mal; static float peor; float d = 0; for (int i = 0; i < 3; i++) d += fabsf(v[12 + i] / 1024 - o[i]); n++; if (d > 3 || v[2] * e[0] + v[6] * e[1] + v[10] * e[2] < .9f) mal++; if (d > peor && d < 1e6f) peor = d; if (n % 500 == 0) anota("[vista] %d cuadros, %d con la camara vieja, peor %.0f", n, mal, peor); if (VEVISTA) return; }
    float an[20]; memcpy(an, v, 80);
#endif
    for (int i = 0; i < 3; i++) { v[i * 4] = -e[4 + i]; v[i * 4 + 1] = -e[8 + i]; v[i * 4 + 2] = e[i]; v[i * 4 + 3] = 0; v[12 + i] = o[i] * 1024; } v[15] = 1024;
    float t = EF(0x16cbf0) * 4 / 3, u = EF(0x16cbf0) * .756f;      /* la pantalla de la PSP abarca un tercio más a lo ancho que la de PS2 */
    static float ut; if (t != ut && t > 0) { ut = t; v[16] = t; v[17] = u; v[18] = sqrtf(1 + t * t); v[19] = sqrtf(1 + u * u); }
#ifdef VEVISTA      /* donde el juego sí la pone (Aridia), tiene que dar lo mismo */
    { static int n; static float pe; if (fabsf(an[12] - v[12]) + fabsf(an[13] - v[13]) + fabsf(an[14] - v[14]) < .5f) { n++; for (int i = 0; i < 20; i++) { float q = fabsf(an[i] - v[i]); if (i < 12) if (q > pe) { pe = q; static int w; if (w++ < 25) anota("[vista] %d: %.4f, el juego %.4f, distancia %.3f, modo %d, angulo fov %.3f", i, v[i], an[i], (fabsf(an[12] - v[12]) + fabsf(an[13] - v[13])) / 1024, (int)E32(0x15f6a8), t); } } if (n % 200 == 0) anota("[vista] %d comparados con la del juego, diferencia mayor %.5f", n, pe); } }
#endif
}
#ifdef VENAVE
/* Prueba (-DVENAVE=clase): mira de lado la nave con la estela más larga. Escribe la cámara antes de correr los efectos */
static void mira_nave(void)
{
    static int z; static u32 f; u32 m = 0; int l = 0; for (u32 q = E32(0x160098); q < E32(0x1600a0) && ram[q + 0x20] != 255; q += 256) if (*(s16 *)(ram + q + 0xa6) == VENAVE && ram[q + 0x20] < 0x80) { int k = *(s16 *)(ram + E32(q + 0x78) + 0x320); if (k > l) l = k, m = q; }
    if (z++ % 400 == 0 || !f) f = m; if (!f) return; u32 v = E32(f + 0x78); int k = *(s16 *)(ram + v + 0x320), c = *(s16 *)(ram + v + 0x322); const float *p = &EF(f + 0x10), *q = &EF(v + 0x20 + ((c - k + 1) & 15) * 16); if (z % 100 == 1) anota("[nave] tramos %d, largo %.1f m", k, hypotf(hypotf(p[0] - q[0], p[1] - q[1]), p[2] - q[2]));
    float dx = p[0] - q[0], dy = p[1] - q[1], d = hypotf(dx, dy); if (d < .1f) return; dx /= d; dy /= d; float *o = &EF(0x166ec0), *M = &EF(0x1670d0), a[3] = { p[0] - dx * 9, p[1] - dy * 9, p[2] }; o[0] = a[0] + dy * 16; o[1] = a[1] - dx * 16; o[2] = a[2] + 3;
    float F[3] = { a[0] - o[0], a[1] - o[1], a[2] - o[2] }, n = sqrtf(F[0] * F[0] + F[1] * F[1] + F[2] * F[2]), h = hypotf(F[0], F[1]); for (int i = 0; i < 3; i++) F[i] /= n; h /= n; float R[3] = { F[1] / h, -F[0] / h, 0 }, U[3] = { -F[0] * F[2] / h, -F[1] * F[2] / h, h }; for (int i = 0; i < 3; i++) M[i] = F[i], M[4 + i] = -R[i], M[8 + i] = U[i];
    pon_vista();
}
#endif
u32 log_cuadro(void) {
    pon_vista();
#ifdef TRUCOS      /* prueba: enciende los trucos del juego, un bit por cada uno de gCheats */
    for (int i = 0; i < 8; i++) ram[0x15eeb0 + i] = TRUCOS >> i & 1;
#endif
#ifdef DEMORA      /* prueba: cambia solo el tiempo, para saber si una diferencia viene del código o de la velocidad */
    for (volatile int z = 0; z < DEMORA; z++) ;
#endif
#ifdef VEOBJ
    { extern u32 oq_n[2]; static int k; if (++k % 1000 == 0) anota("[objetos] iguales %u distintos %u", (unsigned)oq_n[0], (unsigned)oq_n[1]); }
#endif
    mira_tope(); mira_sec(); u32 a = sceKernelGetSystemTimeLow(); limpia_listas(); E32(0x00179200 + 0x14) = 0;
#ifdef PONNAN      /* prueba: quita el valor a la posición de Ratchet cada tantos pasos */
    { static int n; if (++n % PONNAN == 0) E32(HEROE) = 0x7FC00000; }
#endif
    { static u32 lista; if (!lista) lista = E32(0x161280); E32(0x161280) = lista; }      /* lista de dibujo de la PS2: nadie la manda, así que cada paso empieza en el mismo sitio y no pisa el resto */
    E32(0x15f4f8)++; memset(r, 0, 512); salio = 0;
#ifdef MENU
#ifndef SINSEGUIR
    /* Si una escena terminó en un video, el diálogo sigue apenas acaba, antes de que se mueva el mundo. En la PS2 nadie ve ese hueco: con un paso normal
     * en el medio, el plomero de Novalis daba la charla por acabada y no abría el planeta */
    if (!esc_f && E32(0x15f6a8) == 0) sigue_dialogo();
#endif
    if (esc_f) escena_empieza();
    
#ifdef PRUEBAESCENA
    esc_vueltas = 0; if (E32(0x15f6a8) == 2 && E32(0x16c960 + 0x34) % 20 == 0) { anota("va por %d", (int)E32(0x16c960 + 0x34)); reg_vacia(); }
#endif
    { u32 md = E32(0x15f6a8); if (md == 2 || md == 6) { if (!setjmp(vuelta)) llama_ps2(md == 2 ? 0x29a300 : 0x291868, 0, 0); if (E32(0x15f6a8) != md) escena_fin(); mira_salto(); return sceKernelGetSystemTimeLow() - a; } }
#endif
    if (!setjmp(vuelta)) llama_ps2(ENTRADA, 0, 0); mira_salto(); mira_heroe(); mira_animacion(); { static u32 mh; if (E32(0x15f6a8) != mh) { mh = E32(0x15f6a8); memset(hueso_mem, 0, sizeof hueso_mem); memset(choque_mem, 0, sizeof choque_mem); } } mira_huesos(); mira_choques(); mira_puertas(); log_dialogo = E32(0x00179200 + 0x14);
#ifdef MENU
    if (E32(0x15f6a8) != 2 && !esc_f)      /* tras una escena lo sigue el juego; tras un video, aqui */
#endif
    sigue_dialogo(); { static u32 mo; if (E32(0x15f6a8) != mo) { mo = E32(0x15f6a8); anota("modo de juego %d", (int)mo); } } return sceKernelGetSystemTimeLow() - a; }
int log_salio(void) { return salio; }
const float *log_heroe(void) { return (float *)(ram + HEROE); }
void log_datos(int *vida, int *vida_max, int *tornillos) { *vida = E32(0x13f450 + 0x22a8); *vida_max = E32(0x15eea0); *tornillos = E32(0x15ee98); }
/* Puntos de control. Al jugar solo cambian estas partes de la memoria del juego (medido en la PC con 24 recorridos), así que se copian
 * enteras a un lado y revivir es copiarlas de vuelta: enemigos, cajas y tornillos quedan como estaban al pasar por el punto. */
static const u32 PZ[][2] = PARTES;
const u32 log_punto_tam = PUNTO_KB * 1024; static u8 *punto; static int cual;
void log_puntos(void *p) { u32 n = 0; for (u32 i = 0; i < sizeof PZ / 8; i++) n += PZ[i][1] - PZ[i][0]; if (!p || n > log_punto_tam) alto("puntos de control", n); punto = p; }
/* La llave y las armas se descomprimen en dos espacios de 96 KB que el punto de control no guarda. Se recuerda qué había en cada uno y, si al
 * revivir hay otra cosa, se vuelve a cargar con la rutina del juego (0x246140: clase, espacio). */
static void modelos_punto(void)
{
    for (int i = 0; i < 2; i++) if (espacio[i] != espacio_punto[i] && espacio_punto[i]) {
        u32 ac = E32(0x1600cc), bu = E32(0x1600d0), cl = 0; for (u32 k = 0; k < E32(0x1600c8); k++) if (E32(0x1affa0 + k * 4) == espacio_punto[i]) cl = E32(0x1aff40 + k * 4);
        if (!cl) continue; E32(0x1600cc) = ~0u; memset(r, 0, 512); if (!setjmp(vuelta)) llama_ps2(0x246140, cl, i); E32(0x1600cc) = ac; E32(0x1600d0) = bu; anota("al revivir se recarga la clase %d en el espacio %d", (int)cl, i);
    }
}
static void copia_punto(int guarda) { if (guarda) memcpy(espacio_punto, espacio, 8); u8 *q = punto; for (u32 i = 0; i < sizeof PZ / 8; i++) { u32 n = PZ[i][1] - PZ[i][0]; if (guarda) memcpy(q, ram + PZ[i][0], n); else memcpy(ram + PZ[i][0], q, n); q += n; } }
/* Para guardar en la tarjeta: los datos del punto y lo que se recuerda aparte. */
void log_punto_datos(u8 **d, u32 *n, u32 *cab) { *d = punto; *n = log_punto_tam; cab[0] = espacio_punto[0]; cab[1] = espacio_punto[1]; cab[2] = cual; cab[3] = 0; }
void log_punto_pone(const u32 *cab) { espacio_punto[0] = cab[0]; espacio_punto[1] = cab[1]; cual = cab[2]; }
/* Lo que el juego pide y resuelve el programa: videos y el viaje en la nave. Las escenas con el motor todavía se saltan. */
int log_video, log_viaje;
u32 sust_0029a7d0(u32 n) { anota("pide el video %d del nivel", (int)n); if ((int)n >= 0) log_video = 21 + n; return 0; } u32 sust_0029a8d0(u32 n) { anota("pide el video %d de la historia", (int)n); if ((int)n >= 0) log_video = 52 + n; return 0; } u32 sust_0029a868(u32 n) { anota("pide el video %d de los extras", (int)n); if ((int)n >= 0) log_video = 75 + n; return 0; }
int log_idioma(void) { return E32(0x15ee88); }
#ifdef MENU
#ifdef REGALO
u32 SUST_REGALO(u32 m, u32 i) { esc_pide(REGALO, m, i); return 0; }      /* un personaje entrega un objeto */
#endif
u32 sust_0028ffb0(void) { esc_pide(0x28ffb0, 0, 0); return 0; }      /* sube a la nave: su escena, y al terminar el juego abre el mapa */
#else
u32 sust_0028ffb0(void) { anota("sube a la nave"); log_viaje = 1; return 0; }
#endif
#ifdef MENU
/* Menús originales (pausa, mapa, guardar): corre el código del juego y sus paquetes de dibujo los lee gs.h. Lo que habla con la consola va aquí. */
u32 log_cadena[2], log_fondo; int log_fondo_pide, log_fondo_falta, log_viaje_a = -1; static SceUID disco[2] = { -1, -1 }; static u32 *disco_t[2], disco_ult[2];
#define NADA_(a) u32 a(void) { return 0; }
NADA_(sust_00250e88) NADA_(sust_00250fc0) NADA_(sust_00250b08) NADA_(sust_00250e00) NADA_(sust_00250e28) NADA_(sust_00250e58) NADA_(sust_002a1c68) NADA_(sust_002a1b58) NADA_(sust_002a1ae8) NADA_(sust_00122598) NADA_(sust_001224b0) NADA_(sust_0029a940) NADA_(sust_001f9bb8)
/* Los créditos del final: el juego pasa las imágenes y arma los textos; la imagen la pinta dibujo.h */
u32 sust_0029add8(void) { esc_pide(0x29add8, 0, 0); return 0; } u32 log_dia; u32 sust_001fc508(u32 a) { log_dia = a; return 0; }
int log_dia_paso(void) { E32(0x15f4f8)++; E32(0x15f6bc) = 0; juego(0x29afb8, 0, 0); if (E32(0x15f6a8) == 7) return 1; log_escena = 0; log_dia = 0; E32(0x1517d8) = cd_antes[2]; anota("fin de los creditos en %d", *(s16 *)(ram + 0x15f706)); return 0; }
u32 log_marca_n, log_hud_corte[3];      /* la lista lleva cuatro tramos: destello de pantalla, miras y destello de lente, marcador y velos. Aquí, dónde empieza cada uno: marcador, velos, miras */
void log_dia_dibuja(void) { u32 an = E32(0x161280); log_en_menu = 1; E32(0x161280) = log_hud[0] = E32(0x173f04); E32(0x15f6bc) = 0; juego(0x1f92e8, 0, 0); log_hud[1] = E32(0x161280); log_hud_corte[0] = log_hud_corte[1] = log_hud_corte[2] = 0; E32(0x161280) = an; log_en_menu = 0; }
static u32 *marca_menu(u32 que, int qw) { u32 *p = (u32 *)(ram + E32(0x161280)); p[0] = 0x10000000 | qw; p[1] = 0; p[2] = 0x4D4F4259; p[3] = que; E32(0x161280) += 16 + qw * 16; return p + 4; }
static void marca_camara(u32 *p) { p[1] = E32(0x13e600); p[2] = E32(0x13e604); p[3] = E32(0x16cb40 + 0xb0); p[4] = E32(0x16cb40 + 0xb4); p[5] = p[6] = p[7] = 0; memcpy(p + 8, ram + 0x166ec0, 16); memcpy(p + 12, ram + 0x1670d0, 48); }
static u32 *marca_cuadro(int tam) { u32 *p = marca_menu(3, 6 + (tam + 15) / 16); p[0] = 0; marca_camara(p); return p + 24; }
u32 sust_00250f40(u32 m, u32 n)      /* DrawMobyList: apunta el objeto con la cámara de ese momento */
{
    if (!log_en_menu) return 0; for (u32 k = 0; k < n; k++, m += 0x100) { u32 *p = marca_menu(1, 6); p[0] = m; marca_camara(p); } return 0;
}
u32 sust_002a21a8(u32 a, u32 de, u32 tam) { anota("fondo del menu: %06x, %u KB", (unsigned)a, (unsigned)tam >> 10); log_fondo = a; log_fondo_pide = 1; return 0; } u32 sust_002a2258(u32 a) { marca_menu(2, 0); return 0; }
u32 sust_00290188(u32 n) { anota("pide entrar al nivel %d", (int)n); log_viaje_a = 100 + n; return 0; }      /* request_space_load: al cargar una partida, o cuando el juego viaja solo (Veldin, después de encontrar a Clank) */
u32 sust_00290030(u32 n) { anota("viaja al planeta %d", (int)n); if (n == NIVEL) esc_pide(0x290030, n, 0); else log_viaje_a = n; return 0; }      /* el mismo planeta: baja de la nave */
void log_llegada(void) {
    esc_pide(0x2901a8, 0, 0); }      /* la nave aterriza (prepare_level_entry_transition decide si toca) */
/* Lectura del disco: disco.bin (tools/disco.py) trae lo que los menús piden. Fuera del menú queda como siempre: nunca termina. */
u32 sust_00266de8(u32 a, u32 sector, u32 n);
static u32 cd_lee(u32 a, u32 sector, u32 n) { int e = log_escena; log_escena = 1; u32 x = sust_00266de8(a, sector, n); log_escena = e; return x; }
static void arregla_clase(u32 c)      /* lo mismo que hace log_carga con las clases que ya estaban */
{
    for (int k = 0; k < ram[c + 12]; k++) { u32 a = E32(c + 0x48 + k * 4); if (a < 0x100000 || a > RAM - 1100 || a & 3) continue; for (int j = 0; j < ram[a + 16]; j++) { u32 d = E32(a + 28 + j * 4); if (d >= 0x100000 && d < RAM - 4 && !(d & 3) && E32(d) == 0x7F800000) E32(d) = 0x71000000; } }
    u32 s = E32(c + 0x14), h = s + ram[c + 8] * 64, h2 = E32(c + 0x1c); if (h2 > h && h2 < s + 0x4000) h = h2; if (s < 0x100000 || h > RAM || s & 3) return;
    for (u32 a = s + 12; a < h; a += 16) { u32 *p = (u32 *)(ram + a); if (*p >= 0x70000000 && *p < 0x70004000 && !(*p & 63)) *p = *p - 0x70000000 + RAM; }
}
u32 sust_00266de8(u32 a, u32 sector, u32 n)
{
    u32 c = 0x1517d0; if (!log_en_menu && !log_escena) { if (E32(c + 8) || !n) return 0; E32(c + 8) = 1; return n << 11; } if (!n) return 0; disco_ult[0] = sector; disco_ult[1] = n;
#ifdef VESUB
    { static int v; if (v++ < 60) anota("disco: %d x %d a %06x hasta %06x", (int)sector, (int)n, (unsigned)a, (unsigned)(a + n * 2048)); }
#endif

    if (en_hueco(a & 0x1ffffff) || en_hueco((a & 0x1ffffff) + n * 2048 - 1)) { static int v; if (v++ < 20) anota("disco: %u x %u cae en un hueco: %06x", (unsigned)sector, (unsigned)n, (unsigned)a); }
    for (int z = 0; z < 2; z++) {      /* disco.bin: menús; escenas.bin: escenas */
        if (disco[z] == -1) { char q[256]; snprintf(q, sizeof q, "%s../%s", dir, z ? "escenas.bin" : "disco.bin"); disco[z] = sceIoOpen(q, PSP_O_RDONLY, 0); if (disco[z] < 0) { disco[z] = -2; anota("falta %s", q); continue; } u32 h[2]; sceIoRead(disco[z], h, 8); disco_t[z] = malloc(4 + h[1] * 12); disco_t[z][0] = h[1]; sceIoRead(disco[z], disco_t[z] + 1, h[1] * 12); }
        if (disco[z] < 0) continue;
        for (u32 k = 0; k < disco_t[z][0]; k++) { u32 *t = disco_t[z] + 1 + k * 3; if (sector >= t[0] && sector + n <= t[0] + t[1]) { sceIoLseek32(disco[z], (t[2] + sector - t[0]) * 2048, PSP_SEEK_SET); int hay = sceIoRead(disco[z], ram + (a & 0x1ffffff), n * 2048); if (hay != (int)n * 2048) anota("disco: lee %d de %d", hay, (int)n * 2048); return n << 11; } }
    }
    anota("disco: no esta el sector %u (%u)", (unsigned)sector, (unsigned)n); return 0;
}
/* Novalis se preparó con la nave escondida: el alcalde la esconde en cada paso hasta que se habla con él. Al cargar, el juego la muestra (0x2a3560) y el alcalde decide;
 * sin esto, quien vuelve a Novalis con esa charla ya hecha no puede subir. */
void log_nave_libre(void)
{
#ifndef NAVEPRESA
    u32 m = E32(0x13e130); if (!m || m >= RAM || !(EU16(m + 0x34) & 3)) return; EU16(m + 0x34) &= ~3; E32(m + 0x94) = E32(E32(m + 0x24) + 0x10); anota("nave: estaba escondida, se muestra");
#endif
}
#ifdef SUBE      /* prueba: se para junto a la nave y toca triángulo */
void log_sube(u32 *b)
{
    static u32 n, va = ~0u; n++; u32 m = E32(0x13e130), hm = E32(0x13f450 + 0x2080), md = E32(0x15f6a8); if (n < 150 || !m) return;
    if (md == 0) { static const float D[8][2] = { { 3, 0 }, { 0, 3 }, { -3, 0 }, { 0, -3 }, { 2, 2 }, { -2, 2 }, { -2, -2 }, { 2, -2 } }; int k = n / 100 % 8; float p[3] = { EF(m + 0x10) + D[k][0], EF(m + 0x14) + D[k][1], EF(m + 0x18) + .3f };
        if (n % 100 == 0) for (int i = 0; i < 3; i++) EF(HEROE + i * 4) = EF(hm + 0x10 + i * 4) = p[i]; *b = n % 50 > 40 && n % 50 < 44 ? 0x10 : 0; } else *b = 0;
    u32 q = EU16(m + 0x34) | EU16(E32(m + 0x78) + 12) << 16 | md << 24; if (q != va) { va = q; anota("[sube] %u: nave bits %x, cerca %d, modo %d", (unsigned)n, EU16(m + 0x34), EU16(E32(m + 0x78) + 12), (int)md); }
}
#endif
/* La nave que Ratchet trae puede no ser la que había al preparar el planeta (load_hero_ship): se lee su archivo encima de la otra, que es igual o más grande, se registran sus dos clases y se cambia la que está estacionada. */
void log_nave(void)
{
#ifdef CONNAVE      /* prueba: 1 = como si ya tuviera la segunda nave; 2 = también la tercera */
    ram[0x13de48 + 8] = 1; ram[0x13de48 + 14] = CONNAVE > 1;
#endif
    static const u32 TX_[3] = { 0x3e2c0, 0x36bc0, 0x34d00 }, PZ[3] = { 0x32440, 0x2ad40, 0x28e80 }; const u32 sl = 0x197f40, cu = 0x160080, tx = 0x15fcc0, nt = 0x15fce0; u8 *v = ram + 0x13de48;
    int q = v[14] ? 2 : v[8] ? 1 : 0; u32 m = E32(0x13e130), b = 0; if (!NIVEL || !m || m >= RAM) return; int a = *(s16 *)(ram + m + 0xa6) - 531; if (a < 0 || a > 2 || a >= q) return;
    for (u32 k = 0x1000000; k < 0x1f00000 && !b; k += 64) if (E32(k) == 0x40 && E32(k + 4) == TX_[a] && E32(k + 8) == PZ[a] && !en_hueco(k) && !en_hueco(k + TX_[a])) b = k; if (!b) { anota("nave: no esta el archivo de la %d", a); return; }
    u32 t = 0x137c80 + 0x12c8 + 8 + q * 8, no = cd_lee(b, E32(t), (TX_[q] + 2047) / 2048); if (!no) return;
    for (int j = 0; j < 2; j++) { int cl = 531 + q + j * 4; u32 c = b + (j ? PZ[q] : 0x40), n0 = E32(cu); ram[nt] = 0; arg_ps2[0] = nt; arg_ps2[1] = cl; juego(0x241350, c, tx + j * 16); arg_ps2[0] = arg_ps2[1] = 0; anota("nave: clase %d en %06x, lugar %d de %d", cl, (unsigned)c, ram[sl + cl], (int)n0); arregla_clase(c); }
    *(s16 *)(ram + m + 0xa6) = 531 + q; E32(m + 0x24) = b + 0x40; juego(0x28fb78, m, 0);
}
static u32 cad_antes;
#include "tarjeta.h"
/* Lo que el juego guarda empacado en la memoria del procesador de E/S (iconos, animaciones, mapa) está en alijo.bin (work/alijo.py). El único bloque que
 * cambia es el del mapa, y siempre con algo recién leído del disco: basta recordar de dónde vino. */
static SceUID alijo = -1; static u32 alijo_otro = ~0u, alijo_sec, alijo_n;
u32 sust_00295010(u32 a, u32 b, u32 o, u32 n) { alijo_otro = b; alijo_sec = disco_ult[0]; alijo_n = disco_ult[1]; return 0; }
u32 sust_00295090(u32 a, u32 b, u32 o, u32 n)
{
#ifdef VESUB
    anota("alijo: bloque %d a %06x desde %d, %d cuartetos (tiene %d)", (int)b, (unsigned)a, (int)o, (int)n, (int)E32(0x1c1668 + b * 16 + 4));
#endif

    if (b >= 64) return -3; u32 t = 0x1c1668, q = E32(t + b * 16 + 4); if (!q) return -3; if (n == ~0u) n = q; if (q < o + n) return -1; if (b == alijo_otro) { sust_00266de8(a, alijo_sec, alijo_n); return 0; }
    if (alijo < 0) { char z[256]; snprintf(z, sizeof z, "%salijo.bin", dir); alijo = sceIoOpen(z, PSP_O_RDONLY, 0); if (alijo < 0) { anota("falta alijo.bin"); return -3; } }
    sceIoLseek32(alijo, E32(t + b * 16) - E32(t) + o * 16, PSP_SEEK_SET); int hay = sceIoRead(alijo, ram + (a & 0x1ffffff), n * 16); if (hay != (int)n * 16) anota("alijo: bloque %d, lee %d de %d", (int)b, hay, (int)n * 16); return 0;
}
/* Las mismas condiciones del juego: vivo, sin desmayo, y ni quieto por una cámara ni en la nave o el misil. */
int log_menu_puede(void) { const u32 h = 0x13f450; u32 e = E32(h + 0x2084); return e != 0x72 && e != 0x32 && e != 0x1d && !ram[h + 0x20b1] && (int)E32(h + 0x22a8) > 0 && E32(0x15f6a8) == 0; }
/* El video se pidió desde el menú: al terminar se vuelve a la misma página, como en el juego. */
/* La partida elegida en la tarjeta pasa de un nivel a otro, y el juego guarda solo en ella (memcard_Save), como en la PS2. */
#define MC 0x13d390
static s32 mc_quiere[2]; static int mc_hay;
void log_tarjeta_lee(s32 *q) { if (mc_hay) { q[0] = mc_quiere[0]; q[1] = mc_quiere[1]; return; } q[0] = E32(MC + 0x14); q[1] = E32(MC + 0xfc); }
void log_tarjeta_pon(const s32 *q) { mc_quiere[0] = q[0]; mc_quiere[1] = q[1]; mc_hay = 1; }
#define MC_LIBRE ((s32)E32(MC + 0xe4) < 0 && E32(MC + 0xdc) <= 1)
static void mc_aplica(void) { if (!mc_hay || !MC_LIBRE) return; mc_hay = 0; if (!mc_quiere[1] || (u32)mc_quiere[0] > 4) return; E32(MC + 0x14) = mc_quiere[0]; E32(MC + 0xfc) = mc_quiere[1]; E32(MC + 0xc8) = 0; anota("tarjeta: sigue en la partida %d", (int)mc_quiere[0]); }
static int mc_termina(void) { int n = 0; mc_empieza(); while (n < 600 && !MC_LIBRE) juego(0x24c308, 0, 0), n++; mc_aplica(); return n; }
void log_tarjeta(void) { mc_empieza(); if (!MC_LIBRE) juego(0x24c308, 0, 0); mc_aplica(); }      /* un paso de la tarjeta mientras se juega */
void log_autoguarda(int nivel)
{
    u32 t0 = sceKernelGetSystemTimeLow(); mc_termina(); if (!E32(MC + 0xfc)) return;
    juego(0x24e468, 0, nivel); int n = mc_termina(); anota("tarjeta: guardado automatico en la partida %d, %d pasos, %u ms, error %d", (int)E32(MC + 0x14), n, (unsigned)(sceKernelGetSystemTimeLow() - t0) / 1000, (int)E32(MC + 0xec));
}
#ifdef PRUEBANAVE
void log_prueba_planetas(void) { for (int i = 1; i < 12; i++) juego(0x261848, i, 0); }      /* unlock_planet */
#endif
/* Abre el planeta al llegar, como InitLevel: con unlock_planet, que lo suma también a la lista del mapa. Antes repara las partidas viejas, donde la marca se ponía sin la lista. */
void log_planetas(int nivel)
{
    u8 *ab = ram + 0x13de48; const u32 li = 0x13d618; int n = 0, m = 0; ab[0] = 0; for (int i = 1; i < 20; i++) m += ab[i] != 0; while (n < 20 && E32(li + n * 4)) n++;
    if (n != m) { anota("lista de planetas: %d de %d, se rehace", n, m); for (int i = 1; i < 20; i++) if (ab[i]) { int k = 0; while (k < n && E32(li + k * 4) != (u32)i) k++; if (k == n && n < 19) E32(li + n++ * 4) = i; } for (int k = n; k < 20; k++) E32(li + k * 4) = 0; }
    if (nivel) juego(0x261848, nivel, 0);
}
void log_titulo(int si) { E32(0x15f6c8) = si; }      /* el juego sabe que está en el título: cambia los avisos de la tarjeta */
int log_menu_pendiente(void) { return E32(0x1ba070 + 0xf0) != 0 && E32(0x15f6a8) == 0; }
/* El juego también abre el menú por su cuenta (al volver de un video): ya está abierto y solo falta atenderlo. */
int log_modo(void) { return E32(0x15f6a8); }
/* Los avisos que el juego abre solo mientras se juega (el icono de guardar al llegar a Novalis, salir de una carrera o de la nave): el planeta sigue a la vista, quieto, y el cuadro se dibuja encima. */
int log_aviso;
int log_aviso_paso(void)
{
    if (!log_aviso) { log_aviso = 1; anota("aviso %d del juego", (int)E32(0x193400)); mc_empieza(); }
    log_en_menu = 1; E32(0x15f4f8)++; juego(0x202e48, 0, 0); juego(0x24c308, 0, 0); mc_aplica(); juego(0x24b638, 0, 0); tx_mira(); log_en_menu = 0;
    if (E32(0x15f6a8) == 4) return 1; log_aviso = 0; anota("aviso cerrado, modo %d", (int)E32(0x15f6a8)); return 0;
}
int log_menu_solo(void) { if (E32(0x15f6a8) != 3) return 0; log_en_menu = 1; log_fondo_falta = !log_fondo_pide; memcpy(cd_antes, ram + 0x1517d0, 16); E32(0x1517d8) = 0; cad_antes = E32(0x161280); E32(0x161280) = log_cadena[0] = E32(0x173f04); anota("el juego abre el menu, modo %d", (int)E32(0x15f6a8)); mc_empieza(); return 1; }
void log_menu_abre(int estado) { log_en_menu = 1; log_fondo_falta = 1; log_fondo_pide = 0; memcpy(cd_antes, ram + 0x1517d0, 16); E32(0x1517d8) = 0; cad_antes = E32(0x161280); E32(0x161280) = log_cadena[0] = E32(0x173f04); anota("abre el menu %d", estado); mc_empieza(); juego(0x277030, estado, 0); }
/* Un paso; devuelve 0 cuando el menú se cerró. Modo 3: menú; modo 4: un aviso encima (tarjeta, preguntas). Después de cada paso trabaja la tarjeta, como en el bucle del juego. */
int log_menu_paso(void)
{
#ifdef VUELCA      /* prueba: copia de la memoria del juego en el paso VUELCA del menú */
    { static int n; if (++n == VUELCA) { char z[256]; snprintf(z, sizeof z, "%sram.bin", dir); int f = sceIoOpen(z, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777); for (u32 a = 0; a < RAM; a += 0x40000) sceIoWrite(f, ram + a, 0x40000); sceIoClose(f); } }
#endif
    E32(0x15f4f8)++; u32 mo = E32(0x15f6a8); juego(mo == 4 ? 0x202e48 : 0x277a88, 0, 0); u32 md = E32(0x15f6a8); if (md != mo) { anota("menu: modo %d a %d", (int)mo, (int)md); E32(0x15f6ac) = 0; } else E32(0x15f6ac)++;
    juego(0x24c308, 0, 0); mc_aplica(); juego(0x24b638, 0, 0); tx_mira();
 if (E32(0x15f6bc) && (int)E32(0x15f6a4) < 0) { E32(0x15f6bc) = 0; E32(0x15f6a4) = 0; anota("sale al titulo"); log_viaje_a = 199; } md = E32(0x15f6a8); if (esc_f == 0x290030 && md == 3) md = E32(0x15f6a8) = 0;      /* mismo planeta: el menú se cierra y sigue el aterrizaje */
    if (log_viaje_a < 0 && (md == 3 || md == 4)) return 1;
    log_en_menu = 0; E32(0x1517d8) = cd_antes[2]; E32(0x161280) = cad_antes; anota("cierra el menu, modo %d, pide %d, %d punteros por arreglar", (int)md, (int)E32(0x1ba07c), arregla_huesos(ram + E32(0x173f10), 0x30000)); return 0;
}
/* La tienda original (modo 5): update_vendor_menu y draw_vendor_screen. Mientras se abre o se cierra, el juego dibuja el planeta entero: ahí se avisa y lo hace el dibujante propio. */
#define TIENDA 0x1ca7c0
#ifdef VETI
#define TI(...) { static int z_; if (z_++ < 400) { void reg_vacia(void); anota(__VA_ARGS__); reg_vacia(); } }
#else
#define TI(...)
#endif
static int ti_escena, ti_oculta, ti_sale; float log_fundido;
u32 sust_001f8938(void) { ti_escena = 1; return 0; }
u32 sust_0029c070(void) { ti_sale = 1; return 0; }      /* la escena en que Ratchet recibe lo comprado (etapa 3) */
int log_tienda_abierta(void) { return E32(0x15f6a8) == 5; }
void log_tienda_abre(void) { log_en_menu = 1; ti_oculta = ti_sale = 0; log_fondo_pide = 0; memcpy(cd_antes, ram + 0x1517d0, 16); E32(0x1517d8) = 0; cad_antes = E32(0x161280); E32(0x161280) = log_cadena[0] = E32(0x173f04); anota("tienda: abre, %d filas, portatil %d", (int)E32(TIENDA + 0x210), (int)E32(TIENDA + 0x40)); }
void log_prueba_tienda(int abre) { u32 v_ = 0; for (u32 m = E32(0x160098); m < E32(0x1600a0) && ram[m + 0x20] != 255; m += 0x100) if (*(s16 *)(ram + m + 0xa6) == 11 && ram[m + 0x20] < 128) { v_ = m; if (!abre) break; } E32(0x15ee98) = 9000; for (u32 m = E32(0x160098); m < E32(0x1600a0) && ram[m + 0x20] != 255; m += 0x100) if (*(s16 *)(ram + m + 0xa6) == 11) anota("  tienda en %06x, estado %d, %d %d %d", (unsigned)m, ram[m + 0x20], (int)EF(m + 0x10), (int)EF(m + 0x14), (int)EF(m + 0x18)); anota("prueba: tienda %06x", (unsigned)v_); if (v_ && abre) juego(0x29ba20, v_, 0); else if (v_) { float *h = &EF(HEROE); u32 hm = E32(0x13f450 + 0x2080); anota("prueba: heroe %.1f %.1f %.1f, moby %.1f", h[0], h[1], h[2], EF(hm + 0x10)); for (int i = 0; i < 3; i++) h[i] = EF(hm + 0x10 + i * 4) = EF(v_ + 0x10 + i * 4) + (i == 0 ? 2.f : i == 2 ? .5f : 0); } }
int log_tienda_paso(void)
{
    if (ti_oculta == 1 || (E32(TIENDA) == 1 && !E32(TIENDA + 8))) return 1;      /* el dibujo prepara la memoria de la pantalla: hasta entonces no se avanza, aunque toquen dos pasos por imagen */
    E32(0x15f4f8)++; E32(0x15f6bc) = 0; int st = E32(TIENDA);
#ifdef VECAM
    { static int z_; if (z_++ % 60 == 0) { u32 m_ = E32(TIENDA + 0x1c); if (z_ < 1200) anota("tienda t %d: orbe %06x anim %d %d cuadro %.2f vel %.2f | %08x %08x %08x %08x %08x %08x %08x %08x %08x", (int)E32(TIENDA + 4), (unsigned)m_, ram[m_ + 0x56], ram[m_ + 0x51], EF(m_ + 0x50), EF(m_ + 0x54), (unsigned)E32(TIENDA + 8), (unsigned)E32(TIENDA + 0xc), (unsigned)E32(TIENDA + 0x10), (unsigned)E32(TIENDA + 0x14), (unsigned)E32(TIENDA + 0x18), (unsigned)E32(TIENDA + 0x20), (unsigned)E32(TIENDA + 0x24), (unsigned)E32(TIENDA + 0x28), (unsigned)E32(TIENDA + 0x2c)); } }
#endif
 TI("ti: paso, etapa %d, listo %d, quiere %d, tiempo %d", st, (int)E32(TIENDA + 8), (int)E32(TIENDA + 12), (int)E32(TIENDA + 4)) juego(0x29d988, 0, 0); TI("ti: paso hecho") if ((int)E32(TIENDA) != st) anota("tienda: etapa %d a %d", st, (int)E32(TIENDA));
#ifdef PRUEBACOMPRA      /* prueba: compra ese objeto a los 250 pasos */
    { static int n; if (++n == 250) { E32(TIENDA + 0x48) = PRUEBACOMPRA; ti_sale = 1; } }
#endif
    if (ti_sale) { ti_sale = 0; anota("tienda: compra el objeto %d", (int)E32(TIENDA + 0x48)); log_escena = 1; log_en_menu = 0; juego(0x29c070, 0, 0); log_en_menu = 1;
        for (u32 k = 12, b = E32(0x173f10), n = 0; k < 0x30000; k += 16) { u32 *p = &E32(b + k); if (*p >= 0x70000000 && *p < 0x70004000 && !(*p & 63)) *p = *p - 0x70000000 + RAM, n++; if (k + 16 >= 0x30000) anota("tienda: %d punteros del objeto", (int)n); }      /* el objeto ya estaba abierto para mostrarlo en la tienda, sin arreglar */
        log_escena = 0; anota("tienda: escena de %d cuadros, %d actores, etapa %d", *(s16 *)(ram + 0x16c960 + 0x40), *(s16 *)(ram + 0x16c960 + 0x44), (int)E32(TIENDA)); }
    
#ifdef VESUB
    { static int z_; u32 k = E32(TIENDA + 0x24); if (k && E32(0x161248) && z_++ % 30 == 0) { u32 pc = E32(k + 0x24); anota("tendero: estado %d, seq %06x %06x, mezcla %.2f, cuadro %d, clase %06x, hz %d, archivo %06x", ram[k + 0x20], (unsigned)E32(k + 0x68), (unsigned)E32(k + 0x6c), EF(k + 0x54), ram[k + 0x51], (unsigned)pc, ram[pc + 0xc], (unsigned)E32(TIENDA + 0x18));
        for (int q = 0; q < 12; q++) { u32 x_ = E32(pc + 0x48 + q * 4) & 0x1ffffff; anota("  anim %d: %06x %08x %08x", q, (unsigned)x_, (unsigned)E32(x_ + 16), (unsigned)E32(x_ + 28)); } } }
#endif
    float g = EF(0x15f4fc); log_fundido = g < 0 ? 0 : g > 1 ? 1 : g; if (E32(0x15f6a8) == 5) return 1;
    log_en_menu = 0; log_fundido = 0; E32(0x15f6bc) = 0; E32(0x1517d8) = cd_antes[2]; E32(0x161280) = cad_antes; anota("tienda: cierra, %d punteros por arreglar", arregla_huesos(ram + E32(0x173f10), 0x30000)); return 0;
}
/* 1 si hay que dibujar el planeta, 0 si la tienda ya tiene su propia imagen */
int log_tienda_dibuja(void)
{
    if (E32(TIENDA) == 3) { log_en_menu = 0; log_hud[0] = log_hud[1] = 0; return 1; }      /* recibe lo comprado: es el planeta, con la cámara de la escena */
    u32 m = E32(TIENDA + 0x1c); if (E32(TIENDA + 8) == 0 && E32(TIENDA + 0xc) && !ti_oculta) { ti_oculta = 1; EU16(m + 0x34) |= 1; log_hud[0] = log_hud[1] = 0; return 1; }      /* una imagen sin la tienda, que queda de fondo */
    ti_escena = 0; E32(0x15f6bc) = 0; TI("ti: dibuja") juego(0x2a1540, 0, 0); TI("ti: dibujado, escena %d", ti_escena) log_cadena[1] = E32(0x161280); if (ti_oculta == 1) { ti_oculta = 2; return 0; } if (ti_escena) { log_en_menu = 0; log_hud_arma(); log_en_menu = 1; E32(0x161280) = log_cadena[0]; } return ti_escena;
}
void log_menu_dibuja(void) { int av = E32(0x15f6a8) == 4; juego(0x2781d8, av, 0); if (av) juego(0x2018e0, 0, 0); log_cadena[1] = E32(0x161280); }
/* El marcador del juego: una vez por imagen, después de los pasos. Entre 1f93e0 y 1f94f8, como en su propio cuadro. */
u32 log_hud[2];
static u32 velo_fix = 0x80;
static void juego_registro(u32 cual_, u32 val_) { u32 *q = (u32 *)(ram + E32(0x161280)); q[0] = 0x10000002; q[1] = q[2] = 0; q[3] = 0x50000002; q[4] = 0x8001; q[5] = 0x10000000; q[6] = 0xE; q[7] = 0; q[8] = val_; q[9] = velo_fix; q[10] = cual_; q[11] = 0; E32(0x161280) += 48; }      /* un registro del GS, como 0x2a1e38 */
#ifndef VEAGUA
#define VEAGUA      /* prueba: -DVEAGUA="||1" pinta siempre el tinte de bajo el agua */
#endif
static void velo_ps2(u32 c) { arg_ps2[0] = c >> 16 & 255; arg_ps2[1] = c >> 24; juego(0x1fa3d0, c & 255, c >> 8 & 255); arg_ps2[0] = arg_ps2[1] = 0; }
void log_hud_arma(void)
{
    
#ifdef PIDEAYUDA      /* prueba: pide un mensaje de ayuda a la imagen 100 */
    { static int n; if (++n == 100) { E32(0x179510 + 0x30) = 1; juego(0x203f20, PIDEAYUDA, 80); anota("ayuda: pide %d, estado %d", (int)E32(0x179510 + 0x24), (int)E32(0x179510)); } }
#endif
    u32 an = E32(0x161280); log_en_menu = 1; E32(0x161280) = log_hud[0] = E32(0x173f04); juego(0x1f93e0, 0, 0); { u32 *q = (u32 *)(ram + E32(0x161280)); q[0] = 0x30000003; q[1] = 0x1c2870; q[2] = 0; q[3] = 0x50000003; E32(0x161280) += 16; }      /* registros del GS de siempre (vu1_gs_regs_alt) */
    /* lo que el cuadro de la PS2 (0x1f8940) pone delante del mundo y detrás del marcador: destello de lente (suma) y miras de las armas */
    { u8 vis[80]; memcpy(vis, ram + 0x16cdc0, 80); juego(0x1f71c8, 0, 0); memcpy(ram + 0x16cdc0, vis, 80);      /* la matriz con la que el juego lleva un punto del mundo a la pantalla (0x166dc0) */
      /* destello del disparo cargado de Clank gigante y del centinela de Quartu (0x1fa2f8): color y mezcla */
#ifdef VEDESTELLO      /* prueba: color del destello */
      E32(0x15f430 + 4) = VEDESTELLO; E32(0x15f430 + 8) = 0x48; E32(0x15f430 + 12) = 0;
#endif
      if (E32(0x15f430 + 4) >> 24) { if (E32(0x15f430 + 8) | E32(0x15f430 + 12)) { velo_fix = E32(0x15f430 + 12) & 255; juego_registro(66, E32(0x15f430 + 8) & 255); velo_fix = 0x80; } velo_ps2(E32(0x15f430 + 4)); juego_registro(66, 0x44); }
      log_hud_corte[2] = E32(0x161280); juego_registro(66, 0x48); juego(0x1edc00, 0, 0); juego_registro(66, 0x44);
#ifdef VEMIRA      /* prueba: qué miras pide el juego */
      { static int v; vm_hud++; int c_ = E32(0x169200); if (c_ && v++ % 15 == 0) { u32 q_ = 0x169140; anota("[mira] %d: textura %d, color %08x, tamano %.2f, clase %d, en el mundo %d (%.1f %.1f %.1f)", c_, (int)E32(q_ + 24), (unsigned)E32(q_ + 20), EF(q_ + 16), *(s16 *)(ram + E32(q_ + 32) + 0xa6), EU16(q_ + 36), EF(q_), EF(q_ + 4), EF(q_ + 8));  } if (E32(0x167140 + 4) == 1 && EF(0x167140 + 8) > 0) { static int z; if (z++ < 5) anota("[mira] destello de lente"); } }
#endif
#ifdef VEMARCA      /* prueba: una marca verde sobre cada uno de los tres objetos más cercanos de esa clase */
      { u32 q_ = 0x169140, n_ = 0; for (u32 m = E32(0x160098); m < E32(0x1600a0) && ram[m + 0x20] != 255 && n_ < 1; m += 256) if (*(s16 *)(ram + m + 0xa6) == VEMARCA && ram[m + 0x20] < 0x80 && hypotf(EF(m + 0x10) - EF(HEROE), EF(m + 0x14) - EF(HEROE + 4)) < 25) { u32 k = q_ + n_++ * 48; memcpy(ram + k, ram + m + 0x10, 16); EF(k + 16) = .7f; E32(k + 20) = 0xFF0FFF0F; E32(k + 24) = 35; EF(k + 28) = 0; E32(k + 32) = m; EU16(k + 36) = 1; EU16(k + 38) = 0; EF(k + 40) = 1.5707963f; E32(k + 44) = 2; } E32(q_ + 192) = n_; log_marca_n = n_ == 1; }
#endif
      if (E32(0x169200)) juego(0x1ee3c0, 0, 0); } log_hud_corte[0] = E32(0x161280);
    juego(0x23b8e0, 0, 0); juego(0x204dc8, 0, 0); juego(0x1f9f58, 0, 0); if (E32(0x15f6a8) == 2 && E32(0x15ef40)) juego(0x1f9da0, 0, 0); juego(0x1f94f8, 0, 0); if (log_aviso) juego(0x2018e0, 0, 0); log_hud_corte[1] = E32(0x161280);
    /* y los colores sobre toda la imagen: el azul de estar bajo el agua, el fundido a blanco y los velos. El fundido a negro lo pone dib_arma */
    juego_registro(66, 0x44); if (E32(0x167114) VEAGUA) velo_ps2(E32(0x1612c0)); { float b = EF(0x15f500); if (b > 0) velo_ps2((u32)((b > 1 ? 1 : b) * 128) << 24 | 0xFFFFFF); } if (E32(0x15f40c) && E32(0x15f410)) juego(0x1fa178, 0, 0);
    log_hud[1] = E32(0x161280); E32(0x161280) = an; log_en_menu = 0;
#ifdef VEHUD
    { static int n; if (++n % 40 == 0) { char z[200]; int l = 0; for (int i = 0; i < 13; i++) l += snprintf(z + l, sizeof z - l, " %x/%d/%d", (int)E32(0x17dd50 + i * 0x90), (int)E32(0x17dd50 + i * 0x90 + 0x6c), (int)E32(0x17dd50 + i * 0x90 + 0x7c)); u32 *q = &E32(0x17dd50 + 0x90); anota("vida: dibuja %x x %d y %d w %d h %d id %x valor %x max %d meta %d fades %08x dato %x modo %d estado %d", (int)q[6], (int)q[20], (int)q[21], (int)q[22], (int)q[23], (int)q[25], (int)q[3], (int)q[2], (int)q[30], (unsigned)q[28], (int)q[32], (int)E32(0x13f450 + 0x22a8), (int)E32(0x15f8d0)); anota("hud %d: %06x a %06x ayuda %d, salta %d barra %d%s", n, (unsigned)log_hud[0], (unsigned)log_hud[1], (int)E32(0x179510), (int)E32(0x17e608), (int)E32(0x15f504), z); } }
#endif

}
void log_menu_listo(void) { E32(0x161280) = log_cadena[0]; }
#endif
/* Los planetas abiertos no se pierden al morir, como en la PS2: el punto de control puede ser de antes de abrirlos */
void log_vuelve(void) { u8 ab[20]; memcpy(ab, ram + 0x13de48, 20); copia_punto(0);
#ifdef MENU
    for (int i = 1; i < 19; i++) if (ab[i] && !ram[0x13de48 + i]) { juego(0x261848, i, 0); anota("el planeta %d sigue abierto", i); }
#endif
#ifdef MENU
    esc_f = 0; log_escena = 0;
#endif
    tx_pone(0); modelos_punto(); E32(0x13f450 + 0x22a8) = E32(0x15eea0); }
/* Una vez por paso. Guarda al pasar por cada lugar, parado en el suelo y con vida. Devuelve 1 si acaba de guardar. */
int log_punto_pide;      /* se consiguió un arma o aparato: guardar apenas esté parado, para no perderlo al morir */
int log_punto_control(int primero)
{
    static const float L[][3] = { { 167.5f, 133.5f, 29 }, { 148.5f, 159.5f, 34.2f }, { 124.5f, 168.5f, 30.5f }, { 110.5f, 197.5f, 34.5f }, { 108.5f, 218.5f, 35.2f }, { 102.5f, 254.5f, 33.5f }, { 98.5f, 278.5f, 33.5f }, { 117.5f, 283.5f, 33.8f }, { 141.5f, 280.5f, 31.5f } };
    static float za; static int quieto; float x = EF(HEROE), y = EF(HEROE + 4), z = EF(HEROE + 8); if (primero) { cual = 0; copia_punto(1); return 0; }
    if (fabsf(z - za) < .05f) quieto++; else quieto = 0; za = z; if (quieto < 8 || (int)E32(0x13f450 + 0x22a8) <= 0) return 0;
#ifndef SINMUERTE      /* prueba: la falla de la 0.1.3 */
    { u32 e = E32(0x13f450 + 0x2084); if (e == 0x3D || e == 0x6A || e == 0x77 || e >= 0x7B && e <= 0x80 || e == 0x82) return 0; }      /* muriendo: al caer al vacío se queda quieto con vida y revivir ahí no terminaba nunca */
#endif
    if (log_punto_pide && E32(0x15f6a8) == 0) { log_punto_pide = 0; copia_punto(1); anota("punto de control por lo conseguido"); return 2; }
#ifdef PUNTOS_SOLOS
    { static float px, py, pz; static int vida, calma; int v = E32(0x13f450 + 0x22a8); if (v < vida) calma = 0; else calma++; vida = v; if (calma < 150 || quieto < 8 || hypotf(hypotf(x - px, y - py), z - pz) < 25) return 0;
      px = x; py = y; pz = z; cual++; copia_punto(1); anota("punto de control %d en %.1f %.1f %.1f", cual, x, y, z); return 1; }
#endif
    for (int i = sizeof L / 12 - 1; i >= cual; i--) if (hypotf(x - L[i][0], y - L[i][1]) < 7 && fabsf(z - L[i][2]) < 2.5f) { cual = i + 1; copia_punto(1); anota("punto de control %d", cual); return 1; }
    return 0;
}
#ifdef PULSA
void log_estado(const char *n, int f)
{
    u32 m = E32(0x160098), fin = E32(0x16009c), g = 0; for (; m < fin; m += 0x100) if (*(s16 *)(ram + m + 0xa6) == 0 && ram[m + 0x20] < 0x80) { g = m; break; }
    anota("[%s] %2d: mando %04x | heroe %.2f %.2f %.2f | moby %06x cuadro %06x anim %08x %08x | cam %.2f %.2f", n, f, E32(MANDO + 0x1a0), EF(HEROE), EF(HEROE + 4), EF(HEROE + 8), g, g ? E32(g + 0x68) : 0, g ? E32(g + 0x50) : 0, g ? E32(g + 0x54) : 0, EF(0x166ec0), EF(0x166ec4));
}
#endif
#ifdef CAZA
/* Robot de prueba: va hacia la caja, el tornillo o el enemigo más cercano, lo golpea y sigue por la ruta hasta Clank. */
#define E16(a) (*(s16 *)(ram + (a)))
static int caza_ruta = -1; static u32 caza_pon = 3; void log_reini(void) { caza_pon = 0; }
void log_caza(float *x, float *y, u32 *b)
{
    static u32 n, vivo, atasco, malo[64], nm, ob, t0; static float ax, ay; static int cajas = -1, robs; n++; vivo++; if (!caza_pon) vivo = 1, caza_pon = 3; float hx = EF(HEROE), hy = EF(HEROE + 4), hz = EF(HEROE + 8), dm = CAZA, tx = 0, ty = 0; u32 tm = 0; int que = 0, c5 = 0, r14 = 0;
    static const float R[][3] = {
#include "../junto/camino.h"
    }; int nr = sizeof R / 12;
#ifndef TRAMO
#define TRAMO 0
#endif
    if (caza_ruta < 0) caza_ruta = TRAMO;
#define ruta caza_ruta
    
#ifdef JUNTO
    if (vivo == 3 && n > 3) { float me = 1e9f; for (int i = 0; i < nr; i++) { float d = hypotf(R[i][0] - hx, R[i][1] - hy); if (d < me) me = d, ruta = i; } }
    if (n == 3 && ruta) {
#else
    if (vivo == 3 && ruta) {
#endif
        if (n > 3 && ruta < nr - 1) ruta++;      /* murió: sigue un poco más allá */
        for (u32 q = 0; q < 2; q++) { u32 a = q ? E32(0x13f450 + 0x2080) + 0x10 : HEROE; EF(a) = R[ruta][0]; EF(a + 4) = R[ruta][1]; EF(a + 8) = R[ruta][2] + .6f; } hx = R[ruta][0]; hy = R[ruta][1]; hz = R[ruta][2]; }
    for (u32 m = E32(0x160098); m < E32(0x1600a0); m += 0x100) { u8 st = ram[m + 0x20]; if (st == 255) break; if (st >= 0x80) continue; int c = E16(m + 0xa6); if (c == 500) c5++; if (c == 1440) r14++; if (c != 500 && c != 501 && c != 511 && c != 1440) continue;
#ifdef SOLO511
        if (c != 511) continue; if (vivo % 250 == 60 && !tm) { u32 z = E32(0x13f450 + 0x2080) + 0x10; EF(HEROE) = EF(z) = EF(m + 0x10) + 1; EF(HEROE + 4) = EF(z + 4) = EF(m + 0x14); EF(HEROE + 8) = EF(z + 8) = EF(m + 0x18) + 1; for (int i = 1; i < 37; i++) if ((int)E32(0x13d530 + i * 4) > 1) E32(0x13d530 + i * 4) = 1; anota("municion en %.1f %.1f %.1f", EF(m + 0x10), EF(m + 0x14), EF(m + 0x18)); return; }
#endif
        float dx = EF(m + 0x10) - hx, dy = EF(m + 0x14) - hy, dz = EF(m + 0x18) - hz, d = sqrtf(dx * dx + dy * dy); if (fabsf(dz) > 4) continue; int ma = 0; for (u32 k = 0; k < nm; k++) ma |= malo[k] == m; if (ma) continue; if (d < dm) { dm = d; tx = EF(m + 0x10); ty = EF(m + 0x14); que = c; tm = m; } }
    if (tm != ob) { ob = tm; t0 = n; } else if (tm && (n - t0 > 250 || (dm < 1 && EF(tm + 0x18) < hz - .8f)) && nm < 64) malo[nm++] = tm;      /* no llega o está parado encima: lo deja */
    if (cajas >= 0 && (c5 != cajas || r14 != robs)) anota("[caza] %u: cajas %d, robots %d, vida %d, heroe %.1f %.1f %.1f", (unsigned)n, c5, r14, (int)E32(0x13f450 + 0x22a8), hx, hy, hz); cajas = c5; robs = r14;
    while (ruta < nr && hypotf(R[ruta][0] - hx, R[ruta][1] - hy) < 3) { anota("[caza] %u: punto %d de %d, vida %d", (unsigned)n, ruta + 1, nr, (int)E32(0x13f450 + 0x22a8)); ruta++; }
    if (!que) { int q = ruta < nr ? ruta : nr - 1; tx = R[q][0]; ty = R[q][1]; dm = 99; }
    float vx = tx - hx, vy = ty - hy, l = sqrtf(vx * vx + vy * vy) + .001f, f0 = EF(0x1670d0), f1 = EF(0x1670d4), fl = sqrtf(f0 * f0 + f1 * f1) + .001f; f0 /= fl; f1 /= fl; vx /= l; vy /= l;
    *y = -(vx * f0 + vy * f1); *x = vx * f1 - vy * f0; *b = 0; if (dm < 1.8f) { if (n % 24 < 4) *b = 0x80; if (dm < 1) *x *= .3f, *y *= .3f; }
    if (n % 100 == 0) { if (hypotf(hx - ax, hy - ay) < 1) atasco++; else atasco = 0; ax = hx; ay = hy; } if (atasco && (n % 50 < 10 || (n % 50 > 17 && n % 50 < 24))) *b |= 0x40; if (atasco && n % 100 < 30 + 15 * (atasco % 5)) { float q = atasco & 1 ? 1 : -1, w = *x; *x = -*y * q; *y = w * q; if (dm > 50) *b &= ~0x40; }      /* rodea el obstáculo */
#undef ruta
    if (n % 500 == 0) anota("[caza] %u: heroe %.1f %.1f %.1f, busca %d a %.1f, vida %d", (unsigned)n, hx, hy, hz, que, dm, (int)E32(0x13f450 + 0x22a8));
}
#endif
#ifdef CHARLA
void log_charla(int clase, u32 *b)
{
    static u32 n; n++; if (n < 200) return; u32 m = E32(0x160098); for (int i = 0; i < 1500 && ram[m + 0x20] != 0xff && *(s16 *)(ram + m + 0xa6) != clase; i++) m += 0x100;
    if (*(s16 *)(ram + m + 0xa6) != clase) { if (n % 500 == 0) anota("[charla] no hay clase %d: base %x, se queda en %x", clase, (unsigned)E32(0x160098), (unsigned)m); return; }
    u32 v = E32(m + 0x78), md = E32(0x15f6a8); if (n == 200) E32(0x15ee98) = 9000;
    if (md == 0) { float a = EF(m + 0x48), p[3] = { EF(m + 0x10) + cosf(a) * 1.5f, EF(m + 0x14) + sinf(a) * 1.5f, EF(m + 0x18) + .1f }; u32 hm = E32(0x13f450 + 0x2080);
        if (n % 100 == 0) for (int i = 0; i < 3; i++) EF(HEROE + i * 4) = EF(hm + 0x10 + i * 4) = p[i]; EF(HEROE + 0x18) = a > 0 ? a - 3.14159f : a + 3.14159f; *b = n % 50 < 3 ? 0x10 : 0; }
    static u32 va; u32 q = ram[m + 0x20] | (EU16(v + 0x36) & 255) << 8 | md << 16; char t[24]; for (int i = 0; i < 19; i++) t[i] = '0' + ram[0x13de48 + i]; t[19] = 0; static char ta[24];
    if (q != va || strcmp(t, ta)) { va = q; strcpy(ta, t); anota("[charla] %u: personaje estado %d, paso %d, ultimo %d, modo %d, tornillos %d, planetas %s", (unsigned)n, ram[m + 0x20], *(s16 *)(ram + v + 0x36), *(s16 *)(ram + v + 4), (int)md, (int)E32(0x15ee98), t); }
}
#endif
#ifdef BOTS
#include "bot.h"
#endif
#ifdef HISTORIA
#include "historia.h"
#endif
#ifdef CARRERA
#include "carrera.h"
#endif
#ifdef ARMAS
#include "armas.h"
#endif
#ifdef NANO
#include "trucos.h"
#endif
#ifdef VEGIROS      /* la matriz de un hueso según el juego (get_moby_joint_matrices), para compararla con la del dibujo */
void log_hueso(u32 m, int j, float *o) { static int z; z++; if (z < 3) { anota("[giros] pide %06x hueso %d", (unsigned)m, j); reg_vacia(); } static u8 g[128]; const u32 L = 0x110100; memcpy(g, ram + L, 128); E32(L) = j; arg_ps2[0] = L; arg_ps2[1] = L + 64; u32 an = E32(0x161280); juego(0x254fd8, m, 1); E32(0x161280) = an; arg_ps2[0] = arg_ps2[1] = 0; memcpy(o, ram + L + 64, 64); memcpy(ram + L, g, 128); if (z < 3) { anota("[giros] listo"); reg_vacia(); } }
#endif
/* Volver a un planeta: ver regreso.h. `mem` es memoria prestada de `tam` bytes. */
#define REG_BASE E32(0x160098)
#define REG_LLAMA(f, a, b) juego(f, a, b)
#define REG_AVANZA 0x2514b8
#define REG_PONE 0x251e30
#define REG_BORRA 0x24fba0
#define REG_ANOTA anota
#include "regreso.h"
void log_regresa(u8 *mem, u32 tam)
{
    char q[256]; snprintf(q, sizeof q, "%sregreso.bin", dir); SceUID f = sceIoOpen(q, PSP_O_RDONLY, 0); if (f < 0) { anota("falta regreso.bin"); return; } int n = sceIoLseek32(f, 0, PSP_SEEK_END); sceIoLseek32(f, 0, PSP_SEEK_SET);
    if (n < 64 || n + 32768 > (int)tam || sceIoRead(f, mem, n) != n) { anota("regreso.bin: no se pudo leer (%d de %u)", n, (unsigned)tam); sceIoClose(f); return; } sceIoClose(f);
    u32 t = sceKernelGetSystemTimeLow(); regresa(mem, (short *)(mem + (n + 63 & ~63)), NIVEL); anota("regreso: %.0f ms, %u bytes del final de la memoria", (sceKernelGetSystemTimeLow() - t) / 1000.f, (unsigned)reg_final);
}
