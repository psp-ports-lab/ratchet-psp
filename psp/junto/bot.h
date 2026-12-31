/* Jugador automático (-DRECORRE -DBOTS=lugares): recorre el planeta con la palanca y los botones, como una persona. Va siempre al objeto más cercano que todavía no visitó, salta si se traba,
 * golpea, dispara y pulsa triángulo al llegar. Si en unos segundos no llega (hace falta un aparato o un puente), se lo lleva de un salto y lo anota. Al final muere dos veces,
 * para probar el regreso al punto de control. Devuelve 1 cuando terminó. */
#define BOT_TRABA 400      /* pasos sin acercarse: 8 segundos */
static u8 bot_ya[4096 / 8]; static struct { u32 n, t, m; float mejor; int lugares, saltos, muertes, escenas, golpes, fin, objetivo, mata; u32 tornillos, clases; } bt;
static int bot_vale(u32 m) { int s = ram[m + 0x20]; return s < 0x80 && EF(m + 0x18) > 2 && (E32(m + 0x24) || E32(m + 0x74)) && isfinite(EF(m + 0x10)); }
static void bot_marca(float x, float y, float z, float ra)
{
    u32 b = E32(0x160098), i = 0; for (u32 m = b; i < 4096 && m < E32(0x1600a0) && ram[m + 0x20] != 255; m += 0x100, i++) { float dx = EF(m + 0x10) - x, dy = EF(m + 0x14) - y, dz = EF(m + 0x18) - z; if (dx * dx + dy * dy + dz * dz < ra * ra) bot_ya[i >> 3] |= 1 << (i & 7); }
}
static u32 bot_busca(float x, float y, float z)
{
    u32 b = E32(0x160098), i = 0, q = 0; float me = 1e9f; for (u32 m = b; i < 4096 && m < E32(0x16009c) && ram[m + 0x20] != 255; m += 0x100, i++) { if (bot_ya[i >> 3] >> (i & 7) & 1 || !bot_vale(m)) continue; float dx = EF(m + 0x10) - x, dy = EF(m + 0x14) - y, dz = (EF(m + 0x18) - z) * 3, d = dx * dx + dy * dy + dz * dz; if (d < me) me = d, q = m; } return q;
}
int log_bot(float *x, float *y, float *rx, float *ry, u32 *b)
{
    u32 md = E32(0x15f6a8); static u32 ma; *x = *y = *rx = *ry = 0; *b = 0; float hx = EF(HEROE), hy = EF(HEROE + 4), hz = EF(HEROE + 8); int est = E32(0x13f450 + 0x2084), vida = E32(0x13f450 + 0x22a8); static int va = 9;
    (void)ma; { static u32 ua; static int rep; if (ua && !md) { bt.escenas++; if (rep++ < 60) bt.golpes = 100; } ua = md; } if (md) return 0; bt.n++;      /* después de una charla se queda y sigue hablando */
    { static char t[24], ta[24]; for (int i = 0; i < 19; i++) t[i] = '0' + ram[0x13de48 + i]; if (strcmp(t, ta)) { strcpy(ta, t); anota("[bot] %u: planetas abiertos %s, tornillos %d", (unsigned)bt.n, t, (int)E32(0x15ee98)); } if (bt.n == 5 || (int)E32(0x15ee98) < 5000) E32(0x15ee98) = 90000; }
    if (vida <= 0 && va > 0) { bt.muertes++; anota("[bot] %u: muere en %.0f %.0f %.0f, estado %x", (unsigned)bt.n, hx, hy, hz, est); } va = vida;
    if (!isfinite(hx) || !isfinite(hy) || !isfinite(hz)) { static int k; if (!k++) anota("[bot] %u: FALLA, posicion que no es un numero, estado %x", (unsigned)bt.n, est); }
    if (vida <= 0) { bt.m = 0; if (bt.n % 40 < 3) *b = 0x40; return 0; } if (bt.n % 300 == 0 && !bt.mata) E32(0x13f450 + 0x22a8) = E32(0x15eea0);
    if (bt.n % 1000 == 0) anota("[bot] %u: %d lugares, %d saltos, %d muertes, %d escenas, %d tornillos, en %.0f %.0f %.0f", (unsigned)bt.n, bt.lugares, bt.saltos, bt.muertes, bt.escenas, (int)E32(0x15ee98), hx, hy, hz);
    if (bt.golpes) { int k = bt.golpes--; *b = k > 60 ? k % 24 < 4 ? 0x80 : 0 : k > 40 ? k % 20 < 4 ? 0x10 : 0 : k > 20 ? k % 20 < 4 ? 0x20 : 0 : k % 20 > 14 ? 0x40 : k % 20 < 4 ? 0x80 : 0; if (!bt.golpes) bot_marca(EF(HEROE), EF(HEROE + 4), EF(HEROE + 8), 7), bt.m = 0; return 0; }
    if (bt.mata) {      /* las dos muertes del final: una caída y un golpe */
        if (bt.mata++ == 2) { float p[3] = { hx, hy, -30 }; if (bt.fin == 1) log_lleva(p); else E32(0x13f450 + 0x22a8) = 0; } if (bt.mata > 500) { bt.mata = 0; bt.fin++; anota("[bot] %u: despues de la prueba de muerte %d queda en %.0f %.0f %.0f, vida %d, estado %x", (unsigned)bt.n, bt.fin - 1, hx, hy, hz, vida, est); } return 0; }
    if (bt.m && (ram[bt.m + 0x20] >= 0x80 || !isfinite(EF(bt.m + 0x10)))) bot_marca(EF(bt.m + 0x10), EF(bt.m + 0x14), EF(bt.m + 0x18), 3), bt.m = 0;
    if (!bt.m) { if (bt.lugares >= BOTS || !(bt.m = bot_busca(hx, hy, hz))) { if (bt.fin >= 3) { static int k; if (!k++) anota("[bot] LISTO: %d lugares, %d saltos, %d muertes, %d escenas, %d tornillos, %u pasos", bt.lugares, bt.saltos, bt.muertes, bt.escenas, (int)E32(0x15ee98), (unsigned)bt.n); return 1; } if (!bt.fin) bt.fin = 1; bt.mata = 1; bt.m = 0; return 0; } bt.t = 0; bt.mejor = 1e9f; bt.objetivo = 0; }
    float dx = EF(bt.m + 0x10) - hx, dy = EF(bt.m + 0x14) - hy, dz = EF(bt.m + 0x18) - hz, d = sqrtf(dx * dx + dy * dy); bt.t++;
    if (d < 1.8f && fabsf(dz) < 3.5f) { bt.lugares++; bt.golpes = 100; { int i = (bt.m - E32(0x160098)) >> 8; if (i < 4096) bot_ya[i >> 3] |= 1 << (i & 7); } return 0; }
    if (d < bt.mejor - .5f) bt.mejor = d, bt.objetivo = bt.t; if ((int)bt.t - bt.objetivo > BOT_TRABA || (d < 1.8f && (int)bt.t - bt.objetivo > 80)) { float p[3] = { EF(bt.m + 0x10) + 1.2f, EF(bt.m + 0x14), EF(bt.m + 0x18) + .5f }; log_lleva(p); bt.saltos++; bt.lugares++; bt.golpes = 100; { int i = (bt.m - E32(0x160098)) >> 8; if (i < 4096) bot_ya[i >> 3] |= 1 << (i & 7); } return 0; }
    float f0 = EF(0x1670d0), f1 = EF(0x1670d4), fl = sqrtf(f0 * f0 + f1 * f1) + .001f, vx = dx / (d + .001f), vy = dy / (d + .001f); f0 /= fl; f1 /= fl; *y = -(vx * f0 + vy * f1); *x = vx * f1 - vy * f0;
    int tr = (int)bt.t - bt.objetivo; if (tr > 50) { if (bt.n % 50 < 10 || (bt.n % 50 > 17 && bt.n % 50 < 24)) *b |= 0x40; if (tr > 120 && bt.n % 100 < 45) { float q = tr / 100 & 1 ? 1 : -1, w = *x; *x = -*y * q; *y = w * q; } } else if (bt.n % 60 < 4) *b |= 0x80;
    return 0;
}
