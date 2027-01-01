/* Nivel 11. Direcciones de su propia memoria (las halla work/nivel.py); reubica.py no toca los archivos nivel_*.h */
#define BASE_DATOS 0x6a4000
#define HUECOS { { BASE_DATOS + 0x0, BASE_DATOS + 0x2549c0 }, { BASE_DATOS + 0x45bd80, BASE_DATOS + 0x4920c0 }, { BASE_DATOS + 0x6eafc0, BASE_DATOS + 0xc3cdc0 }, { BASE_DATOS + 0x10a18c0, BASE_DATOS + 0x13c7880 } }
#define PARTES { { 0x12f000, 0x21c500 }, { 0x66c000, 0x66d000 }, { 0x12e1000, 0x12e2000 }, { 0x1e2b000, 0x1e87000 }, { 0x1e92000, 0x1eb4000 }, { 0x1edb000, 0x1ef2000 }, { RAM, RAM + 16384 } }
#define PUNTO_KB 1792
#define ESTADOS { "nivel11" }
#define NESTADOS 1
#define FIN_DATOS (BASE_DATOS + 0x10a18c0)
#define PUNTOS_SOLOS
#define AG_ESTANQUE 002c94e8
#define AG_CUAL 0x1612a0
#define AG_TABLA 0x1cb500
#define AG_TABLA2 0x1cb7e0
#define AG_OJO 0x167840
#define AG_FRENTE 0x167a50
#define AGUA "agua.h"
#define CIELO_F 0x264210      /* el cielo de este planeta: su función, y las que dibujan una capa, abren, cierran y ponen las estrellas */
#define CIELO_CAPA 002afd08
#define CIELO_ABRE 002afb40
#define CIELO_CIERRA 002afbd0
