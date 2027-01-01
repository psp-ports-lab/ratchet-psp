/* Nivel 5. Direcciones de su propia memoria (las halla work/nivel.py); reubica.py no toca los archivos nivel_*.h */
#define BASE_DATOS 0x688000
#define HUECOS { { BASE_DATOS + 0x0, BASE_DATOS + 0x247b40 }, { BASE_DATOS + 0x2cf880, BASE_DATOS + 0x30a000 }, { BASE_DATOS + 0x59ad40, BASE_DATOS + 0xaa8000 }, { BASE_DATOS + 0xf4fc00, BASE_DATOS + 0x1440840 } }
#define PARTES { { 0x12f000, 0x219900 }, { 0x64a000, 0x653000 }, { 0x1130000, 0x1131000 }, { 0x1ee5000, 0x1fab000 }, { 0x1fd6000, 0x1ff0000 }, { RAM, RAM + 16384 } }
#define PUNTO_KB 2112
#define ESTADOS { "nivel5" }
#define NESTADOS 1
#define FIN_DATOS (BASE_DATOS + 0xf4fc00)
#define PUNTOS_SOLOS
#define AG_ESTANQUE 002cedc8
#define AG_CUAL 0x1612e0
#define AG_TABLA 0x1cb000
#define AG_TABLA2 0x1cb2e0
#define AG_MAR 002cfa68
#define AG_MAR_UV 0x1cbb40
#define AG_OJO 0x1672c0
#define AG_FRENTE 0x1674d0
#define AGUA "agua.h"
#define CIELO_F 0x267eb0      /* el cielo de este planeta: su función, y las que dibujan una capa, abren, cierran y ponen las estrellas */
#define CIELO_CAPA 002b5188
#define CIELO_ABRE 002b4fc0
#define CIELO_CIERRA 002b5050
#define CIELO_ESTRELLAS 002b5698
