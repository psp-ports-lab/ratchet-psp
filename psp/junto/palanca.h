/* Centro de la palanca. La de muchas PSP no vuelve al centro: queda recostada hasta que se mueve la primera vez (`consola_v33`: 181 138 al empezar), y Ratchet camina solo.
 * - Al empezar, la primera posición quieta por 0,4 s decide: si está corrida, es el centro.
 * - Después, a 30 o 40 del centro hacen falta 3 s; más lejos 12, porque 3 también los aguanta un pulgar que camina despacio y Ratchet se frenaba.
 * - A menos de 30 no hace falta, lo cubre la zona muerta, y correr el centro le quitaba recorrido a ese lado. Al volver ahí se usa el centro de fábrica.
 * Devuelve 1 si acaba de tomar un centro nuevo. */
typedef struct { int px, py, cx, cy, visto, ya; unsigned tq; } Palanca;
static int palanca_centro(Palanca *q, int lx, int ly, unsigned ahora)
{
    if (!q->ya) { q->ya = 1; q->tq = ahora; q->px = lx; q->py = ly; q->cx = q->cy = 128; }
    if (abs(lx - q->px) > 2 || abs(ly - q->py) > 2) { q->px = lx; q->py = ly; q->tq = ahora; }
    float r = hypotf(lx - 128, ly - 128); unsigned quieta = ahora - q->tq;
    if (r < (op_zona < 30 ? op_zona - 2 : 30)) { q->cx = q->cy = 128; if (quieta > 400000 && (lx != 128 || ly != 128)) q->visto = 1; return 0; }      /* 128 128 exacto es que todavía no hay lectura */
    if (r >= 75) { if (!q->visto) q->cx = q->cy = 128; q->visto = 1; return 0; }
    if (!q->visto && quieta <= 400000) { q->cx = lx; q->cy = ly; return 0; }      /* mientras decide no camina */
    if (quieta <= (!q->visto ? 0 : r < 40 ? 3000000u : 12000000u)) return 0;
    if (!q->visto) { q->visto = 1; return 1; } if (abs(lx - q->cx) <= 4 && abs(ly - q->cy) <= 4) return 0;
    q->cx = lx; q->cy = ly; return 1;
}
