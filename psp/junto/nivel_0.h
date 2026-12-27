/* Veldin (nivel 0). Direcciones de su propia memoria: reubica.py no toca los archivos nivel_*.h */
#define BASE_DATOS 0x708000      /* donde el juego deja los datos del nivel */
/* Gráficos originales que la lógica no lee (terreno, cielo, texturas, objetos fijos y plantas; work/mapa.py): ahí van las cosas de la PSP. */
#define HUECOS { { BASE_DATOS, BASE_DATOS + 0x113f40 }, { BASE_DATOS + 0x17c240, BASE_DATOS + 0x1fea40 }, { BASE_DATOS + 0x2c1d40, BASE_DATOS + 0x73eb80 }, { BASE_DATOS + 0xa83a80, BASE_DATOS + 0xc99ac0 } }
/* Lo que cambia al jugar: se copia en cada punto de control */
#define PARTES { { 0x12f000, 0x1e8000 }, { 0x371000, 0x372000 }, { 0x6c6000, 0x6ce000 }, { 0xe47000, 0xe48000 }, { 0x184b000, 0x1872000 }, { 0x1876000, 0x18b8000 }, { RAM, RAM + 16384 } }
#define PUNTO_KB 1264
#define ESTADOS { "quieto", "enemigos", "pelea2" }
#define NESTADOS 3
#define FIN_DATOS 0x1400000
