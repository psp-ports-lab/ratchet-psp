/* Prueba de la historia (-DHISTORIA): en cada planeta cumple la condición de cada paso que abre otro planeta (llegar al infobot, hablar, que caiga el jefe)
 * y deja que el código del juego haga lo demás: escenas, video y abrir el planeta. Anota "[historia] ... ABRE" o "NO ABRE". */
#ifndef NIVEL
#define NIVEL 0
#endif
typedef struct { u8 n, p, modo; s16 clase; } Hist;      /* modos: b infobot, c charla, s escena con condición propia */
#ifdef APARATOS      /* lo mismo con los aparatos: O quien lo da hablando, B el que se recoge; `p` es el objeto */
static const Hist HI[] = { {2,26,'B',1005}, {2,5,'O',786}, {2,30,'O',788}, {3,2,'O',909}, {3,12,'O',890}, {4,9,'B',1120}, {5,23,'O',925}, {6,22,'B',1016}, {6,29,'O',1105}, {8,27,'O',1283}, {9,7,'B',1290}, {10,28,'B',18}, {11,3,'O',90}, {11,6,'O',114}, {12,4,'O',328}, {14,21,'B',1354}, {14,32,'O',851}, {15,34,'B',1388}, {16,31,'O',1455}, {16,33,'O',1377} };
#define HI_BASE 0x13d5c8
#else
#define HI_BASE 0x13de48
static const Hist HI[] = { {0,1,'c',834}, {1,2,'c',774}, {1,3,'s',790}, {3,4,'b',750}, {4,6,'c',1190}, {5,7,'c',919}, {6,5,'b',750}, {7,8,'s',436}, {8,9,'c',1144}, {8,10,'c',1130}, {10,11,'b',750}, {10,12,'b',750},
    {12,13,'s',1267}, {13,14,'s',1353}, {14,15,'c',924}, {15,16,'s',1446}, {15,17,'s',1419}, {17,18,'b',750} };
#endif
#define H_PASOS 6000
#define REG_BORRA_ 0x24fba0      /* mark_moby_for_removal */
static u32 hi_quita(u32 i) { if (i == 0xffffffff) return 0; u32 m = E32(0x160098) + i * 256; if (ram[m + 0x20] < 0x80) { juego(REG_BORRA_, m, 0); return 1; } return 0; }
static void hi_vol(u32 i) { if (i < 4096) log_lleva(&EF(E32(0x1601ac) + i * 128 + 0x30)); }
void log_historia(u32 *b)
{
    static int k = -1, t, fin, tras; static u32 n, ua; if (++n < 150 || fin) return;
    if (k < 0 || (t > H_PASOS && !E32(0x15f6a8)) || tras > 400) {
        if (k >= 0) anota("[historia] %d abre %d (clase %d): %s en %d pasos", HI[k].n, HI[k].p, HI[k].clase, ram[HI_BASE + HI[k].p] ? "ABRE" : "NO ABRE", t);
        for (k++; k < (int)(sizeof HI / sizeof *HI) && HI[k].n != NIVEL; k++) ;
        t = tras = 0; ua = 0; if (k >= (int)(sizeof HI / sizeof *HI)) { fin = 1; anota("[bot] LISTO historia"); return; }
        ram[HI_BASE + HI[k].p] = 0;
    }
    t++; if (!ram[HI_BASE + HI[k].p] || E32(0x15f6a8)) tras = 0; else if (!tras++) anota("[historia] %d: abierto, se espera a que acabe la escena", t);
    const Hist *h = HI + k; u32 md = E32(0x15f6a8), m = 0; if (n == 150) E32(0x15ee98) = 300000; E32(0x13f450 + 0x22a8) = E32(0x15eea0);
    for (u32 q = E32(0x160098); q < E32(0x1600a0) && ram[q + 0x20] != 255; q += 256) if (*(s16 *)(ram + q + 0xa6) == h->clase && ram[q + 0x20] < 0x80 && (h->modo != 'b' || ram[E32(q + 0x78) + 4] == h->p)) { m = q; if (h->modo != 'b' || ram[q + 0x20] != 1) break; }
    if (!m) { if (t % 1000 == 1) anota("[historia] %d: no hay clase %d", t, h->clase); return; }
    u32 v = E32(m + 0x78), e = ram[m + 0x20] | md << 8 | ((h->modo == 'c' || h->modo == 'O') ? (u32)(EU16(v + 0x36) & 255) << 16 | (u32)(EU16(v + 4) & 255) << 24 : 0);
    if (e != ua) { static int w; ua = e; if (w++ < 150) anota("[historia] %d: estado %d, modo %d, charla %d/%d, en %.0f %.0f %.0f", t, ram[m + 0x20], (int)md, (int)(e >> 16 & 255), (int)(e >> 24), EF(m + 0x10), EF(m + 0x14), EF(m + 0x18)); }
    *b = 0; if (md || tras) return;
    if (h->modo == 'b') { if (t == 20 && ram[m + 0x20] < 8) { ram[m + 0x20] = 2; *(u16 *)(ram + m + 0x34) &= ~0x41; } if (ram[m + 0x20] < 8 && t % 50 == 25) log_lleva(&EF(m + 0x10)); }
    if ((h->modo == 'c' || h->modo == 'O')) { float a = EF(m + 0x48), p[3] = { EF(m + 0x10) + cosf(a) * 1.5f, EF(m + 0x14) + sinf(a) * 1.5f, EF(m + 0x18) + .1f };
        if (t % 100 == 1 && h->clase != 1377) log_lleva(p); EF(HEROE + 0x18) = a > 0 ? a - 3.14159f : a + 3.14159f; if (t % 50 < 3) *b = 0x10; }
    if (h->modo == 'B' && t % 50 == 25) log_lleva(&EF(m + 0x10));
#ifdef APARATOS
    /* condiciones de cada uno, como si ya se hubiera ganado o vencido lo que piden */
    if (h->clase == 1105) for (u32 q = E32(0x160098); q < E32(0x1600a0) && ram[q + 0x20] != 255; q += 256) if (*(s16 *)(ram + q + 0xa6) == 0x33b && ram[q + 0x20] < 0x80) juego(REG_BORRA_, q, 0);      /* ranas */
    if (h->clase == 788 && t > 2500) *(s16 *)(ram + v + 4) = 2;      /* ganó la carrera */
    if (h->clase == 1283 && t > 2500 && ram[m + 0x20] <= 2) { ram[m + 0x20] = 1; *(s16 *)(ram + v + 4) = 3; }      /* ganó en el cañón */
    if (h->clase == 114) { ram[0x14c150 + NIVEL * 16 + E32(v + 0x118)] = 255; if (ram[m + 0x20] >= 3 && ram[m + 0x20] < 14) ram[m + 0x20] = 14; }
    if (h->clase == 1455 && t > 2500 && ram[m + 0x20] == 1) ram[m + 0x20] = 4;      /* ganó el desafío */
    if (h->clase == 1377 && t % 50 == 25) hi_vol(E32(v + 0x160));
    if (h->clase == 786) ram[0x13d490] = 1;      /* la pieza que pide */
#endif
    if (h->modo == 's') switch (h->clase) {
        case 436: if (ram[m + 0x20] == 4 && t % 50 == 0) hi_vol(E32(v)); if (ram[m + 0x20] == 8) { hi_quita(E32(v + 12)); if (t % 50 == 0) hi_vol(E32(v + 4)); } break;
        case 1353: if (ram[m + 0x20] == 4 && t % 50 == 0) hi_vol(E32(v)); if (ram[m + 0x20] == 7) hi_quita(E32(v + 20)); break;
        case 1419: { u32 o = E32(0x160098) + E32(v + 8) * 256; if (ram[m + 0x20] == 0) { ram[o + 0x20] = 3; if (t % 50 == 0) hi_vol(E32(v)); } } break;
        case 790: if (ram[m + 0x20] == 1 && t % 50 == 0) hi_vol(E32(v + 16)); if (ram[m + 0x20] == 4) for (int i = 0; i < 3; i++) hi_quita(E32(v + 20 + i * 4)); break;
        case 1446: if (t > 60 && ram[m + 0x20] < 4) { ram[m + 0x20] = 4; E32(v + 0x15c) = 5; } break;
        case 1267: if (t % 100 == 1 && ram[m + 0x20] < 4) { float p[3] = { EF(m + 0x10), EF(m + 0x14), EF(m + 0x18) + 1 }; log_lleva(p); } if (ram[m + 0x20] == 4 && t % 200 == 199 && E32(v + 0x94) != 0xffffffff) hi_quita(E32(v + 0x94)); break;
    }
}
