/* Nivel 2. Direcciones de su propia memoria (las halla work/nivel.py); reubica.py no toca los archivos nivel_*.h */
#define BASE_DATOS 0x6d8000
#define HUECOS { { BASE_DATOS + 0xb000, BASE_DATOS + 0x1bc880 }, { BASE_DATOS + 0x251200, BASE_DATOS + 0x2a1980 }, { BASE_DATOS + 0x3b6a40, BASE_DATOS + 0x979000 }, { BASE_DATOS + 0xf77400, BASE_DATOS + 0x1166bc0 } }
#define PARTES { { 0x12f000, 0x1fbb00 }, { 0x304000, 0x305000 }, { 0x4a4000, 0x4a5000 }, { 0x698000, 0x69f000 }, { 0x6d8000, 0x6e3000 }, { 0x1051000, 0x1052000 }, { 0x1b02000, 0x1b0e000 }, { 0x1b1a000, 0x1b1b000 }, { 0x1cf2000, 0x1d60000 }, { 0x1d7a000, 0x1d9b000 }, { RAM, RAM + 16384 } }
#define PUNTO_KB 1728
#define ESTADOS { "nivel2" }
#define NESTADOS 1
#define FIN_DATOS (BASE_DATOS + 0xf77400)
#define PUNTOS_SOLOS
#define AG_MAR 002a5a80
#define AG_MAR_UV 0x1cbc40
#define AG_CELDAS 140
#define AG_OJO 0x167440
#define AG_FRENTE 0x167650
#define AGUA "agua.h"
#define CIELO_F 0x240980      /* el cielo de este planeta: su función, y las que dibujan una capa, abren, cierran y ponen las estrellas */
#define CIELO_CAPA 0028c150
#define CIELO_ABRE 0028bf88
#define CIELO_CIERRA 0028c018
#define CIELO_ESTRELLAS 0028c660
