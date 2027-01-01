/* Nivel 3. Direcciones de su propia memoria (las halla work/nivel.py); reubica.py no toca los archivos nivel_*.h */
#define BASE_DATOS 0x668000
#define HUECOS { { BASE_DATOS + 0x0, BASE_DATOS + 0x2853c0 }, { BASE_DATOS + 0x3e47c0, BASE_DATOS + 0x409540 }, { BASE_DATOS + 0x77f500, BASE_DATOS + 0xc39c40 }, { BASE_DATOS + 0x10cc980, BASE_DATOS + 0x1326840 } }
#define PARTES { { 0x12f000, 0x1e4600 }, { 0x628000, 0x631000 }, { 0x12a2000, 0x12a3000 }, { 0x1eb0000, 0x1f44000 }, { 0x1f5a000, 0x1f5b000 }, { 0x1f6b000, 0x1f84000 }, { RAM, RAM + 16384 } }
#define PUNTO_KB 1664
#define ESTADOS { "nivel3" }
#define NESTADOS 1
#define FIN_DATOS (BASE_DATOS + 0x10cc980)
#define PUNTOS_SOLOS
#define AG_MAR 00292ac0
#define AG_MAR_UV 0x1cb740
#define AG_OJO 0x166f40
#define AG_FRENTE 0x167150
#define AGUA "agua.h"
#define CIELO_F 0x22cfa8      /* el cielo de este planeta: su función, y las que dibujan una capa, abren, cierran y ponen las estrellas */
#define CIELO_CAPA 00279670
#define CIELO_ABRE 002794a8
#define CIELO_CIERRA 00279538
