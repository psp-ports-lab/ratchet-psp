#pragma once
/* Lo que se ven entre sí la lógica (logica.h), el dibujo (dibujo.h) y el programa (main.c). */
#include <psptypes.h>
#ifndef NIVEL
#define NIVEL 0
#endif
#define COMO_TEXTO_(x) #x
#define COMO_TEXTO(x) COMO_TEXTO_(x)
#define ARCH_NIVEL_(n) nivel_##n.h
#define ARCH_NIVEL(n) ARCH_NIVEL_(n)
#include COMO_TEXTO(ARCH_NIVEL(NIVEL))      /* nivel_N.h */
void reg_vacia(void);
void log_inicia(const char *dir); int log_carga(const char *estado); void log_mando(float x, float y, float rx, float ry, u32 botones, int primero);
void log_prueba(int i); u32 log_cuadro(void); int log_salio(void); void log_estado(const char *n, int f); void log_caza(float *x, float *y, u32 *b); void log_reini(void); void log_perfil(void); void log_lugar(int paso); const float *log_heroe(void); void log_anota(const char *fmt, ...); extern u8 *const log_ram;
#ifdef RECORRE      /* recorrido de prueba: los datos se leen de una carpeta y se escribe en otra */
extern char reg_dir[200]; void rec_sale(const char *por);
#else
#define reg_dir dir
#endif
/* El registro anterior se conserva como X_ant.txt: si el juego se cierra al abrir, volver a abrirlo no borra lo que pasó. */
static inline void reg_guarda(const char *q) { char z[270]; int l = strlen(q); if (l < 5 || l > 256) return; memcpy(z, q, l - 4); strcpy(z + l - 4, "_ant.txt"); sceIoRemove(z); sceIoRename(q, z); sceIoRemove(q); }
void dib_inicia(const char *dir); int dib_nivel(const char *nombre); void dib_texturas(int si); void dib_cielo(int tarde); void log_cielo(void); void dib_orden(int si); void dib_repara(int forzar); void dib_color(int bits); void dib_texto(int k, const char *t); void dib_arma(int k); void dib_manda(int k); void dib_espera(void); void dib_muestra(int k); void dib_foto(const char *nombre, int k);
#define SUELOS 24
typedef struct { u32 m, im; float x, y, z, n[3]; int vale; } Suelo; extern Suelo log_suelos[SUELOS]; extern u32 log_suelo_im;
#ifdef VETOPE      /* prueba: lo máximo que se pide de cada lista con tope, lo que se pierde incluido */
#define PIDE(q, n, tope) do { static int pide_mx; int pide_n = (n); if (pide_n > pide_mx) { pide_mx = pide_n; anota("[tope] %s: %d de %d%s", q, pide_n, (int)(tope), pide_n > (int)(tope) ? " PIERDE" : ""); } } while (0)
#else
#define PIDE(q, n, tope) ((void)0)
#endif
#define MAXC 900      /* con 200 se perdían efectos en nueve planetas; las estelas largas de Rilgar piden 1.120 antes de descartar lo que no se ve */
typedef struct { float p[4][3], uv[4][2]; u32 c[4]; u8 tex, mez, fijo, cero; } Cuadro; extern Cuadro log_cuadros[MAXC];
/* tiras de triángulos con textura que piden los efectos (vidrios, bola de nanotec, propulsores, misiles) */
#if NIVEL == 8 || NIVEL == 11      /* fuego y capas de Batalia, capas de Pokitaru */
#define MAXTI 200
#if NIVEL == 8
#define MAXTV 9600      /* Batalia pide más de 6.500 con varios incendios a la vista */
#else
#define MAXTV 6400
#endif
#else
#define MAXTI 48
#define MAXTV 2600
#endif
typedef struct { float u, v; u32 c; float x, y, z; } VTira; typedef struct { short ini, n; u8 tex, mez, fijo, cero; } Tira; extern VTira log_tv[MAXTV]; extern Tira log_ti[MAXTI]; extern int log_nti, log_ntv, log_ti_falta;
 extern int log_ncuadros; void log_efectos(void); void log_mano(int paso); int log_bombas(void); u32 log_tiempo(void); void log_pierde(void); void log_solo(int lx, int ly, u32 botones);
extern u8 *const log_ram; extern int log_video, log_viaje;      /* pedidos del juego: ver un video, subir a la nave */
int dib_tiene(int clase); void log_punto_datos(u8 **d, u32 *n, u32 *cab), log_punto_pone(const u32 *cab); void dib_uso_parejo(void); void dib_pon(const u16 *m); int log_escena_prueba(int n), log_fundido_escena(void); void log_nave(void); void log_nave_libre(void), log_regresa(u8 *mem, u32 tam); void log_prueba_f(int q), log_llegada(void), log_planetas(int nivel), log_tarjeta(void), log_tarjeta_lee(s32 *q), log_tarjeta_pon(const s32 *q), log_autoguarda(int nivel), log_titulo(int si); int dib_uso(int guarda); u8 *dib_presta(u32 *tam), *dib_otra(void);
typedef struct { int item, bala, precio, hay, max; } Fila; extern u32 log_tienda, log_dialogo; int log_filas(Fila *f, int todo), log_compra(const Fila *f); void log_cierra_tienda(void), log_elige(int item); int log_nuevo(void); u32 log_nombre(int item); const char *dib_txt(u32 id);
typedef struct { int modo, sel, n; Fila f[40]; const char *dice; } Menu; extern Menu dib_menu;      /* 1 tienda, 2 armas y aparatos */
typedef struct { int integrado, vida, vida_max, tornillos, bombas, balas, arma, antes, gira, fps, pausa, opcion, fin, tiempo, muertes, negro, aviso_t; float fps_v; const char *aviso; } Marcador; extern Marcador dib_m; extern int dib_pila, dib_nota_t; extern char dib_nota[64]; extern int dib_rend, dib_nit, dib_grande, dib_ver, log_mando_modo, op_cuadros, op_zona, dib_subt; u32 log_cara(u32 b); void log_botones(u32 b, float *rx, float *ry, u32 *sal), log_camara_sigue(float x, float y, float *rx, float ry, u32 b); int log_en_mapa(void); void *dib_aparta(u32 n);
void log_datos(int *vida, int *vida_max, int *tornillos); void log_puntos(void *memoria); int log_punto_control(int primero); void log_vuelve(void); extern const u32 log_punto_tam;
extern volatile u32 dib_t_fin; extern u32 dib_poses, dib_objetos, dib_vert, dib_t_poses, dib_moviles, dib_binds, dib_piezas;
/* Las sombras pintadas en el terreno están en memoria que el dibujo recicla: se leen aparte al cargar (junto/manchas.h). */
#if NIVEL == 0
#define MA_TAM 31744
#elif NIVEL == 1
#define MA_TAM 27648
#elif NIVEL == 2
#define MA_TAM 11264
#elif NIVEL == 11
#define MA_TAM 5120
#endif
#ifdef MA_TAM
extern u8 log_ma[MA_TAM];
#endif
extern u32 log_dia, log_hud_corte[3]; int log_dia_paso(void); void log_dia_dibuja(void); void dib_arma_dia(int); int log_tienda_abierta(void), log_tienda_paso(void), log_tienda_dibuja(void); void log_tienda_abre(void); void log_prueba_tienda(int); extern float log_fundido; int log_idioma(void), log_menu_pendiente(void), log_menu_solo(void), log_aviso_paso(void), log_modo(void); extern u32 log_hud[2]; void log_hud_arma(void), dib_hud_memoria(void); extern u32 log_cadena[2], log_fondo; extern int log_fondo_pide, log_fondo_falta, log_viaje_a; void log_menu_abre(int estado); int log_menu_puede(void); int log_menu_paso(void); void log_menu_dibuja(void), log_menu_listo(void); void dib_arma_menu(int k);      /* menús originales */
#ifdef EXPLORA
void dib_camara(const float *p, float yaw, float pitch), dib_arma_quieto(int k, float t); int dib_estaciones(int e, float *p);
#endif
u32 log_textos_tam(void); void log_textos_inicia(u8 *m, u32 tam);      /* textos.h */
