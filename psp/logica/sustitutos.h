/* Datos comunes al intérprete y a la prueba en la PSP: qué función se corre y qué se sustituye (Veldin, PAL v2.00). */
#define GP 0x00166d00u
#define PILA 0x01ffbf00u  /* la pila del juego: 0x1FF8000-0x1FFC000 */
#define ENTRADA 0x00299250u  /* update_play_frame */
#define MANDO 0x0013ca40u
static struct { u32 a; s32 v; u32 n; } SUST[] = {
    { 0x0011b4c8u, 0, 0 },   /* sif_call_rpc: órdenes al procesador de sonido y disco */
    { 0x0012dfb0u, 1, 0 },   /* snd_GotReturns: respuesta del procesador de sonido */
    { 0x0011b6b8u, 0, 0 },   /* sce_sif_check_stat_rpc: siempre libre */
    { 0x00118d80u, 0, 0 },   /* vaciar la caché */
    { 0x00119008u, 0, 0 },   /* escritura de texto de depuración */
};
static void prepara_memoria(void) {}
#define HEROE 0x0013f4d0u  /* g_hero + 0x80: posición */
#define E32(a) (*(u32*)(ram + (a)))
#define EF(a) (*(float*)(ram + (a)))
/* Contesta como el procesador de sonido: cada orden recibe un número de voz distinto de cero. */
#ifdef SONIDO
#include "../sonido/snd989.h"
/* El lote que se acaba de mandar está en el búfer que no es el actual: cantidad y, por cada orden, número, bytes y datos. */
static void responde_sonido(void)
{
    u32 b = E32(0x15ed80), n = E32(0x15ed84), p = E32(0x15eda0 + 4 * (E32(0x15edc0) == 0)); if (!b) return; if (!p || E32(p) < n) n = p ? E32(p) : 0; p += 4;
    for (u32 k = 1; k <= n && k < 512; k++) { u32 z = *(unsigned short *)(ram + p + 2); E32(b + 4 * k) = snd_orden(*(unsigned short *)(ram + p), (const int *)(ram + p + 4), z); p += 4 + ((z + 3) & ~3); }
    E32(b) = 0xffffffffu; E32(0x15ed80) = 0;
}
#else
static void responde_sonido(void) { static u32 voz = 0x1000; u32 b = E32(0x15ed80), n = E32(0x15ed84); if (!b) return; for (u32 k = 1; k <= n && k < 512; k++) E32(b + 4 * k) = ++voz; E32(b) = 0xffffffffu; E32(0x15ed80) = 0; }
#endif
/* Escribe el mando como lo deja la lectura del juego: palanca izquierda de -1 a 1 (y negativa es arriba) y botones de la PS2. */
static void mando(float x, float y, u32 bot, int primero)
{
    /* Truco de niveles en espejo (gCheats[4]): izquierda y derecha cambian de lugar al jugar, pero no en los valores que leen los menús (+0x140 y +0x1c0) */
    float xm = x; const int esp = ram[0x15eeb4]; if (esp) { x = -x; bot = (bot & ~0xA000u) | (bot & 0x8000) >> 2 | (bot & 0x2000) << 2; }
    u32 dir = (y < 0 ? 0x1000 : y > 0 ? 0x4000 : 0) | (x > 0 ? 0x2000 : x < 0 ? 0x8000 : 0), h = dir | bot, prev = primero ? 0 : E32(MANDO + 0x1a0), pr = primero ? 0 : E32(MANDO + 0x1b0);
    EF(MANDO + 0x108) = x; EF(MANDO + 0x148) = xm; EF(MANDO + 0x10c) = EF(MANDO + 0x14c) = y;
    E32(MANDO + 0x1ac) = prev; E32(MANDO + 0x1a0) = h; E32(MANDO + 0x1a4) = h & ~prev; E32(MANDO + 0x1a8) = prev & ~h; E32(MANDO + 0x1b0) = bot; E32(MANDO + 0x1b4) = bot & ~pr; E32(MANDO + 0x1b8) = pr & ~bot; E32(MANDO + 0x1bc) = pr;
    E32(MANDO + 0x1c0) = h; E32(MANDO + 0x1c4) = h & ~prev; E32(MANDO + 0x1c8) = prev & ~h; if (esp) for (int k = 0; k < 3; k++) { u32 *q = &E32(MANDO + 0x1c0 + k * 4); *q = (*q & ~0xA000u) | (*q & 0x8000) >> 2 | (*q & 0x2000) << 2; } E32(MANDO + 0x1d0) = !h; E32(MANDO + 0x1d4) = !dir; E32(MANDO + 0x1d8) = x || y; E32(MANDO + 0x348) = h;
    /* Historial de 30 cuadros (rutina 0x268020 del juego): saltar, golpear y usar armas se deciden con esto y no con el estado del botón. */
    int i = *(short *)(ram + MANDO + 0x18e), n = E32(MANDO + 0x190); if (i < 0 || i > 29) i = 0; if (n < 0 || n > 30) n = 0;
    float mag = sqrtf(x * x + y * y), ang = mag ? atan2f(y, x) : 0; if (mag > 1) mag = 1; EF(MANDO + 0x2d0 + i * 4) = mag; EF(MANDO + 0x258 + i * 4) = ang;
    if (mag > .9f) {        /* tirón del stick: venía suelto o cambió de rumbo de golpe */
        int tiron = 0; for (int k = 1; k < 3; k++) { float a = EF(MANDO + 0x2d0 + (i - k + 30) % 30 * 4); if (a > .9f) break; if (a < .25f) { tiron = 1; break; } }
        for (int k = 1; k < 4 && !tiron; k++) { float d = fabsf(EF(MANDO + 0x258 + (i - k + 30) % 30 * 4) - ang); if (d > 3.14159265f) d = 6.2831853f - d; if (d > .96f) tiron = 1; }
        if (tiron) E32(MANDO + 0x1a4) |= 0x10000;
    }
    E32(MANDO + 0x1e0 + i * 4) = E32(MANDO + 0x1a4); *(short *)(ram + MANDO + 0x18e) = (i + 1) % 30; E32(MANDO + 0x190) = n < 30 ? n + 1 : 30;
}
/* Mando de mentira: camina, gira cada segundo y medio, golpea y salta. Igual en la PC y en la PSP. */
static void entrada(int i)
{
    static const float X[] = { 0, .7f, 0, -.7f, 0, 1, -1, 0 }, Y[] = { -1, -.7f, -1, -.7f, 1, 0, 0, -1 }; int g = (i / 75) & 7;
    mando(X[g], Y[g], i % 40 < 4 ? 0x80 : i % 100 >= 60 && i % 100 < 70 ? 0x40 : 0, !i);
}
