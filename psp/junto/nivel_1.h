/* Novalis (nivel 1). Direcciones de su propia memoria: reubica.py no toca los archivos nivel_*.h */
#define BASE_DATOS 0x674000
#define HUECOS { { BASE_DATOS, BASE_DATOS + 0x251340 }, { BASE_DATOS + 0x2aedc0, BASE_DATOS + 0x2e51c0 }, { BASE_DATOS + 0x47a980, BASE_DATOS + 0xb1c580 }, { BASE_DATOS + 0x1061d80, BASE_DATOS + 0x1455200 } }
#define PARTES { { 0x12f000, 0x20c900 }, { 0x635000, 0x63d000 }, { 0x1190580, 0x1191000 }, { 0x1e9c000, 0x1f15000 }, { 0x1f31000, 0x1f45000 }, { RAM, RAM + 16384 } }
#define PUNTO_KB 1600
#define ESTADOS { "novalis" }
#define NESTADOS 1
#define FIN_DATOS (BASE_DATOS + 0x1061d80)      /* hasta donde llegan los modelos: más allá hay animaciones y armas comprimidas */
#define PUNTOS_SOLOS      /* sin lista de lugares: guarda al alejarse del último punto, parado y sin recibir daño */
/* Dibujos propios del nivel que se hacen en C (MAS_RET al traducir): agua y capas que se deslizan. La versión de la PS2 escribe directo a su gráfica y pisa la memoria. */
#define AG_ESTANQUE 002ba380
#define AG_CUAL 0x1612a0
#define AG_TABLA 0x1caf80
#define AG_TABLA2 0x1cb260
#define AG_CAPAS 002ba898
#define AG_OJO 0x1672c0
#define AG_FRENTE 0x1674d0
#define AGUA "agua.h"
#define REGALO 0x2afd00      /* PROPIO: start_giver_scene */
#define SUST_REGALO sust_002afd00      /* PROPIO */
#define CIELO_F 0x252e80      /* el cielo de este planeta: su función, y las que dibujan una capa, abren, cierran y ponen las estrellas */
#define CIELO_CAPA 002a0868
#define CIELO_ABRE 002a06a0
#define CIELO_CIERRA 002a0730
