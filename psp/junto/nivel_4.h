/* Nivel 4. Direcciones de su propia memoria (las halla work/nivel.py); reubica.py no toca los archivos nivel_*.h */
#define BASE_DATOS 0x6cc000
#define HUECOS { { BASE_DATOS + 0x0, BASE_DATOS + 0x1b4580 }, { BASE_DATOS + 0x2396c0, BASE_DATOS + 0x261e80 }, { BASE_DATOS + 0x393300, BASE_DATOS + 0x844000 }, { BASE_DATOS + 0xe55980, BASE_DATOS + 0x117c540 } }
#define PARTES { { 0x12f000, 0x1dd600 }, { 0x68c000, 0x693000 }, { 0xf10000, 0xf11000 }, { 0x1bc4000, 0x1c1b000 }, { 0x1c38000, 0x1c3d000 }, { RAM, RAM + 16384 } }
#define PUNTO_KB 1600
#define ESTADOS { "nivel4" }
#define NESTADOS 1
#define FIN_DATOS (BASE_DATOS + 0xe55980)
#define PUNTOS_SOLOS
#define CIELO_F 0x231860      /* el cielo de este planeta: su función, y las que dibujan una capa, abren, cierran y ponen las estrellas */
#define CIELO_CAPA 0027dda0
#define CIELO_ABRE 0027dbd8
#define CIELO_CIERRA 0027dc68
