/* Controlador de sonido del juego (989snd) hecho de nuevo en C para la PSP, solo con lo que Veldin usa.
 * El comportamiento de los granos, volúmenes, tonos y osciladores sigue al 989snd de OpenGOAL, Copyright (c) 2020-2026 OpenGOAL Team,
 * licencia ISC: ver LICENSE-989snd-OpenGOAL.txt.
 * El hilo del juego solo reserva sonidos y deja órdenes en una cola; todo lo demás pasa en el hilo de sonido. */
#include "snd_irx.h"
#include "snd_spu.h"
#include "snd_me.h"
#include "platform.h"
#include "snd989.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stdarg.h>
#ifdef SND_HOST
typedef signed char s8; typedef short s16; typedef int s32; typedef unsigned char u8; typedef unsigned short u16; typedef unsigned u32;
#define sceKernelDelayThread(x) ((void)(x))
#else
#include <pspkernel.h>
#include <pspaudio.h>
#define u32 unsigned
#define s32 int
#endif
typedef struct { s8 vol, grupo; s16 pan; s8 granos, limite; u16 banderas; u32 pos; } Efecto;
typedef struct { s8 prio, vol, cn, cf; s16 pan; s8 bajo, alto, pbl, pbh; u16 a1, a2, ban; u32 muestra; } Tono;
typedef struct { u8 cual, meta, extra, forma; u16 ciclo, hondo, ban, ini; u32 paso; } Osc;
typedef struct { u32 tipo; s32 espera; union { Tono t; s16 p[16]; s32 n[8]; Osc o; }; } Grano;
typedef struct { int meta, tipo, ban, rango, paso, sig, h1, h2, tic; } Lfo;
enum { LIBRE, PIDE, SUENA };
#define NM 40
typedef struct { volatile int est; volatile int serie; int padre, sonido, grano, cuenta, vol0, pan0, vol, pan, pm, pb, cvol, cpan, cpm, cpb, lvol, lpan, lpm, lpb, grupo, fin, salta, tocar, saltar, nac; s8 reg[4]; Lfo lfo[4]; const Efecto *e; } Son;
typedef struct { int son, serie; const Tono *t; int vol, pan, izq, der, grupo, tope, ini; } Voz;
typedef struct { u32 sector, pos, bytes, rep; } Pista;
#define NS 3                                /* dos de música, porque al cambiar de pista suena un puente sobre la que se va, y una de habla */
#define HABLA 2
#define ANILLO 0xA800                       /* 1,7 s; las tres caben entre las muestras y la reverberación */
#define VOZ_S 45                            /* las tres últimas voces del chip son para música y habla */
typedef struct { volatile int est; volatile int serie; int vol, grupo; u32 leido, falta; int mitad, listo, pausa; const Pista *p, *sig; int bucle; } Cinta;      /* est: 0 libre, 1 pedida, 2 cargada, 3 sonando, 4 parar */
static Son S[NM]; static Voz V[48]; static Cinta C[NS]; static Efecto *E; static Grano *G; static int nE, nG; static u32 base = 0x5000; static Pista P[40]; static int nP;
static int maestro[16]; static s8 regb[16]; static volatile int pausa; static int tics, series; static u32 azar = 12345;
static volatile struct { int op, h, m, v, p, pm, pb; } Q[1024]; static volatile u32 qe, ql;
static u32 cinta_ini(void) { return 0x1C0000; }
static int al(void) { azar = azar * 1103515245 + 12345; return azar >> 1 & 0x7fffffff; }
static int rec(int x, int a, int b) { return x < a ? a : x > b ? b : x; }
static int gira(int p) { p %= 360; return p < 0 ? p + 360 : p; }
enum { QUEDA_V = 0x7fffffff, PAN_INI = -1, QUEDA_P = -2 };
#define ENT(c, v, r) ((c) | (v) << 1 | (r) << 8)
static void reg(int v, int r, int x) { spu_set_param(ENT(v / 24, v % 24, r), x & 0xffff); }
static void volumen(int v, int l, int r, int grupo)
{
    int m = grupo < 15 ? maestro[grupo & 15] : 1024, x[2] = { l, r }; for (int i = 0; i < 2; i++) { int q = x[i] >= 0x7fff ? 0x7ffe : x[i]; q = q * m / 1024; reg(v, i, q * q / 0x7ffe >> 1); }
}
static void lado(int v1, int v2, int v3, int pan, int *l, int *r)
{
    int v = v1 * 258 * v2 / 127 * v3 / 127, t = gira(pan); t = t >= 270 ? t - 270 : t + 90;      /* 0: izquierda, 90: centro, 180: derecha, más: atrás */
    float a = (t < 180 ? t : t - 180) * 3.14159265f / 360; int A = v * cosf(a), B = v * sinf(a); if (t < 180) *l = A, *r = B; else *l = B, *r = A;
}
static int tono(const Tono *t, int pb, int pm, int n60)
{
    int x = (n60 << 7) + pm + (pb >= 0 ? t->pbh * (pb << 7) / 0x7fff : t->pbl * (pb << 7) / 0x8000), cn = t->cn, ps1 = cn >= 0; if (!ps1) cn = -cn;
    float p = 4096 * powf(2, (x + (u8)t->cf - (cn << 7)) / 1536.f); if (ps1) p = p * 44100 / 48000; return p > 0x3fff ? 0x3fff : (int)p;
}
static void granos(Son *s);
static int nuevo(int sonido, int vol, int pan, int pm, int pb, int v0, int p0, const s8 *r, int padre, Son *s)      /* prepara un sonido ya reservado */
{
    const Efecto *e = E + sonido; memset(s->lfo, 0, sizeof s->lfo); s->e = e; s->sonido = sonido; s->padre = padre; s->vol0 = v0 == -1 ? e->vol : v0; s->pan0 = p0 == -1 ? e->pan : p0; s->vol = vol == QUEDA_V ? 1024 : vol; s->pan = pan == PAN_INI || pan == QUEDA_P ? s->pan0 : pan;
    s->pm = s->cpm = pm; s->pb = s->cpb = pb; s->lvol = s->lpan = s->lpm = s->lpb = 0; s->grupo = e->grupo; s->fin = s->salta = s->tocar = s->saltar = 0; s->nac = tics; s->grano = 0; if (r) memcpy(s->reg, r, 4); else memset(s->reg, 0, 4);
    s->cvol = rec(s->vol * s->vol0 >> 10, 0, 127); s->cpan = gira(s->pan); s->cuenta = G[e->pos / 40].espera; s->est = SUENA; for (int i = 0; s->cuenta <= 0 && !s->fin && i < 64; i++) granos(s); return 1;
}
static void suelta_voz(int v, int ya) { if (V[v].son < 0) return; if (ya) reg(v, 0, 0), reg(v, 1, 0); spu_set_switch(ENT(v / 24, 0, 0x16), 1 << v % 24); }
#define VOCES(s) for (int v = 0; v < VOZ_S; v++) if (V[v].son == (s) - S)
static void aplica(Son *s)
{
    int v1 = rec((s->vol * s->vol0 >> 10) + s->lvol, 0, 127), p1 = gira(s->pan + s->lpan); if (v1 == s->cvol && p1 == s->cpan) return; s->cvol = v1; s->cpan = p1;
    VOCES(s) { lado(127, v1, V[v].vol, p1 + V[v].pan, &V[v].izq, &V[v].der); volumen(v, V[v].izq, V[v].der, V[v].grupo); }
}
static int plazo(const Tono *t, int paso);
static void afina(Son *s)
{
    s->cpm = s->pm + s->lpm; s->cpb = rec(s->pb + s->lpb, -32768, 32767);
    VOCES(s) { int p = tono(V[v].t, s->cpb, s->cpm, 60); reg(v, 2, p); if (V[v].tope) { int q = plazo(V[v].t, p); if (q && V[v].ini + q > V[v].tope) V[v].tope = V[v].ini + q; } }      /* más grave dura más: el plazo se alarga */
}
static void hijos(Son *s, int op, int a, int b);
static void pon_vol(Son *s, int vol, int pan) { if (vol != QUEDA_V) s->vol = vol >= 0 ? vol : -1024 * vol / 127; if (pan == PAN_INI) s->pan = s->e->pan; else if (pan != QUEDA_P) s->pan = pan; aplica(s); hijos(s, 0, s->vol * s->vol0 / 127, pan); }
static void pon_pb(Son *s, int pb) { s->pb = pb; afina(s); hijos(s, 1, pb, 0); }
static void pon_pm(Son *s, int pm) { s->pm = pm; afina(s); hijos(s, 2, pm, 0); }
static void para(Son *s) { s->fin = 1; VOCES(s) suelta_voz(v, 0); hijos(s, 3, 0, 0); }
static void hijos(Son *s, int op, int a, int b) { for (int i = 0; i < NM; i++) if (S[i].est == SUENA && S[i].padre == s - S) { if (op == 0) pon_vol(S + i, a, b); if (op == 1) pon_pb(S + i, a); if (op == 2) pon_pm(S + i, a); if (op == 3) para(S + i); } }
static int valor(Son *s, int x, int d) { if (x >= 0) return x; int r = x >= -4 ? s->reg[-x - 1] : x == -5 ? al() % d : regb[(-x - 6) & 15]; return x == -5 ? r : d == 360 ? 360 * abs(r) / 127 : abs(r); }
static s8 *registro(Son *s, int r) { return r < 0 ? regb + ((-r - 1) & 15) : s->reg + (r & 3); }
static void toca(Son *s, const Tono *t)
{
    int v = -1, peor = 1 << 30, cual = -1; for (int i = 0; i < VOZ_S; i++) { if (V[i].son < 0) { v = i; break; } int f = V[i].izq + V[i].der + (V[i].t->prio << 9); if (f < peor) peor = f, cual = i; } if (v < 0) v = cual; if (t->ban & 8) return;      /* ruido: Veldin no lo usa */
    s->cvol = rec((s->vol * s->vol0 >> 10) + s->lvol, 0, 127); s->cpan = gira(s->pan + s->lpan); Voz *w = V + v; w->son = s - S; w->t = t; w->grupo = s->grupo; { int q = plazo(t, tono(t, s->cpb, s->cpm, 60)); w->tope = q ? tics + q : 0; w->ini = tics; } w->vol = valor(s, t->vol, 127); w->pan = gira(valor(s, t->pan, 360));
    lado(127, s->cvol, w->vol, s->cpan + w->pan, &w->izq, &w->der); volumen(v, w->izq, w->der, w->grupo); reg(v, 2, tono(t, s->cpb, s->cpm, 60)); reg(v, 3, t->a1); reg(v, 4, t->a2);
    spu_set_addr(ENT(v / 24, v % 24, 0x20), base + t->muestra); spu_set_switch(ENT(v / 24, 0, 0x15), 1 << v % 24);
}
/* En la consola algunos sonidos de una sola vez (los del menú) se quedaban prendidos para siempre: 29 de los 40 lugares ocupados y ya no sonaban los
 * enemigos. Se mide cada muestra una vez: si no es un bucle, tiene un plazo (el doble de lo que dura más un segundo) y al vencer se corta. */
static u16 *largos; static int colgadas; static volatile int revisa;
static int plazo(const Tono *t, int paso)
{
    if (!largos || paso < 64) return 0; int k = ((const u8 *)t - (const u8 *)G) / 40; if (k < 0 || k >= nG) return 0;
    if (!largos[k]) { const u8 *m = spu_st.ram + base + t->muestra, *z = spu_st.ram + cinta_ini(); int n = 0; while (m < z && !(m[1] & 1)) m += 16, n++; largos[k] = m >= z || m[1] & 2 || n > 65000 ? 65535 : n + 1; }
    return largos[k] == 65535 ? 0 : (int)(largos[k] * 28ll * 4096 / paso * 240 / 48000) * 2 + 240;
}
static void vence(int v)
{
    const spu_voice *p = spu_v + v; if (colgadas++ < 20) { psp_log("voz %d colgada: sonido %d, estado %x, volumen %d, va en %x, repite en %x, empieza en %x, marca %x, ME %d", v, S[V[v].son].sonido, p->state, p->env, p->nax, p->lsa, base + V[v].t->muestra, spu_st.ram[p->nax + 1], snd_me_on); revisa = 1; }
    reg(v, 0, 0); reg(v, 1, 0); suelta_voz(v, 1); V[v].son = -1;
}
static void busca_marca(Son *s, const Grano *g, int m) { for (int i = 0; i < s->e->granos; i++) if (g[i].tipo == 35 && g[i].p[0] == m) { s->grano = i - 1; return; } }
static void granos(Son *s)
{
    Grano *g = G + s->e->pos / 40, *x = g + s->grano; int n = s->e->granos, r = 0, i;
    switch (x->tipo) {
    case 1: case 9: toca(s, &x->t); break;
    case 4: { const Osc *o = &x->o; Lfo *l = s->lfo + (o->cual & 3); memset(l, 0, sizeof *l); l->meta = o->meta; if (!l->meta) break; l->tipo = o->forma; l->ban = o->ban; l->paso = o->paso; if (l->tipo == 2) l->h1 = o->ciclo; if (l->tipo == 5) l->h1 = -(al() & 0x7fff) * (al() & 1), l->h2 = 1; l->sig = (o->ban & 2 ? al() & 0x7ff : o->ini) << 16;
        l->rango = ((l->meta == 1 ? s->e->vol : l->meta == 2 ? 180 : l->meta == 3 ? 6096 : 0x7fff) * o->hondo) >> 10; break; }
    case 5: { int id = x->n[3]; if (id < 0 || id >= nE || !E[id].granos) break; for (i = NM - 1; i >= 0 && S[i].est; i--); if (i < 0) break; S[i].serie = 0;      /* desde el final: el hilo del juego reserva desde el principio y así no eligen el mismo */ nuevo(id, s->vol * s->vol0 / 127, s->pan, s->pm, s->pb, rec(valor(s, x->n[0], 127), 0, 127), valor(s, x->n[1], 360), s->reg, s - S, S + i); break; }
    case 6: for (i = 0; i < NM; i++) if (S[i].est == SUENA && S[i].padre == s - S && S[i].sonido == x->n[3]) para(S + i); break;
    case 8: { int id = x->n[3]; VOCES(s) suelta_voz(v, 1); if (id < 0 || id >= nE || !E[id].granos) break; s->e = E + id; s->vol0 = s->e->vol; s->pan0 = s->e->pan; s->grupo = s->e->grupo; s->cuenta = G[s->e->pos / 40].espera; s->grano = 0; s->salta = 0; return; }
    case 22: for (i = s->grano - 1; i >= 0; i--) if (g[i].tipo == 21) { s->grano = i - 1; break; } break;
    case 23: for (i = s->grano + 1; i < n; i++) if (g[i].tipo == 22) { s->grano = i; break; } break;
    case 24: s->fin = 1; break;
    case 25: { int k = al() % x->p[0]; if (k == x->p[2] && ++k >= x->p[0]) k = 0; x->p[2] = k; s->grano += k * x->p[1]; s->tocar = x->p[1] + 1; s->saltar = (x->p[0] - 1 - k) * x->p[1]; s->salta = 1; break; }
    case 26: if (x->n[0] > 0) r = al() % x->n[0]; break;
    case 27: pon_pb(s, x->p[0] * (int)(0xffffll * (al() % 0x7fff) / 0x7fff - 0x8000) / 100); break;
    case 28: pon_pb(s, x->p[0] >= 0 ? 0x7fff * x->p[0] / 127 : 0x8000 * x->p[0] / 128); break;
    case 29: pon_pb(s, rec(s->cpb + 0x7fff * x->p[0] / 127, -32768, 32767)); break;
    case 30: *registro(s, x->p[0]) = x->p[1]; break;
    case 31: *registro(s, x->p[0]) = al() % (x->p[2] - x->p[1] + 1) + x->p[1]; break;
    case 32: case 33: { s8 *q = registro(s, x->p[0]); *q = rec(*q + (x->tipo == 32 ? 1 : -1), -128, 127); break; }
    case 34: { int q = *registro(s, x->p[0]), c = x->p[2]; if (x->p[1] == 0 ? q >= c : x->p[1] == 1 ? q != c : c >= q) s->grano++; break; }
    case 36: busca_marca(s, g, x->p[0]); break;
    case 37: busca_marca(s, g, al() % (x->p[1] - x->p[0] + 1) + x->p[0]); break;
    case 38: { int hay = 0; VOCES(s) hay = 1; if (hay) s->grano--, r = 1; break; }
    case 39: { int a = x->p[2]++; if (x->p[2] >= x->p[0]) x->p[2] = 0; s->grano += x->p[1] * a; s->tocar = x->p[1] + 1; s->saltar = (x->p[0] - 1 - a) * x->p[1]; s->salta = 1; break; }
    case 40: { s8 *q = registro(s, x->p[1]); *q = rec(*q + x->p[0], -128, 127); break; }
    case 41: VOCES(s) suelta_voz(v, 0); break;
    case 42: VOCES(s) suelta_voz(v, 1); break;
    case 43: s->grano = n - 1; break;
    case 44: *registro(s, x->p[1]) = *registro(s, x->p[0]); break;
    }
    if (s->salta && --s->tocar == 0) s->grano += s->saltar, s->salta = 0;
    if (++s->grano >= n) { s->fin = 1; return; } s->cuenta = g[s->grano].espera + r;
}
static int onda(Lfo *l)
{
    int p = l->sig >> 16, r = 0; l->sig += 2 * l->paso; if (l->sig > 0x7ffffff) l->sig -= 0x8000000; p &= 2047;
    switch (l->tipo) { case 1: r = 32767 * sinf(p * 3.14159265f / 1024); break; case 2: r = p >= l->h1 ? -32767 : 32767; break; case 3: r = p < 512 ? 0x7fff * p / 512 : p >= 1536 ? 0x7fff * (p - 1536) / 512 - 0x7fff : 0x7fff - 65534 * (p - 512) / 1024; break;
    case 4: r = p >= 1024 ? 0x7fff * (p - 1024) / 1024 - 0x7fff : 0x7fff * p / 1023; break; case 5: if (p >= 1024 && l->h2) l->h2 = 0, l->h1 = 2 * ((al() & 0x7fff) - 0x3fff); else if (p < 1024 && !l->h2) l->h2 = 1, l->h1 = -(al() & 0x7fff) * (al() & 1); r = l->h1; break; }
    return l->ban & 1 ? -r : r;
}
static void tic(void)      /* 240 por segundo */
{
    tics++; for (int v = 0; v < VOZ_S; v++) if (V[v].son >= 0 && !spu_v[v].state
#ifdef NOFIN
        && S[V[v].son].sonido < 272
#endif
        ) V[v].son = -1; for (int v = 0; v < VOZ_S; v++) if (V[v].son >= 0 && V[v].tope && tics - V[v].tope > 0) vence(v);
    for (int i = 0; i < NM; i++) {
        Son *s = S + i; if (s->est != SUENA) continue;
        for (int k = 0; k < 4; k++) { Lfo *l = s->lfo + k; if (!l->meta || !(++l->tic & 1)) continue; int o = onda(l), x;
            if (l->meta == 1) { x = (int)((long long)l->rango * (o - 0x7fff) >> 16); if (x != s->lvol) s->lvol = x, aplica(s); } else if (l->meta == 2) { x = (int)((long long)l->rango * o >> 15); if (x != s->lpan) s->lpan = x, aplica(s); }
            else if (l->meta == 3) { x = (int)((long long)l->rango * o >> 15); if (x != s->lpm) s->lpm = x, afina(s); } else if (l->meta == 4) { x = (int)((long long)l->rango * o >> 15); if (x != s->lpb) s->lpb = x, afina(s); } }
        if (s->fin) { int hay = 0; VOCES(s) hay = 1; for (int j = 0; j < NM; j++) if (S[j].est == SUENA && S[j].padre == i) hay = 1; if (!hay) s->padre = -1, s->est = LIBRE; continue; }
        s->cuenta--; for (int k = 0; s->cuenta <= 0 && !s->fin && k < 64; k++) granos(s);
    }
}
/* ---- música y habla: anillo de 64 KB en la memoria del chip, que otro hilo va llenando por mitades ---- */
/* Las voces de los cinco idiomas están aparte, en voces.bin: su posición lleva el bit más alto. */
#define DE_VOCES 0x80000000u
static u32 *voces; static int nvoces; static Pista voz_p[NS];
static const Pista *busca_voz(int c, u32 sector) { int a = 0, z = nvoces; while (a < z) { int m = (a + z) / 2; if (voces[m * 3] < sector) a = m + 1; else z = m; } if (a >= nvoces || voces[a * 3] != sector) return 0; voz_p[c] = (Pista){ sector, voces[a * 3 + 1] | DE_VOCES, voces[a * 3 + 2], 0 }; return voz_p + c; }
static const Pista *pista_de(int c, u32 sector) { for (int i = 0; i < nP; i++) if (P[i].sector == sector) return P + i; return busca_voz(c, sector); }
static u32 cinta_dir(int c) { return 0x1C0000 + c * ANILLO; }
static int cinta_pide(int c, u32 sector, int vol, int grupo, int pausada, int primera);
static void cinta_vol(int c) { int v = 0x7ffe * rec(C[c].vol, 0, 1024) / 1024; volumen(VOZ_S + c, v * 23170 / 32768, v * 23170 / 32768, C[c].grupo); }
static int cinta_lee(int c, int mitad, int (*lee)(u32 pos, void *a, int n))
{
    static u8 b[ANILLO / 2] __attribute__((aligned(64))); Cinta *t = C + c; int n = 0; while (n < (int)sizeof b) { int k = t->p->bytes - t->leido; if (!k) { if (t->sig) t->p = t->sig, t->sig = 0; else if (!t->bucle || !t->p->bytes) break; t->leido = 0; continue; } if (k > (int)sizeof b - n) k = sizeof b - n; if (lee(t->p->pos + t->leido, b + n, k) != k) return 0; t->leido += k; n += k; }
    int fin = n < (int)sizeof b; if (fin) { memset(b + n, 0, sizeof b - n); b[n + 1] = 1; for (int i = n + 16; i < (int)sizeof b; i += 16) b[i + 1] = 1; } if (!mitad) b[1] |= 4; else if (!fin) b[sizeof b - 15] = 3;
    spu_write(cinta_dir(c) + mitad * (ANILLO / 2), b, sizeof b); t->mitad = mitad; return 1;
}
static volatile int inicial, vista84; static u32 suma0;      /* inicial: 1 falta poner la primera pista, 2 sonando, 0 el juego ya la paró */ static u32 suma(void) { const u32 *p = (const u32 *)(spu_st.ram + base), *z = (const u32 *)(spu_st.ram + cinta_ini()); u32 s = 0; for (; p < z; p++) s = (s << 1 | s >> 31) ^ *p; return s; }
static void cintas(int (*lee)(u32, void *, int))      /* en su propio hilo: la tarjeta puede tardar */
{
    if (revisa) { revisa = 0; static int n; if (n++ < 3) psp_log("memoria de sonidos: %s", suma() == suma0 ? "intacta" : "CAMBIADA"); }
    if (inicial == 1 && !C[0].est && !pausa) { inicial = 2; cinta_pide(0, P[0].sector, 1024, 1, 0, 1); }
    for (int c = 0; c < NS; c++) { Cinta *t = C + c; int v = VOZ_S + c;
        if (t->est == 4) { spu_set_switch(ENT(1, 0, 0x16), 1 << (v - 24)); reg(v, 0, 0); reg(v, 1, 0); if (t->est == 4) t->est = 0; continue; }
        if (t->est == 1) { t->leido = 0; if (!cinta_lee(c, 0, lee) || !cinta_lee(c, 1, lee)) { t->est = 0; continue; } cinta_vol(c); reg(v, 2, 0x1000 * 44100 / 48000); reg(v, 3, 0x000f); reg(v, 4, 0x1fc0); spu_set_addr(ENT(1, v - 24, 0x20), cinta_dir(c)); if (t->est == 1) t->est = 2; }
        if (t->est == 2 && !t->pausa) { spu_set_switch(ENT(1, 0, 0x15), 1 << (v - 24)); t->est = 3; continue; }
        if (t->est == 3) { if (!spu_v[v].state) { t->est = 0; continue; } int m = (spu_v[v].nax - cinta_dir(c)) >= ANILLO / 2; if (m == t->mitad && (t->leido < t->p->bytes || t->sig || t->bucle)) cinta_lee(c, !m, lee); }
    }
}
static int cinta_pide(int c, u32 sector, int vol, int grupo, int pausada, int primera)
{
    static u32 ult; static int ule = -1; int falta = 1; for (int i = 0; i < nP; i++) falta &= P[i].sector != sector; if (falta) falta = !busca_voz(c, sector); if (sector != ult || C[c].est != ule) { ult = sector; ule = C[c].est; psp_log("pista %u%s, vol %d, grupo %d, estado %d", sector, falta ? " (no esta)" : "", vol, grupo, C[c].est); }
    /* Mientras espera una voz, el juego calla los efectos. Por eso siempre se contesta: si la pista no está en sonido.bin se toca una vacía,
     * y si la anterior sigue ocupada se corta (el juego vuelve a pedir en el paso siguiente). */
    static const Pista nada; if (c == HABLA && C[c].est && C[c].est != 4) { C[c].est = 4; return 0; }
    { const Pista *o = pista_de(c, sector); C[c].p = o ? o : &nada; C[c].sig = primera && nP > 1 ? P + 1 : 0; C[c].bucle = primera; C[c].vol = vol; C[c].grupo = grupo; C[c].pausa = pausada; C[c].leido = 0; if (!(++series & 0xffff)) series++; C[c].serie = primera ? 0 : series & 0xffff; C[c].est = 1; return 0x04000000 | C[c].serie << 8 | c; }
}
/* ---- lado del juego ---- */
/* En las escenas el juego manda más de mil órdenes de volumen entre dos tandas de sonido, y casi todas repiten la anterior. Solo cuenta la
 * última de cada sonido o grupo: si la anterior sigue sin leer se cambia ahí mismo. Si el hilo de sonido la leyó mientras tanto, va una nueva. */
static u32 pend[4][NM];
static int junta(int op, int h, int m, int v, int p, int pm, int pb)
{
    int k = op == 9 ? 0 : op == 21 ? 1 : op == 33 ? 2 : op == 34 ? 3 : -1, i = h & 255; if (k < 0 || i >= NM) return 0;
    u32 x = pend[k][i]; if (x && x - 1 - ql < qe - ql) { volatile __typeof__(Q[0]) *q = Q + (x - 1 & 1023);
        if (q->op == op && q->h == h) { if (op != 33 || m & 1) q->v = v; if (m & 6) q->p = p; if (m & 8) q->pm = pm; if (m & 16) q->pb = pb; q->m |= m; __asm__ volatile("" ::: "memory"); if (x - 1 - ql < qe - ql) return 1; } }
    pend[k][i] = qe + 1; return 0;
}
static int perdidas; static int encola(int op, int h, int m, int v, int p, int pm, int pb) { if (junta(op, h, m, v, p, pm, pb)) return 1; u32 e = qe; if (e - ql >= 1024) { perdidas++; return 0; } Q[e & 1023].op = op; Q[e & 1023].h = h; Q[e & 1023].m = m; Q[e & 1023].v = v; Q[e & 1023].p = p; Q[e & 1023].pm = pm; Q[e & 1023].pb = pb; __asm__ volatile("" ::: "memory"); qe = e + 1; return 1; }
static Son *de(int h) { int i = h & 255; return h >> 24 == 5 && i < NM && S[i].est && S[i].serie == (h >> 8 & 0xffff) ? S + i : 0; }
/* La música que ya sonaba en la copia de memoria tiene un número del controlador original: es el canal 0 mientras el juego no la pare. */
static Cinta *cinta(int h) { if ((h & 0xff000000) == (int)0x84000000) { if (inicial) vista84 = 1; return inicial ? C : 0; }
    int i = h & 255; return h >> 24 == 4 && i < NS && C[i].est && C[i].est != 4 && C[i].serie == (h >> 8 & 0xffff) ? C + i : 0; }
static int vistas[128]; static int listo;
unsigned snd_orden(int o, const int *a, int bytes)
{
    if (!listo) return 0; if (o >= 0 && o < 128) vistas[o]++; Son *s; Cinta *c;
#ifdef VEORD
    if (o != 9 && o != 25 && o != 50 && (o != 33 || vistas[33] % 40 == 0)) psp_log("orden %d: %x %x %x %x %x", o, a[0], a[1], a[2], a[3], a[4]);
#endif
    switch (o) {
    case 9: if (a[0] >= 0 && a[0] < 16 && maestro[a[0]] != a[1]) encola(9, a[0], 0, a[1], 0, 0, 0); return 1;
    case 17: { int id = a[1]; if (id < 0 || id >= nE || !E[id].granos) return 0; const Efecto *e = E + id;
        if ((e->banderas & 8) && e->limite > 0) { int n = 0; Son *peor = 0; for (int i = 0; i < NM; i++) if (S[i].est && S[i].serie && S[i].sonido == id && !S[i].fin) { n++; if (!peor || ((e->banderas & 16) && S[i].vol < peor->vol) || ((e->banderas & 32) && S[i].nac < peor->nac)) peor = S + i; }
            if (n >= e->limite) { if (!(((e->banderas & 16) && peor->vol < a[2]) || (e->banderas & 32))) return 0; encola(21, 5 << 24 | peor->serie << 8 | (peor - S), 0, 0, 0, 0, 0); } }
        int i = 0; while (i < NM && S[i].est) i++; if (i == NM) return 0; if (!(++series & 0xffff)) series++; S[i].serie = series & 0xffff; S[i].sonido = id; S[i].vol = a[2]; S[i].fin = 0; S[i].padre = -1; S[i].est = PIDE; int h = 5 << 24 | S[i].serie << 8 | i; if (!encola(17, h, id, a[2], a[3], a[4], a[5])) { S[i].est = LIBRE; return 0; } return h; }
    case 21: if ((s = de(a[0]))) encola(21, a[0], 0, 0, 0, 0, 0); else if ((c = cinta(a[0]))) { if (c == C && inicial) inicial = 0; if (c->est) c->est = 4; } return 1;
    case 24: snd_calla(); return 1;
    case 25: return (s = de(a[0])) || cinta(a[0]) ? a[0] : 0;
    case 33: if ((s = de(a[0]))) { encola(33, a[0], a[1], a[2], a[3], a[4], a[5]); return a[0]; } if ((c = cinta(a[0]))) { if (a[1] & 1) encola(34, c - C, 0, a[2], 0, 0, 0); return a[0]; } return 0;
    /* a[5]: la pista a la que sigue, en el mismo canal; a[6]: 1 empieza en pausa, 4 se repite */
    case 44: if ((c = cinta(a[5]))) { const Pista *q = pista_de(c - C, a[0]); if (!q) return 0; c->bucle = a[6] >> 2 & 1; c->sig = q; return a[5]; }
        { int k = HABLA; if (a[4] == 1) { if (inicial && !vista84) { inicial = 0; if (C[0].est) C[0].est = 4; }
            k = !C[0].est && !inicial ? 0 : !C[1].est ? 1 : C[0].est == 4 && !inicial ? 0 : C[1].est == 4 ? 1 : inicial || (C[1].serie - C[0].serie & 0xffff) > 0x8000 ? 1 : 0; }
        return cinta_pide(k, a[0], a[2] >> 16, a[4], a[6] & 1, 0); }
    case 45: if ((c = cinta(a[0]))) c->pausa = 1; return 1;
    case 46: if ((c = cinta(a[0]))) c->pausa = 0; return a[0];
    case 50: if (!(c = cinta(a[0]))) return 0; return c->p && !c->bucle && !c->sig ? (c->p->bytes - c->leido + ANILLO / 2) / 16 * 28 / 735 : 100000;      /* en sesentavos de segundo */
    case 79: return (c = cinta(a[0])) && c->est >= 2;
    case 22: snd_pausa(1); return 1; case 23: snd_pausa(0); return 1;
    default: return 1;
    }
}
void snd_calla(void) { for (int i = 0; i < NM; i++) if (S[i].est && S[i].serie) encola(21, 5 << 24 | S[i].serie << 8 | i, 0, 0, 0, 0, 0); if (C[HABLA].est) C[HABLA].est = 4; }
void snd_pausa(int si) { pausa = si; }
/* Se corta aquí mismo y se espera a que el hilo de la música lo haga. Si solo se dejara un aviso, el hilo lo leería cuando la escena de llegada ya
 * pidió su voz, la cortaría, y el juego la espera para siempre. */
void snd_reinicia(void)
{
    if (listo) { inicial = 0; for (int i = 0; i < 100; i++) { int hay = 0; for (int c = 0; c < NS; c++) if (C[c].est) C[c].est = 4, hay = 1; if (!hay) break; sceKernelDelayThread(5000); } vista84 = 0; inicial = 1; }
    pausa = 0;
}
static void ordenes(void)
{
    while (ql != qe) { volatile __typeof__(Q[0]) *q = Q + (ql & 1023); Son *s = de(q->h);
        switch (q->op) {
        case 9: maestro[q->h] = q->v; for (int v = 0; v < VOZ_S; v++) if (V[v].son >= 0 && V[v].grupo == q->h) volumen(v, V[v].izq, V[v].der, V[v].grupo); for (int c = 0; c < NS; c++) if (C[c].est >= 2 && C[c].grupo == q->h) cinta_vol(c); break;
        case 17: if (s) nuevo(q->m, q->v, q->p, q->pm, q->pb, -1, -1, 0, -1, s); break;
        case 21: if (s) para(s); break;
        case 33: if (s && s->est == SUENA) { if (q->m & 7) pon_vol(s, q->m & 1 ? q->v : QUEDA_V, q->m & 6 ? q->p : QUEDA_P); if (q->m & 8) pon_pm(s, q->pm); if (q->m & 16) pon_pb(s, q->pb); } break;
        case 34: C[q->h].vol = q->v; if (C[q->h].est >= 2) cinta_vol(q->h); break;
        }
        __asm__ volatile("" ::: "memory"); ql++; }
}
static void antes_bloque(int n) { static int r; ordenes(); for (r += n * 240; r >= 22050; r -= 22050) tic(); }
void snd_bloque(short *out, int n) { antes_bloque(n); spu_mix(out, n); }
int snd_irx_idle(void) { return 1; }
static int prepara(const u8 *cab, u8 *ram, void *cache, u32 ncache, int (*lee)(u32, void *, int))      /* tras leer la cabecera de 4096 bytes */
{
    const u32 *h = (const u32 *)cab; if (memcmp(cab, "SND1", 4)) return 0; nE = h[1]; nG = h[3]; nP = h[7]; if (nP > 40 || base + h[5] > cinta_dir(0)) return 0; E = malloc(nE * 12); G = malloc(nG * 40); memcpy(P, cab + h[8], nP * 16);
    if (!E || !G || lee(h[2], E, nE * 12) != nE * 12 || lee(h[4], G, nG * 40) != nG * 40) return 0;
    spu_init(ram); spu_cache(cache, ncache); if (lee(h[6], ram + base, h[5]) != (int)h[5]) return 0;
    for (int i = 0; i < 48; i++) V[i].son = -1; for (int i = 0; i < NM; i++) S[i].padre = -1; for (int i = 0; i < 16; i++) maestro[i] = 716; for (int c = 0; c < 2; c++) for (int r = 9; r <= 10; r++) spu_set_param(ENT(c, 0, r), 0x3fff); spu_set_param(ENT(1, 0, 0x0d), 0x7fff); spu_set_param(ENT(1, 0, 0x0e), 0x7fff);
    spu_set_param(ENT(1, 0, 8), 0xffc); largos = calloc(nG, 2); suma0 = suma(); listo = 1; inicial = 1; return 1;
}
#ifdef SND_HOST      /* en la PC: el intérprete le pasa las órdenes y se guarda un WAV */
static FILE *arch; static int lee_arch(u32 p, void *a, int n) { fseek(arch, p, SEEK_SET); return fread(a, 1, n, arch); }
volatile int snd_me_on; void snd_me_push(unsigned a, unsigned b, unsigned c) {} unsigned long long snd_usec(void) { return 0; }
int snd_abre(const char *d) { static u8 cab[4096]; arch = fopen(d, "rb"); return arch && fread(cab, 1, 4096, arch) == 4096 && prepara(cab, malloc(0x200000), malloc(SND_CACHE_SIZE), SND_CACHE_SIZE, lee_arch); }
void snd_cuadro_pc(FILE *wav) { static int r; short b[512]; cintas(lee_arch); for (r += 441; r >= 64; r -= 64) { snd_bloque(b, 64); fwrite(b, 4, 64, wav); } }
void snd_informe(void) { for (int i = 0; i < 128; i++) if (vistas[i]) printf("orden %d: %d\n", i, vistas[i]); }
#else
char g_dir[200]; extern void log_anota(const char *, ...);
void psp_log(const char *f, ...) { char t[256]; va_list a; va_start(a, f); vsnprintf(t, sizeof t, f, a); va_end(a); log_anota("%s", t); }
unsigned long long snd_usec(void) { return sceKernelGetSystemTimeWide(); }
static SceUID arch = -1, arch_v = -1; static char ruta[256], ruta_v[256];
static int lee_arch(u32 p, void *a, int n)
{
    if (p & DE_VOCES) {
        p &= ~DE_VOCES; if (arch_v >= 0) { sceIoLseek32(arch_v, p, PSP_SEEK_SET); int r = sceIoRead(arch_v, a, n); if (r == n) return r; sceIoClose(arch_v); }
        arch_v = sceIoOpen(ruta_v, PSP_O_RDONLY, 0); if (arch_v < 0) return -1; sceIoLseek32(arch_v, p, PSP_SEEK_SET); return sceIoRead(arch_v, a, n);
    }
    sceIoLseek32(arch, p, PSP_SEEK_SET); int r = sceIoRead(arch, a, n); if (r == n) return r;
    sceIoClose(arch); arch = sceIoOpen(ruta, PSP_O_RDONLY, 0); if (arch < 0) return -1; sceIoLseek32(arch, p, PSP_SEEK_SET); return sceIoRead(arch, a, n);      /* al volver del reposo el archivo queda cerrado */
}
static u32 costo, ncosto, peor, tarde_s, hueco, tope, sat; static int maxv; int psp_snd_on;
#define BLK 256
#define SAL (BLK * 4)
static int hilo_mezcla(SceSize z, void *p)
{
    static short out[2][SAL * 2] __attribute__((aligned(64))), lo[BLK * 2] __attribute__((aligned(64))); int ch = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, SAL, PSP_AUDIO_FORMAT_STEREO); __asm__ volatile("ctc1 $0, $31");
    for (int k = 0;; k ^= 1) {
        for (int j = 0; j < SAL; j += 2 * BLK) {
            if (pausa) { memset(out[k] + 2 * j, 0, BLK * 8); ordenes(); continue; }
            u32 t = sceKernelGetSystemTimeLow(); antes_bloque(BLK); if (snd_me_block(out[k] + 2 * j, BLK) < 0) { spu_mix(lo, BLK); spu_up2(lo, out[k] + 2 * j, BLK); }
            t = sceKernelGetSystemTimeLow() - t; costo += t; ncosto++; if (t > peor) peor = t; int a = spu_active(); if (a > maxv) maxv = a;
        }
#ifdef GRABA      /* para revisar en el emulador lo que suena */
        static SceUID gr = -2; if (gr == -2) { char q[256]; snprintf(q, sizeof q, "%s/sonido.raw", g_dir); gr = sceIoOpen(q, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777); } sceIoWrite(gr, out[k], sizeof out[k]);
#endif
        { static u32 ta; u32 t = sceKernelGetSystemTimeLow(); if (ta && t - ta > 45000) { tarde_s++; if (t - ta > hueco) hueco = t - ta; } ta = t; const short *o = out[k]; for (int j = 0; j < SAL * 2; j += 8) { u32 a = abs(o[j]); if (a > tope) tope = a; if (a >= 32700) sat++; } }      /* 45 ms sin entregar: se oyó un corte */
        if (ch < 0 || sceAudioOutputPannedBlocking(ch, PSP_AUDIO_VOLUME_MAX, PSP_AUDIO_VOLUME_MAX, out[k]) < 0) sceKernelDelayThread(SAL * 1000 / 44);
    }
}
static int hilo_cintas(SceSize z, void *p) { for (;;) { cintas(lee_arch); sceKernelDelayThread(60000); } }
int sceKernelVolatileMemLock(int, void **, int *);
int snd_abre(const char *d)
{
    static u8 cab[4096] __attribute__((aligned(64))); char *q = ruta; void *m = 0; int n = 0; strncpy(g_dir, d, sizeof g_dir - 1); int l = strlen(g_dir); snprintf(ruta, sizeof ruta, "%ssonido.bin", d); if (l && g_dir[l - 1] == '/') g_dir[l - 1] = 0;
    if ((arch = sceIoOpen(q, PSP_O_RDONLY, 0)) < 0) { psp_log("falta sonido.bin: sin sonido"); return 0; } if (sceKernelVolatileMemLock(0, &m, &n) < 0 || n < 0x400000) { psp_log("sin memoria para el sonido"); return 0; }
#ifdef ME_HILO
    me_local = (u8 *)m + 0x300000;
#endif
    if (sceIoRead(arch, cab, 4096) != 4096 || !prepara(cab, m, (u8 *)m + 0x200000, SND_CACHE_SIZE, lee_arch)) { psp_log("sonido.bin no sirve"); return 0; } sceKernelDcacheWritebackAll();
    snprintf(ruta_v, sizeof ruta_v, "%s../voces.bin", d); arch_v = sceIoOpen(ruta_v, PSP_O_RDONLY, 0); u32 hv[2]; if (arch_v >= 0 && sceIoRead(arch_v, hv, 8) == 8 && !memcmp(hv, "VOZ1", 4) && (voces = malloc(hv[1] * 12))) { if (sceIoRead(arch_v, voces, hv[1] * 12) == (int)hv[1] * 12) nvoces = hv[1]; } psp_log("voces: %d", nvoces);
    sceKernelStartThread(sceKernelCreateThread("cintas", hilo_cintas, 0x16, 0x4000, PSP_THREAD_ATTR_USER, 0), 0, 0); sceKernelStartThread(sceKernelCreateThread("sonido", hilo_mezcla, 0x14, 0x4000, PSP_THREAD_ATTR_USER, 0), 0, 0); psp_snd_on = 1; psp_log("sonido: %d efectos, %d pistas", nE, nP); return 1;
}
void snd_informe(void)
{
    if (!ncosto) return; int s = 0; for (int i = 0; i < NM; i++) s += S[i].est != 0; psp_log("sonido: %u us por bloque de 11,6 ms (peor %u), voces %d, sonidos %d, ordenes 17:%d 33:%d 44:%d", costo / ncosto, peor, maxv, s, vistas[17], vistas[33], vistas[44]); { char t[200]; int n = 0; t[0] = 0; for (int i = 0; i < NM && n < 170; i++) if (S[i].est) { int nv = 0, en = 0, es = 0, a1 = 0, a2 = 0; VOCES(S + i) nv++, en = spu_v[v].env, es = spu_v[v].state, a1 = V[v].t->a1, a2 = V[v].t->a2; n += snprintf(t + n, sizeof t - n, " %d:%ds%s%s v%d e%d s%x %04x %04x g%d", S[i].sonido, (tics - S[i].nac) / 240, S[i].fin ? "F" : "", S[i].serie ? "" : "h", nv, en, es, a1, a2, S[i].grano); } psp_log("suenan%s", t); }      /* sonido, segundos, F: terminando, h: hijo, voces, grano */
    psp_log("salida: %u cortes (el mayor %u us), volumen máximo %u, saturadas %u, órdenes perdidas %d, colgadas %d, voz de ayuda %d, grupos %d %d %d %d", tarde_s, hueco, tope, sat, perdidas, colgadas, C[HABLA].est, maestro[0], maestro[1], maestro[2], maestro[3]); tarde_s = hueco = tope = sat = 0; costo = ncosto = peor = maxv = 0; snd_me_log();
}
#endif
