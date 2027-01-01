/* Prueba de armas (-DARMAS=clase de los blancos): da cada arma, lleva a Ratchet frente a un blanco vivo y la dispara; primero la normal y después la dorada.
 * Anota munición gastada, blancos caídos, objetos creados y estados del héroe, y pide una foto. */
static const u8 AR[] = { 10, 9, 11, 13, 14, 15, 16, 17, 18, 19, 20, 21, 23, 24, 25, 22, 26, 27, 31 };
#define AR_BALA 0x13d530
#define AR_USO 0x13dfa8
#define AR_ORO 0x13e620
int log_pidefoto, log_quefoto;
static int ar_vivos(void) { int n = 0; for (u32 q = E32(0x160098); q < E32(0x1600a0) && ram[q + 0x20] != 255; q += 256) if (*(s16 *)(ram + q + 0xa6) == ARMAS && ram[q + 0x20] < 0x80) n++; return n; }
static u32 ar_blanco(void) { u32 m = 0; float me = 1e9f; for (u32 q = E32(0x160098); q < E32(0x1600a0) && ram[q + 0x20] != 255; q += 256) if (*(s16 *)(ram + q + 0xa6) == ARMAS && ram[q + 0x20] < 0x80) {
    float a = EF(q + 0x10) - EF(HEROE), b = EF(q + 0x14) - EF(HEROE + 4), d = a * a + b * b; if (d < me) me = d, m = q; } return m; }
void log_armas(float *x, float *y, u32 *b)
{
    static int t, i = -1, fi, oro, v0, b0, u0, fin; static u8 hay[2048 / 8], est[32]; static short nue[24]; static int nn; u32 H = 0x13f450; *x = *y = 0; *b = 0; if (fin) return; if (E32(0x15f6a8)) { static int z; if (++z % 50 < 3) *b = 0x40; return; }
    if (i < 0) { char z[256]; snprintf(z, sizeof z, "%sarmas.txt", dir); char c[32] = ""; SceUID f = sceIoOpen(z, PSP_O_RDONLY, 0); if (f >= 0) { sceIoRead(f, c, 31); sceIoClose(f); } i = 0; fi = sizeof AR; sscanf(c, "%d %d %d", &i, &fi, &oro); }      /* qué tanda le toca */
    t++; if (t == 190) for (int c = 0; c < 2048; c++) { int n = 0; u32 w = 0; for (u32 q = E32(0x160098); q < E32(0x1600a0) && ram[q + 0x20] != 255; q += 256) if (*(s16 *)(ram + q + 0xa6) == c && ram[q + 0x20] < 0x80) n++, w = q; if (n > 1) anota("[censo] %d x%d en %.0f %.0f %.0f", c, n, EF(w + 0x10), EF(w + 0x14), EF(w + 0x18)); }
    if (t < 200) return; int k = t - 200, a = AR[i]; E32(H + 0x22a8) = 4;
    if (oro) E32(0x15ef20) = E32(0x15efa0) = 1;      /* la dorada, en modo desafío */
    if (k == 0) {
        if (!oro) juego(0x002618d8, a, 1); ram[AR_ORO + a] = oro; E32(AR_BALA + a * 4) = 20; if (a == 24) ram[H + 0x1ff5] = 1, E32(0x13f450 + 0x20b8) = 10; else log_elige(a); memset(hay, 0, sizeof hay); memset(est, 0, sizeof est); nn = 0;
        u32 m = ar_blanco();
#if defined VEMIRA && !defined VEBLANCO
        m = 0;
#endif
        if (m) { float q[3] = { EF(m + 0x10) + 5, EF(m + 0x14), EF(m + 0x18) + .5f }; log_lleva(q); EF(HEROE + 0x18) = 3.14159f; }
        return; }
    if (k == 1) { v0 = ar_vivos(); b0 = E32(AR_BALA + a * 4); u0 = E32(AR_USO + a * 4); for (u32 q = E32(0x160098); q < E32(0x1600a0) && ram[q + 0x20] != 255; q += 256) { int c = *(s16 *)(ram + q + 0xa6); if (c >= 0 && c < 2048) hay[c >> 3] |= 1 << (c & 7); } }
    if (k > 30) {
        for (u32 q = E32(0x160098); q < E32(0x1600a0) && ram[q + 0x20] != 255; q += 256) { int c = *(s16 *)(ram + q + 0xa6); if (ram[q + 0x20] < 0x80 && c >= 0 && c < 2048 && !(hay[c >> 3] >> (c & 7) & 1)) { hay[c >> 3] |= 1 << (c & 7); if (nn < 24) nue[nn++] = c; } }
        int e = E32(H + 0x2084); if (e >= 0 && e < 256) est[e >> 3] |= 1 << (e & 7);
        u32 m = ar_blanco(); if (m && k % 40 == 31 && k < 180) EF(HEROE + 0x18) = atan2f(EF(m + 0x14) - EF(HEROE + 4), EF(m + 0x10) - EF(HEROE));
        *b = k < 190 ? (k % 40 < 4 ? 0x20 : 0) : k < 330 ? 0x20 : 0; }
#ifdef VEMIRA      /* en primera persona: ahí salen las miras */
    *b = k > 30 ? VEMIRA | (k > 260 && k % 40 < 6 ? 0x20 : 0) : 0;
 if (k > 180 && k % 30 == 5) anota("[mira] arma %d k %d: estado %d, modo del heroe %x, 20ac %d, mano %d clase %d, modo %d", a, k, (int)E32(H + 0x2084), *(u16 *)(ram + E32(H + 0x2080) + 0x34), ram[H + 0x20ac], (int)E32(H + 0x10b4), E32(H + 0x12b0) ? *(s16 *)(ram + E32(H + 0x12b0) + 0xa6) : -1, (int)E32(0x15f6a8));
#endif
    if (k == 75 || k == 260) log_quefoto = a * 10 + oro * 2 + (k > 100), log_pidefoto = 1;
    if (k < 420) return;
    char p[120] = "", s[120] = ""; for (int j = 0; j < nn; j++) snprintf(p + strlen(p), sizeof p - strlen(p), " %d", nue[j]); for (int j = 0; j < 256; j++) if (est[j >> 3] >> (j & 7) & 1) snprintf(s + strlen(s), sizeof s - strlen(s), " %x", j);
    anota("[armas] %d%s: municion %d -> %d, usos %d, blancos %d -> %d, vida %d, nuevos:%s, estados:%s", a, oro ? " dorada" : "", b0, (int)E32(AR_BALA + a * 4), (int)E32(AR_USO + a * 4) - u0, v0, ar_vivos(), (int)E32(H + 0x22a8), p, s);
    t = 199; E32(0x13f450 + 0x20b8) = 0; if (++i >= fi) { { fin = 1; anota("[bot] LISTO armas"); } }
}
