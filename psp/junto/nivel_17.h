/* Nivel 17. Direcciones de su propia memoria (las halla work/nivel.py); reubica.py no toca los archivos nivel_*.h */
#define BASE_DATOS 0x6dc000
#define HUECOS { { BASE_DATOS + 0xf000, BASE_DATOS + 0x2d2600 }, { BASE_DATOS + 0x392a00, BASE_DATOS + 0x3cf540 }, { BASE_DATOS + 0x69fd40, BASE_DATOS + 0xbccac0 }, { BASE_DATOS + 0xfaa000, BASE_DATOS + 0x11a7d00 } }
#define PARTES { { 0x12f000, 0x1e7e00 }, { 0x69b000, 0x69e000 }, { 0x6dc000, 0x6eb000 }, { 0x12a9000, 0x12aa000 }, { 0x1bb5000, 0x1bbb000 }, { 0x1c55000, 0x1c9e000 }, { 0x1ca8000, 0x1cd2000 }, { 0x1cf2000, 0x1d13000 }, { RAM, RAM + 16384 } }
#define PUNTO_KB 1664
#define ESTADOS { "nivel17" }
#define NESTADOS 1
#define FIN_DATOS (BASE_DATOS + 0xfaa000)
#define PUNTOS_SOLOS
#define CIELO_F 0x239660      /* el cielo de este planeta: su función, y las que dibujan una capa, abren, cierran y ponen las estrellas */
#define CIELO_CAPA 00284da8
#define CIELO_ABRE 00284be0
#define CIELO_CIERRA 00284c70
#define CIELO_ESTRELLAS 002852b8
