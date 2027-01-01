/* Jugador automático de los desafíos (-DCARRERA): los juega con la palanca y los botones, sin forzar la victoria.
 * Rilgar y Kalebo III: la carrera en aerotabla. Batalia: el cañón contra las cuatro naves. Aridia: la caza de tiburones de Skid. */
#define CA_TOPE 60000
#ifndef CA_MIRA
#define CA_MIRA 6
#endif
#ifndef CA_BALA
#define CA_BALA 3.600f      /* lo que avanza un tiro del cañón por cuadro */
#endif
static int ca_dif(float a, float b, float *d) { float q = a - b; while (q > 3.14159f) q -= 6.28318f; while (q < -3.14159f) q += 6.28318f; *d = q; return q > 0; }
static u32 ca_busca(int clase) { for (u32 q = E32(0x160098); q < E32(0x1600a0) && ram[q + 0x20] != 255; q += 256) if (*(s16 *)(ram + q + 0xa6) == clase && ram[q + 0x20] < 0x80) return q; return 0; }
static float ca_recorta(float v) { return v > 1 ? 1 : v < -1 ? -1 : v; }
void log_carrera(float *x, float *y, u32 *b)
{
    static u32 t, fin, ini; static int ue = -1, carreras; u32 md = E32(0x15f6a8), H = 0x13f450; *x = *y = 0; *b = 0; if (fin) return; t++;
    int est = E32(H + 0x2084); if (est != ue && !(NIVEL == 2)) { static int k; if (k++ < 400) anota("[carrera] %u: estado del heroe %x, modo %d", (unsigned)t, est, (int)md); } ue = est;
    if (t > CA_TOPE) { fin = 1; anota("[bot] LISTO carrera: se acabo el tiempo"); return; } if (t < 200) return;
#if NIVEL == 5 || NIVEL == 16
#define PASO_CH (NIVEL == 5 ? 0x36 : 0x56)
    u32 m = ca_busca(NIVEL == 5 ? 918 : 1455), v = m ? E32(m + 0x78) : 0, pr = NIVEL == 5 ? 0x13d490 : 0x13d5c8 + 31; if (!m) return;
    if (t == 200) { ram[pr] = 0; ram[0x13d5c8 + 30] = 1; E32(0x15ee98) = 90000; *(s16 *)(ram + v + PASO_CH) = 2; anota("[carrera] quien da el premio: estado %d, paso %d", ram[m + 0x20], *(s16 *)(ram + v + PASO_CH)); }
    if (ram[pr]) { fin = 1; anota("[carrera] PREMIO despues de %d carreras, paso %u", carreras, (unsigned)t); anota("[bot] LISTO carrera"); return; }
    if (md == 2) return; if (md) { if (t % 50 < 3) *b = 0x40; return; }      /* la caja del final: otra vez */
    if ((t < 700 && t % 50 == 2) || t % 1000 == 0) { u32 q = ca_busca(439); anota("[carrera] %u: estado %d, paso %d, heroe %.1f %.1f %.1f, tabla %.1f %.1f %.1f estado %d", (unsigned)t, ram[m + 0x20], *(s16 *)(ram + v + PASO_CH), EF(HEROE), EF(HEROE + 4), EF(HEROE + 8), q ? EF(q + 0x10) : 0, q ? EF(q + 0x14) : 0, q ? EF(q + 0x18) : 0, q ? ram[q + 0x20] : -1); }
    if (est < 0x6b || est > 0x6f) { if (t == 202 || t % 500 == 300) { float a = EF(m + 0x48), q[3] = { EF(m + 0x10) + cosf(a) * 2, EF(m + 0x14) + sinf(a) * 2, EF(m + 0x18) + .3f }; log_lleva(q); ini = t; return; } if (t - ini == 30) { *(s16 *)(ram + v + PASO_CH) = 3; ini = t; anota("[carrera] %u: empieza", (unsigned)t); } if (t - ini > 100 && *(s16 *)(ram + v + PASO_CH) != 3) { u32 q = ca_busca(439); if (q) { float dx = EF(q + 0x10) - EF(HEROE), dy = EF(q + 0x14) - EF(HEROE + 4), f0 = EF(0x1670d0), f1 = EF(0x1670d4), fl = sqrtf(f0 * f0 + f1 * f1) + .001f, d = sqrtf(dx * dx + dy * dy) + .001f; *y = -(dx * f0 + dy * f1) / d / fl; *x = (dx * f1 - dy * f0) / d / fl; } } return; }
    u32 c = E32(H + 0x8b4); int i = *(s16 *)(ram + H + 0x898), vu = *(s16 *)(ram + H + 0x89a); static int uv = -1; if (vu != uv) { uv = vu; if (vu >= 3) carreras++; anota("[carrera] %u: vuelta %d, puesto %d, %d cuadros", (unsigned)t, vu, (int)E32(H + 0x8c0), (int)E32(H + 0x894)); }
    if (!c || c >= 0x2000000) { static int k; if (!k++) anota("[carrera] sin camino"); *y = -1; return; }
#ifdef PISO      /* suelta al corredor sobre cada punto del salto y anota dónde se apoya */
    { static int j = 22; if (t > 300 && j < 32) { u32 w = c + 16 + j * 16; static int q; if (!q) { float l[3] = { EF(w), EF(w + 4), EF(w + 8) + 2 }; log_lleva(l); } if (++q == 45) { anota("   punto %d (%.0f %.0f %.1f): cae hasta %.1f, queda en %.0f %.0f", j, EF(w), EF(w + 4), EF(w + 8), EF(HEROE + 8), EF(HEROE), EF(HEROE + 4)); q = 0; j++; } return; } }
#endif
    { static int k; if (!k++) for (u32 q = E32(0x160098), j = 0; q < E32(0x1600a0) && ram[q + 0x20] != 255; q += 256, j++) { int cl = *(s16 *)(ram + q + 0xa6); if (cl == 1139 || cl == 1140) anota("   %s %u en %.0f %.0f %.1f estado %d", cl == 1139 ? "aro" : "placa", (unsigned)j, EF(q + 0x10), EF(q + 0x14), EF(q + 0x18), ram[q + 0x20]); } }
    int n = E32(c); if (n < 2) return; /* el punto de la pista que queda unos metros por delante */
    float px = EF(HEROE), py = EF(HEROE + 4), me2 = 1e9f, cu = 0; int se = i; for (int k = -3; k < 6; k++) { int a = (i + n + k) % n, z = (a + 1) % n; u32 A = c + 16 + a * 16, Z = c + 16 + z * 16; float vx = EF(Z) - EF(A), vy = EF(Z + 4) - EF(A + 4), ll = vx * vx + vy * vy + .001f, u = ((px - EF(A)) * vx + (py - EF(A + 4)) * vy) / ll; u = u < 0 ? 0 : u > 1 ? 1 : u;
        float qx = EF(A) + vx * u - px, qy = EF(A + 4) + vy * u - py, q = qx * qx + qy * qy; if (q < me2) me2 = q, se = a, cu = u * sqrtf(ll); }
    float falta = cu + CA_MIRA, dx, dy; for (int k = 0;; k++) { int a = (se + k) % n, z = (a + 1) % n; u32 A = c + 16 + a * 16, Z = c + 16 + z * 16; float vx = EF(Z) - EF(A), vy = EF(Z + 4) - EF(A + 4), ll = sqrtf(vx * vx + vy * vy) + .001f; if (falta <= ll || k > 20) { dx = EF(A) + vx * falta / ll - px; dy = EF(A + 4) + vy * falta / ll - py; break; } falta -= ll; } i = se;
    { static int ue2, lado = -1; static float zx, zy; static u32 zt; if (est == 0x6f && ue2 != 0x6f) { zx = px, zy = py, zt = t, lado = -lado; } ue2 = est;      /* chocó contra una pared: la próxima pasa por un costado */
      if (zt && t - zt < 260 && (zx - px) * (zx - px) + (zy - py) * (zy - py) < 400) { float l = sqrtf(dx * dx + dy * dy) + .001f, ux = dx / l, uy = dy / l; dx += -uy * lado * 5; dy += ux * lado * 5; } }
    { float l = sqrtf(dx * dx + dy * dy) + .001f, ux = dx / l, uy = dy / l, me = 14; int lado = 0; for (u32 q = E32(0x160098); q < E32(0x1600a0) && ram[q + 0x20] != 255; q += 256) { int cl = *(s16 *)(ram + q + 0xa6); if (!((cl >= 500 && cl <= 512) && ram[q + 0x20] && ram[q + 0x20] < 3)) continue;
        float ex = EF(q + 0x10) - EF(HEROE), ey = EF(q + 0x14) - EF(HEROE + 4), ad = ex * ux + ey * uy, la = ux * ey - uy * ex; if (fabsf(EF(q + 0x18) - EF(HEROE + 8)) > 3 || ad < 0 || ad > me || fabsf(la) > 2.2f) continue; me = ad; lado = la > 0 ? -1 : 1; }
      if (lado) { dx += -uy * lado * l * .5f; dy += ux * lado * l * .5f; }
      if (!lado) for (u32 q = E32(0x160098); q < E32(0x1600a0) && ram[q + 0x20] != 255; q += 256) { int cl = *(s16 *)(ram + q + 0xa6); if ((cl != 1140 && cl != 1139) || ram[q + 0x20] >= 0x80) continue; float ex = EF(q + 0x10) - EF(HEROE), ey = EF(q + 0x14) - EF(HEROE + 4), ad = ex * ux + ey * uy, la = ux * ey - uy * ex; if (fabsf(EF(q + 0x18) - EF(HEROE + 8)) > 4 || ad < 1 || ad > 22 || fabsf(la) > 6) continue; dx = ex; dy = ey; break; } }
    float d; ca_dif(atan2f(dy, dx), EF(H + 0x98), &d); { float f0 = EF(0x1670d0), f1 = EF(0x1670d4), fl = sqrtf(f0 * f0 + f1 * f1) + .001f, l = sqrtf(dx * dx + dy * dy) + .001f; f0 /= fl; f1 /= fl; dx /= l; dy /= l; *y = -(dx * f0 + dy * f1); *x = dx * f1 - dy * f0; } *b |= 0x80;      /* cuadrado: turbo */
    if (!ram[H + 0x12e8] && *(s16 *)(ram + H + 0x8ac)) *b |= 0x40;      /* rampa: salta alto */
#ifdef AYUDA      /* los rivales no cuentan vueltas: prueba el final y el premio, no la dificultad */
    for (int k = 0; k < 8; k++) *(s16 *)(ram + H + 0x7a0 + k * 2) = -1;
#endif
   
    static float mx, my; static u32 desde; { static int ua; int w = ram[H + 0x12e8]; static int k; if (w != ua && k++ < 40 && NIVEL == 16) anota("[carrera] %u: rampa %d en %.1f %.1f %.1f, velocidad %.3f", (unsigned)t, w, EF(HEROE), EF(HEROE + 4), EF(HEROE + 8), EF(H + 0x8d4)); ua = w; } if ((mx - EF(HEROE)) * (mx - EF(HEROE)) + (my - EF(HEROE + 4)) * (my - EF(HEROE + 4)) > 9) mx = EF(HEROE), my = EF(HEROE + 4), desde = t;
    if (t - desde > 150 && t % 50 < 12) *b |= 0x40;
    if (t % 250 == 0) { static int k; if (k++ < 40) anota("[carrera] %u: en %.0f %.0f %.0f, punto %d de %d, giro que falta %.2f, puesto %d", (unsigned)t, EF(HEROE), EF(HEROE + 4), EF(HEROE + 8), i, n, d, (int)E32(H + 0x8c0)); }
#elif NIVEL == 8
    u32 m = ca_busca(1283), c = ca_busca(440), v, cv; static int dentro, naves = -1, vida; if (!m || !c) return; v = E32(m + 0x78); cv = E32(c + 0x78); int paso = *(s16 *)(ram + v + 4);
    if (ram[0x13d5c8 + 27] && t > 300) { fin = 1; anota("[carrera] PREMIO despues de %d intentos, paso %u", carreras, (unsigned)t); anota("[bot] LISTO carrera"); return; }
    if (md) return;
    if (ram[m + 0x20] == 1 && t % 100 == 1) { ram[0x13d5c8 + 27] = 0; float a = EF(m + 0x48), q[3] = { EF(m + 0x10) + cosf(a) * 1.5f, EF(m + 0x14) + sinf(a) * 1.5f, EF(m + 0x18) + .1f }; log_lleva(q); }
    if (t % 500 == 1) anota("[carrera] %u: estado %d, paso %d, canon %d", (unsigned)t, ram[m + 0x20], paso, ram[c + 0x20]);
    if (ram[m + 0x20] != 2) { if (dentro) { dentro = 0; anota("[carrera] %u: sale del canon, paso %d, vida %d", (unsigned)t, paso, (int)E32(cv + 0x58)); } if (ram[m + 0x20] == 1) { float a = EF(m + 0x48); EF(HEROE + 0x18) = a > 0 ? a - 3.14159f : a + 3.14159f; } if (t % 50 < 3) *b = 0x10; return; }
    if (!dentro) { dentro = 1; carreras++; anota("[carrera] %u: dentro del canon, vida %d", (unsigned)t, (int)E32(cv + 0x58)); }
    u32 bl = 0; float me = 1e9f; int vivas = 0; if (t % 3000 == 0) for (int i = 0; i < 4; i++) { u32 q = E32(0x160098) + E32(cv + 0x80 + i * 4) * 256; anota("   nave %d: clase %d estado %d en %.0f %.0f %.0f, puntos %d", i, *(s16 *)(ram + q + 0xa6), ram[q + 0x20], EF(q + 0x10), EF(q + 0x14), EF(q + 0x18), *(s16 *)(ram + E32(q + 0x78) + (*(s16 *)(ram + q + 0xa6) == 444 ? 0x28c : *(s16 *)(ram + q + 0xa6) == 462 ? 0x13c : 0x17c))); } static float ax[4], ay[4], az[4]; float gx = 0, gy = 0, gz = 0; for (int i = 0; i < 4; i++) { u32 q = E32(0x160098) + E32(cv + 0x80 + i * 4) * 256; if (ram[q + 0x20] >= 99) continue; vivas++; float dx = EF(q + 0x10) - EF(c + 0x10), dy = EF(q + 0x14) - EF(c + 0x14), d = dx * dx + dy * dy + (ram[q + 0x20] != 1) * 1e6f; float wx = EF(q + 0x10) - ax[i], wy = EF(q + 0x14) - ay[i], wz = EF(q + 0x18) - az[i]; ax[i] += wx; ay[i] += wy; az[i] += wz; if (d < me) me = d, bl = q, gx = wx, gy = wy, gz = wz; }
#ifdef AYUDA      /* aguanta los golpes y va solo por las naves: prueba la victoria y el premio */
    E32(cv + 0x58) = 200; for (int i = 0; i < 4; i++) { u32 q = E32(0x160098) + E32(cv + 0x80 + i * 4) * 256; int cl = *(s16 *)(ram + q + 0xa6), o = cl == 444 ? 0x28c : cl == 462 ? 0x13c : 0x17c; s16 *g = (s16 *)(ram + E32(q + 0x78) + o); static int ug[4]; if (ram[q + 0x20] < 99 && *g > ug[i] && *g < (cl == 463 ? 11 : 7)) *g = cl == 463 ? 11 : 7; ug[i] = *g; }      /* y cada acierto casi arranca una pieza */
    if (!vivas)
#endif
    for (int i = 0; i < 8; i++) { u32 q = E32(cv + 0x60 + i * 4); if (!q || q >= 0x2000000 || ram[q + 0x20] >= 0x80) continue; float dx = EF(q + 0x10) - EF(c + 0x10), dy = EF(q + 0x14) - EF(c + 0x14), d = dx * dx + dy * dy; if (d < 1600) { bl = q; gx = 1e3f; break; } }
    if (vivas != naves || (int)E32(cv + 0x58) != vida) { naves = vivas; vida = E32(cv + 0x58); anota("[carrera] %u: quedan %d naves, vida %d", (unsigned)t, vivas, vida); } if (!bl) return;
    if (gx < 500) { int cl = *(s16 *)(ram + bl + 0xa6), fn = cl == 444 ? 34 : cl == 462 ? 13 : 17, pr = cl == 444 ? 10 : cl == 462 ? 5 : 9; u32 pa = E32(bl + 0x78) + 0x60; static u32 pz; static float ox, oy, oz; u32 q = bl; for (int k = fn - 1; k >= pr; k--) { u32 w = E32(pa + k * 16); if (w && w < 0x2000000 && ram[w + 0x20] < 0x80) { q = w; break; } }
        if (q != pz) gx = gy = gz = 0; else gx = EF(q + 0x10) - ox, gy = EF(q + 0x14) - oy, gz = EF(q + 0x18) - oz; pz = q; ox = EF(q + 0x10); oy = EF(q + 0x14); oz = EF(q + 0x18); bl = q; }      /* a una de las piezas que todavía tiene */
    u32 de = gx > 500 ? 0x166eb0 : c; float dx = EF(bl + 0x10) - EF(de + 0x10), dy = EF(bl + 0x14) - EF(de + 0x14), dz = EF(bl + 0x18) - EF(de + 0x18) - (de == c), d, e;      /* a los cohetes se les apunta visto desde la cámara */ { float k = sqrtf(dx * dx + dy * dy + dz * dz) / CA_BALA; if (fabsf(gx) + fabsf(gy) < 3) dx += gx * k, dy += gy * k, dz += gz * k; } ca_dif(atan2f(dy, dx), EF(c + 0x48), &d); ca_dif(-atan2f(dz, sqrtf(dx * dx + dy * dy)), EF(c + 0x44), &e);
    *x = ca_recorta(-d * 12); *y = ca_recorta(-e * 12); *b = 0x20; if (t % 250 == 0) { static int k; if (k++ < 40) anota("[carrera] %u: apunta a clase %d, faltan %.2f de giro y %.2f de altura", (unsigned)t, *(s16 *)(ram + bl + 0xa6), d, e); }
#elif NIVEL == 2
    u32 m = ca_busca(788), v; static int ut = -1, un = -1; static u32 bl, desde; if (!m) { fin = 1; anota("[bot] LISTO carrera: no esta Skid"); return; } v = E32(m + 0x78); int ti = E32(v + 0x14c), ni = E32(v + 0x150);
    if (t == 200) { ram[0x13d5c8 + 30] = 0; ram[0x13d5c8 + 10] = 1; anota("[carrera] caza: %d tiburones, %d nidos, fase %d", ti, ni, (int)E32(v + 0x180)); } if (ram[0x13d5c8 + 30] && t > 300) { fin = 1; anota("[carrera] PREMIO, paso %u", (unsigned)t); anota("[bot] LISTO carrera"); return; }
    if (ni != un || (ti < 10 ? ti != ut : ti / 10 != ut / 10)) { un = ni; ut = ti; anota("[carrera] %u: quedan %d tiburones y %d nidos, fase %d", (unsigned)t, ti, ni, (int)E32(v + 0x180)); } if (md) return; E32(H + 0x22a8) = E32(0x15eea0);
    if (E32(v + 0x180) == 2) { if (t % 50 < 3) *b = 0x10; return; }
    { static int k; if (ti < 10 && ni == 0 && t % 777 == 0 && k++ < 8) { anota("[carrera] %u: contados %d, objetivo %d", (unsigned)t, ti, bl ? (int)((bl - E32(0x160098)) >> 8) : -1); int o = 0; for (u32 q = E32(0x160098); q < E32(0x1600a0) && ram[q + 0x20] != 255; q += 256, o++) if (*(s16 *)(ram + q + 0xa6) == 580 && (ram[q + 0x20] == 253 || (int)E32(E32(q + 0x78) + 0x288) >= 0)) anota("   tiburon %d estado %d en %.1f %.1f %.1f, casa %.0f %.0f", o, ram[q + 0x20], EF(q + 0x10), EF(q + 0x14), EF(q + 0x18), 0.f, 0.f); } }
        { static float ux, uy, uz; static u32 q0; static int k; if (EF(HEROE) != ux || EF(HEROE + 4) != uy || EF(HEROE + 8) != uz) q0 = t; ux = EF(HEROE); uy = EF(HEROE + 4); uz = EF(HEROE + 8);
        if ((t - q0 == 300 || t - q0 == 301) && k++ < 8) anota("[carrera] %u: quieto 300 pasos: estado %x, lleva %d, vida %d, cuadro %d, modo %d, pausa %d %d, en %.1f %.1f %.1f, botones %x, velocidad %.3f %.3f", (unsigned)t, est, (int)E32(H + 0x198), (int)E32(H + 0x22a8), (int)E32(0x15f4f8), (int)E32(0x15f6a8), (int)E32(0x15f6bc), (int)E32(0x15f4fc), ux, uy, uz, (unsigned)*b, EF(H + 0x100), EF(H + 0x104)); }
    { static float l0[3]; static u32 fuera; if (t == 201) memcpy(l0, &EF(HEROE), 12); if (bl && (ram[bl + 0x20] == 23 || ram[bl + 0x20] == 18) && t - desde > 120) { fuera = t + 130; log_lleva(l0); bl = 0; } if (t < fuera) return; }      /* vuelve a su casa bajo la arena: se aparta y espera */
    static u8 malo[512]; if (bl && t - desde > 250) { u32 o = (bl - E32(0x160098)) >> 8; if (o < 4096) malo[o >> 3] |= 1 << (o & 7); bl = 0; } if (bl && (ram[bl + 0x20] >= 0x80 || ram[bl + 0x20] > 23)) bl = 0; if (t % 6000 == 0) memset(malo, 0, sizeof malo);
    if (!bl) { float me = 1e9f; for (int cl = 0; cl < 2 && !bl; cl++) for (u32 q = E32(0x160098); q < E32(0x1600a0) && ram[q + 0x20] != 255; q += 256) if (*(s16 *)(ram + q + 0xa6) == (cl ? 580 : 668) && ram[q + 0x20] < 24 && (int)E32(E32(q + 0x78) + (cl ? 0x288 : 0xe0)) >= 0 && !(malo[(q - E32(0x160098)) >> 11 & 511] >> ((q - E32(0x160098)) >> 8 & 7) & 1)) { float dx = EF(q + 0x10) - EF(HEROE), dy = EF(q + 0x14) - EF(HEROE + 4), d = dx * dx + dy * dy + (float)((q >> 8) * 2654435761u >> 20); if (d < me) me = d, bl = q; } desde = t; if (!bl) { memset(malo, 0, sizeof malo); if (t % 1000 < 2) anota("[carrera] %u: nadie a la vista, quedan %d", (unsigned)t, ti); return; } }
    float dx = EF(bl + 0x10) - EF(HEROE), dy = EF(bl + 0x14) - EF(HEROE + 4), d = sqrtf(dx * dx + dy * dy) + .001f; { static u32 ea, et; if (est != (int)ea) ea = est, et = t; if (t - et == 600) { static int k; if (k++ < 10) anota("[carrera] %u: 600 pasos en el estado %x, suelo %.2f, en %.1f %.1f %.1f, accion %d", (unsigned)t, est, EF(H + 0x2c0), EF(HEROE), EF(HEROE + 4), EF(HEROE + 8), (int)E32(H + 0x198)); } }
    if ((d > 4 || fabsf(EF(bl + 0x18) - EF(HEROE + 8)) > 4) && t % 10 == 0) { float q[3] = { EF(bl + 0x10) - dx / d * 1.6f, EF(bl + 0x14) - dy / d * 1.6f, EF(bl + 0x18) + 1 }; log_lleva(q); return; }
    if (d > 1.3f) { float f0 = EF(0x1670d0), f1 = EF(0x1670d4), fl = sqrtf(f0 * f0 + f1 * f1) + .001f; *y = -(dx * f0 + dy * f1) / d / fl; *x = (dx * f1 - dy * f0) / d / fl; }
    EF(HEROE + 0x18) = atan2f(dy, dx); if (t % 25 < 4) *b = 0x80; if (t % 100 > 70 && t % 100 < 75) *b = 0x40;
#endif
}
