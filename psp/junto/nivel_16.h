/* Nivel 16. Direcciones de su propia memoria (las halla work/nivel.py); reubica.py no toca los archivos nivel_*.h */
#define BASE_DATOS 0x670000
#define HUECOS { { BASE_DATOS + 0x0, BASE_DATOS + 0x335580 }, { BASE_DATOS + 0x4b6d40, BASE_DATOS + 0x4ee980 }, { BASE_DATOS + 0x754340, BASE_DATOS + 0xc4dc80 }, { BASE_DATOS + 0x10a6f00, BASE_DATOS + 0x12f7740 } }
#define PARTES { { 0x12f000, 0x1e9500 }, { 0x632000, 0x63a000 }, { 0x12be000, 0x12bf000 }, { 0x1df6000, 0x1e7c000 }, { 0x1e8a000, 0x1ea4000 }, { 0x1efe000, 0x1f12000 }, { RAM, RAM + 16384 } }
#define PUNTO_KB 1728
#define ESTADOS { "nivel16" }
#define NESTADOS 1
#define FIN_DATOS (BASE_DATOS + 0x10a6f00)
#define PUNTOS_SOLOS
#define CIELO_F 0x23a530      /* el cielo de este planeta: su función, y las que dibujan una capa, abren, cierran y ponen las estrellas */
#define CIELO_CAPA 00285c70
#define CIELO_ABRE 00285aa8
#define CIELO_CIERRA 00285b38
