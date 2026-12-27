static int posa_vieja(int c, u32 mo)
{
    static float tr[128][3], es[128][3], ep[128][3]; static u8 hay[128];
    Clase *k = &K[c]; Hueso *h = (Hueso *)(B + k->j); int n = k->nj; u32 f[2] = { R32(mo + 0x68), R32(mo + 0x6c) }, pc = R32(mo + 0x24);
    if (f[1] - 1 >= 0x1ff0000 || (f[1] & 15) || *(u16 *)&R8(f[1] + 8) != n * 8) f[1] = f[0];
#ifdef VESUB
    if (*(s16 *)&R8(mo + 0xa6) == 12) { static int z; if (z++ % 60 == 0) { float *w = RF(f[0]); anota("posa tendero: %06x huesos %d, cuadro %08x %08x %08x %08x", (unsigned)f[0], n, (unsigned)R32(f[0]), (unsigned)R32(f[0] + 4), (unsigned)R32(f[0] + 8), (unsigned)R32(f[0] + 12)); (void)w; } }
#endif
    if (f[0] - 1 >= 0x1ff0000 || (f[0] & 15) || *(u16 *)&R8(f[0] + 8) != n * 8) return 0;
    if (!ibs[c]) { ibs[c] = memalign(16, n * sizeof(M4)); for (int i = 0; i < n; i++) for (int a = 0; a < 4; a++) { memcpy(ibs[c][i].m[a], h[i].ib + a * 3, 12); ibs[c][i].m[a][3] = a == 3; } }
    float u = *RF(mo + 0x54), w2[2]; if (!(u >= 0 && u <= 1)) u = 0; if (f[0] == f[1]) u = 0; w2[0] = 1 - u; w2[1] = u;
    const float *re = RF(R32(pc + 0x18)); memset(hay, 0, n);
    for (int i = 0; i < n; i++) { tr[i][0] = re[i * 4] * (1 / 1024.f); tr[i][1] = re[i * 4 + 1] * (1 / 1024.f); tr[i][2] = re[i * 4 + 2] * (1 / 1024.f); }
    for (int q = 0; q < 2; q++) {
        float w = w2[q]; if (w == 0) continue; const u16 *cab = (u16 *)&R8(f[q]); const u8 *d = &R8(f[q] + 16);
        const u16 *s = (u16 *)(d + n * 8);
        for (int i = 0; i < cab[5]; i++, s += 4) { int j = s[3] & 255, m = s[3] >> 15 ? 1 : 2; if (j >= n) continue; float (*o)[3] = m == 1 ? es : ep; if (!(hay[j] & m)) { hay[j] |= m; o[j][0] = o[j][1] = o[j][2] = 1; } for (int a = 0; a < 3; a++) o[j][a] += (s[a] * (1 / 4096.f) - 1) * w; }
        const s16 *t = (s16 *)(d + cab[6]);
        for (int i = 0; i < cab[7]; i++, t += 4) { int j = t[3] & 255; if (j < n) for (int a = 0; a < 3; a++) tr[j][a] += (t[a] - re[j * 4 + a]) * (1 / 1024.f) * w; }
    }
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
    return 1;
}
static void compara_posa(int c, u32 m, int g)
{
    static M4 nue[128]; static u32 n_, tn, tv, nh; static float peor; int n = K[c].nj; memset(hueso, 0, sizeof hueso); u32 a = us(); int r1 = posa_viva(c, m, g); u32 b = us(); memcpy(nue, hueso, n * sizeof(M4)); int r2 = posa_vieja(c, m); u32 e = us(); (void)e;
    const u8 *hf = hace_falta(c, g, n, (Hueso *)(B + K[c].j)); tn += b - a; tv += e - b; if (r1 != r2) anota("posa: distinto resultado %d %d", r1, r2); if (!r1) return;
    for (int i = 0; i < n; i++) { if (hf && !hf[i]) continue; nh++; for (int x = 0; x < 4; x++) for (int y = 0; y < 3; y++) { float d = fabsf(nue[i].m[x][y] - hueso[i].m[x][y]); if (!(d <= peor)) { peor = d; if (d > .001f || d != d) anota("posa: clase %d hueso %d [%d][%d] %.5f %.5f", *(s16 *)&R8(m + 0xa6), i, x, y, nue[i].m[x][y], hueso[i].m[x][y]); } } }
    if (++n_ % 2000 == 0) anota("posa: %u poses, %u huesos, peor diferencia %.6f, nueva %u us, vieja %u us", n_, nh, peor, tn / n_, tv / n_);
}
