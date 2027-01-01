/* Nivel 15. Direcciones de su propia memoria (las halla work/nivel.py); reubica.py no toca los archivos nivel_*.h */
#define BASE_DATOS 0x674000
#define HUECOS { { BASE_DATOS + 0x6000, BASE_DATOS + 0x10000 }, { BASE_DATOS + 0x11000, BASE_DATOS + 0x16000 }, { BASE_DATOS + 0x17000, BASE_DATOS + 0x1b000 }, { BASE_DATOS + 0x1f000, BASE_DATOS + 0x3f61c0 }, { BASE_DATOS + 0x4b2380, BASE_DATOS + 0x4e41c0 }, { BASE_DATOS + 0x66ad00, BASE_DATOS + 0xbd4e40 }, { BASE_DATOS + 0x1081200, BASE_DATOS + 0x1481840 } }
#define PARTES { { 0x12f000, 0x1e4300 }, { 0x300000, 0x301000 }, { 0x470000, 0x471000 }, { 0x634000, 0x63b000 }, { 0x676000, 0x67a000 }, { 0x684000, 0x693000 }, { 0x1249000, 0x124a000 }, { 0x1dcf000, 0x1de3000 }, { 0x1f28000, 0x1fa3000 }, { 0x1fbe000, 0x1fdf000 }, { RAM, RAM + 16384 } }
#define PUNTO_KB 1792
#define ESTADOS { "nivel15" }
#define NESTADOS 1
#define FIN_DATOS (BASE_DATOS + 0x1081200)
#define PUNTOS_SOLOS
#define CIELO_F 0x22e3f8      /* el cielo de este planeta: su función, y las que dibujan una capa, abren, cierran y ponen las estrellas */
#define CIELO_CAPA 0027a938
#define CIELO_ABRE 0027a770
#define CIELO_CIERRA 0027a800
#define CIELO_ESTRELLAS 0027ae48
