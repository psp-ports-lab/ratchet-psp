/* Nivel 9. Direcciones de su propia memoria (las halla work/nivel.py); reubica.py no toca los archivos nivel_*.h */
#define BASE_DATOS 0x6f0000
#define HUECOS { { BASE_DATOS + 0x0, BASE_DATOS + 0x140380 }, { BASE_DATOS + 0x412cc0, BASE_DATOS + 0x45d1c0 }, { BASE_DATOS + 0x6b3740, BASE_DATOS + 0xb00000 }, { BASE_DATOS + 0xf41e00, BASE_DATOS + 0x11948c0 } }
#define PARTES { { 0x12f000, 0x209f00 }, { 0x31c000, 0x31d000 }, { 0x4bc000, 0x4bd000 }, { 0x6b0000, 0x6b3000 }, { 0x11f0000, 0x11f1000 }, { 0x1cc4000, 0x1d39000 }, { 0x1d4e000, 0x1d6f000 }, { RAM, RAM + 16384 } }
#define PUNTO_KB 1728
#define ESTADOS { "nivel9" }
#define NESTADOS 1
#define FIN_DATOS (BASE_DATOS + 0xf41e00)
#define PUNTOS_SOLOS
#define AG_MAR 002c2ab0
#define AG_TIRAS 0021e770
#define AG_PARCHES 002c2b08
#define AG_RELOJ 0x15f6b0
#define AG_MAR_UV 0x1cb7c0
#define AG_OJO 0x166fc0
#define AG_FRENTE 0x1671d0
#define AGUA "agua.h"
#define CIELO_F 0x25dee0      /* el cielo de este planeta: su función, y las que dibujan una capa, abren, cierran y ponen las estrellas */
#define CIELO_CAPA 002a96d0
#define CIELO_ABRE 002a9508
#define CIELO_CIERRA 002a9598
