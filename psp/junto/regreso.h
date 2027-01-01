/* Volver a un planeta. La memoria con la que empieza cada nivel (.mem) se tomó sin nada guardado y con el planeta ya en marcha, pero la PS2 mira lo guardado al crear los
 * objetos: no crea los que ya se rompieron, crea otros cuando un grupo está vencido, y varios se arman distinto en su primer paso (puertas, personajes, premios).
 * regreso.bin (tools/regreso.py) trae cada objeto como estaba justo antes de su primer paso. Aquí se aplican las mismas reglas que en InitLevel y se vuelve a dar el primer paso
 * solo a los que dependen de lo guardado; los demás quedan como estaban. Lo usan el juego y el simulador de la PC, que lo compara con un arranque de verdad.
 *
 * Quien lo incluye define: E32, REG_BASE (lista de objetos), REG_LLAMA(función, a, b), REG_AVANZA, REG_PONE, REG_BORRA y REG_ANOTA. */
typedef struct { char m[4]; u32 nreg, nrel, datos, nst, base, tam, grupos; } RegCab;
typedef struct { short clase, id, s6, s7, ind, nada; u8 gru, regla, lee, x; u32 tam, datos; } RegObj;      /* datos: 0 si nunca hace falta rehacerlo */
typedef struct { u16 de, tipo; u32 en; int val; } RegRel;      /* tipo 0: número de otro objeto; 1: dirección dentro de sus propias variables; 2: objeto que creó en su primer paso (lugar y clase); 3: integrante de un grupo (de: grupo, en: su lista, val: objeto, y 0x8000 en el último) */
static int reg_crea(const RegObj *g, int planeta, short *a, short *b)
{
    int ap = g->regla, hecho = E32(0x14c290 + planeta * 256 + (g->id >> 5) * 4) >> (g->id & 31) & 1; *a = *b = g->s6; if (!ap) return 1;
    if (ap & 3) { if (g->gru < 16 && ram[0x14c150 + planeta * 16 + g->gru] == 255) { *a = *b = g->s7; return ap & 2; } if (!(ap & 1)) return 0; if (hecho) *a = (g->s6 + 1) / 2; return 1; }
    if (ap & 8) return 1;      /* solo por esta visita */
    return (ap & 12) != 4 || !hecho;
}
/* contador de tornillos ya dados por los enemigos que vuelven a salir: 64 por planeta, se toma uno la primera vez (func_L00_00286068) */
static int reg_cuenta(int planeta, int id) { for (int k = 63; k >= 0; k--) { short *h = (short *)(ram + 0x14d690 + planeta * 256 + k * 4); if (*h == id + 1) return k; if (!*h) { *h = id + 1; return k; } } return -1; }
static void reg_quita(u32 q) { if (ram[q + 0x20] < 128) { REG_LLAMA(REG_BORRA, q, 0); E32(q + 0x38) = E32(q + 0x3c) = 0; } }      /* la función del juego: también lo saca de la rejilla de búsqueda. +0x38 es desde qué cuadro se puede reusar el lugar */
static u32 reg_final;      /* cuánto se tomó del final de la memoria */
/* mem: el archivo entero, que se puede soltar al terminar. pas: un hueco de 3 * nreg * 2 bytes. */
static int regresa(u8 *mem, short *pas, int planeta)
{
    RegCab *c = (RegCab *)mem; RegObj *o = (RegObj *)(c + 1); RegRel *l = (RegRel *)(o + c->nreg); u32 B = REG_BASE; int n = c->nreg, muertos = 0, nuevos = 0, rehechos = 0, faltan = 0, repuestos = 0;
    if (memcmp(c->m, "REG1", 4) || B != c->base) { REG_ANOTA("regreso.bin no es de este nivel"); return 0; }
    short *lugar = pas, *ga = pas + n, *gb = pas + 2 * n; memcpy(ram + 0x15fd08, ram + 0x14c150 + planeta * 16, 16);
#define REG_CREA 0x4000
    /* 1. quién existe y en qué lugar de la lista. Los que en la primera visita no están toman el sitio de uno que ya no está */
    for (int i = 0; i < n; i++) { int s = reg_crea(o + i, planeta, ga + i, gb + i); lugar[i] = s ? o[i].ind >= 0 ? o[i].ind : -2 : -1; if (!s && o[i].ind >= 0) { u32 q = B + o[i].ind * 256; if (ram[q + 0x20] < 128) muertos++; reg_quita(q); o[i].x = 1; } }
    for (u32 k = 0; k < c->nrel; k++) if (l[k].tipo == 2) { RegObj *g = o + l[k].de; u32 q = B + l[k].en * 256; if ((g->x == 1 || g->lee || g->regla & 16) && *(short *)(ram + q + 0xa6) == l[k].val) reg_quita(q); }
    /* Las variables de los que ya no están se juntan cuando son vecinas y de ahí se reparte: las de un nuevo pueden ser más grandes que las de cualquiera de ellos */
    static struct { u32 a, n; } libre[256]; int nl = 0; for (int i = 0; i < n; i++) if (o[i].x == 1 && o[i].tam && o[i].datos) { u32 v = *(u32 *)(mem + o[i].datos + 0x78); if (nl && libre[nl - 1].a + libre[nl - 1].n == v) libre[nl - 1].n += o[i].tam; else if (nl < 256) libre[nl].a = v, libre[nl++].n = o[i].tam; }
    u32 tope = 0x1ff0000, piso = E32(0x160250); if (piso < 0x1800000 || piso > tope) piso = 0x1f80000; piso += 0x10000;      /* desde ahí van las listas de dibujo de las escenas */
    for (int i = 0, j = 0; i < n; i++) if (lugar[i] == -2) { u32 t = o[i].tam + 15 & ~15, v = 0; int m = -1; while (j < n && o[j].x != 1) j++; for (int k = 0; k < nl && t; k++) if (libre[k].n >= t && (m < 0 || libre[k].n < libre[m].n)) m = k;
            u32 pide = t && m < 0 && j < n && o[i].datos && tope - t > piso;      /* sin hueco: del final de la memoria, bajo la pila, que ni el juego ni el port usan */
            if (j == n || !o[i].datos || t && m < 0 && !pide) { lugar[i] = -1; if (faltan++ < 8) REG_ANOTA("regreso: sin %s para la clase %d, id %d, %u bytes", j == n ? "lugar" : !o[i].datos ? "datos" : "memoria", o[i].clase, o[i].id, (unsigned)t); continue; } if (pide) v = tope -= t; else if (t) v = libre[m].a, libre[m].a += t, libre[m].n -= t; o[j].x = 2; lugar[i] = o[j].ind; *(u32 *)(mem + o[i].datos + 0x78) = v; o[i].x = 4; nuevos++; }
    /* 2. a quién se rehace: los que leen lo guardado, los nuevos y los que apuntan a alguien que cambió de sitio */
    for (int i = 0; i < n; i++) if (lugar[i] >= 0 && (o[i].lee || o[i].regla & 16)) o[i].x = 4;
    /* Con la misión hecha quedan en pie algunos que en la primera visita su dueño borra al empezar (los perros que trae la nave de Kerwan): el dueño ya no se crea */
    for (int i = 0; i < n; i++) if (lugar[i] >= 0 && lugar[i] == o[i].ind && !o[i].x && o[i].datos && o[i].regla & 2 && o[i].gru < 16 && ram[0x14c150 + planeta * 16 + o[i].gru] == 255 && ram[B + lugar[i] * 256 + 0x20] >= 128) { o[i].x = 4; repuestos++; }
    for (u32 k = 0; k < c->nrel; k++) if (l[k].tipo == 0 && lugar[l[k].de] >= 0 && (u32)l[k].val < (u32)n && lugar[l[k].val] != o[l[k].val].ind) o[l[k].de].x = 4;
    /* Los que ya anduvieron guardan direcciones de otros (las cajas apiladas, la de arriba y la de abajo). Si ese otro ya no está o se rehace por esto, también se rehacen */
    static u8 cam[512]; memset(cam, 0, sizeof cam); for (int i = 0; i < n; i++) if (o[i].ind >= 0 && o[i].ind < 4096 && (o[i].x == 1 || o[i].x == 2)) cam[o[i].ind >> 3] |= 1 << (o[i].ind & 7);
    for (u32 k = 0; k < c->nrel; k++) if (l[k].tipo == 2 && l[k].en < 4096 && ram[B + l[k].en * 256 + 0x20] >= 128) cam[l[k].en >> 3] |= 1 << (l[k].en & 7);
    for (int otra = 1, v_ = 0; otra && v_ < 8; v_++) { otra = 0; for (int i = 0; i < n; i++) { if (lugar[i] < 0 || o[i].x == 4) continue; u32 v = E32(B + lugar[i] * 256 + 0x78); if (!v) continue;
            for (u32 k = 0; k + 4 <= o[i].tam; k += 4) { u32 d = E32(v + k) - B; if (d & 255 || d >> 8 >= 4096 || !(cam[d >> 11] >> (d >> 8 & 7) & 1)) continue; if (!o[i].datos) { E32(v + k) = 0; continue; } o[i].x = 4; cam[lugar[i] >> 3] |= 1 << (lugar[i] & 7); otra = 1; break; } } }
    static struct { u32 en, a; } vec[1024]; int nv = 0;      /* direcciones de vecinos que siguen: algunas las escribe el vecino en su primer paso, y ese no se repite */
    for (int i = 0; i < n; i++) { if (lugar[i] < 0) continue; u32 q = B + lugar[i] * 256; if (o[i].x == 4 && o[i].datos) { u32 v = *(u32 *)(mem + o[i].datos + 0x78); u32 rej = E32(q + 0xa0);
            if (v && o[i].ind >= 0) for (u32 k = 0; k + 4 <= o[i].tam && nv < 1024; k += 4) { u32 d = E32(v + k) - B; if (!(d & 255) && d >> 8 < 4096 && !(cam[d >> 11] >> (d >> 8 & 7) & 1) && ram[B + d + 0x20] < 128) vec[nv].en = v + k, vec[nv++].a = B + d; }
            memcpy(ram + q, mem + o[i].datos, 256); E32(q + 0xa0) = rej; *(int *)(ram + q + 0xac) = lugar[i]; *(int *)(ram + q + 0xa8) = lugar[i] << 16; if (v) memcpy(ram + v, mem + o[i].datos + 256, o[i].tam); if (o[i].regla & 16) { ram[q + 0xb1] = reg_cuenta(planeta, o[i].id); } }
        *(short *)(ram + q + 0xb4) = ga[i]; *(short *)(ram + q + 0xb6) = gb[i]; }
    for (u32 k = 0; k < c->nrel; k++) { if (l[k].tipo > 1) continue; RegObj *g = o + l[k].de; int s = lugar[l[k].de]; if (s < 0 || g->x != 4 || !g->datos) continue; u32 v = E32(B + s * 256 + 0x78); if (v) E32(v + l[k].en) = l[k].tipo ? v + l[k].val : (u32)l[k].val < (u32)n ? (u32)lugar[l[k].val] : (u32)l[k].val; }
    /* los grupos se arman con los que existen, como InitLevel; uno vacío no tiene lista */
    for (u32 k = 0; k < c->nrel; k++) if (l[k].tipo == 3) { u32 e = l[k].en, z = e; for (;; k++) { int j = l[k].val & 0x7fff, s = j < n ? lugar[j] : -1; if (s >= 0) *(short *)(ram + z) = s, z += 2; if (l[k].val & 0x8000 || k + 1 >= c->nrel) break; } if (z > e) *(short *)(ram + z - 2) |= 0x8000; E32(c->grupos + l[k].de * 4) = z > e ? e : 0; }
    /* 3. su primer paso, en el orden de la lista, como la función que lo hace en la PS2 */
    for (int s = 0; s < (int)c->nst; s++) for (int i = 0; i < n; i++) { if (lugar[i] != s || o[i].x != 4 || !o[i].datos) continue; u32 q = B + s * 256; if (ram[q + 0x20] & 128) break; if (!(E32(q + 0x34) & 0x40)) REG_LLAMA(REG_AVANZA, q, 0); u32 f = E32(q + 0x74); if (f) REG_LLAMA(f, q, 0); if (!(E32(q + 0x34) & 4)) REG_LLAMA(REG_PONE, q, 0); rehechos++; break; }
    for (int k = 0; k < nv; k++) if (!E32(vec[k].en) && ram[vec[k].a + 0x20] < 128) E32(vec[k].en) = vec[k].a;
    reg_final = 0x1ff0000 - tope;
    REG_ANOTA("regreso: %d ya no estan, %d nuevos (%d sin sitio), %d rehechos, %d que su dueño borraba", muertos, nuevos, faltan, rehechos, repuestos); return 1;
}
