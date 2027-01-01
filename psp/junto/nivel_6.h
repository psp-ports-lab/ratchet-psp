/* Nivel 6. Direcciones de su propia memoria (las halla work/nivel.py); reubica.py no toca los archivos nivel_*.h */
#define BASE_DATOS 0x670000
#define HUECOS { { BASE_DATOS + 0x0, BASE_DATOS + 0x511b40 }, { BASE_DATOS + 0x587240, BASE_DATOS + 0x5b6980 }, { BASE_DATOS + 0x6da100, BASE_DATOS + 0xbd9a40 }, { BASE_DATOS + 0x1078e80, BASE_DATOS + 0x1547740 } }
#define PARTES { { 0x12f000, 0x202900 }, { 0x631000, 0x639000 }, { 0x124a000, 0x124b000 }, { 0x1f23000, 0x1f9e000 }, { 0x1fd5000, 0x1fde000 }, { RAM, RAM + 16384 } }
#define PUNTO_KB 1664
#define ESTADOS { "nivel6" }
#define NESTADOS 1
#define FIN_DATOS (BASE_DATOS + 0x1078e80)
#define PUNTOS_SOLOS
#define CIELO_F 0x24db80      /* el cielo de este planeta: su función, y las que dibujan una capa, abren, cierran y ponen las estrellas */
#define CIELO_CAPA 00299b90
#define CIELO_ABRE 002999c8
#define CIELO_CIERRA 00299a58
#define CIELO_ESTRELLAS 0029a0a0
