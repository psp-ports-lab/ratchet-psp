/* Nivel 13. Direcciones de su propia memoria (las halla work/nivel.py); reubica.py no toca los archivos nivel_*.h */
#define BASE_DATOS 0x694000
#define HUECOS { { BASE_DATOS + 0x0, BASE_DATOS + 0x2fccc0 }, { BASE_DATOS + 0x3ac3c0, BASE_DATOS + 0x3e8cc0 }, { BASE_DATOS + 0x6b7940, BASE_DATOS + 0xcd8dc0 }, { BASE_DATOS + 0x11e9600, BASE_DATOS + 0x1479280 } }
#define PARTES { { 0x12f000, 0x1f6600 }, { 0x320000, 0x321000 }, { 0x490000, 0x491000 }, { 0x655000, 0x65f000 }, { 0x136d000, 0x136e000 }, { 0x15c3000, 0x15d3000 }, { 0x170c000, 0x170e000 }, { 0x1ee5000, 0x1f67000 }, { 0x1f8b000, 0x1f93000 }, { RAM, RAM + 16384 } }
#define PUNTO_KB 1728
#define ESTADOS { "nivel13" }
#define NESTADOS 1
#define FIN_DATOS (BASE_DATOS + 0x11e9600)
#define PUNTOS_SOLOS
#define AG_ESTANQUE 002b0c88
#define AG_CUAL 0x1612a0
#define AG_TABLA 0x1cae00
#define AG_TABLA2 0x1cb0e0
#define AG_OJO 0x167140
#define AG_FRENTE 0x167350
#define AGUA "agua.h"
#define REGALO 0x2a6608      /* PROPIO: start_giver_scene */
#define SUST_REGALO sust_002a6608      /* PROPIO */
#define CIELO_F 0x24a0f0      /* el cielo de este planeta: su función, y las que dibujan una capa, abren, cierran y ponen las estrellas */
#define CIELO_CAPA 00296de8
#define CIELO_ABRE 00296c20
#define CIELO_CIERRA 00296cb0
#define CIELO_ESTRELLAS 002972f8
