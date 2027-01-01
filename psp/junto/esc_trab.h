/* Elegir y ordenar las piezas del escenario: el trabajo que puede hacer la CPU o el segundo procesador (esc_trab.c). */
#ifndef ESC_TRAB_H
#define ESC_TRAB_H
typedef unsigned char eu8; typedef unsigned short eu16; typedef unsigned long eu32;
#define ESC_MAXP 8192
#define ESC_MAXT 513
#define ESC_MAXCAR 256
#define ESC_SAL (64 * 1024)      /* palabras para las listas de los cinco grupos: 4 por pieza (las que se desvanecen, 9) y 4 por textura */
typedef struct { eu32 *mat, *geo; int sig; eu32 modo; } Pieza;      /* modo: 0 opaca; 1..255 mezcla fija; 256 + n: alfa de la planta */
typedef struct { eu32 *geo; eu16 tex, tr; } Trozo;      /* lo que se necesita de cada parte: su lista, su textura y si es translúcida */
typedef struct { eu32 de, nv; eu16 np, cero; float esc; } Modelo;
/* Cambios de detalle y desvanecidos. La PS2 deforma cada modelo hasta que coincide con el siguiente; el GE no puede sin duplicar los vértices, así que los dos
 * modelos se cruzan durante un tercio de segundo: primero entra el nuevo sobre el viejo y después sale el viejo sobre el nuevo. */
typedef struct { eu8 niv, viejo, fase, cero; eu16 vista; } Est;
typedef struct { float e[4], dist; eu16 oc, tipo, m[3]; short moby; float corte[2]; eu32 col; float mat[12]; } EscInst;      /* la misma forma que Inst (dibujo/main.c) */
/* Lo que es de quien trabaja y no se comparte. En el segundo procesador está entero en su memoria propia. */
typedef struct {
    eu32 carga; int cerca_ok, ncerca; eu16 im_v; eu8 ve_ant[128]; short cab[5][ESC_MAXT];
    Pieza *pz; Est *est; eu16 *cerca, *oc; float (*esf)[4];
} EscW;
/* Mezcla de dos cuadros de la textura del mar o de la lava (64 x 64, de 8 bits con paleta) en una de 16 bits. m: 0 a 32 */
typedef struct { const eu32 *qa, *qb; const eu8 *a, *b; eu16 *sal; int m; } EscMez;
void esc_mezcla(const EscMez *z);
/* El encargo de cada imagen. La CPU lo escribe sin caché. */
typedef struct {
    /* tablas del nivel: no cambian mientras se juega */
    const EscInst *I; const float (*esf)[4]; const eu16 *oc; const Modelo *mo; const Trozo *tz; eu32 *const *lmat, *const *ltex; eu32 n0, n01, ni, ntex, carga;
    /* la cámara */
    float X, Y, Z, f[3], r[3], u[3], cx, sx, cy, sy, ini, det; int paso, rev; eu8 ve[128];
    /* dónde se escribe */
    eu32 *sal, (*car)[20]; eu32 *uso;
    EscMez mz;      /* si mz.sal no es 0 */
    /* resultado */
    eu32 *de[5], *a[5]; int npz, ngr[5], ncru, ncar, n_vert, n_obj, binds, falta;
} __attribute__((aligned(64))) EscT;
void esc_trabaja(EscT *t, EscW *w, void (*cede)(void));
void esc_trabaja_me(void *t, unsigned char *mem, unsigned int tam, void (*cede)(void));
#endif
