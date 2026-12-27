/* Lo que contesta el sistema. Direcciones del programa principal del disco PAL v2.00 (SCES_509.16). */
static int mc, aprieta;
static void vif0(u32 p, u32 fin) { while (p < fin) { u32 c = E32(p), n = c >> 16 & 255, d = c & 0xffff; p += 4; if ((c >> 24 & 127) != 0x4a) continue; if (!n) n = 256; for (u32 i = 0; i < n * 2; i++, p += 4) vumic[(d * 2 + i) & 1023] = E32(p); } }
/* programas de VU0: etiquetas de DMA con paquetes de VIF adentro */
static void programas_vu0(u32 t) { t &= 0x1ffffff; for (int g = 0; g < 64; g++) { u32 q = E32(t) & 0xffff, id = E32(t) >> 28 & 7; vif0(t + 8, t + 16 + (id == 0 || id == 3 || id == 4 ? 0 : q * 16)); if (id == 0 || id == 3 || id == 4) { u32 d = E32(t + 4) & 0x1ffffff; vif0(d, d + q * 16); } if (id == 0 || id == 7) break; t = id == 1 ? t + 16 + q * 16 : id == 3 || id == 4 ? t + 16 : E32(t + 4) & 0x1ffffff; } }
static void otro_canal(u32 b) { if (b != 0x8000) return; if (HW(b) >> 2 & 3) programas_vu0(HW(b + 0x30)); else { u32 m = HW(b + 0x10) & 0x1ffffff; vif0(m, m + (HW(b + 0x20) & 0xffff) * 16); } }
/* Cada nivel trae su propia copia de estas funciones, en otro sitio y encima del programa principal: se buscan por sus instrucciones, sin contar
 * las direcciones que llevan adentro. */
static const u32 PROPIAS[] = { 0x2347f0, 0x2349b8, 0x234ac8, 0x201d58, 0x209bb8, 0x23b670, 0x232920, 0x1ebb48, 0x212658, 0x20dff8, 0x1f856c }; enum { NP = sizeof PROPIAS / 4 }; static u32 firma[NP][24], nf[NP], donde[NP]; static int en_nivel;
static u32 limpia(u32 o) { u32 c = o >> 26; return c == 2 || c == 3 ? c << 26 : c == 15 || c == 9 || c >= 32 ? o & 0xffff0000 : o; }
static void ubica(int primera)
{
    for (int k = 0; k < NP; k++) if (primera) { u32 n = 0; while (n < 24) { u32 o = E32(PROPIAS[k] + n * 4); firma[k][n++] = limpia(o); if (o == 0x03e00008) break; } nf[k] = n; donde[k] = PROPIAS[k]; }
        else { int v = 0; donde[k] = 0; for (u32 a = 0x1e0000; a < 0x340000; a += 4) { u32 n = 0; while (n < nf[k] && limpia(E32(a + n * 4)) == firma[k][n]) n++; if (n == nf[k]) donde[k] = a, v++; } di("función %x del nivel: %x (%d)", PROPIAS[k], donde[k], v); if (v != 1) donde[k] = 0; }
}
/* El procesador de sonido: cada sonido dura medio segundo y cada voz uno y medio. */
static void contesta_sonido(void)
{
    static u32 voz = 0x1000, hasta[4096]; u32 b = E32(0x15ed80), n = E32(0x15ed84), p = E32(0x15eda0 + 4 * (E32(0x15edc0) == 0)); if (!b) return; if (!p || E32(p) < n) n = p ? E32(p) : 0; p += 4;
    for (u32 k = 1; k <= n && k < 512; k++) { u32 o = *(u16 *)(ram + p), z = *(u16 *)(ram + p + 2), v = E32(p + 4), q = 1;
        if (o == 17 || o == 44) { q = ++voz; hasta[q & 4095] = vsync_n + (o == 17 ? 25 : 75); } else if (o == 25 || o == 50) q = v && hasta[v & 4095] > vsync_n ? o == 25 ? v : (hasta[v & 4095] - vsync_n) * 20 : 0; else if (o == 21) hasta[v & 4095] = 0; else if (o == 24 || o == 52) memset(hasta, 0, sizeof hasta);
        E32(b + 4 * k) = q; p += 4 + ((z + 3) & ~3); }
    E32(b) = 0xffffffffu; E32(0x15ed80) = 0;
}
static int responde(u32 a)
{
    if (W(31) >= 0x12db18 && W(31) < 0x12db68 && a > 0x1e0000) { di("programa %x", a); ubica(!en_nivel++); }
    if (a > 0x1e0000) { int k = 0; while (k < NP && donde[k] != a) k++; if (k == NP) return 0; a = PROPIAS[k]; }
    switch (a) {
    case 0x11da98: case 0x11dba8: case 0x11dcb8: case 0x11de38: SG(2) = 0; return 1;      /* parches del sistema de la consola */
    case 0x2347f0: programas_vu0(W(4)); return 1;
    /* disco */
    case 0x121750: lee_disco(W(4), W(5), W(6)); SG(2) = 1; return 1;      /* leer */
    case 0x12ee98: lee_disco(W(4), W(5), W(6)); fin_disco = 3; SG(2) = 1; return 1;      /* leer sin cortar la voz */
    case 0x120f30: case 0x12ef48: case 0x121930: case 0x12f030: case 0x12ee70: SG(2) = 0; return 1;      /* esperar, error, aviso */
    case 0x12f068: SG(2) = aviso; aviso = W(4); return 1;
    case 0x121490: SG(2) = 2; return 1; case 0x1211b0: case 0x121688: case 0x1219c8: case 0x12efe8: SG(2) = 1; return 1;      /* listo */
    case 0x121a80: memset(ram + (W(4) & 0x1ffffff), 0, 8); SG(2) = 1; return 1;
    /* procesador de entrada y salida */
    case 0x11d248: case 0x11d210: case 0x201d58: case 0x11d078: SG(2) = 1; return 1; case 0x11ae20: case 0x11bf48: case 0x11cb40: SG(2) = 0; return 1;
    case 0x11cbc8: SG(2) = iop; iop += (W(4) + 63) & ~63u; return 1; case 0x11ccb0: SG(2) = 0; return 1;
    case 0x11b2f8: E32((W(4) & 0x1ffffff) + 36) = 1; SG(2) = 0; return 1;      /* enlazar servicio */
    case 0x11b4c8: { u32 g = W(11); static u32 ya[64]; static int k; int i; for (i = 0; i < k && ya[i] != W(31); i++); if (i == k && k < 64) { ya[k++] = W(31); di("orden al otro procesador: %u, envía %x+%x recibe %x+%x fin %x ra=%x", W(5), W(7), W(8), W(9), W(10), g, W(31)); } if (W(5) == 2 && !W(8) && W(10) == 16) { u32 d = W(9) & 0x1ffffff; E32(d) = ALIJO; E32(d + 4) = 0x94000; }      /* dónde guarda el juego lo suyo, y cuánto cabe */
        if (W(8) == 16 && W(7)) { u32 o = E32(W(7) & 0x1ffffff), n = W(10), d = W(9) & 0x1ffffff; if (o >= ALIJO && o + n <= sizeof alijo && d + n <= RAM) memcpy(ram + d, alijo + o, n); }
        if (g) llama(g, E32(W(29) & 0x1ffffff), 0, 0); SG(2) = 0; return 1; }
    case 0x11b6b8: SG(2) = 0; return 1; case 0x118e20: for (u32 i = 0, p = W(4) & 0x1ffffff; i < W(5); i++, p += 16) { u32 o = E32(p) & 0x1ffffff, d = E32(p + 4), n = E32(p + 8); if (d >= ALIJO && d + n <= sizeof alijo && o + n <= RAM) memcpy(alijo + d, ram + o, n); }      /* lo que el juego guarda en la otra memoria */
        SG(2) = 1; return 1; case 0x118e10: SG(2) = ~0ull; return 1; case 0x118d80: case 0x119008: return 1;
    /* sonido */
    case 0x12dfb0: contesta_sonido(); SG(2) = 1; return 1; case 0x12e1c8: banco_cb = W(5); banco_arg = W(6); SG(2) = 0; return 1; case 0x12e060: di("banco %u %u ra=%x", W(4), W(5), W(31)); SG(2) = 0x1b0000; return 1; case 0x12e688: di("sonido y espera %u ra=%x", W(4), W(31)); SG(2) = 1; return 1;
    /* imagen, mando y tarjeta */
    case 0x2349b8: case 0x234ac8: return 1;      /* mandar la lista de dibujo y esperarla: no hay a quién */
    case 0x122598: { static int bien, antes = -1; int modo = E32(0x15f6a8), cual = E32(0x15ee84); if (fin_disco) fin_disco = 1; vsync(); if (modo != antes) di("imagen %u: modo %d nivel %d (%llu M)", vsync_n, antes = modo, cual, cuenta / 1000000);
        if (en_nivel > 1 && cual == nivel && !modo) { if (++bien >= 60) listo = 1; } else bien = 0; aprieta = en_nivel > 1 && modo ? vsync_n / 8 & 3 : 0; SG(2) = vsync_n & 1; return 1; }
    case 0x20dff8: case 0x1f856c: return 1; case 0x212658: SG(2) = SG(5); return 1;      /* personajes */ case 0x121b78: SG(2) = 0; return 1;
    case 0x124650: case 0x125218: case 0x125290: SG(2) = 0; return 1; case 0x124b88: case 0x124bc8: SG(2) = 1; return 1; case 0x124ee0: SG(2) = 1; return 1; case 0x124d18: memset(ram + (W(5) & 0x1ffffff), 0xff, 2); if (aprieta == 1) ram[(W(5) & 0x1ffffff) + 1] &= ~0x40; if (aprieta == 3) ram[W(5) & 0x1ffffff] &= ~8;      /* X e Inicio, para pasar las escenas */
        memset(ram + (W(5) & 0x1ffffff) + 2, 0x80, 4); SG(2) = 6; return 1;
    case 0x12d380: SG(2) = 1; return 1;      /* idioma de la consola: inglés */
    case 0x1236f0: SG(2) = 0; return 1;
    case 0x124068: mc = 1; if (W(6)) E32(W(6) & 0x1ffffff) = 0; if (W(7)) E32(W(7) & 0x1ffffff) = 0; if (W(8)) E32(W(8) & 0x1ffffff) = 0; SG(2) = 0; return 1;      /* no hay tarjeta */
    case 0x1238b0: case 0x1239d8: case 0x123a10: case 0x123ac8: case 0x123c30: case 0x123d48: case 0x1241f0: case 0x124340: case 0x124410: case 0x124528: mc = 2; SG(2) = 0; return 1;
    case 0x123f30: if (!mc) { SG(2) = -1; return 1; } if (W(5)) E32(W(5) & 0x1ffffff) = mc; if (W(6)) E32(W(6) & 0x1ffffff) = -10; mc = 0; SG(2) = 1; return 1;
    case 0x209bb8: SG(2) = 0; return 1; case 0x23b670: SG(2) = 0; return 1; case 0x232920: return 1;      /* tarjeta y videos */
    case 0x1ebb48: di("título"); if (nivel) for (int i = 0; i <= nivel; i++) ram[0x13de48 + i] = 1; E32(0x15ee84) = nivel; ram[0x16044c] = ram[0x15ee80]; return 1;      /* el título deja elegido el modo de video que ya hay (PAL): sin esto el juego se pasa a 60 Hz */
    }
    return 0;
}
