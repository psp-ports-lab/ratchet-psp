/* Mezcla de sonido en el Media Engine: lo que comparten la CPU (snd_me.c), el ME (snd_me_core.c) y el módulo de kernel que lo
 * arranca (psp/me). Las cachés de los dos procesadores no se ven entre sí: todo esto se lee y escribe sin caché, salvo lo que
 * se indica. */
#ifndef SND_ME_H
#define SND_ME_H

typedef struct {                        /* con el módulo de kernel */
    unsigned int entry, want, taken, asleep;
    int status;                         /* 1: en marcha; negativo: por qué no */
    unsigned int inner, inner_n;        /* código que va en la memoria interna: al despertar se vuelve a poner */
} me_link;

#ifndef ME_KERNEL
enum { ME_PARAM, ME_SWITCH, ME_ADDR, ME_ATTR, ME_REVERB, ME_WRITE, ME_SILENCE };     /* órdenes para el mezclador */
enum { ME_LOAD, ME_MIX, ME_SAVE };                                                       /* trabajos */
#define ME_Q 2048

typedef struct {   /* lo que el módulo de audio puede preguntar de cada voz, más el estado. Con caché: el ME lo baja y la CPU lo suelta */
    unsigned int nax, lsa;
    short env;
    unsigned char state, pad;
} me_voice;
typedef struct {
    me_voice v[48];
    unsigned int endx[2], pad[14];
} __attribute__((aligned(64))) me_mirror;

typedef struct {
    me_link link;
    volatile unsigned int beat, stop, stopped;
    volatile unsigned int req, done;            /* número de trabajo pedido y terminado */
    unsigned int job, tail, n;                  /* tail: hasta dónde leer las órdenes antes de trabajar */
    short *out;                                 /* n * 2 muestras estéreo; con caché del lado del ME, que la baja */
    void *state;                                /* ME_LOAD: copia del estado */
    me_mirror *mirror;
    unsigned int irq, ticks, rv_mode, reparados;
    volatile unsigned int req2, done2; void (*fn)(void *, unsigned char *, unsigned int, void (*)(void)); void *arg;      /* encargos que no son de sonido: uno a la vez */
    struct { unsigned int op, a, b; } q[ME_Q];
#ifdef VEME      /* prueba: el Media Engine comprueba lo que lee. ram: con caché contra sin caché; propia: memoria sin usar con un patrón */
    unsigned int ram_n, ram_mal, ram_dos, propia_n, propia_mal, estado_mal, ej_n;
    struct { unsigned int clase, dir, leido, debia; } ej[12];
#endif
} __attribute__((aligned(64))) me_box;

void me_main(volatile me_box *b);               /* no vuelve hasta que se pide parar */
void me_step(volatile me_box *b);
int me_libre(void), me_encarga(void (*fn)(void *, unsigned char *, unsigned int, void (*)(void)), void *arg), me_termino(void);      /* 1: terminó; 0: sigue; -1: se durmió */

/* ---- Lado de la CPU ---- */
extern volatile int snd_me_on;                  /* las órdenes también van al ME */
void snd_me_push(unsigned int op, unsigned int a, unsigned int b);
#define ME_PUSH(op, a, b) (__builtin_expect(snd_me_on, 0) ? snd_me_push(op, a, b) : (void)0)
int snd_me_block(short *out, int n);            /* mezcla un bloque: -1 si no pudo (que lo haga la CPU); si no, lo que da spu_mix */
void snd_me_frame(int ready);                   /* en cada cuadro del juego */
void snd_me_resume(void);                       /* la consola volvió de reposo */
void snd_me_halt(void);                         /* al salir */
#ifdef SND_DIAG
void snd_diag_wav(void);                        /* guarda en sonido/ lo último que sonó */
#endif
int snd_me_live(void);                          /* ya mezcla solo */
void snd_me_inner(const void *p, unsigned int n);
int snd_me_taken(void);                         /* el programa de Sony ya no está: no hay sceJpeg */
void snd_me_log(void);
#endif
#endif
