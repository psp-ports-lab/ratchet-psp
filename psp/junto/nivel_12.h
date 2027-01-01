/* Nivel 12. Direcciones de su propia memoria (las halla work/nivel.py); reubica.py no toca los archivos nivel_*.h */
#define BASE_DATOS 0x690000
#define HUECOS { { BASE_DATOS + 0x0, BASE_DATOS + 0x322900 }, { BASE_DATOS + 0x385fc0, BASE_DATOS + 0x3c3d40 }, { BASE_DATOS + 0x576000, BASE_DATOS + 0xaf4000 }, { BASE_DATOS + 0xf72180, BASE_DATOS + 0x1245940 } }
#define PARTES { { 0x12f000, 0x20d700 }, { 0x3d6000, 0x3d7000 }, { 0x651000, 0x659000 }, { 0x1184000, 0x1185000 }, { 0x1e86000, 0x1f17000 }, { 0x1f36000, 0x1f55000 }, { RAM, RAM + 16384 } }
#define PUNTO_KB 1856
#define ESTADOS { "nivel12" }
#define NESTADOS 1
#define FIN_DATOS (BASE_DATOS + 0xf72180)
#define PUNTOS_SOLOS
#define AG_ESTANQUE 002bce88
#define AG_CUAL 0x1612a0
#define AG_TABLA 0x1caf80
#define AG_TABLA2 0x1cb260
#define AG_OJO 0x1672c0
#define AG_FRENTE 0x1674d0
#define AGUA "agua.h"
#define CIELO_F 0x257060      /* el cielo de este planeta: su función, y las que dibujan una capa, abren, cierran y ponen las estrellas */
#define CIELO_CAPA 002a3638
#define CIELO_ABRE 002a3470
#define CIELO_CIERRA 002a3500
