/* Nivel 18. Direcciones de su propia memoria (las halla work/nivel.py); reubica.py no toca los archivos nivel_*.h */
#define BASE_DATOS 0x680000
#define HUECOS { { BASE_DATOS + 0x0, BASE_DATOS + 0x2a63c0 }, { BASE_DATOS + 0x379b80, BASE_DATOS + 0x3f0e80 }, { BASE_DATOS + 0x669040, BASE_DATOS + 0xbcdf80 }, { BASE_DATOS + 0x102e200, BASE_DATOS + 0x12e47c0 } }
#define PARTES { { 0x12f000, 0x1f3900 }, { 0x641000, 0x649000 }, { 0x124e000, 0x124f000 }, { 0x1ecd000, 0x1f58000 }, { 0x1f7b000, 0x1f9c000 }, { RAM, RAM + 16384 } }
#define PUNTO_KB 1728
#define ESTADOS { "nivel18" }
#define NESTADOS 1
#define FIN_DATOS (BASE_DATOS + 0x102e200)
#define PUNTOS_SOLOS
#define CIELO_F 0x241168      /* el cielo de este planeta: su función, y las que dibujan una capa, abren, cierran y ponen las estrellas */
#define CIELO_CAPA 0028c8f8
#define CIELO_ABRE 0028c730
#define CIELO_CIERRA 0028c7c0
