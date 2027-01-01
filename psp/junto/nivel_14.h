/* Nivel 14. Direcciones de su propia memoria (las halla work/nivel.py); reubica.py no toca los archivos nivel_*.h */
#define BASE_DATOS 0x6b0000
#define HUECOS { { BASE_DATOS + 0x0, BASE_DATOS + 0x249200 }, { BASE_DATOS + 0x3d1240, BASE_DATOS + 0x3fc780 }, { BASE_DATOS + 0x7f13c0, BASE_DATOS + 0xd02940 }, { BASE_DATOS + 0x11b6080, BASE_DATOS + 0x1447900 } }
#define PARTES { { 0x12f000, 0x1fdf00 }, { 0x672000, 0x678000 }, { 0x13b3000, 0x13b4000 }, { 0x1eb4000, 0x1f0b000 }, { 0x1f14000, 0x1f16000 }, { 0x1f52000, 0x1f64000 }, { RAM, RAM + 16384 } }
#define PUNTO_KB 1600
#define ESTADOS { "nivel14" }
#define NESTADOS 1
#define FIN_DATOS (BASE_DATOS + 0x11b6080)
#define PUNTOS_SOLOS
#define AG_MAR 002ac5b8
#define AG_MAR_UV 0x1cbdc0
#define AG_OJO 0x1675c0
#define AG_FRENTE 0x1677d0
#define AGUA "agua.h"
#define CIELO_F 0x2462d8      /* el cielo de este planeta: su función, y las que dibujan una capa, abren, cierran y ponen las estrellas */
#define CIELO_CAPA 00293118
#define CIELO_ABRE 00292f50
#define CIELO_CIERRA 00292fe0
