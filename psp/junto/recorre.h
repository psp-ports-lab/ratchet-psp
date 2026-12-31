/* Recorrido de prueba (-DRECORRE): lleva a Ratchet solo por varios puntos del planeta, gira la cámara, golpea y mide. Usa los datos de la carpeta RATCHET y
 * escribe únicamente en la suya (RATCHETREC): partidas y ajustes no se tocan. Lo lanza recorre/main.c, planeta por planeta. */
#define REC_PUNTOS 12
#define REC_ASIENTA 40
#ifndef REC_TOPE
#define REC_TOPE 300u      /* segundos por planeta */
#endif
#define REC_MIDE 200      /* pasos: 4 segundos */
static struct { int fase, t, i, n, ok, foto, cayo, midiendo, nd; float p[REC_PUNTOS][3], suma, mejorp, peorp; u32 im, pasos, dt, peor, lo, cpu, ge, ult; u32 tim, tdt, tpeor; } rec;
extern volatile u32 log_atasco[];      /* 0 encendido, 1 cuántas, 2 cuántas caben, 3 en adelante direcciones: una cada 2 ms (psp/caja) */
static volatile u32 rec_late, rec_ini, rec_listo;
static void rec_anota(const char *nombre, const char *fmt, ...) { char p[256], t[256]; va_list a; va_start(a, fmt); int n = vsnprintf(t, sizeof t - 1, fmt, a); va_end(a); if (n > (int)sizeof t - 2) n = sizeof t - 2; t[n++] = '\n'; snprintf(p, sizeof p, "%s../%s", reg_dir, nombre); SceUID f = sceIoOpen(p, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777); if (f >= 0) { sceIoWrite(f, t, n); sceIoClose(f); } }
void rec_sale(const char *por)      /* vuelve al lanzador; también la llama la pantalla de caída */
{
    static volatile int ya; if (ya) for (;;) sceKernelDelayThread(1000000); ya = 1; float m = rec.tdt ? rec.tim * 1e6f / rec.tdt : 0, peor = rec.peorp;
    rec_anota("informe.txt", "nivel %d: %s, %d puntos medidos, media %.1f", NIVEL, por, rec.ok, m); rec_anota("resumen.txt", "%2d %-13s %4.1f FPS, peor punto %4.1f  %s", NIVEL, NOMN[NIVEL], m, peor, por);
    extern u32 log_redondeos(u32 *); u32 q[8], n = log_redondeos(q); rec_anota("informe.txt", "accesos redondeados %u, los últimos en %08x %08x %08x %08x %08x %08x %08x %08x", (unsigned)n, (unsigned)q[0], (unsigned)q[1], (unsigned)q[2], (unsigned)q[3], (unsigned)q[4], (unsigned)q[5], (unsigned)q[6], (unsigned)q[7]);
    if (!strcmp(por, "COLGADO")) {      /* dónde está el procesador durante medio segundo y qué espera cada hilo */
        log_atasco[1] = 0; log_atasco[2] = 256; log_atasco[0] = 1; sceKernelDelayThread(520000); log_atasco[0] = 0; for (u32 i = 0; i < log_atasco[1]; i += 8) { const volatile u32 *a = log_atasco + 3 + i; rec_anota("informe.txt", "  en %08x %08x %08x %08x %08x %08x %08x %08x", a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]); }
        SceUID id[32]; int c = 0; sceKernelGetThreadmanIdList(SCE_KERNEL_TMID_Thread, id, 32, &c); for (int i = 0; i < c && i < 32; i++) { SceKernelThreadInfo t; memset(&t, 0, sizeof t); t.size = sizeof t; if (sceKernelReferThreadStatus(id[i], &t) >= 0) rec_anota("informe.txt", "  hilo %s: estado %x, prioridad %d, espera %d de %08x", t.name, t.status, t.currentPriority, t.waitType, (unsigned)t.waitId); }
    }
    snd_me_halt(); sceKernelDelayThread(300000); lanza(0, 0, 0, 0, 0); for (;;) sceKernelDelayThread(1000000);
}
static int rec_vigila(SceSize n, void *a)      /* si deja de dibujar 30 s, tarda más de 150 s en cargar o pasa de 5 minutos, sigue con otro planeta */
{
    for (;;) { sceKernelDelayThread(1000000); u32 h = us(); if (rec_listo ? h - rec_late > 30000000u : h - rec_ini > 150000000u) rec_sale("COLGADO"); if (h - rec_ini > REC_TOPE * 1000000u) rec_sale("sin tiempo"); }
}
static void rec_empieza(void) { rec_ini = rec_late = us(); rec.peorp = 999; sceKernelStartThread(sceKernelCreateThread("vigila", rec_vigila, 0x10, 0x2000, PSP_THREAD_ATTR_USER, 0), 0, 0); rec_anota("informe.txt", "== nivel %d %s", NIVEL, NOMN[NIVEL]); }
/* Botones: salta la escena de llegada con Start y cierra los avisos del juego con X o círculo */
static void rec_botones(SceCtrlData *p, int menu, int k)
{
    static u32 c; c++; rec_late = us(); rec_listo = 1; if (c % 50 == 0) scePowerTick(0); p->Buttons = 0; p->Lx = p->Ly = 128; log_video = log_viaje = 0;
    if (menu) { if (c % 20 < 3) p->Buttons = c / 200 & 1 ? PSP_CTRL_CROSS : PSP_CTRL_CIRCLE; } else if ((log_modo() == 2 || log_modo() == 6) && c % 20 < 3) p->Buttons = PSP_CTRL_START;
    if (rec.foto) { char q[256]; snprintf(q, sizeof q, "%s../fotos/n%02d_p%02d", reg_dir, NIVEL, rec.foto - 1); rec.foto = 0; dib_espera(); dib_foto(q, k ^ 1); }
}
/* Los puntos: cajas repartidas por el planeta (están sobre el piso y donde se juega), cada una lo más lejos posible de las ya elegidas */
static void rec_elige(void)
{
    static float c[600][3]; int n = 0; const float *h = log_heroe(); memcpy(rec.p[0], h, 12); rec.n = 1;
    for (int v = 0; v < 2 && (!v || n < REC_PUNTOS); v++) for (u32 m = E_(0x160098); m < E_(0x1600a0) && log_ram[m + 0x20] != 255 && n < 600; m += 0x100) { if (log_ram[m + 0x20] >= 0x80) continue; int cl = *(s16 *)(log_ram + m + 0xa6), caja = cl == 500 || cl == 501 || cl == 511; if (caja == v || cl < 1 || (v && !E_(m + 0x24))) continue; const float *q = (float *)(log_ram + m + 0x10); if (q[2] < 2) continue; memcpy(c[n++], q, 12); }
    while (rec.n < REC_PUNTOS && n) { int g = -1; float mg = 6; for (int i = 0; i < n; i++) { float d = 1e9f; for (int j = 0; j < rec.n; j++) { float a = hypotf(hypotf(c[i][0] - rec.p[j][0], c[i][1] - rec.p[j][1]), c[i][2] - rec.p[j][2]); if (a < d) d = a; } if (d > mg) mg = d, g = i; } if (g < 0) break; memcpy(rec.p[rec.n++], c[g], 12); }
#ifdef VACIO      /* prueba: los lugares 1 a 3 quedan por debajo del planeta, lejos entre sí */
    for (int i = 1; i < 4; i++) { rec.p[i][0] = h[0] + i * 40; rec.p[i][1] = h[1]; rec.p[i][2] = VACIO; } rec.n = 6;
#endif
    rec_anota("informe.txt", "%d lugares posibles, %d elegidos, memoria libre %u KB", n, rec.n, (unsigned)sceKernelTotalFreeMemSize() >> 10);
}
/* Una vez por paso del juego */
static void rec_paso(float *x, float *y, float *rx, float *ry, u32 *b)
{
    static int calma, total; int mo = log_modo(); total++;
#ifdef BOTS
    if (mo == 2 || mo == 6) { extern int log_bot(float *, float *, float *, float *, u32 *); log_bot(x, y, rx, ry, b); }
#endif
    if (mo == 2 || mo == 6) {      /* las charlas con personajes duran más de un minuto y no se saltan con Start: se les acorta el final */
        static int e; static u32 ce; u32 cu = E_(0x16c960 + 0x34); if (cu < ce) e = 0; ce = cu; calma = 0; if (++e > 100 && mo == 2 && rec.fase) { s16 *fin = (s16 *)(log_ram + 0x16c960 + 0x40); if (*fin > (int)cu + 3) *fin = cu + 3; } return; } *x = *y = *rx = *ry = 0; *b = 0; E_(0x13f450 + 0x22a8) = E_(0x15eea0);
#ifdef BOTS
    { extern int log_bot(float *, float *, float *, float *, u32 *); static int kf; if (++calma > 60 && log_bot(x, y, rx, ry, b)) rec.fase = 2; if (++kf % 1500 == 0 && !rec.foto) rec.foto = kf / 1500; return; }
#endif
    if (!rec.fase) { if (++calma > 100 || total > 2500) { rec_elige(); rec.fase = 1; rec.i = rec.t = 0; } return; }
    int t = rec.t++; if (rec.i && t < 12) { extern void log_lleva(const float *); float q[3] = { rec.p[rec.i][0], rec.p[rec.i][1], rec.p[rec.i][2] + 1 }; log_lleva(q); }      /* varios pasos: con uno solo, a veces el juego lo devolvía a donde estaba */
#ifdef VACIO      /* apenas empieza a morir por la caída se lo lleva a un lugar bueno, como pasaba en la consola */
    { static int k; extern void log_lleva(const float *); if (E_(0x13f450 + 0x2084) == 0x77 && k < 40) { k++; float q[3] = { rec.p[4][0], rec.p[4][1], rec.p[4][2] + 1 }; log_lleva(q); if (k == 1) rec_anota("informe.txt", "cae: se lo lleva a un lugar bueno"); } }
#endif
    if (t == REC_ASIENTA && rec.i) { const float *h = log_heroe(); if (hypotf(h[0] - rec.p[rec.i][0], h[1] - rec.p[rec.i][1]) > 12) { rec_anota("informe.txt", "p%02d lugar %.0f %.0f %.0f: no llego, queda en %.0f %.0f %.0f", rec.i, rec.p[rec.i][0], rec.p[rec.i][1], rec.p[rec.i][2], h[0], h[1], h[2]); rec.t = rec.cayo = 0; if (++rec.i >= rec.n) rec.fase = 2; return; } }
    if (t == REC_ASIENTA) { rec.im = rec.pasos = rec.dt = rec.peor = rec.lo = rec.cpu = rec.ge = 0; rec.ult = 0; rec.midiendo = 1; log_atasco[1] = 0; log_atasco[2] = 2500; log_atasco[0] = 1; }
#ifdef CORRE      /* prueba del sonido: corre en círculos, golpea, salta y dispara sin parar */
    if (t > REC_ASIENTA) { *x = cosf(t * .03f); *y = sinf(t * .03f); *b = t % 40 < 4 ? 0x80 : t % 90 > 84 ? 0x40 : t % 150 > 120 && t % 6 < 3 ? 0x20 : 0; } else
#endif
    if (t > REC_ASIENTA) *rx = 1; if (t > REC_ASIENTA && t < REC_ASIENTA + 150 && t % 50 > 20 && t % 50 < 25) *b = 0x80;
    if (t < REC_ASIENTA + REC_MIDE) return;
    const float *h = log_heroe(); float f = rec.dt ? rec.im * 1e6f / rec.dt : 0; u32 n = rec.im ? rec.im : 1, ps = rec.pasos ? rec.pasos : 1; extern float dib_det; rec.midiendo = 0; rec.t = 0; rec.foto = rec.i + 1; log_atasco[0] = 0;
    { char p[256]; snprintf(p, sizeof p, "%s../perfil.bin", reg_dir); SceUID fd = sceIoOpen(p, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777); u32 c[4] = { NIVEL, rec.i, log_atasco[1], (u32)&rec_sale }; if (fd >= 0) { sceIoWrite(fd, c, 16); sceIoWrite(fd, (void *)(log_atasco + 3), c[2] * 4); sceIoClose(fd); } }      /* dónde se fue el tiempo */
    rec_anota("informe.txt", "p%02d lugar %.0f %.0f %.0f queda %.0f %.0f %.0f: %.1f FPS, peor imagen %.0f ms, pasos por segundo %.0f, un paso %.1f, resto de CPU %.1f, GE %.1f, detalle %.2f, piezas %d, moviles %d%s", rec.i, rec.p[rec.i][0], rec.p[rec.i][1], rec.p[rec.i][2], h[0], h[1], h[2], f, rec.peor / 1000.f, rec.dt ? rec.pasos * 1e6f / rec.dt : 0, rec.lo / 1000.f / ps, rec.cpu / 1000.f / n, rec.ge / 1000.f / n, dib_det, dib_piezas, dib_moviles, rec.cayo ? ", volvio al punto de control" : "");
    if (f > 0) { rec.ok++; rec.tim += rec.im; rec.tdt += rec.dt; if (f < rec.peorp) rec.peorp = f; } rec.cayo = 0; if (++rec.i >= rec.n) rec.fase = 2;
}
static void rec_cuadro(u32 l, u32 cpu, u32 ge, int pasos)
{
    u32 h = us(); if (rec.midiendo) { if (rec.ult) { u32 d = h - rec.ult; rec.im++; rec.dt += d; if (d > rec.peor) rec.peor = d; rec.lo += l; rec.cpu += cpu - l; rec.ge += ge; rec.pasos += pasos; } rec.ult = h; }
    if (rec.fase == 2 && !rec.foto) rec_sale("completo");
}
