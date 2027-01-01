/* Nivel 10. Direcciones de su propia memoria (las halla work/nivel.py); reubica.py no toca los archivos nivel_*.h */
#define BASE_DATOS 0x6d0000
#define HUECOS { { BASE_DATOS + 0x0, BASE_DATOS + 0x246780 }, { BASE_DATOS + 0x32b400, BASE_DATOS + 0x366980 }, { BASE_DATOS + 0x558d00, BASE_DATOS + 0x991a40 }, { BASE_DATOS + 0xe11fc0, BASE_DATOS + 0x1149200 } }
#define PARTES { { 0x12f000, 0x1de300 }, { 0x691000, 0x699000 }, { 0x1180000, 0x1181000 }, { 0x1bf5000, 0x1c6a000 }, { 0x1c7e000, 0x1c90000 }, { 0x1cb7000, 0x1cd8000 }, { RAM, RAM + 16384 } }
#define PUNTO_KB 1664
#define ESTADOS { "nivel10" }
#define NESTADOS 1
#define FIN_DATOS (BASE_DATOS + 0xe11fc0)
#define PUNTOS_SOLOS
#define CIELO_F 0x2318e8      /* el cielo de este planeta: su función, y las que dibujan una capa, abren, cierran y ponen las estrellas */
#define CIELO_CAPA 0027d8b0
#define CIELO_ABRE 0027d6e8
#define CIELO_CIERRA 0027d778
