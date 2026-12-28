/* titulo_pc sonido99.bin game.elf titulo.pcm: corre en la PC. Toca los cinco sonidos de la pantalla de título en los cuadros que dice el juego y guarda la
 * mezcla (44100 Hz, dos canales), porque en la consola el banco cargado en ese momento es el de Veldin. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
int snd_abre(const char *); void snd_cuadro_pc(FILE *); unsigned snd_orden(int, const int *, int);
void psp_log(const char *f, ...) { }
typedef struct { int ini, fin, son, voz; } Pista; typedef struct { float cerca, lejos; int vl, vc, bmin, bmax; unsigned char rep, ban; short num; int banco; } Def;
static unsigned char *elf; static void *en(unsigned a) { unsigned p = *(unsigned *)(elf + 28); int t = *(unsigned short *)(elf + 42), n = *(unsigned short *)(elf + 44); for (int i = 0; i < n; i++) { unsigned *h = (unsigned *)(elf + p + i * t); if (h[0] == 1 && a >= h[2] && a < h[2] + h[4]) return elf + h[1] + a - h[2]; } exit(3); }
int main(int c, char **v)
{
    if (c < 4) return 2; FILE *f = fopen(v[2], "rb"); if (!f) return 3; fseek(f, 0, SEEK_END); long l = ftell(f); rewind(f); elf = malloc(l); if (fread(elf, 1, l, f) != l) return 3; fclose(f);
    if (!snd_abre(v[1])) { puts("no se pudo leer el banco"); return 4; } Pista *p = en(0x1863b0); Def *d = en(0x186200); FILE *w = tmpfile(); int voz[8] = { 0 };
    for (int t = 0; t < 1398; t++) {
        for (int i = 0; p[i].ini != -1 && i < 8; i++) if (t == p[i].ini) { Def *q = d + p[i].son; int a[6] = { 1, q->num, 1024, 0, 0, q->bmin }; voz[i] = snd_orden(17, a, 24); printf("cuadro %d: sonido %d, repite %d, voz %x, volumen %d, tono %d %d\n", t, q->num, q->rep, voz[i], q->vc, q->bmin, q->bmax); } else if (t == p[i].fin + 1 && voz[i]) { int a[6] = { voz[i] }; snd_orden(21, a, 24); }
        snd_cuadro_pc(w);
    }
    long n = ftell(w) / 4; short *s = malloc(n * 4 + 4); rewind(w); if (fread(s, 4, n, w) != n) return 5; s[n * 2] = s[0]; s[n * 2 + 1] = s[1]; f = fopen(v[3], "wb"); int tope = 0;
    for (long i = 0; i < n; i++) { short o[4] = { s[i * 2], s[i * 2 + 1], (s[i * 2] + s[i * 2 + 2]) / 2, (s[i * 2 + 1] + s[i * 2 + 3]) / 2 }; fwrite(o, 2, 4, f); if (abs(o[0]) > tope) tope = abs(o[0]); }
    printf("%.1f s, tope %d\n", n / 22050., tope); return fclose(f) || !tope;
}
