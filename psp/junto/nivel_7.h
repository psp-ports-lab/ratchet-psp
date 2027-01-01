/* Nivel 7. Direcciones de su propia memoria (las halla work/nivel.py); reubica.py no toca los archivos nivel_*.h */
#define BASE_DATOS 0x704000
#define HUECOS { { BASE_DATOS + 0x0, BASE_DATOS + 0x4000 }, { BASE_DATOS + 0xb000, BASE_DATOS + 0x223bc0 }, { BASE_DATOS + 0x2b0a00, BASE_DATOS + 0x3004c0 }, { BASE_DATOS + 0x4abd00, BASE_DATOS + 0x990a40 }, { BASE_DATOS + 0xe497c0, BASE_DATOS + 0x1092600 } }
#define PARTES { { 0x12f000, 0x212a00 }, { 0x330000, 0x331000 }, { 0x4d0000, 0x4d1000 }, { 0x6c4000, 0x6cd000 }, { 0x708000, 0x70f000 }, { 0x1095000, 0x1096000 }, { 0x1a93000, 0x1a99000 }, { 0x1b3e000, 0x1b9d000 }, { 0x1bb8000, 0x1bd9000 }, { RAM, RAM + 16384 } }
#define PUNTO_KB 1728
#define ESTADOS { "nivel7" }
#define NESTADOS 1
#define FIN_DATOS (BASE_DATOS + 0xe497c0)
#define PUNTOS_SOLOS
#define AG_ESTANQUE 002cd2c0
#define AG_CUAL 0x1612a0
#define AG_TABLA 0x1cab80
#define AG_TABLA2 0x1cae60
#define AG_MAR 002cdf60
#define AG_MAR_UV 0x1cb6c0
#define AG_OJO 0x166ec0
#define AG_FRENTE 0x1670d0
#define AGUA "agua.h"
#define CIELO_F 0x266470      /* el cielo de este planeta: su función, y las que dibujan una capa, abren, cierran y ponen las estrellas */
#define CIELO_CAPA 002b3710
#define CIELO_ABRE 002b3548
#define CIELO_CIERRA 002b35d8
#define CIELO_ESTRELLAS 002b3c20
