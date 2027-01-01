/* Nivel 8. Direcciones de su propia memoria (las halla work/nivel.py); reubica.py no toca los archivos nivel_*.h */
#define BASE_DATOS 0x6f0000
#define HUECOS { { BASE_DATOS + 0x0, BASE_DATOS + 0x125e00 }, { BASE_DATOS + 0x209280, BASE_DATOS + 0x231f80 }, { BASE_DATOS + 0x325ec0, BASE_DATOS + 0x8b9000 }, { BASE_DATOS + 0xe4c980, BASE_DATOS + 0xffd7c0 } }
#define PARTES { { 0x12f000, 0x1fd700 }, { 0x6b1000, 0x6b7000 }, { 0xfa9000, 0xfaa000 }, { 0x1bd0000, 0x1c3b000 }, { 0x1c57000, 0x1c58000 }, { 0x1c78000, 0x1c99000 }, { RAM, RAM + 16384 } }
#define PUNTO_KB 1664
#define ESTADOS { "nivel8" }
#define NESTADOS 1
#define FIN_DATOS (BASE_DATOS + 0xe4c980)
#define PUNTOS_SOLOS
#define AG_MAR 002ae5c0
#define AG_MAR_UV 0x1cbe40
#define AG_OJO 0x167640
#define AG_FRENTE 0x167850
#define AGUA "agua.h"
#define CIELO_F 0x248a58      /* el cielo de este planeta: su función, y las que dibujan una capa, abren, cierran y ponen las estrellas */
#define CIELO_CAPA 00295130
#define CIELO_ABRE 00294f68
#define CIELO_CIERRA 00294ff8
