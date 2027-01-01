# Notas técnicas

Estudio para llevar Ratchet & Clank (PS2, 2002) a una PSP-2000 real. Cada cifra dice de dónde sale:
**(m)** medida en consola, **(c)** contada o probada aquí, **(d)** declarada por otro proyecto, **(e)** estimada.

## Estado

**Viable con recortes, no a la velocidad de la PS2.** Dibujo y lógica de Veldin están medidos en una PSP-2000 (m), primero por separado y después juntos.

- **Juntos (m): 22 a 31 ms por imagen con dos actualizaciones**, a velocidad normal del juego. Cabe en 40 ms, o sea 25 FPS parejos. Jugando se mantiene en 25 FPS, con unos 4 ms de CPU libres.
- La suma de partes que se hizo antes daba más: 38 a 40 ms por imagen con una actualización (25 a 26 FPS) y 45 a 49 ms con dos (20 a 22 FPS). Es una suma de medias (e).
- Con 20 personajes más en pantalla: 62 a 72 ms, 14 a 16 FPS (e). Ahí van los recortes.
- Faltan en la suma: agua, partículas, sombras, HUD, sonido y los otros niveles.
- Siguiente paso: bajar el costo de la lógica, que es lo que ahora limita, antes de sumar sonido y efectos.
- El juego completo (inicio, videos, menú y 19 niveles) ya corre en PC: ver "Juego completo" al final.

## Las decompilaciones

| | OpenRAC/rac1-decomp | Lombyte | rac1-native | rac-rs |
|---|---|---|---|---|
| Qué es | Decomp en C | Decomp en C | Port de PC en C++ | Port de PC en Rust |
| Licencia | GPL-3.0 | GPL-3.0 | GPL-3.0 | GPL-3.0 |
| Disco | PAL v2.00 `SCES_509.16`. También PAL v1.00, Japón y USA | USA `SCUS_971.99` | USA; también PAL | PAL v1.00, USA, Japón |
| Avance declarado | 5118 de 5118 funciones (d) | 100 % (d) | Todo el juego, terminado de principio a fin (d) | Jugable (d) |
| Uso aquí | **Base** | Respaldo para USA | Referencia del dibujo y del código de VU ya pasado a C++ | Poco: es otro lenguaje |

El código rescatado del juego sigue siendo de sus dueños: la GPL cubre lo que escribió cada proyecto. Si se usa código GPL, el port
también es GPL-3.0.

### Qué hay detrás del "100 %" de OpenRAC (c)

- El 100 % cuenta como terminado el ensamblador original. No todo es C.
- Escritas a mano en ensamblador: 285 funciones del ejecutable y 86 de los niveles. Son sobre todo el dibujo (`tfragproc`, `tieproc`,
  `shrubproc`, `mobyproc`, `skyproc`, `partproc`, `shadowproc`), la colisión, la matemática con VU0 y el SDK.
- 232 `INCLUDE_ASM` siguen activos en los niveles. Los que se miraron son finales de función que la decomp cortó aparte; falta revisar todos.
- El ensamblador sale del disco del usuario. No está en el repositorio.
- El microcódigo de VU1 tampoco está en C. rac1-native tiene 10 programas de VU, generados desde el disco.
- El juego está en C, no en C++. Eso ahorra el problema de tablas virtuales que tuvo Downhill.
- Cada nivel trae su propia copia del juego: 1,07 a 1,21 MB de código (d) que reemplaza al ejecutable principal.
- La compilación original no se probó: pide el disco y un contenedor con los compiladores.

### Prueba con el compilador de PSP (c)

255 archivos (`src/game`, `src/core`, código compartido de niveles y nivel 0), con `psp-gcc -O2`, sin el ensamblador:

| | Archivos |
|---|---|
| Compilan sin tocar nada | 54 |
| Compilan al cambiar solo el tipo de 128 bits | 145 |
| Fallan todavía | 110 |

Lo que falta es conocido: asignaciones de 128 bits, `lq`/`sq`/VU0 en línea y campos de bits sobre `long`, que en la PS2 mide 64 bits y en la
PSP 32. Los `long` hay que cambiarlos en todo el código, también donde compila. Compilar no prueba que funcione.

## Cómo corre San Andreas en la PSP

Es [PS2RC](https://github.com/SandstoneDev/PS2RC), un recompilador estático. Cifras de sus notas, en una PSP-3000 a 333 MHz (d, medidas por
su autor):

| Situación | FPS |
|---|---|
| Primera versión jugable | 8,4 |
| Interiores | 29 a 30 |
| Calle, a pie o manejando | **17 a 21** |
| Misiones con muchos personajes | 9 a 10 |

No va a velocidad completa. Qué hicieron:

1. **No emulan el dibujo de la PS2.** Cortan en la capa del motor que manda a dibujar y usan el GE. Unos 10.000 triángulos cuestan 1,4 ms de
   GE. Saltarse el código original de dibujo ahorró unos 10 ms.
2. **Convierten cada malla y textura una vez** y las guardan. Texturas con paleta y mipmaps.
3. **Recortan:** densidad de gente y autos (50 % menos ahorró 18,6 ms), distancia de dibujo y efectos.
4. **Achican el código traducido** de 3,9 a unas 2,3 veces el original, porque la caché de 16 KB es el freno.
5. **Sonido en el Media Engine.**

Su límite es el mismo de Downhill: la mitad del tiempo la CPU espera memoria. Licencia PS2RC 1.2, que se contagia a lo derivado: solo ideas,
nada de código.

**Diferencia con Ratchet:** San Andreas apunta a 30 FPS en la PS2 y Ratchet a 60. Y aquí hay C del juego, así que no hace falta recompilar todo.

## Lo que juega a favor

- **El juego escala su paso de tiempo.** `frame_scale` vale 1 a 60 Hz y 1,2 a 50 Hz (d), y se usa en unos 178 archivos (c). Ponerlo en 2
  permitiría una sola actualización por imagen a 30 FPS. Riesgo: contadores enteros por cuadro, y colisiones con pasos más largos.
- **La PS2 ya se salva así:** si un cuadro se atrasa, el juego actualiza dos veces y dibuja una (d).
- **Escenario fijo.** Terreno, objetos grandes y chicos no se mueven, tienen niveles de detalle y sus formatos están documentados. Se pueden
  convertir de antemano.
- **Visibilidad calculada de fábrica.** Cada nivel trae una lista de qué se ve desde cada celda (d).

## Memoria en la consola

| Parte | MB |
|---|---|
| Memoria del juego sin sus listas de dibujo (32 menos 2,8) | 29 |
| Código para PSP de un nivel, más el port | 3 a 5 (e) |
| Texturas que en la PS2 vivían en la memoria de video | hasta 4 (e) |
| Listas del GE, sonido y colchón | 4 a 5 (e) |
| **Total** | **40 a 43 (e)** |
| Disponible en una PSP-2000 | unos 51 (d) |

Entra. Falta medir un nivel real. La geometría convertida debe reemplazar a la original, no sumarse.

## Costo por cuadro

La PS2 tiene como mucho 4,9 millones de ciclos de CPU por cuadro a 60 Hz. Los ports anteriores dan la escala:

| Port | En la PSP | Dibujo |
|---|---|---|
| Downhill Domination | 103 ms (m) | Traducido de la PS2 |
| San Andreas, calle | unos 51 ms (d) | Rehecho para el GE, con recortes |
| Rumble Racing, SE1 | 25 a 29 ms de trabajo (m) | Programas nativos y texturas en video |

Si Ratchet necesita entre 1,7 y 3,5 veces los ciclos de la PS2, una actualización con su imagen cuesta de 25 a 52 ms, o sea 19 a 40 FPS en
el papel (e). El 1,7 sale de comparar San Andreas entre las dos consolas; el 3,5 es un margen propio. Se baja a **15 a 25 FPS** porque la
animación de personajes usa mucho VU0 y porque varias escenas necesitarán dos actualizaciones por imagen.

No se sabe todavía cuántos vértices dibuja la PS2 por cuadro. La cifra de rac1-native (34 a 38 mil triángulos y 60 a 80 personajes u objetos
móviles) es de su propio dibujo de PC, no del original.

## Riesgos

| Riesgo | Nivel | Detalle |
|---|---|---|
| Personajes y objetos móviles | **Alto** | Pose y piel usan VU0. Es la parte más pesada del código en el port de PC (d) |
| Caché de código | **Alto** | Fue el freno en Downhill y en San Andreas |
| Paso de 30 Hz | **Alto** | Si `frame_scale = 2` rompe algo, hay que actualizar dos veces por imagen |
| Dibujo por rehacer | **Alto** | Terreno, objetos, personajes, cielo, partículas, sombras, agua y HUD |
| Llenado de pantalla | Medio | Transparencias, partículas y desenfoque. Se puede recortar |
| `long` de 64 bits y accesos de 128 | Medio | Errores silenciosos si se escapa alguno |
| Memoria | Medio | Entra por estimación |
| Controles | Bajo | Faltan L2, R2 y el stick derecho |

## Plan

1. **Prueba corta en la consola, con decisión.** Un solo nivel (Veldin), dos medidas separadas:
   - **Dibujo:** convertir terreno y objetos fijos desde el disco y dibujarlos con el GE en un recorrido de cámara fijo, más unos 20
     personajes con piel. Da los ms de escenario y de objetos.
   - **Lógica:** compilar la parte del nivel que actualiza objetos, colisión y pose, correrla sin dibujar y medirla con 1 y con 2
     actualizaciones por imagen. El sonido se toma de lo ya medido en Rumble (cerca de 1 % de CPU en el Media Engine).
   - Primero en PPSSPP para que no se caiga, después los tiempos en la PSP.

   | Suma de las partes en la PSP | Decisión |
   |---|---|
   | Hasta 40 ms (25 FPS o más) | Se sigue |
   | 40 a 66 ms (15 a 25 FPS) | Se sigue solo con recortes acordados |
   | Más de 66 ms (menos de 15 FPS) | Se para |

2. Arrancar el nivel completo: carga, control, cámara y personaje.
3. Dibujo completo de ese nivel, HUD y sonido.
4. Los demás niveles, menús, partidas y videos.
5. Velocidad y armador para el usuario.

La medida de dibujo va primero: cuesta menos y puede parar el proyecto sola.

## Prueba de dibujo

`psp/tools/convierte.py` pasa un nivel del disco a geometría para el GE (`nivel.bin`) y `psp/dibujo` la recorre y mide cada parte.

```bash
git clone --depth 1 https://github.com/OpenRAC/rac1-decomp ref/openrac
python psp/tools/convierte.py disco.iso 0 nivel.bin      # 0 Veldin, 1 Novalis, 3 Kerwan
make -C psp/dibujo TITULO="Ratchet dibujo"               # en WSL, en una ruta sin espacios
```

`EBOOT.PBP` y `nivel.bin` van juntos en una carpeta de `PSP/GAME`. Al terminar (cerca de un minuto) quedan `medida.txt`, `vistas.csv` y `capturas/`.

- 24 lugares donde el juego admite cámara, 4 direcciones cada uno: 96 vistas. Dos o tres lugares de cada 24 quedan dentro de una pared y
  bajan un poco la media; por eso importa también el peor 10 %.
- Usa la visibilidad por celdas, las distancias de detalle y las distancias de dibujo del propio juego, en 16:9.
- Cada parte se mide sola, con las cachés vacías: ms de CPU para armar la lista y ms del GE. Aparte, el cuadro con la CPU y el GE a la vez.
- Los personajes tienen animación, mezcla de dos poses y piel de hasta 8 huesos en el GE.

Vértices por cuadro contados en esa prueba (c), media de las 96 vistas:

| | Veldin | Novalis | Kerwan |
|---|---|---|---|
| Terreno | 2.906 | 2.253 | 3.873 |
| Objetos fijos | 43.270 | 23.201 | 43.093 |
| Plantas | 40.403 | 96.481 | 42.435 |
| Móviles y Ratchet | 21.216 | 29.908 | 27.923 |
| **Total** | **110.639** | **153.202** | **118.537** |
| 20 personajes más | 47.372 | 51.629 | 79.356 |
| `nivel.bin` | 8,0 MB | 13,7 MB | 12,1 MB |

### Resultado en la consola (m)

PSP-2000, 333/166 MHz, texturas en la memoria principal, sin optimizar. ms por cuadro, media / peor 10 %:

| | Veldin | Novalis | Kerwan |
|---|---|---|---|
| Escenario, GE | 19,9 / 26,3 | 15,1 / 25,5 | 17,6 / 24,8 |
| Móviles y Ratchet, GE | 10,8 / 15,7 | 12,2 / 23,4 | 11,3 / 19,8 |
| Todo, CPU | 3,7 / 5,3 | 4,1 / 6,9 | 5,0 / 6,5 |
| **Cuadro completo, CPU y GE a la vez** | **31,0 / 42,1** | **27,5 / 45,6** | **29,2 / 41,9** |
| Vistas que entran en 33 ms | 56 % | 71 % | 69 % |
| Con 20 personajes más | 54,8 / 66,0 | 56,3 / 73,5 | 70,8 / 83,6 |

- **Aquí el freno es el GE, no la CPU.** Es lo contrario de Downhill: armar el cuadro cuesta 4 a 5 ms, y eso ya incluye animar a los
  personajes. Mientras el GE dibuja, la CPU queda libre unos 23 a 27 ms para la lógica. Falta ver cuánto se estorban en la memoria.
- **Los personajes con piel son lo caro:** 0,5 µs por vértice, contra 0,2 a 0,3 de los objetos fijos y 0,1 de las plantas. La prueba usa hasta 8
  pesos por vértice y el juego nunca pasa de 3.
- Las plantas tienen muchos vértices pero cuestan poco (4 a 8 ms). Contar vértices no alcanzaba para saber qué recortar.
- 20 personajes complejos a la vez no entran en 30 FPS sin recortes.

Por probar, de más a menos prometedor: menos pesos por vértice, texturas en los 2 MB de video extra (en Rumble fue la mayor mejora), pasar antes al
modelo simple de los personajes y dibujar de cerca a lejos.

Los tiempos de PPSSPP no se anotan aquí: no imitan la consola.

`pasos.txt` guarda cada paso y cada vista al momento. Si el GE no termina en 4 s, el programa lo dice en pantalla y anota en qué parte fue.

**Primera corrida en la consola: pantalla negra.** Cargó el nivel y se colgó en el primer dibujo. `sceGuStart` escribe la lista sin pasar por la
caché (suma `0x40000000` a la dirección) y el port la copiaba leyéndola con caché: en la consola salían listas con basura. PPSSPP no imita
la caché y no lo mostraba. Regla: toda lista hecha con `sceGu` se lee por la dirección sin caché.

Diferencias con el juego: la luz del escenario es aproximada (ocupa lo mismo que la real), falta el detalle intermedio del terreno y las
plantas lejanas desaparecen en vez de volverse un cartel plano. En esa prueba no estaban las partículas, las sombras, el HUD ni la lógica (llegaron después, ver "Primera versión completa").

## Qué se reutiliza

De los ports propios: vigía, registro y caja de errores, apertura de los 4 MB de video, texturas en video, mezcla en el Media Engine, VU0 a
VFPU (`vu0_vfpu.py`), simulador de caché y medición por partes (`mide.c`). El intérprete de VU1 y la cadena de GS no: son lo que salió caro.

## Qué hace falta

- Una imagen `.iso` del disco propio, PAL v2.00 (`SCES_509.16`). Los extractores solo aceptan esa versión.
- Para la medida final, la PSP-2000 conectada.

## Prueba de la lógica (Veldin)

Qué corre: `update_play_frame` (0x00299250), la función del juego que actualiza un cuadro (héroe, objetos, enemigos, colisiones,
cámara y órdenes de sonido). No dibuja. Parte de tres copias de la memoria tomadas en PCSX2 (`quieto`, `enemigos`, `pelea2`) y
corre 300 cuadros de cada una con un mando simulado que camina, gira, golpea y salta.

- `psp/logica/interprete.c`: intérprete de referencia para la PC.
- `psp/tools/traduce.py`: traduce el código de PS2 a ensamblador de PSP. `psp/tools/parches.py`: dos bucles de colisión a mano.
- `psp/logica/main.c`, `puente.S`: programa de la PSP. Escribe `logica.txt` junto al EBOOT.
- Sustituido: las órdenes al procesador de sonido (se responde como si aceptara), vaciar la caché y el texto de depuración. El costo
  real del sonido no está medido.

Verificación en PPSSPP contra el intérprete (el intérprete no se ha contrastado con PCSX2):

- Primeros 3 cuadros de `quieto`: 19.448 entradas a función en el mismo orden. Solo difieren registros que ya nadie lee.
- 300 cuadros en los tres estados: la posición del héroe, leída cada 25 cuadros, coincide con 0,01 de margen (redondeo al imprimir).
- Memoria entera tras el primer cuadro: iguales salvo los números de voz del sonido simulado, una entrada de la tabla de saltos y
  4 palabras en 0x1670EC-0x1673BC (cuarto componente de filas de matriz; parece no usarse, sin confirmar).
- PPSSPP da 3,2-4,2 ms por actualización. No cuenta fallos de caché ni esperas de memoria: **no vale como medida**.

### Resultado en la consola (m)

PSP-2000, 333/166 MHz, 300 cuadros por situación, sin dibujar. ms por actualización:

| | quieto | enemigos | pelea2 |
|---|---|---|---|
| Media | 8,82 | 7,45 | 6,81 |
| Peor 10 % | 9,61 | 8,04 | 7,84 |
| Máximo | 13,36 | 8,51 | 8,85 |

La consola tarda cerca del doble que PPSSPP. El recorrido del héroe coincide con la referencia en `quieto` y `enemigos`. En `pelea2` coincide
hasta el cuadro 200; en el 225 ya difiere, durante una caída, y llega a 2,1 unidades. En PPSSPP no pasa. Sospecha sin confirmar:
redondeos distintos de la VFPU real. El trabajo por cuadro es parecido, así que el tiempo sirve igual.

### Dibujo y lógica sumados, Veldin (e)

Suma de medidas hechas por separado, en ms. El rango va de la situación más liviana a la más pesada:

| | 1 actualización | 2 actualizaciones |
|---|---|---|
| Media | 37,8 a 39,8 | 44,6 a 48,6 |
| Peor 10 % de cada parte | 49,9 a 51,7 | 57,8 a 61,3 |
| Media con 20 personajes más | 61,6 a 63,6 | 68,4 a 72,4 |

- Según la tabla del plan: con una actualización se sigue, por muy poco; con dos, solo con recortes. El disco es PAL (50 Hz): a 25 FPS hacen
  falta dos para conservar la velocidad del juego, o que el paso de tiempo doble funcione, que no está probado.
- La suma es pesimista: el GE dibuja mientras la CPU calcula. Lista más dos actualizaciones son unos 21 ms de CPU contra 31 ms de cuadro.
  Si no se estorbaran en la memoria, el cuadro seguiría en 31 ms. Hay que medirlos juntos.
- Los 20 personajes extra solo se dibujan: su lógica no está sumada.

### Lo que PPSSPP perdona y la consola no

- La pila debe quedarse en la del hilo: si `sp` sale de ella, el núcleo se detiene al cambiar de hilo.
- El juego deja avisos de error en el registro de la FPU. Activar las excepciones con avisos pendientes detiene el programa: al volver del
  código del juego se escribe 0.
- `psp/caja` (caja negra propia, traída de Rumble) anota instrucción y registros cuando el procesador falla.

Detalles que costaron:

- Los datos guardan punteros a la memoria rápida (0x7000xxxx). Se convierten al cargar: variables globales, esqueletos de los modelos
  (0x500000-0x1400000) y la propia memoria rápida.
- Las cuentas de 64 bits de la PS2 no tocan la mitad alta de 128, y hay rutinas a mano que guardan registros ahí.
- Si un registro llega con 32 bits por un camino y con 64 por otro, hay que completar su parte alta donde se define.
- Algunas rutinas a mano guardan `ra` en otro registro y vuelven con `jr` por él.

## Lógica y dibujo juntos (Veldin)

`psp/junto` une las dos pruebas en un programa. La lógica traducida mueve el juego en la memoria de la PS2 y el dibujo lee de ahí la cámara,
los personajes y sus poses. La CPU corre la lógica y arma la imagen siguiente mientras el GE dibuja la anterior.

- Mide solo: tres situaciones, los mismos 200 cuadros de juego con 1 y con 2 actualizaciones por imagen. Deja `junto.txt` y una foto de cada una.
- Después se puede jugar. Palanca: moverse. Cruceta: cámara. X, círculo, cuadrado, triángulo, L (L1) y R (R1) como en la PS2. SELECT: salir. Ajusta
  las actualizaciones por imagen para mantener los 50 cuadros de juego por segundo, con un tope de 3. Si el héroe muere, vuelve al inicio.
- Archivos junto al EBOOT: `ratchet_caja.prx`, `ratchet_video.prx`, `nivel.bin`, `nivel3.bin` (`todas 3`), `nivel3c.bin` (`todas 3 cosidas`) y los tres `.mem`. `nivel.bin` se hace con `convierte.py ... todas`, porque
  el juego crea clases que no están puestas en el nivel.
- Memoria: el juego y su memoria rápida en 0x08C00000-0x0AC04000, el programa debajo y el nivel detrás (11,3 MB contando las listas).

Lo que el dibujo lee de la memoria del juego (Veldin, PAL v2.00): cámara en 0x166EC0, sus ejes en 0x1670D0 (adelante, izquierda, arriba), lista de
personajes entre 0x160098 y 0x16009C. La esfera de cada uno está en unidades de 1/1024. La oclusión 0x7F80 significa siempre visible. El dibujo escribe
`visible`, porque la lógica lo usa para decidir a quién actualiza.

Verificado en PPSSPP: con el dibujo puesto, el héroe queda en el cuadro 200 donde dice la referencia en las tres situaciones. Tres corridas con botones al azar
suman unos 9.000 cuadros sin fallas. Los tiempos de PPSSPP no valen; los de la consola están abajo.

Para que el modo jugable no caiga en código sin traducir, el intérprete de la PC jugó al azar en las tres situaciones y las funciones que usó entraron en la
traducción (1.110 en total). Si aun así falta alguna, se anota en `logica.txt` y vuelve al inicio.

Falta en la imagen: HUD, partículas, sombras y agua. Sin sonido. (De esa etapa: todo eso ya está; las animaciones parciales y los giros llegaron en la 0.2.2.)

## Mejoras de velocidad

La corrida de `psp/junto` mide primero la base y después prueba cada mejora encima de las que ya ganaron. Se queda solo si baja el tiempo. Todas están
revisadas en PPSSPP (la imagen cambia en 0,5 % de los píxeles o menos, en bordes de hojas) y medidas en la consola (tabla de abajo).

| Mejora | Qué hace | Contado aquí (c) |
|---|---|---|
| `orden` | Junta lo que usa la misma textura; niebla solo pasados los 100 metros; lo transparente al final | De unos 1.500 cambios de textura por cuadro a 208 |
| `3huesos` | Partes de personaje con 3 huesos en vez de 8 | 2,5 % más de vértices; antes el 77 % mezclaba 8 |
| `cosidas` | Une las tiras de una parte con triángulos vacíos | De 14 a 17 % más de vértices, muchas menos órdenes |
| `cielo` | El cielo se pinta después de lo opaco, solo donde no hay nada | |
| `video` | Copia a la memoria de video las texturas más usadas; `psp/video` pide los 4 MB | Con 2 MB ya cubre el 82 % de los usos de la zona |
| `color16` | Color de 16 bits con tramado | Libera 544 KB de video |

Costos del GE que guiaron la lista, medidos por otros en consolas reales (d):

- [PSPBench](https://github.com/SandstoneDev/PSPBench) (PSP-3000, MIT): cada cambio de textura 6,5 a 7 us; cada peso de piel extra unos 40 ns por vértice; texturas en
  video, 54 % menos de tiempo; la niebla encarece cerca de 40 % el relleno con textura; dibujar con índices es de 4 a 6 veces más lento.
- [phobos](https://github.com/pwnedbygary/phobos/pull/270): cada orden de dibujo unos 60 ciclos; si la CPU lee memoria a la vez, dibujar con texturas en memoria principal
  tarda 2,12 veces más. Por eso las texturas en video importan más con la lógica corriendo.

Por probar: nivel de detalle de texturas (PSPBench dice que el automático elige unos 2,2 niveles más borroso) y cargar las texturas de video según la zona. La elección
actual sale de lo que se vio en ese mismo recorrido, así que es un caso favorable.

### Resultado en la consola (m)

PSP-2000 a 333 MHz, 200 cuadros de juego por situación, sin sonido. Milisegundos por imagen, media y peor 10 %.

| Situación | Base, 2 actualizaciones | Con mejoras, 2 actualizaciones | Con mejoras, 1 actualización |
|---|---|---|---|
| quieto (la más cargada) | 39,2 / 45,5 | **30,9 / 34,2** | 23,7 / 27,5 |
| enemigos | 33,7 / 40,4 | **26,3 / 28,8** | 20,4 / 23,8 |
| pelea2 | 27,2 / 33,0 | **22,2 / 24,0** | 16,6 / 19,9 |

Cada mejora sobre `quieto`, acumulada:

| Mejora | Imagen | GE | Queda |
|---|---|---|---|
| base | 39,2 | 39,1 | |
| `orden` | 33,6 | 33,4 | sí |
| `3huesos` | 31,7 | 28,5 | sí |
| `cosidas` | 32,0 | 27,0 | no: baja el GE, pero ahí ya manda la CPU |
| `cielo` | 31,9 | 29,1 | no |
| `video` | 31,1 | 27,8 | sí |
| `color16` | 30,9 | 23,7 | sí |

- Con dos actualizaciones ahora limita la CPU: 24 ms de lógica y 6,5 de armar la lista. El GE queda en 23,7 y espera. Las diferencias de 0,1 a 0,3 ms de la columna Imagen
  no alcanzan para decidir; la del GE es la que separa a las últimas.
- La lógica cuesta más junto al dibujo (12 ms por paso contra 8,8 sola), porque comparten la memoria.
- El módulo de video abrió los 4 MB: 212 texturas, 3.265 KB, el 100 % de los usos del recorrido.

**Falla del ritmo, corregida.** En el modo jugable la consola se quedó en 59,8 ms (17 FPS). El número de pasos por imagen salía de lo que duraba la imagen, que incluye la
espera: con 3 pasos esperaba hasta 60 ms y volvía a pedir 3. Ahora sale del trabajo medido de CPU y GE. Con los tiempos de la consola imitados en PPSSPP (`-DLENTO`) queda en
39,7 ms parejos y se recupera de un tirón de 90 ms. **Confirmado en la consola (m)**, en unos 19 s de juego: 39,6 a 40,3 ms por imagen, 25 FPS. La CPU usa
unos 36 ms de esos 40 (dos pasos de 14 y 7,7 de lista) y el GE 27: el margen que queda para sonido, efectos y HUD es de unos 4 ms de CPU.

El programa arranca directo con lo que ganó; `-DMIDE` vuelve a comparar todo.

**Pantalla morada, corregida.** Con `color16` la consola mostraba todo morado y con basura abajo. `sceDisplaySetFrameBuf` rechaza el cambio inmediato si también cambia el
formato (`80000107`), así que la pantalla seguía leyendo 32 bits de una imagen de 16. El primer cambio va ahora en el siguiente refresco. PPSSPP mostraba la misma falla en su
ventana, pero las fotos del programa salían bien porque leen la memoria de video: **revisar siempre la captura de la ventana (`work/foto_*.png`), no solo las fotos**. Los
tiempos medidos valen, porque el dibujo era el correcto.

**Botones que no respondían, corregido.** El stick, L y R andaban, pero X, cuadrado, círculo y triángulo no hacían nada en las tres situaciones. El juego decide saltar y
golpear con un historial de los últimos 30 cuadros (lo lee `0x267ba8`), no con el estado del botón. `mando()` ahora lo llena como la rutina original (`0x268020`):
pulsaciones en `+0x1e0`, ángulo del stick en `+0x258`, fuerza en `+0x2d0`, índice en `+0x18e` y cantidad en `+0x190`. El tirón del stick (bit `0x10000`) usa tiempos
aproximados para 50 Hz.

- Por esa falla, los robots de antes nunca golpearon ni saltaron. Se repitió la exploración con 48 recorridos: de 652 a 710 funciones visitadas, y la última tanda casi no
  agregó nuevas. El código traducido tiene 1.117.
- Comprobado en PPSSPP con `-DPULSA=0`, un botón a la vez: X sube a Ratchet 1,9 unidades y cuadrado hace el golpe. Tres robots suman más de 6.000 cuadros sin fallas.
- Los tiempos de la consola se midieron sin golpes ni saltos. Hay que volver a mirarlos con pelea de verdad.

## Primera versión completa de Veldin

**Veldin completo en la consola (m)**: 227 s, 1.206 tornillos, 0 muertes, sin cierres ni funciones sin traducir. Media de 30,4 ms por imagen hasta el final: de 123 bloques de 60
imágenes, 50 fueron a 50 FPS, 52 a 25, 19 entre medio y 2 por debajo de 25 (el peor, 44,2 ms). La memoria alcanzó. El Media Engine dio los 400 bloques iguales y mezcló solo: unos
0,4 ms de espera por bloque de 11,6 ms.

- **Objetos que faltaban.** La llave, los tornillos, los pedazos y los disparos están entre `*0x16009c` y `*0x1600a0`; el estado 255 cierra la lista. Los objetos con distancia de
  dibujo 0 (`+0x32`) son muros invisibles y no se dibujan. La clase 531 (nave verde) no tiene modelo convertido.
- **Vida, tornillos, pausa y final** (`marcador.h`). Los iconos salen del disco con `marcador.py`; las letras son de una fuente libre.
- **Puntos de control.** El original no tiene en Veldin. Hay 9; cada uno guarda 1.264 KB (los rangos de memoria que el nivel cambia) y se vuelve a él al morir.
- **Final.** Termina cuando la charla con Clank llama a `0x299b68`. La muerte se detecta en `0x211908`.
- **Código traducido.** 1.257 funciones con `MUERTE=1`. El cierre sigue las direcciones armadas con `lui`+`addiu`. Las funciones a las que solo se llega por punteros en los datos no
  entran en la memoria (serían 2.038 y se pasan por unos 350 KB): si se llama a una, `se_salta` la anota en `logica.txt` y sigue. En las pruebas no salió ninguna.
- **Memoria del programa.** `_end` más los 80 KB de montón tiene que quedar por debajo de `0x08BFC000`. Quedan 110 KB o más.

### Sonido

El juego manda lotes de órdenes al 989snd del procesador de sonido. `responde_sonido()` los lee y `psp/sonido/snd989.c` los toca: efectos con sus granos, osciladores, tono y panorama.
El comportamiento sigue al 989snd de OpenGOAL (licencia ISC, copiada en la carpeta).

- `sonido.py` arma `sonido.bin` (7,9 MB) desde el disco: 236 efectos, la música del nivel (2 minutos, mono, 44,1 kHz) y 24 voces de ayuda. La música y las voces se leen de la tarjeta por mitades de 32 KB.
- Todo vive en los 4 MB de memoria volátil: 2 MB de muestras y el resto para muestras ya decodificadas.
- Mezcla a 22 kHz y sube a 44,1. El Media Engine mezcla solo después de dar 400 bloques iguales a los de la CPU. Si falla o no está, sigue la CPU. En PPSSPP se probó con un hilo que hace
  de Media Engine (`-DME_HILO`) y los 400 bloques salieron iguales.
- Falla corregida en el mezclador: con caídas muy rápidas la envolvente se pasaba del nivel de sostenido hasta cero y la música no se oía.
- **Efectos que se cortaban, corregido.** En la consola dejaron de sonar desde el punto de control 3. El juego calla los efectos mientras espera una voz de ayuda, y una (la 116) no estaba
  en `sonido.bin`: la pidió 14.000 veces. Ahora están todas las que puede pedir Veldin y, si falta alguna, se contesta con una pista vacía. Comprobado en PPSSPP de las dos formas;
  falta repetirlo en la consola.
- **Sonidos colgados** (`consola_v22`). En la consola, con el Media Engine, sonidos de una sola vez del menú de pausa no terminaban: 11 y 9 por visita, hasta 29 de 40 lugares, y faltaban los de los enemigos. `plazo` mide cada muestra y `vence` corta la que se pasa (el doble de su duración más un segundo); lo anota con el estado de la voz y dice si cambió la memoria de sonidos. La causa de fondo sigue sin saberse. `-DNOFIN` lo provoca en el emulador. `suenan` lista lo que suena.
- `-DGRABA` guarda en `sonido.raw` lo que suena (`work/oye.py` busca cortes y saturación). `-DME_HILO -DCOTEJO=1000000` compara los dos mezcladores durante toda la partida. `logica.txt` anota en `salida:` cortes, volumen máximo, saturación y órdenes perdidas; con eso se busca en la consola la falla al eliminar enemigos, que en el emulador no sale.
- La música empieza con su introducción (7,7 s) y pasa sin corte a la parte que se repite. Veldin no usa eco en el original.

### Efectos en pantalla

`efectos.py` saca del disco `efectos.bin` (232 KB): 40 texturas de partículas, 43 de efectos y 19 mensajes de ayuda en español, con los nombres de los botones de la PSP. Lo dibuja `psp/junto/efectos.h`.

- Partículas: las mueve la lógica del juego. Se leen de su lista (`*0x16022C`, 64 bytes cada una) y se dibujan de frente, acostadas o como línea.
- Estela de la llave, rayos y chorros de los robots, orbes y reflejo de la nave: el juego apunta en dos listas (0x16D980 y 0x16DB80) qué función los dibuja. Se corren una vez por imagen y
  `draw_world_quad` (0x1FD1D8) está sustituida por una que guarda el rectángulo.
- Brillos de los tornillos (0x16EB40), con el tamaño en puntos de pantalla, como en el original.
- Sombras redondas en el suelo que el juego ya busca para cada personaje. En el original son siluetas; estas son una simplificación.
- Ayuda: el juego decide cuál y cuándo (0x179510). La ventana y la letra son propias.
- `sceGuEnable(GU_FRAGMENT_2X)` deja el modo de textura sin transparencia: hay que repetir `sceGuTexFunc` después de prenderlo y apagarlo.
- La clase 531, que salía como "sin modelo", es la nave de viaje del héroe: el juego la guarda fuera del mapa en (20, 20, 20) y en Veldin no se ve. No hace falta.
- Probado en PPSSPP con jugadores automáticos (rayos, explosiones, ayuda, muertes y final).
- **Falla en la consola, corregida.** A los 50 s se detuvo por leer 0x70000000, la memoria rápida de la PS2. El juego pidió dibujar el brillo de la nave de viaje (0x294890) y el esqueleto de su
  modelo está en 0x170CFB0, fuera de la zona que `carga()` convertía. Ahora se convierten los esqueletos de todos los objetos y esa nave no se actualiza ni se dibuja.
  PPSSPP lee esa dirección sin avisar, por eso no apareció en las pruebas. Con `-DNAVE` se fuerza el caso: 26 punteros malos antes, 0 ahora. En la consola ya no se detuvo.
- **Piso y cajas transparentes en la consola, sin causa confirmada.** En PPSSPP no pasa. Sospecha: se perdieron los 2 MB extra de video (por ejemplo, al suspender) y esas texturas muestran la
  propia pantalla. `dib_repara()` compara unas pocas texturas por imagen con su original y, si no coinciden, vuelve a pedir la memoria y las copia; también al despertar. Lo anota en `pasos.txt`.
  Probado con `-DROMPE`, que daña las texturas a propósito.
- En la siguiente partida en la consola el piso y las cajas se vieron bien hasta el final. `dib_repara()` no anotó daños ni hubo suspensión, así que la pérdida de video no queda probada. En esa
  versión también se quitó `sceGuDepthOffset` de los efectos, el otro sospechoso. No volver a usarlo sin probar en la consola.
- Los efectos de sonido siguieron después del punto de control 3: las órdenes 17 pasan de 386 a 1.432 hasta el final y la voz 116 sí suena.
- L + SELECT guarda `captura_N.bmp` con lo que se ve y anota la posición en `junto.txt`.

## Revisión del nivel completo

Fallas de la lógica encontradas al revisar Veldin contra el original:

- **La llave se perdía.** Círculo pide el guante de bombas. El juego guarda la llave y espera a que avance `rendered_frame_count` (0x15f4f8) para crear lo nuevo, y ese contador lo subía el dibujo de la PS2. Ahora sube en cada paso.
- **Descompresión de armas** (0x24e908): esperaba un DMA que no existe. Se reemplazó por una propia; los 21 modelos salen idénticos a los del disco. Los punteros a la memoria rápida de la PS2 se convierten.
- **Accesos a registros de la PS2** en animaciones y partículas: 106 más en `work/hw.txt` (los busca `work/dmas2.py`). PPSSPP los perdona, la consola no.
- **Funciones a las que solo se llega por puntero** (guante, bomba, cámaras, partículas): agregadas como raíces en `traduce.py`.
- **El juego se congelaba al lanzar la llave.** `sub.s x, x, x` es la forma del juego de poner cero. Con basura en el registro la PSP da NaN y el bucle de `MobyAnimAdvance` no termina. Se traduce como cero.
- **Ratchet quedaba trabado tras lanzar la llave**, corriendo en el sitio y sin llave (visto en la consola, `consola_v6`). `advance_hero_animation` usa +infinito (constante en 0x15f7e8) como velocidad para saltar de cuadro; en la PSP infinito / infinito da NaN. Se cambia por 1e30 al cargar. Es lo que parecía "se mueve solo": la palanca estaba en reposo. Prueba: `-DUNAVEZ`, y `-DINFVIEJO` para ver la falla.
- **División entre cero**: la PS2 da el mayor número y la PSP infinito. Las 412 `div.s` quedan protegidas, con signo.
- **Punto de control**: si al revivir los espacios de armas tienen otro modelo, se recargan (0x246140).

Dibujo: se respeta la transparencia de cada objeto (+0x23), que usan la estela de la llave y lo que se desvanece. El HUD muestra las bombas (0x13d558) con el guante puesto.

Conteo contra el disco (`work/fijos.py`, `work/inventario.py`): 460 piezas de terreno, 1114 fijos, 1697 plantas y 296 actores, sin faltantes. De 125 clases de actores, 12 no se convierten: 10 no tienen modelo y 2 son armas que no se tienen en Veldin.

Palanca: si queda quieta 3 s entre 30 y 40 del centro (12 s hasta 75), esa posición pasa a ser el centro; con 3 s para todo, un pulgar que caminaba despacio movía el centro y Ratchet se frenaba (`consola_v16`: 183 120). El juego tiene dos marchas: 0,018 por paso con menos de ~0,8 y 0,114 desde ahí; en la palanca corta de la PSP se caía en la lenta. Zona muerta de 32, lenta hasta ~50 y a fondo desde 58 de 127. `-DVEPAL` anota palanca y velocidad. `logica.txt` anota "empuja y no avanza" si pasa un segundo empujando sin moverse. Se anota en `junto.txt` con la posición cruda cada 5 s. En reposo, la palanca de la consola marca entre 117 y 142; la zona muerta lo cubre.

Memoria: las dos zonas donde se arman las listas fijas ahora son una (256 KB menos). `_end` + 80 KB debe quedar por debajo de 0x08BFC000.

`work/tanda.sh` se detiene si algo no compila y avisa si el juego se cayó o dejó de avanzar. Antes un juego congelado pasaba como bueno.

Falta frente al original: luz del escenario aproximada, detalle medio del terreno, carteles de plantas lejanas, reflejos (0x1fde48), menú de pausa y vendedor originales. Termina en la escena de Clank.

Consola con estos arreglos (`consola_v7`): nivel terminado en 246 s, 800 tornillos, 0 muertes. 17 lanzamientos de llave y los 17 volvieron (48 pasos como máximo). Velocidad: 41,4 ms por imagen (34,4 en `consola_v5`). Paso 10,9 ms (10,3), resto de CPU 10,1 (7,1), GE 23,0 (19,9); 18 % de las imágenes a 3 pasos (5 %). La partida fue distinta, así que falta medir el mismo recorrido con las dos versiones antes de culpar a un cambio.

### Registros en segundo plano

La baja de velocidad de `consola_v7` venía de los registros, no de los arreglos. Sin contar los 70 s quieto en el arranque, los tramos sin líneas de `logica.txt` dan 35,6 ms por imagen y los que tienen 10 o más dan 48,6 (peor CPU 35 contra 78 ms): cada línea abría y cerraba el archivo en la tarjeta. Ahora `psp/junto/registro.h` las junta en memoria y un hilo de prioridad baja las escribe cada 2 s; también se vacían al pausar, al terminar, al salir y en `alto()`. Una caída de golpe pierde como máximo unos 2 s. `-DREGVIEJO` deja el método anterior. Falta medirlo en la consola.

## Novalis (nivel 1): explorador

`-DEXPLORA` (`psp/junto/explora.h`) dibuja un nivel convertido (`nivel.bin`) sin la lógica ni la copia de la memoria de la PS2: quedan unos 48 MB. Mide 4 vistas en 24 estaciones (`junto.txt`, línea `MEDIDA`) y luego deja volar. `-DCORTO` termina solo. Convertir: `convierte.py disco.iso 1 nivel1t3.bin todas 3`.

| | Veldin | Novalis |
|---|---|---|
| Archivo / memoria con listas | 11,5 / 13,0 MB | 17,3 / 19,9 MB |
| Vértices por vista, media / máximo | 102 / 185 mil | 145 / 300 mil |
| Personajes por vista, media / máximo | 17 / 51 | 29 / 94 |

- El juego completo deja 13 MB para el nivel, así que Novalis jugable necesita unos 7 MB más. Sin explorar: reusar zonas de los 32 MB de la PS2 que el port no lee (gráficos originales) y no convertir armas que no se tienen.
- La lista de dibujo de 160 mil palabras se desborda (Novalis llegó a 249 mil) y pisa las variables sin avisar. En el explorador es de 640 mil y se comprueba; en el juego sigue en 160 mil y hay que cambiarla antes de usar otro nivel.
- **Consola** (`consola_v9`), 96 vistas de Novalis: GE 16,2 ms de media, 27,1 en el peor 10 %, 33,4 máximo; CPU 7,1 / 13,4 / 27,9. En la primera etapa eran 26,7 / 43,5 / 53,6 de GE. 95 de 96 vistas quedan bajo 33,3 ms. No incluye la lógica. La referencia de Veldin no se corrió.
- **Memoria**: los datos del nivel se cargan seguidos desde 0x708000 (`work/mapa.py`). En Novalis 13,1 de los 22,8 MB son gráficos originales; en los 19 niveles, entre 8,2 y 15,1 MB. Sumados a los 13 MB libres alcanzan para los 19,9 de Novalis. Prueba `-DBASURA`: con esas zonas pisadas (8,2 MB) en Veldin, la partida del robot es idéntica, así que la lógica no las lee. Falta repartir el nivel convertido en esos huecos.

## Novalis jugable (nivel 1)

Estado: juega en PC con robots de prueba (9 corridas de 35 a 65 segundos sin caídas). Falta medirlo en la consola. Se copia con `work/copia1.sh` a su propia carpeta, `RATCHETJ1`.

- **Código.** Cada nivel trae el mismo motor en otras direcciones. `reubica.py` pasa las fuentes de `psp/` y la lista de funciones de Veldin a las de otro nivel (los archivos `nivel_*` no se tocan) y `funciones.py` agrega los comienzos que faltan. `work/trad1.sh` hace todo y traduce; se arma con `-DNIVEL=1`. Si se cambia algo en `psp/`, hay que correr antes `work/reub1.sh`.
- **Estado inicial.** Sale de una partida en PCSX2 (`pine.py`, `ram_de.py`), igual que en Veldin.
- **Comprobación.** 300 cuadros traducidos dan la misma posición que el intérprete (diferencias de centésimas). Llenar los huecos con basura no cambia nada en tres recorridos.
- **Memoria.** Las texturas, las listas de dibujo y los puntos de control van en los huecos: usa 12.356 KB de la memoria propia. Veldin baja de 12.973 a 8.458 KB.
- **Fallas encontradas.** (1) El agua y las capas escribían paquetes para la gráfica de la PS2 y pisaban la memoria del juego. (2) `sw $sp, n($sp)` guardaba la pila como dirección de la PSP; solo lo usa el robot pájaro de Novalis. Ahora se guarda como dirección de PS2.
- **Agua** (`nivel_1_agua.h`). Los estanques son fichas de 17 x 17 puntos; las capas, tiras de triángulos que se subdividen porque la PSP descarta los que se salen mucho de la pantalla. Llevan dos pasadas con mezcla fija: una textura que se desliza y otra que refleja según la inclinación. El reflejo y la luz son una aproximación propia, no el cálculo exacto del original.
- **Sonido y efectos.** `sonido.py disco 1 salida` y `efectos.py disco salida hoja 1`.
- **Falta.** Comprobar que el nivel se pueda terminar.

Veldin se volvió a traducir con 78 funciones más y el arreglo de la pila. Corre en PC, pero la consola conserva la versión anterior.

### Primera partida de Novalis en la consola (`work/consola_v10`)

- Jugó unos 7.100 pasos (2 min 20 s) y 9 puntos de control. Se cayó poco después de revivir de una muerte.
- **Velocidad:** entre 37 y 65 ms por imagen, casi siempre 53 a 60 (unos 17 FPS). Un paso de lógica cuesta 8 a 17 ms; el resto de la CPU, 8 a 16; el GE, 16 a 36. Con pasos de más de 13 ms hacen falta tres por imagen para conservar la velocidad del juego, y ahí baja de 25 FPS a 16.
- **Caída:** la posición de Ratchet dejó de ser un número y `env_zone_grid_lookup` leyó fuera de la memoria. No se repitió en PC con muertes forzadas ni reales en el mismo lugar. Causa probable, sin confirmar: el arreglo de la división entre cero suponía cómo se escribe 0/0, y eso puede cambiar entre el emulador y la consola. Ahora no depende de eso.
- **Red de seguridad:** `mira_heroe` detecta el valor inválido, anota qué campos de la ficha de Ratchet están mal (`HEROE SIN LUGAR`), los limpia y lo devuelve al último lugar bueno. Prueba: `-DPONNAN=300`. La búsqueda por zonas está en C y responde "sin zona" fuera del mapa.
- **DMA de las colisiones:** guardar dirección, tamaño y destino se traduce directo y la espera se quitó (`canal()` en `traduce.py`). Las operaciones interpretadas bajan de unas 1.000 a 551 por paso. Los 300 cuadros siguen iguales a la referencia.
- **Muestreo:** con `-DPERFIL=1`, `ratchet_caja.prx` anota cada 2 ms dónde está la CPU. Al minuto queda `perfil.bin`; se lee con `work/perfil_psp.py perfil.bin programa.elf`.
- Pruebas nuevas: `-DMUERE=n` (revive cada n pasos), `-DLUGAR=x,y,z` (empieza ahí) y `-DSINVIDA=n`.

## Juego completo

Estado: los 19 niveles arrancan, se juegan con el robot de prueba y se encadenan, todo en PPSSPP. En la consola solo se han probado Veldin y Novalis, con versiones anteriores.

- **Estructura.** Cada nivel es un programa aparte y se lanzan uno a otro: `RATCHET/EBOOT.PBP` (inicio, menú, viajes y videos) y `RATCHET/nivelN/EBOOT.PBP`. Se pasan la orden por `orden.bin` y la partida por `partidaN.dat` y `puntoN.dat` (`psp/cine/partida.h`).
- **Armar.** `work/junta.sh destino` con `NIVELES="2 3 … 18"` copia todo y compara cada archivo. Ocupa unos 1,8 GB con videos.
- **Un nivel nuevo.** `work/nivel.py N base reub robots trad datos`: saca las direcciones, prueba con robots qué memoria cambia (`PARTES`), traduce y convierte modelos, sonido y efectos. Después `work/par.sh "VN|N|"`.
- **Cambios en `psp/`.** Hay que repetir `reub trad` en cada nivel (`work/_t.sh`), porque cada uno compila su propia copia. Si cambia el convertidor, `work/conv.sh "niveles"`.

### Agua (`agua.h`, `work/agua.py`)

- `agua.py` halla en cada nivel las funciones y tablas del agua y las escribe en `nivel_N.h` y `masret.txt`.
- **Estanques** (niveles 1, 5, 7, 11, 12 y 13): los mismos de Novalis.
- **Mares** (2, 3, 5, 7, 8, 9 y 14; en Gaspar es lava): celdas de 7 x 7 cuadros, colores por vértice, niebla propia y una textura de 64 x 64 que mezcla dos cuadros de la animación por CPU cada 60 ms. Usa 1 KB por celda. Los cuadros junto a la cámara se parten para que la PSP no los descarte.

- **Topes.** El agua de Novalis necesita hasta 302 mallas y cabían 140: las que sobraban no se dibujaban y aparecía y desaparecía al girar la cámara. Ahora caben 700, se descarta lo que queda fuera de la vista y los estanques guardan solo los puntos con agua.

### Fallas encontradas al sumar niveles

- **Listas de dibujo.** El juego tiene cuatro listas de funciones que dibujan y se ejecutaban dos. Faltaban las que van antes de las plantas y antes de los personajes.
- **Plantas negras.** El color guardado en el disco es solo la luz ambiental. El juego calcula 24 colores por planta con las luces del nivel; el convertidor los toma de su memoria y los promedia según los lados de cada modelo.
- **Niebla y fondo.** Estaban fijos con los valores de Veldin. Ahora salen de la vista de cada nivel.
- **Ritmo infinito.** Los niveles 9, 15, 16 y 18 traen un cuadro de animación con ritmo 0x7F800000. En la PS2 es un número enorme; en la PSP infinito por cero no es un número y la animación daba vueltas sin fin. `carga()` lo cambia por un número grande.
- **Registro auxiliar.** Las rutinas hechas a mano guardan valores en registros que el traductor usaba como auxiliar. `veda` los prohíbe en todo lo que llaman.
- **Memoria rápida.** Los esqueletos de todas las clases traen punteros a 0x7000xxxx; se convierten al cargar.
- **Puntos de control.** `PARTES` incluye siempre la tabla de objetos completa, aunque el robot dure poco.

### Comprobado en PC

- Cadena de viajes de 0 a 18, con el botón de fin de nivel forzado. Películas revisadas en los viajes 0 a 1 y 9 a 13.
- 20 segundos de robot en cada nivel nuevo reviviendo cada 250 pasos: sin cuelgues.
- Intro, menú, nueva partida, película y entrada a Veldin.

### Falta

- Todo lo anterior en la consola, sobre todo velocidad y memoria.
- Que cada nivel se pueda terminar jugando: solo se comprobó que arrancan y que el viaje funciona.

### Primera prueba del juego completo en la consola (`work/consola_v11`)

- Intro, menú y películas corren: abrir un cuadro cuesta 35 a 37 ms y se salta cerca del 18 %. La decodificación por el segundo procesador no funciona (error 80650051), sigue la CPU.
- Veldin no cargó al venir del menú. El programa del nivel sí arrancó (borró `orden.bin`), pero cayó antes de escribir registros. Causa sin confirmar; sospecha: leer la imagen de carga de la tarjeta directo a la memoria de video.
- Cambios: la imagen se lee por trozos a memoria normal, el registro de caídas se instala antes que nada y cada paso del arranque se anota al momento en `junto.txt`.
- `RATCHETS0` es Veldin suelto, para separar si falla el salto o el nivel.

### Segunda prueba del juego completo en la consola (`work/consola_v12`)

- Veldin cargó desde el menú (leer la imagen de carga por trozos arregló la primera falla) y se mantuvo casi siempre en 25 FPS.
- **Caída al entrar en primera persona.** `SwitchCamera` volvía sin devolver la pila y saltaba a la dirección 0. La lista de funciones trae comienzos falsos: la instrucción pegada a un `jr $31`. El traductor cortaba ahí y la función perdía lo último que hace: devolver la pila o poner el resultado. Pasaba entre 5 y 16 veces en cada nivel. `traduce.py` los descarta y avisa `SIN HUECO` si queda alguno; `work/pila_mal.py` revisa el código ya traducido. Se reprodujo en PC con `-DVISTA`: la versión vieja cae y la nueva sigue.
- **Ratchet se movía solo al cargar.** Era la pasada que mide qué texturas se dibujan; se repetía porque `uso.bin` no coincidía con los modelos nuevos. Ahora esa pasada solo existe con `-DCALIENTA` y se corre en PC con `work/usos.sh` cada vez que cambian los modelos. Si `uso.bin` falta, se eligen por tamaño.

## Menús originales: qué hace el juego y qué falta

Meta: 1 a 1 con la PS2. Capturas de referencia tomadas en PCSX2 (`work/pausa2.png`, `work/a.png`).

- **Idioma.** Al arrancar toma el de la consola (inglés si no es uno de los cinco: inglés, francés, alemán, español, italiano) y se cambia en Options > Language. `g_game_language` = 0, 2, 3, 4, 5. El port quedó fijo en español; falta convertir los textos y las voces de los otros cuatro.
- **Título.** Escena 3D con su vuelo, logotipo y menú New Game / Load Game / Options (Language, Video, Sound). Tras 25 s sin tocar nada pasa un video.
- **Pausa.** Weapons, Gadgets, Quick Select, Items, Help y Options (HelpDesk, Save, Load, Sound, Camera, Subtitles, Quit Game), además del mapa con Select.
- **Código.** Desde las páginas del menú se alcanzan 662 funciones y solo 13 no están traducidas (`work/menu_grafo.py`), casi todas del sistema. Las que dibujan escriben paquetes en la lista que apunta 0x161280.
- **Plan.** Dejar correr ese código y traducir sus paquetes GIF al GE, en vez de imitar las pantallas. Sirve también para el mapa, la tienda y los avisos.

### Menús de pausa originales en el port (opción `-DMENU`)

El código del menú es el del juego, traducido como el resto (`MENU=1` al correr `traduce.py`; Veldin con `work/tradm.sh`, los demás con `MENU=1 nivel.py N reub trad`, Novalis con `MENU=1 work/trad1.sh`). START abre la pausa y SELECT el mapa, con las mismas condiciones que en la PS2. L + SELECT sigue sacando la captura y R + SELECT muestra los cuadros por segundo.

- `gs.h` lee los paquetes que el juego arma para el chip gráfico de la PS2 y los pasa al de la PSP. Reglas que costaron: las direcciones de video se reusan dentro del mismo cuadro (cada orden recuerda su subida); 128 es el color entero; el registro CLAMP decide si la textura se repite; si la prueba de alfa trae el modo 1 o 3, el color se pinta igual aunque no pase; las texturas de efectos llevan el formato 0x3F para no chocar con direcciones reales.
- `alijoN.bin` (`work/alijo.py`): iconos, mapa y animaciones que la PS2 guardaba empacados en la memoria del procesador de sonido. Uno por planeta, en su carpeta.
- `disco.bin` (`work/disco.py`): lo que el menú lee del disco. Uno solo, en la carpeta del juego.
- `tarjeta.h`: la tarjeta de memoria es la carpeta `tarjeta`. Guardar y cargar usan las pantallas y las cinco ranuras del juego. Cargar abre el planeta guardado; Quit Game vuelve al título.
- El fondo congelado lo copia el chip gráfico. Hasta que el juego lo pide, se repite la última imagen.
- `reubica.py` cambia todo número entre 0x15ed80 y 0x300000. Una constante propia en ese rango se escribe de otra forma (`MB2` y no `0x200000`): por eso, sin los 2 MB extra de video, las texturas pisaban la pantalla.
- Pruebas: `work/pm.sh` (Veldin), `work/pmn.sh "planetas"` (varios a la vez) y `work/integ.sh nivel` (dentro del juego completo).

Comprobado en PPSSPP: página principal, Weapons y mapa en los 19 planetas; en Veldin, todas las páginas, equipar, Quick Select, guardar en Aridia y cargar desde Veldin, y Quit Game. Sin medir en la consola.

### Idiomas, marcador, tienda, título y viaje originales

- **Idiomas** (`textos.h`, `tools/textos.py`, `textosN.bin`). La primera vez se toma el de la consola; el elegido en Options > Language queda en `ajustes.dat`. Cambian los textos, las voces, los doblajes de los videos, los textos de la historia (`inicioL.bin`) y los nombres de los planetas en la pantalla de carga (`nombres.bin`).
- **Voces.** `tools/voces.py` arma `voces.bin` (1608 voces, 476 MB, los cinco idiomas), una sola para todo el juego; `snd989.c` las busca por su sector del disco. Los `sonidoN.bin` quedan solo con efectos y música.
- **Doblaje de los videos.** El español va dentro del `.vid`; los otros, en `vNN.sL` (IMA ADPCM), que reemplaza el sonido cuadro por cuadro (`cine.h`). Se hacen con `DOBLAJES=1 tools/videos.py`.
- **Marcador.** Vida, tornillos, munición, avisos y conversaciones salen del código del juego (`hud_gs` en `gs.h`), con su propia memoria de trabajo.
- **Tienda.** `update_vendor_menu` y `draw_vendor_screen` del juego. El vendedor (clase 12) no trae sus animaciones en el nivel: se sacan del disco (sector 2904 por 175). El juego da dos o tres pasos por imagen y la tienda necesita un dibujo entre pasos: sin esa espera se trababa.
- **Título.** La escena de la PS2 se graba del disco propio en PCSX2, en 16:9 y en cada idioma (`work/titulo.py`), y `tools/titulo.py` la pasa a `v90` a `v95`. La muestra el programa de Veldin (orden `ORD_TITULO`), que tiene el menú original: al pulsar Start la última imagen queda de fondo y se abre la página 45. A los 25 segundos pasa un avance (85, 86 u 87), como en el original.
- **Partidas.** Solo las de la tarjeta, cinco ranuras. La ranura elegida pasa de un planeta a otro al final de la tabla de `partidaN.dat`, y el juego guarda solo en ella (`memcard_Save`, 0x24e468) al viajar y en los momentos de la PS2. `puntoN.dat` ya no se escribe: el punto de control vive en memoria mientras se juega el planeta. Los avisos que el juego abre solo (modo 4, como el del icono de guardar al llegar a Novalis) se dibujan sobre el planeta con la lista del marcador. El espacio libre de la tarjeta se responde fijo: `sceIoDevctl` tardaba 13,7 s en una tarjeta de 256 GB.
- **Elegir planeta.** Subir a la nave abre la página 14, con la lista de `unlock_planet`. Play Infobot muestra el video y el juego vuelve a abrir el menú por su cuenta (`log_menu_solo`).
- Con `-DMENU` no queda ninguna pantalla propia: la pausa vieja solo existe sin esa opción.
- **Prueba de punta a punta:** `work/completo.py "4:START 11:START 14:X ..."` maneja el juego completo por archivo (programas armados con `-DTECLADO`, `work/todos.sh VT "-DTECLADO"`).

Comprobado en PPSSPP: intro, título, partida nueva con sus videos, cargar, tienda y marcador en los 18 planetas, viaje de Novalis a Kerwan, Infobot en inglés y vuelta al mapa. Sin medir en la consola.

### Escenas, nave, compras, vidrios, créditos y extras

- **Escenas del motor** (`escenas.bin`, `tools/escenas.py`). Actores, cámara, voces y textos los mueve `update_cutscene_playback`, con datos del disco en partes de 80 cuadros. Las funciones que leen del disco van en `ENV`: se anotan con `esc_pide` y corren al empezar el paso siguiente (`escena_empieza`). Al terminar una escena el diálogo lo sigue el juego; al terminar un video lo sigue `sigue_dialogo`, y hay que pasarle el tercer argumento en 1 (`arg_ps2[0]`) o repite el mismo paso para siempre.
- **Nave.** Subir, despegar y aterrizar. Los modelos de cada nivel son los de las naves que se pueden tener al llegar: forzar el nivel 18 con la primera nave cae, y es un estado que el juego no permite (`-DCONNAVE` da las otras para probar). Elegir en el mapa el planeta donde ya se está cierra el menú y baja de la nave.
- **Compra y regalo.** Ratchet recibe el objeto con su escena. Los punteros del objeto a la memoria rápida de la PS2 se corrigen después de `0x29c070`.
- **Vidrios y tiras.** `sust_001fde48` copia las tiras con su textura y su mezcla, y `tiras()` las dibuja al final.
- **Créditos** (modo 7). Imágenes de 512 x 448 armadas desde la memoria del juego, con sus textos.
- **Título.** El sonido sigue con el menú abierto (`titulo_suena`), desde donde iba el video.
- **Extras.** El video 78 (cómo se hizo) está en `videos/`.
- **Memoria.** El programa tiene que terminar antes de `0x08BE8000` (`0x08BFC000` menos 80 KB de montón); si no, la consola responde 800200d9 al reservar. Le pasó a Novalis. `work/finmem.sh` lo revisa.

- **Final del juego.** El robot de Drek (clase 1422) encadena la última escena, los créditos, la película END y el menú de partida ganada. Desde ahí se vuelve a antes de la pelea o se empieza la segunda vuelta con armas y tornillos; `entra()` lleva esa partida a Veldin si `0x15ef20` no es cero. Prueba: `-DPRUEBAF=9 -DFINALJ=8` (fase del robot).
- **Accesorios.** Puntos de habilidad, créditos, trampas, secuencias, películas de niveles, bocetos, epílogo y cómo se hizo. La película elegida se ve antes de que el juego reabra la lista. Prueba: `-DPRUEBAF=9 -DMODOR=0x15efa0`.

Al probar en PPSSPP: si se mata el programa, su registro queda sin escribir y parece que no hubo errores. `work/cierra.py` lo cierra bien y reconoce la pantalla morada de caída.

Todo esto está probado en PPSSPP y sin medir en la consola.

### Prueba en la consola (`work/consola_v16`)

- Novalis completo hasta la nave, viaje, aterrizaje en Kerwan y tienda. Cayó al salir de la tienda sin comprar.
- **Causa.** La tienda abre los modelos en los dos espacios de armas (`0x173f10`) y al cerrarse recarga el arma de la mano. `sust_0024e908` no convertía los punteros a la memoria rápida con un menú abierto. Ahora los convierte siempre en esos dos espacios (`arregla_huesos`). Se reproduce con `-DPRUEBAF=4 -DSINARREGLO`.
- **Velocidad.** Novalis: 40 a 60 ms por imagen. Kerwan: 76 a 90 ms, con pasos de lógica de 20 a 23 ms. Es lo siguiente por mejorar.
- PPSSPP puede marcar Vulkan como fallido al abrir varios a la vez y después queda en negro; las pruebas borran `FailedGraphicsBackends.txt`.

## Lógica más rápida (versión siguiente a `consola_v16`)

Medido en PC con el intérprete y una caché simulada de 16 KB (`work/cache.sh`, `work/cache_ver.py`). Los tiempos en la consola faltan.

- **Dónde se va el tiempo.** En Kerwan un paso son 1,12 millones de instrucciones de PS2 y unas 37.000 idas a la memoria: 16.800 por código y 20.100 por datos.
- **Orden del código.** Lo que casi nunca corre va aparte y lo demás se coloca para no vaciar la caché: `work/orden_todos.sh prefijo segundos "niveles"` busca el orden y deja `work/orden_nN.txt`; `traduce.py` lo usa con `ORDEN=`. Kerwan baja a 8.000-10.000 fallos por código. Conviene dar dos pasadas (`work/dos_pasadas.sh`), porque el tamaño cambia con la primera.
- **Instrucciones interpretadas.** De unas 390 por paso a 16 en Veldin (en Kerwan quedan las de una vez por paso): cuentas de 64 bits, mezclas de bytes y arranque del DMA (`hw_sw` en `puente.S`).
- **Bucles a mano** (`parches.py`, se buscan por sus instrucciones y son iguales en los 19 niveles): C, vértices de los objetos con choque; D, celdas que toca un objeto; P, color de las partículas.
- **Comprobación.** `work/igual0_corre.sh`: Veldin, 300 pasos en tres situaciones, memoria final idéntica a la del traductor anterior salvo direcciones de código. `work/logicak.sh niveles`: niveles 1 a 18, 300 pasos, posición de Ratchet igual a la del intérprete (0,01 de redondeo).
- **Muestreo.** Veldin, Novalis y Kerwan llevan `-DPERFIL=1` (60 KB, no cabe en todos): a los 30 s de juego deja `nivelN/perfil.bin`. Se lee con `work/perfil_psp.py` y los programas guardados en `work/elf_v17/`.

## Dibujo más rápido y opción Rendimiento

**Medido en la consola** (`consola_v17`, Kerwan, 328 tramos de 60 imágenes, casi todo con Rendimiento encendido): de 65,1 a 37,4 ms por imagen (15,4 a 26,7 FPS); 92 % de los tramos en 40 ms o menos. Paso 20,5 -> 12,1 ms, resto de CPU 10,2 -> 6,1, GE 23,8 -> 13,9. Recorridos distintos. Novalis sin medir.

- **Esferas de las plantas.** `convierte.py` no multiplicaba la esfera de los objetos fijos por la escala del modelo: el radio salía 11 a 16 veces más grande y se dibujaba lo que estaba detrás de la cámara. Vértices del escenario por vista: Novalis de 122 mil a 41 mil, Kerwan de 89 mil a 63 mil.
- **Partes de un solo hueso** (`Parte.cero = 1`): van sin pesos y el hueso entra en la matriz del modelo. Los programas anteriores no leen estos niveles.
- **Tiras** más largas (`tools/tiras_nuevas.py`) y **escenario** con lista escrita a mano y con caché (`junto/escena.h`); lo que admite la celda de la cámara se guarda hasta cambiar de celda. El tramo se descarga de la caché al cerrarlo.
- **Poses** (`posa_viva`): con el VFPU y solo los huesos que usa la malla dibujada. Mitad de tiempo en PPSSPP; `-DCOMPARAPOSA` la compara con la versión en C (diferencia máxima 0,00005 en más de un millón de huesos).
- **Texturas en video** según los bytes que lee el GE en todo el nivel (`calor.bin`), con las paletas. Rehacer cuando cambien los modelos: `work/ag_texturas/calor_todo.sh` y `calor.py`.
- **Ritmo.** Si dos pasos no caben en 40 ms ya no se esperan los 60: se muestran dos y se hace un tercero solo al atrasarse un paso entero. Con pasos de 16 ms simulados, de 60 a 52 ms por imagen. Como la CPU ya no descansa, los hilos de guardado y de registro tienen prioridad sobre el juego. `-DRITMOVIEJO` vuelve al anterior.
- **Rendimiento** (Opciones > PSP, apagada, se guarda en `ajustes.dat`): a más de 25 metros los personajes cambian de pose una imagen sí y otra no, y termina antes la mitad de las partículas de tipos 4, 6 y 22.
- **Memoria.** Las tablas grandes del dibujo pasaron a la memoria del nivel. Umbris (7) y Gemlik (13) no arrancaban por pasarse del límite: `escena_ver.py` ahora avisa si un nivel no llega a jugar.
- **Probado y sin usar.** Dibujar a menor resolución (`work/ag_upscaler`): la CPU es el límite. Avanzar en pasos de 40 ms: cambiaría saltos y choques.

## Segunda ronda de la lógica (versión siguiente a `consola_v17`)

Comprobado en PC y en PPSSPP; falta medir en la consola.

- **`tools/pospase.py`** repasa el ensamblador traducido: quita cuentas y guardados que nadie lee, llena los huecos de los saltos y mete en su lugar las funciones mínimas. Va siempre al final. Si algo en C lee la mitad alta de un registro de la PS2, hay que avisarle.
- **`tools/vu_mano.py`**: seno, coseno y matriz de giro de VU0 a mano. **`tools/parches_log.py`**: siete tramos más (esferas de cámara, coll_line, lista de visibles, mapa).
- Instrucciones por paso: Kerwan -23 %, Novalis -25 %. Cada programa ocupa unos 270 KB menos.
- **Comprobación.** Veldin: memoria final idéntica en tres situaciones (`igual0_corre.sh`). Niveles 1 a 18: posición igual a la del intérprete (`logicak.sh`).
- `work/arma19.sh` traduce y arma todo; `work/dos_pasadas.sh` además rehace el orden del código.

## Nitidez de las texturas

- Las texturas van a la resolución del disco (casi todas de 64 y 128, hasta 512). Las copias para lejos ahora promedian cuatro puntos y buscan el color más parecido de la paleta; antes se saltaban puntos.
- **Opciones > PSP > Texturas** elige nítidas, medias o suaves: `sceGuTexLevelMode` con -2,5, -1,25 o 0 (`pon_nitidez`). Se guarda en `ajustes.dat`; de fábrica, nítidas. PSPBench dice que la consola elige sola 2,2 niveles más borroso y el emulador no, así que el valor se decide mirando la consola. Falta medir cuánto GE cuesta.
- El registro anota texturas y rendimiento en cada tramo, para comparar.

## Ícono y fondo del menú de la PSP

`python psp/tools/portada.py titulo_0.mp4 work/psp/INICIO/EBOOT.PBP` los saca de la grabación del título del propio disco. **Repetirlo cada vez que se vuelva a armar el programa de inicio**: al compilar se pierden. Lo mismo con la música: `python psp/tools/musica_menu.py musica.pcm EBOOT.PBP wsl -u root <ruta>/atracdenc` pone los 12,5 s del título en ATRAC3 (207 KB). `atracdenc` se compila de https://github.com/dcherednik/atracdenc y pide `libsndfile1-dev`; sale con la polaridad invertida, así que al comparar hay que mirar el valor absoluto (0,99). Los programas de cada nivel no los llevan porque no salen en el menú.

## Prueba en la consola con texturas nítidas (`work/consola_v19`)

- Todo con texturas nítidas. Sin medias ni suaves para comparar: falta saber cuánto GE cuesta el ajuste.
- **Novalis**, Rendimiento apagado (111 tramos): 38,4 ms de mediana, 98 % en 25 FPS o más; paso 9,4 ms, resto de CPU 8,9, GE 17,0. Encendido (28 tramos): 40,0 ms, 89 %. Antes de las mejoras: 40 a 60 ms.
- **Veldin**, Rendimiento encendido (154 tramos): 40,0 ms, 98 %; paso 5,9, CPU 5,5, GE 27,9.
- Zonas distintas, así que no se puede decir que Rendimiento empeore; sí que Novalis no lo necesita.

## Adaptación a la PSP (`junto/opciones_psp.h`)

La historia, los niveles y la dificultad no cambian. Comprobado en PPSSPP; falta la consola.

- **Página PSP en Opciones** (pausa y título), con los menús del propio juego: `xt_pagina` copia la página de Cámara, le pone los paneles de la de trucos (alto) y suma la fila al final para no correr los índices. En el título la lista se cambia al vuelo (`op_mira`). Todo se guarda en `ajustes.dat`; `op[15] = 1` marca que ya tiene estos campos.
- **Controles.** Clásicos: L = L1 y L2 (mirar), R = R1 y R2 (agacharse), cruceta = cámara. Cámara en L/R: L y R giran, L+R agacha, cruceta arriba mira. Cambiados: L y R al revés. En la tabla voladora cada truco usa L, R, izquierda o derecha. En el mapa la cruceta hace zoom.
- **Textos.** `xt_textos` copia la tabla de cada nivel a una región propia de 48 KB y cambia los botones de PS2 por los de la opción elegida, en cinco idiomas. Los avisos de la memory card hablan de la Memory Stick (`CT`).
- **Cámara asistida** (apagada, suave, rápida): gira detrás de Ratchet mientras camina, se detiene al quedar atrás y no toca nada si se usa la cruceta. `-DVECAM` anota velocidad y ángulo.
- **Marcador grande**: 1,25 veces, desde el borde de la pantalla. El texto de la ayuda trae su propio recorte (44 a 468) y también crece; si no, queda corrido dentro de su cuadro. Las piezas que se tocan crecen como un grupo: letra por letra, los avisos que cruzaban x = 128 o 372 salían partidos (el de la munición).
- **Cuadros/s**: hasta 50, 25 fijos, libre o 30 fijos (libre con un mínimo de 33 ms por imagen). Libre dibuja un paso por imagen y hace el segundo solo al atrasarse 20 ms, así que da valores intermedios (30, 40); a cambio las imágenes avanzan desparejo. Si dos pasos tampoco caben, usa el ritmo normal. Para subir a 50 pide 25 imágenes con holgura, y el doble cada vez que se cae antes de 5 segundos.
- **Consola**: al volver del reposo abre la pausa; aviso de batería a 15 % y 5 %; Select + L guarda una foto en `PSP/PHOTO/RATCHET`; Mostrar enseña FPS, batería o ambos.
- **Música en el menú de la consola**: ver abajo.
- **Pruebas**: `work/guion.py` maneja niveles sueltos con teclas escritas (`-DMENU -DTECLADO -DTECLASUELTA`) y `work/vemenu.py` lista las páginas del menú.
- **Falta en la consola**: reposo, batería, si el paso de 25 a 50 molesta, y elegir cámara de fábrica.

## Detalle, música por zonas y agua cercana (versión siguiente a `consola_v22`)

- **Cambio de detalle.** Las distancias salen del juego: terreno 30, 60 y 90 m; objetos, las de su clase. La PS2 deforma un modelo en otro; aquí se funden dos modelos durante 330 ms, con 3 % de margen para que no vayan y vuelvan. `dib_det` mueve el punto de cambio según lo que le sobre a la gráfica.
- **Salto de brillo.** Los modelos lejanos calculaban su luz aparte. Ahora la heredan del modelo completo (`hereda()`).
- **Plantas.** Se desvanecen en los últimos 8 m, y las clases que traen cartel pasan a él desde su distancia `plano`. Antes desaparecían de golpe.
- **Música por zonas.** Cada nivel trae hasta tres canciones, cada una con entrada y cuerpo, y los puentes entre ellas. `sonido.bin` solo llevaba la primera, y el puente ocupaba el canal de las voces: el cambio quedaba a medias. Hay tres canales de 43 KB (dos de música y uno de voz) y la orden que encadena una pista tras otra funciona. Prueba: `-DMUSICA`.
- **Bajo el agua.** El juego original baja una octava los sonidos y pone la música a 3/5 cuando la cámara se sumerge. Es de golpe, no un defecto. El registro anota cuándo entra y sale la cámara.
- **Agua junto a la cámara.** La PSP descarta entero el triángulo que se sale de su espacio de dibujo. En Hoven el agua usa triángulos de 30 m y quedaban huecos. `re_tira` (tiras y capas) y `mar_corta` (mares) recortan por CPU lo que hace falta.
- Comprobado en PC: los 19 niveles arrancan sin accesos malos. Falta medir en la consola la velocidad con el fundido y el recorte.

## Luz original (versión siguiente a `consola_v23`)

- **Terreno y objetos fijos** (`tools/luz.py`). El juego calcula su luz una vez al cargar y la deja en memoria: un color por punto del terreno y 64 por objeto. El conversor la lee de `work/ramN.bin`. Un modelo repetido tiene otra luz en cada lugar, así que los objetos con luz parecida comparten una copia: 3 MB por planeta, error medio de 0,02 a 0,14 (1 es el color de la textura). Tope de mallas: 6.144. Memoria usada: esa versión no cabía en la consola; ver la sección siguiente.
- **Personajes y objetos móviles** (`luz_de` en `junto/dibujo.h`). Antes tenían dos luces fijas inventadas. Ahora usan su color de ambiente (+0x3c), dos luces direccionales de la tabla 0x17FFC0 (fila en +0x38, segunda fila en +0x39 y su peso en +0x3A) y las 8 luces de punto que siguen a la tabla. La PS2 llega al doble del color de la textura: las luces van a la mitad y el GE duplica.
- **Partes que brillan.** Con la bandera 0x10, los paquetes desde el byte +10 de la clase (+11 en el modelo simple) no reciben luz: van del color +0x90. En la malla es el bit 1 de `cero`.
- **Desvanecido.** Un móvil se va borrando en los últimos 16 m antes de su distancia límite. El cambio al modelo simple es de golpe también en el original.
- **Banderas.** 0x80 no se dibuja durante una escena; 0x200 suma su color a lo de atrás.
- **Metal.** Hecho después: ver «Reflejo de metal».
- **Rebote (0.2.1).** El cuarto valor del color, negativo (de -0,11 a -0,6 en 12 planetas), es lo que esa luz alumbra por detrás: `max(d, d * valor)`. Va en la luz 3 del GE, al revés; el metal la apaga porque usa esa luz para sus ejes. Las luces de punto sobre el terreno: ver «Luces de punto sobre el escenario».
- Comprobado en PC: los 19 niveles sin accesos malos. Falta medir la velocidad en la consola.

## Memoria y velocidad reales de la consola (`consola_v25`)

La primera partida con luz original y con recorte de agua (los dos cambios se estrenaron juntos) fue más lenta en Novalis: 28,0 ms por imagen en la partida anterior y 45,0 en esta. En lugares parecidos el resto de CPU pasó de 12-15 a 22-27 ms y el GE de 16-20 a 25-27.

- **Memoria.** La PSP-2000 deja 14567 KB para el dibujo y el emulador 19687. Con esos 5 MB de diferencia, 10 planetas (2, 3, 4, 5, 6, 8, 9, 11, 14 y 16) no llegaban a cargar en la consola y Novalis quedaba en 0 KB libres. `prepara` descuenta 5 MB cuando detecta el emulador, y `LUZ_KB` tiene un tope por planeta. Uso actual: 12,2 a 14,1 MB. El precio es una luz un poco menos exacta en los objetos repetidos (el error medio sube, por ejemplo, de 0,071 a 0,097 en Novalis).
- **Recorte de agua.** `re_tira` leía los vértices de `sceGuGetMemory`, que no pasa por la caché. Ahora lee la copia con caché y descarta o acepta la malla entera con una caja (`re_caja`) antes de mirar punto por punto. Medido en la consola: Novalis pasó de 45,0 a 31,1 ms por imagen (mediana) y el resto de CPU de 27,1 a 16,9. En la misma tanda bajó también la memoria usada, así que la mejora es de los dos cambios juntos.
- **GE.** No subió: la partida de 19 ms usaba texturas suaves (2) y las otras nítidas (0). Con el mismo ajuste eran 24,7 ms antes y 23,9 ahora. Comparar siempre partidas con el mismo ajuste (`lee_fps.py` las separa).
- **Agua en una sola tira.** Quedaban unos 4 ms de CPU en efectos y agua aunque el agua no se viera: se copiaban y mandaban hasta 684 mallas, una por una. Ahora `agua()` descarta con `re_caja` lo que no se ve y une lo visible de cada textura en una sola tira. Falta medirlo en la consola.
- **Registro.** `junto.txt` trae la línea `armar la imagen` con el tiempo de escenario, móviles y efectos con agua. `work/lugar.py` compara dos partidas por punto de control.

## Reflejo de metal (`tools/metal.py`, `metal()` en `junto/dibujo.h`)

- La nave, Clank, la llave y las cajas metálicas tienen una pasada más, con paquetes propios: cada vértice trae posición, dirección y pesos, sin coordenadas de textura. El juego las saca de la dirección vista desde la cámara y pinta la textura de cromo (-2) o de vidrio (-3) del nivel. `convierte.py` agrega esa malla a cada clase.
- En la PSP lo hace el mapa de entorno del GE: los ejes salen de dos luces libres (la 3 y la más débil de las otras). Se mezcla por alfa, que baja con la distancia del móvil (+0x73). La profundidad se corre 12 pasos con la orden 0x47 del GE; `sceGuDepthOffset` dañaba la escena entera.
- Memoria de dibujo: 12,4 a 14,3 MB. El más justo es el nivel 6 (14.317 de 14.567 KB).
- Comprobado en PPSSPP: los 19 niveles, sin accesos malos. **Sin medir en la consola.**

## Arranque en la PC (`psp/arranque`)

Cada planeta empieza de una copia de la memoria ya cargada. Antes salía de PCSX2; ahora la hace el armador.

- `arranca disco.iso programa.elf nivel salida` corre el arranque del propio juego con el intérprete de `psp/logica`. No usa BIOS. Contesta lo que el juego pide al sistema: disco, hilos, semáforos, sonido, tarjeta (ausente) e interrupciones. Salta el dibujo y los videos, y pulsa X y Start en las escenas.
- Deja `.mem` (32 MB y la memoria rápida), `.vum` (programas de VU0) y `.alijo` (lo que el juego guarda en el otro procesador). `VER=1` escribe el registro; `TOPE` es el máximo de millones de instrucciones.
- Comparado con las copias de PCSX2: programas de VU0 iguales en los 19, posición de Ratchet igual en 18 (Novalis, a 4 m), alijo igual en 9 y en los otros solo cambian restos sin uso. Los 19 niveles corren en PPSSPP con estas memorias.

## Armador (`psp/tools/build.py`)

- Arma la carpeta `RATCHET` completa desde la ISO (`SCES_509.16`, PAL v2.00; comprueba la huella del ejecutable). En Windows lo abre `Build Ratchet.bat`, que baja herramientas con versión y huella fijas.
- Copia `psp/` y los lectores de OpenRAC a `trabajo/build`, con la misma forma de este proyecto, así cada herramienta corre sin cambios. Cada paso deja una marca en `done/`: si se corta, sigue donde quedó. Si cambia `psp/`, empieza de nuevo.
- `perfiles.zip`: lo medido que no se puede sacar del disco. Funciones, qué direcciones se ejecutaron y cuántas veces, orden del código y peso de cada textura (por huella). Son números propios, sin datos del juego. Lo hace `work/hace_perfiles.py`; repetirlo si cambian el orden del código o los modelos.
- **Modo de video.** El título, que el simulador salta, copia el modo de video que ya hay (`0x15EE80`) a la opción elegida (`0x16044C`). Sin esa copia el juego se pasaba a 60 Hz: 416 líneas en lugar de 448 (menús y textos corridos) y la lista de escenas NTSC, que no está en `escenas.bin` (caída al llegar a Novalis en la consola, `consola_v28b`). El armador se detiene si un planeta no queda en 50 Hz.
- Probar siempre la llegada con partida y escena (`orden.bin` con acción 4), no solo el planeta suelto: suelto no pide escenas ni muestra textos, y por eso el error pasó.
- **Windows.** El simulador de arranque se compila con Zig y sale igual byte a byte que con gcc. El compilador de PSP para Windows no trae `systemctrl.h`, `kubridge.h` ni sus librerías: las tres funciones que se usan se declaran a mano y se importan en `logica/kubridge.S`, `inicio/sysctrl.S` y `video/sysctrl.S`. Al sumar una cabecera o librería, correr también el armador de Windows. Medido: armado completo con las herramientas ya bajadas, unos 7 minutos en una PC de 28 hilos.
- `programa.py N` traduce el código de un planeta. `compila.py` hace lo de los Makefile sin make.
- **Título.** Escena 3D en vivo, como en la PS2 (`titulo3d.py`, `junto/titulo3d.h`). El disco la trae como un nivel chico aparte (tabla 0x14e8) con las tablas en otro orden; `convierte.py iso 99` la pasa por el mismo convertidor, recortada a lo que ve la cámara, que no se mueve.
  - `titulo3d.bin` (6,2 MB) va en lugar de `nivel3.bin`. `vuelo.bin` (1,4 MB): 699 poses de cinco actores, ajustes, luces, logo y «Press Start» en cinco idiomas. Los actores se ponen como objetos del juego (`0x160098`) y los dibuja `moviles`; antes del menú se devuelve todo.
  - Ratchet no trae animación propia en ese archivo: sus huesos se leen con la de la escena (`secuencia`).
  - Sonido: cinco efectos de un banco propio, en los cuadros de `0x1863B0`. `sonido/titulo_pc.c` los mezcla una vez en la PC (`titulo.pcm`, 28 s, igual que la vuelta de la escena).
  - Medido en la consola: 29,7 imágenes por segundo, 3,1 ms de CPU por imagen. Novalis con la 0.1.2: media 28,8, bajo 25 el 5 % del tiempo, sin caídas.
  - Tras un video hay que llamar a `dib_repara(1)`: `cine` borra 1 MB de memoria gráfica donde también hay texturas copiadas.
  - Sin esos archivos queda el camino anterior: `titulo.py`, con el dibujo del disco o una grabación propia (`titulo_L.mp4`).
- `check_repo.py` revisa que no entren archivos del juego.
- Licencia GPL-3.0, por los lectores de OpenRAC.

## Recorrido de prueba (`-DRECORRE`)

- Pasa solo por los 19 planetas y mide: 12 lugares por planeta (cajas del nivel, repartidas), 4 segundos en cada uno girando la cámara y golpeando. `psp/recorre` es el lanzador, `junto/recorre.h` lo que hace cada planeta.
- Va en `PSP/GAME/RATCHETREC` y lee los datos de `PSP/GAME/RATCHET`. Escribe solo en su carpeta: no toca partidas ni ajustes. Tarda unos 30 minutos.
- Deja `informe.txt` (una línea por lugar), `resumen.txt`, `fotos/` y los registros de cada planeta. Si un planeta se cae o se cuelga, lo anota y sigue con el siguiente; si la consola se apaga, al abrirlo otra vez continúa.
- Corre en modo Libre, entra a cada planeta sin partida y no prueba misiones, jefes ni compras.
- En PPSSPP completan los 19. Las charlas con personajes no se saltan con Start: el recorrido les acorta el final.

### Primer recorrido en la PSP (0.1.2)

- 16 de 19 planetas completos. FPS medios: Veldin 45, Novalis 37, Aridia 38, Kerwan 34, Eudora 41, Rilgar 48, Blarg 48, Umbris 45, Batalia 27, Gaspar 29, Orxon 44, Gemlik 40, Oltanis 48, Quartu 29, Kalebo III 29. De 182 lugares, 17 bajan de 25 FPS (Quartu, Kalebo III, Batalia, Gaspar y uno de Aridia).
- **Pokitaru se caía en la escena de llegada.** `pospase.py` tomó por tabla de saltos un número de los datos que coincidía con una etiqueta (`L_231800`), y al creer que esa rutina no volvía borró `move $19, $4` y unas 25 instrucciones más. Los saltos por tabla van por `$25`; una rutina que vuelve por otro registro ya no se confunde. Los otros 18 planetas quedan iguales.
- **Hoven se caía en el segundo lugar.** El juego lee un vector en una dirección que no es múltiplo de 16. La PS2 la redondea; `lv.q` y `sv.q` se caen, y PPSSPP no lo muestra. `psp/caja` repite el acceso redondeado y sigue; en el hueco de un salto redondea `pospase.py`. No cuesta nada cuando la dirección está bien.
- **La Flota de Drek se colgó al ir al segundo lugar**, sin caída, y el Media Engine dejó de contestar a la vez. Causa sin confirmar: el recorrido ahora anota por dónde anda el procesador y qué espera cada hilo.
- `perfil.bin` guarda, por lugar, en qué instrucción estaba el procesador cada 2 ms.

### Lava de Gaspar

Faltaban dos dibujos propios del planeta 9 y se veía el vacío. `coladas()` hace las tiras que bajan por los cerros (0x21e770): dos pasadas de la misma textura animada, la segunda al 75 % y al doble de velocidad. `mar()` tapa los huecos de la cuadrícula con 10 parches (0x2c2b08, `AG_PARCHES`). Comprobado en PPSSPP; falta en la consola. Después de cambiar `masret.txt` hay que actualizarlo dentro de `perfiles.zip`.

## Pendiente

- Medir en la consola el metal y los planetas que no se han jugado. Terminar cada planeta jugando.
- Reposo. Error 80650051 del video en el segundo procesador.

## Lluvia, líneas y capas que no entraban

- **La lluvia salía en abanico.** Las partículas de línea (forma 3) guardan un número en cada punta. Creíamos que eran dos anchos. El microcódigo `vu1_101084` (0x508) dice otra cosa: el
  primero es el medio ancho y el segundo la proporción que queda en la otra punta. La lluvia usa 0,015 y 1, así que cada gota se abría hasta medio metro. También corrige las chispas (0,09 y 0,5) y las estelas.
- **Forma 2:** línea de un punto sin textura. La usan los disparos de Kerwan (`spawn_beam_shot_particle`) y las estelas de Kalebo III (`spawn_pulled_streak_particle`), que no llenan ni ancho ni textura.
- **Río de Pokitaru:** no se veía porque la lista de tiras de los efectos se llenaba (48 tiras, 2.600 puntos). En Batalia y Pokitaru ahora caben 140 y 6.400, y en todos los planetas las tiras
  que quedan fuera de la pantalla ya no ocupan lugar (`tira_fuera`).

## Segundo recorrido en la PSP

- **17 de 19 planetas completos.** Pokitaru ya no falla y Veldin final corrió por primera vez en la consola (28,8 FPS). Se colgaron Hoven y la Flota de Drek, los dos al ir al segundo lugar.
- **Hoven: la pila fuera de su sitio.** `update_electric_arcs` reserva espacio moviendo `sp`, lo guarda en memoria y lo recupera. El traductor lo guardaba como dirección de PS2 y no lo convertía al
  leerlo. La PSP mata al hilo (`estado 20`) si `sp` está fuera de su pila cuando llega una interrupción; PPSSPP no lo mira. Ahora se convierte al leer. Al guardar tampoco se mueve `sp`: otras seis
  funciones lo dejaban mal durante una instrucción.
- **Flota: vuelta sin fin en `MobyProc`.** El avance de la animación repite hasta que la fracción baja de 1. Con NaN, infinito o un número enorme no salía nunca. Desde 256 vuelve a cero, y se anota
  `ANIMACION IMPOSIBLE` con el personaje. El origen está en el tercer recorrido.
- **`el Media Engine deja de mezclar`** al final del registro sale porque el recorrido lo apaga antes de irse. No es una falla.
- **Kalebo III p09 a p11** no sirven para medir: Ratchet cae al vacío y el juego recarga el punto de control en cada paso.
- **Más lentos:** Quartu (paso de hasta 24 ms), Batalia, Gaspar y Veldin final. En Quartu y Batalia lo que más pesa es `eval_marked_moby_joints` (7 a 10 %); después, `coll_line`.
- **Pasada corta:** `lista.txt` junto al lanzador dice qué planetas recorrer (`12 17 11 8`). Sin ella van los 19.

## Tercer recorrido en la PSP (pasada corta)

- **Los 7 planetas completos.** Hoven 48,8 FPS de media y la Flota 38,1: ya no se cuelgan. Pokitaru 37,2, Batalia 25,8, Oltanis 48,0, Gaspar 27,8 y Quartu 27,7.
- **De dónde salía el NaN de la Flota.** `spiderbot_update` divide entre un ángulo que todavía vale cero. En la PS2 eso da un número enorme y su coseno, uno cualquiera pero finito. En la PSP el
  polinomio del seno se iba a infinito y a NaN, que quedaba guardado como velocidad. `vu_mano.py` deja ahora el ángulo entre -pi y pi; con ángulos normales no cambia nada. La guarda de `MobyProc` se queda.
- **Tiras de los efectos con niebla.** La plantilla de la PS2 la lleva (`PRIM 0x7C`) y `tiras()` la apagaba: la cascada lejana de Batalia brillaba de más.
- **Huesos (`eval_marked_moby_joints`, tramos L, M y N de `parches_log.py`).** Abrir los giros de 16 bits pasa por la VFPU de a cuatro: la vuelta de mezcla baja de 144 a 28 instrucciones y la
  normalizada de 202 a 87. Además, `cache 0x18` prepara la línea de cada hueso sin leerla de memoria, porque se escribe entera.
- **`FastTweenColor` (tramo K):** 90 instrucciones a 30. K, L, M y N se compararon con el código anterior en PPSSPP con datos al azar (400.000 colores y 60.000 huesos): salen iguales bit a bit.
- **Tramos que cruzan un bloque:** si uno a mano pasa por encima de un comienzo de bloque, `traduce.py` corta también donde termina. Antes seguía con el resto del original.
- **Medido en la consola** (mismos lugares): Flota de 38,1 a 40,7 FPS y Quartu de 27,7 a 30,3 (un paso baja de 16,4 a 15,5 ms). Hoven, Oltanis, Pokitaru, Batalia y Gaspar quedan igual: ahí manda el dibujo.
- **`tira_fuera` en la VFPU:** la caja de cada tira se saca con `vmin`/`vmax` de tres ejes. Era el 6 % de la CPU en Batalia y el 7,6 % en Pokitaru. Decide igual que antes en 60.000 casos. Falta medirlo.
- **Capas que no entraban en Pokitaru:** faltaban puntos, no tiras (piden unos 8.200 al cargar). `MAXTV` sube a 9.600 solo en ese planeta y ya no queda ninguna fuera.
- En PPSSPP completan los 19 planetas con todo esto.

## Ratchet se movía solo

- **Causa: la palanca recostada.** Al empezar un planeta, la de esta consola se queda entre 156 y 183 hasta que se mueve por primera vez, y desde 160 el juego la toma como caminar a la derecha.
  El port esperaba 12 s para tomarla como centro. Visto en `consola_v16` y `consola_v33`. Al soltarla durante el juego vuelve a menos de 30 del centro y no pasa.
- **Arreglo (`palanca.h`):** la primera posición quieta por 0,4 s decide el centro. Mientras decide, Ratchet no camina. Después sigue la regla anterior, para no frenar a quien camina despacio. Al volver cerca de 128 se usa el centro de fábrica.
- **Avisos que no eran fallas.** De los 50 `se mueve solo` de todas las sesiones, los que ocurren parado son el ascensor de Novalis (clase 726), la corriente del río (613, estado 37), los cables (74),
  la llave lanzada tras reaparecer (15) y las muertes (3d, 77).

## Velocidad de la lógica: huesos y puertas

En los lugares pesados manda el paso: a 50 pasos por segundo se come entre 650 y 1.000 ms de cada segundo, y cada milisegundo que baja vale entre 2 y 4 FPS. Contando llamadas en PPSSPP:

- **Huesos repetidos (`parches_log.py`, tramo H).** `get_moby_joint_matrices` calcula la matriz de un hueso cada vez que alguien la pide. En Batalia son hasta 170 por paso: las unas 100 piezas de las
  naves (clases 441 a 465) preguntan dónde van, y son figuras rígidas. En Gaspar hacen lo mismo las de la clase 1184. El resultado solo depende de la clase, los dos cuadros, la mezcla y el hueso, así que
  se guarda en `hueso_mem` (128 entradas). Se repite el 93 % de las veces en Batalia, el 97 % en Gaspar y entre el 25 y el 97 % en los demás.
- **Cuándo no se guarda:** con piezas movidas a mano (0x60, 0x64), con una pose guardada (255) y en las escenas (modo de juego distinto de 0), donde los cuadros se leen del disco sobre la misma memoria.
  Sin esa última regla salían diferencias en Clank y en la nave.
- **Puertas de Quartu (tramo U).** Cada `swinging_door_update` recorría todos los objetos activos para ver si había un enemigo cerca: entre 13 y 16 % de la CPU en los peores lugares. Ahora la lista de
  enemigos se arma una vez por paso (`puerta_mira`) y cada puerta mira solo esos, con su posición del momento.
- **Mapa de choques (`copia`).** Las líneas que se escriben enteras en la memoria rápida se crean en la caché con `cache 0x18`, sin leerlas antes. Igual en 40.000 copias al azar.
- **Comprobación.** Traducir con `VEHUESOS=1 VEPUERTA=1` y compilar con `MAS="-DVEHUESOS -DVEPUERTA"`: el juego calcula también lo suyo y anota las diferencias. En el recorrido, 0 distintos en más de
  600.000 huesos y en 6.901 puertas.
- En PPSSPP completan los 19 planetas. Falta medirlo en la consola (`work/listo_rec5`, con sus ELF en `work/elf_rec5`).

## Cuarta medida en la PSP y el revivir sin fin

- **Un paso más corto en los mismos lugares:** Gaspar de 11,9 a 10,1 ms, Batalia de 13,5 a 12,4 (solo los lugares sin muertes) y Quartu de 15,5 a 14,6. En el peor lugar de Quartu, de 22,6 a 19,9.
- **El GE salió entre 30 y 50 % más lento por la opción Texturas.** El recorrido leía los ajustes del jugador, que pasó de Medias a Nítidas entre una medida y otra. Ahora el recorrido las fija en Medias.
- **Lugares con 10 a 15 FPS y 70 ms de CPU en Batalia y Kalebo III:** el port revivía en cada paso. El recorrido se llevaba a Ratchet a otro lugar mientras moría por una caída (estado 0x77), ahí se guardaba
  el punto de control y revivir volvía a matarlo. `log_punto_control` ya no guarda en ningún estado de muerte. Reproducido en PPSSPP con `-DVACIO=5` (sin el arreglo, `-DSINMUERTE`: 56 revividas; con él, 13).
  Jugando, una caída normal revive bien con o sin el cambio.
- **Lo que sigue:** `coll_line` es hasta el 20 % de la CPU en Veldin final. Con el contador de llamadas salen hasta 155 por paso, y 104 son de `probe_ground_height`, con líneas de 92 unidades hacia abajo;
  un tercio son repetidas en el mismo paso.

## Órdenes de sonido perdidas en las escenas

Alguien reportó ruido de estática con mucha acción o al correr. En los registros de la PSP-2000 no hay cortes y casi no hay saturación, así que ese ruido **no está reproducido**. Al buscarlo aparecieron dos fallas reales:

- **Colas desbordadas.** En las escenas el juego manda más de mil órdenes de volumen (9 y 33) entre dos tandas de sonido. En Gaspar se perdían 5406 por recorrido, y entre ellas podía ir la de parar un bucle. También se llenaba la cola del Media Engine y la CPU mezclaba el resto del nivel ("cola llena", en los cinco recorridos de la consola). Ahora `junta` deja solo la última orden de cada sonido o grupo, y `spu_set_param` no manda un volumen o tono que ya estaba puesto.
- **Cola del Media Engine escrita por dos hilos.** El de música y el de efectos podían pisarse la cuenta. `snd_me_push` ahora corta las interrupciones mientras anota.

Comprobado en PPSSPP con `-DCORRE` (corre, golpea, salta y dispara sin parar) en los niveles 0, 1, 8 y 15: 0 órdenes perdidas, ninguna cola llena y los dos mezcladores iguales en todos los bloques. Falta medirlo en la consola.

Descartado: que el volumen cambie de golpe en cada tanda de 46 ms. Hay saltos en 1 a 3 % de los bordes y en 1 a 2 % de los puntos del medio.

## El infobot del plomero de Novalis no abría el planeta

En la consola: se paga, salen la escena, el video y la última escena, pero el planeta no aparece y la misión sigue pendiente. El personaje revisa, en su primer paso con el juego en modo 0, si el último renglón de la charla fue el 4. En la PS2 el video y la escena que sigue no dejan ningún paso en el medio; aquí el video se muestra fuera de `log_cuadro` y el mundo daba un paso antes de `sigue_dialogo`, así que el personaje daba la charla por acabada en el renglón 3.

Ahora `sigue_dialogo` corre también al empezar el paso, antes de mover el mundo. Siete charlas del juego tienen un video con otra escena detrás (personajes 1, 3, 24, 36, 39, 55 y 56 de la tabla de charlas), y todas pasan por ahí. Prueba: `BASE="-DMENU " MAS="-DCHARLA=774" work/recorre.py 1` y `work/prueba_ch.py`; con `-DSINSEGUIR` vuelve la falla.

## Estática: la memoria del Media Engine pierde bits

Reporte de una PSP-3000: estática leve sin overclock y fuerte con overclock. En sus registros había voces que pasaban de largo su marca de fin y se quedaban sonando a volumen máximo, con la RAM intacta. En los recorridos de la PSP-2000 había unas pocas iguales.

`-DVEME` lo midió en la PSP-2000 (`work/consola_rec6`):

| Nivel | Lecturas de RAM, malas | Bloques decodificados, malos | Memoria propia que se relee cada 0,7 s |
|---|---|---|---|
| Kerwan (3) | 396 613, 0 | 210 298, 583 | 0 |
| 9 | 341 861, 0 | 178 392, 444 | 0 |
| 11 | 307 542, 0 | 143 519, 425 | 0 |

Los errores son bits sueltos en los bloques ya decodificados, que viven en la memoria propia del Media Engine y pueden pasar mucho tiempo sin tocarse. Lo que se relee seguido no falla. La explicación más probable es que nadie refresca esa memoria desde que se quita el programa de Sony; no está comprobada por separado.

Arreglo, en dos partes:

- Mientras espera trabajo, el Media Engine lee toda su memoria a saltos de 64 bytes, sin caché. También corre con el juego en pausa.
- Cada bloque decodificado lleva una suma (`suma_de`). Si no cuadra se decodifica otra vez de la RAM y se cuenta; `logica.txt` lo muestra como "bloques reparados".

`-DFALLA=N` voltea un bit cada N lecturas para probarlo. En PPSSPP, con FALLA=300, Novalis salió igual a la CPU en todos los bloques; en Kerwan hubo un bloque distinto (diferencia máxima 198), que se atribuye a recalcular en el punto donde la muestra se repite, con otra historia del decodificador.

Confirmado en la PSP-2000 (`work/consola_rec7`, mismos tres niveles): 0 bloques reparados, contra 583, 444 y 425 de antes. Como la suma no encontró nada que reparar, el repaso solo ya basta y respalda la explicación del refresco. En la misma visita, el infobot del plomero abrió el planeta 2 en la partida real. Falta una PSP-3000.

Queda una "voz colgada" en el nivel 9 sin ningún dato dañado: es un sonido en su primera pasada, así que puede ser uno que el juego hizo más lento después de empezar y que `plazo` cortó antes de tiempo. Sin revisar.

## Al volver a Novalis no se podía subir a la nave

Visto en la consola: con Kerwan ya abierto, se carga una partida en Novalis y la nave no ofrece subir.

El alcalde (clase 730, función 0x2fc140 en Novalis) esconde la nave en cada paso con 0x2a3650, que pone los bits 0 y 1 de `+0x34`, hasta que se habla con él; después de sus escenas 3 y 4 abre el planeta 3 y la muestra con 0x2a3680. Al cargar el nivel, el juego la muestra siempre (0x2a3560) y el alcalde decide. La memoria de Novalis que trae el port ya había corrido un paso con la charla pendiente, así que la nave venía escondida (bits 0x13). En la primera visita la soltaba el alcalde; al volver, con la charla hecha, nadie la soltaba.

Ahora `log_nave_libre` la muestra al entrar al nivel. En los 19 niveles solo Novalis venía así; el nivel 14, el otro que la esconde (clase 684), trae la nave a la vista. Prueba: `BASE="-DMENU " MAS="-DSUBE" work/recorre.py 1` y `work/prueba_nave.py`, que carga una partida real; `-DNAVEPRESA` deja la falla. Con la charla sin hacer, la nave sigue escondida.

## Volver a un planeta (`junto/regreso.h`)

En la PS2, `InitLevel` (0x2422d8) lee las marcas guardadas del planeta antes de crear los objetos: no crea los ya hechos (tabla 0x14c290), crea otros cuando un grupo está vencido (0x14c150, copiado a 0x15fd08) y el resto decide en su primer paso si empieza abierto, vencido o hablado. El port parte de una memoria tomada 60 cuadros después y sin marcas, así que al volver casi todo quedaba como en la primera visita. La falla de la nave de Novalis era un caso de esto.

Ahora cada `nivelN` lleva `regreso.bin`, con cada objeto como estaba justo antes de su primer paso. Lo arma `tools/regreso.py` con dos arranques simulados, el normal y otro en el que se crean todos los objetos. Al entrar con una partida, `log_regresa` aplica las reglas de `InitLevel`:

1. Borra los que ya no están con la función del juego (0x24fba0) y pone los nuevos en sus lugares. Las variables salen de los huecos que dejan los borrados y, si no alcanza, del final de la memoria (hacia abajo desde 0x1ff0000), que nadie más usa. El puntero 0x160250 no sirve para eso: ahí arman su lista de dibujo las escenas y pisaban a los enemigos apenas terminaba la llegada.
2. Rehace los que leen lo guardado, los nuevos y los que apuntan a alguien que cambió. Corrige enlaces y listas de grupos.
   Un objeto con un puntero a otro borrado (las cajas apiladas, por ejemplo) también se rehace. Los lugares borrados quedan libres en el mismo cuadro (`+0x38` y `+0x3c` en cero). Si el rehecho pierde a un vecino que sigue vivo, se le devuelve después del primer paso.
3. Da el primer paso solo a los rehechos.

Tarda unos 30 ms en PPSSPP con una partida real de Novalis. Comparado en el simulador con un arranque de verdad (240 cuadros) con todas las marcas, con marcas al azar y sin marcas: ningún nivel se cae. Con marcas al azar quedan distintos entre 0 y 75 objetos por nivel, casi todos por los bits de visibilidad. Sin marcas la primera visita no cambia más que eso.

Con la partida real de prueba, Aridia y Kerwan quedan iguales a la PS2 y en Novalis difieren 3 objetos de 727.

Prueba: `work/marcas.sh medio|vacio|todo niveles` y `-DVUELVE` en el recorrido.

## Punto de control que mata

Con el jugador automático, en Quartu se guardó un punto en un lugar donde Ratchet moría apenas revivía y no se salía más. Si muere tres veces seguidas a menos de 100 pasos de revivir, ahora se vuelve a la entrada del planeta con lo ya guardado.

Al volver a leer el planeta, la escena de llegada se quedaba esperando su voz para siempre: `snd_reinicia` solo dejaba un aviso y el hilo de la música lo atendía tarde, cuando la escena ya había pedido la pista, y la cortaba. Ahora corta en el momento y espera a que los canales queden libres.

Además del punto normal, se guarda uno apenas se consigue un arma o un aparato (`log_punto_pide`) y al abrirse un planeta. Antes, si se moría antes del siguiente punto, se perdía. Prueba: `-DMUERE=2500 -DENSAYO=ENSAYO_ARMA`.

## Jugador automático (`junto/bot.h`)

Recorrido con `-DBOTS=lugares`: camina con la palanca hacia el objeto más cercano que no visitó, salta si se traba, golpea, dispara, habla con triángulo y al final muere dos veces. Si no llega en 8 segundos, se lo lleva de un salto y lo cuenta. `-DBOTS_PASOS=12` da doce pasos por imagen y sirve solo en la PC. Si se abre la tienda o un menú, compra una vez y sale. Se corre con `work/bots.py carpeta segundos hilos niveles`.

Para saber dónde da vueltas un juego trabado en PPSSPP, `work/cazapc.sh nivel mínimo` tapa las funciones traducidas con una escritura imposible cuando el registro se detiene: la pantalla de error del emulador muestra la dirección. `-DVIGILASEC` avisa si un objeto usa una animación que su modelo no tiene.

Resultado para la 0.1.4 en PPSSPP: los 19 planetas en primera visita y los 19 como si se volviera a ellos, sin cierres ni cuelgues con el código final. Un cierre anterior en Eudora, con el jugador automático fuera del mapa, no se repitió.

Charlas con video en medio probadas con `-DCHARLA=clase`: Novalis 774, Eudora 1190, Rilgar 919 y Kalebo 924. Las tres últimas abren su planeta. En Kerwan (914) el personaje pide otra cosa antes y el video no salió. `work/charlas.py` lista los personajes con video o escena.

No termina misiones que piden un aparato concreto. Las carreras y desafíos los gana `junto/carrera.h`.

## Apertura

`inicio.txt` guarda cada apertura en vez de borrarse, y `junto.txt` y `logica.txt` conservan la anterior con `_ant`. El video del comienzo ya no intenta usar el segundo procesador, que en la PSP-2000 siempre fallaba. La lectura de los dibujos se reintenta. En la PSP a veces se cerraba al abrir y no hay causa confirmada.

## Choques repetidos con el escenario (0.2)

`coll_line` (0x1efff0 en Veldin) busca qué toca una línea. El perfil de `consola_rec5` le daba de 5 a 15 % de la CPU en los planetas pesados. Dentro de un mismo paso, entre 28 y 84 % de las consultas se repiten con los mismos puntos.

El parche V de `tools/parches_log.py` guarda el resultado de la parte fija del escenario en una tabla de 128 lugares (`choque_mem`): la cara tocada y la lista de celdas. La parte de los objetos que se mueven se calcula siempre. La tabla se borra al cambiar de modo. Acierta entre 27 y 39 % de las veces.

- `VECHOQUE=1` al traducir y `-DVECHOQUE` al compilar: además de usar lo guardado, calcula otra vez y compara. En los 19 planetas, más de 1,5 millones de repetidos y 0 distintos.
- Ese modo no veía un error en la parte que restaura: pisaba S733, una constante que usa todo el código traducido, y Ratchet atravesaba el piso. `work/estado.py` compara todos los registros después de restaurar con los de calcular de verdad; quedan iguales salvo valores que nadie lee.

## Accesibilidad (0.2)

Segunda página en Opciones, `junto/opciones_psp.h`:

- Botones: saltar, arma, llave y selección rápida en cualquiera de los cuatro. Al poner una acción en un botón ocupado, se intercambian. Solo cambia mientras se juega; en los menús quedan como siempre. Los dibujos de los botones en los textos de ayuda siguen el cambio.
- Zona muerta de la palanca: normal, chica o grande (32, 18 o 46 de 128).
- Mirar y agacharse: manteniendo o con un toque.
- Subtítulos: originales, grandes o de alto contraste. Al elegir uno de los dos últimos se encienden los subtítulos del juego. `subt_escala()` en `junto/gs.h`.

## Escenario en el segundo procesador (0.2)

Elegir las piezas del escenario y ordenarlas por textura era de 2,3 a 4,7 ms por imagen en la consola. Ahora lo hace el Media Engine mientras la CPU arma los personajes y los efectos.

- `junto/esc_trab.c` tiene el trabajo, sin variables globales, llamadas al sistema ni VFPU. Lo puede correr cualquiera de los dos procesadores.
- `junto/escena.h` hace el encargo al empezar la imagen y deja en la lista principal el lugar de cada grupo. Antes de cerrar la lista espera y enlaza (`escena_une`).
- `sonido/snd_me_core.c` atiende un encargo a la vez. El trabajo cede el turno al sonido cada 128 objetos. Al terminar se baja y se suelta la caché entera.
- Lo que recorre en cada imagen se copia una vez por nivel a su memoria propia. Para hacerle lugar, las muestras decodificadas bajaron de 1,8 a 1,4 MB.
- La mezcla de la textura del mar y de la lava (64 x 64, cada 60 ms) va en el mismo encargo.
- Empieza cuando el sonido ya se comprobó. En las primeras 60 imágenes trabajan los dos y se compara la lista entera; si una sola palabra es distinta, sigue la CPU y queda anotado en `pasos.txt`. Si no contesta en 100 ms, también sigue la CPU. Al volver de reposo se compara otra vez.
- `junto.txt` muestra el modo (0 CPU, 1 comparando, 2 segundo procesador, -1 descartado) y cuánto esperó la CPU.

En PPSSPP se prueba con `-DME_HILO`, donde un hilo hace de segundo procesador. `-DFALLA_ESC=N` lo deja mudo en la imagen N.

Falla encontrada con esta prueba: `spu_cache` no volvía a cero el turno (`g_hand`) al pasar a una caché más chica, y las muestras decodificadas se escribían detrás de su zona. Al bajar la caché del Media Engine a 1,4 MB habría pasado también en la consola. `-DVETABLAS` vigila las tablas fijas del dibujo y la copia del segundo procesador.

## Veldin se podía cerrar: una espera de DMA sin traducir (0.2)

El jugador automático se cerró en Veldin (0) al volver al planeta: lectura en 0x18c0d400, dentro de `coll_line`. Era el registro 0x1000D400 de la PS2 (la espera del DMA de la memoria rápida), leído tal cual. `especiales.py` encuentra esas lecturas mirando el código, pero solo se corría para los niveles 1 a 18; Veldin usaba lo visto al simular y ese camino casi nunca se toma. Ahora `programa.py` lo corre también para Veldin. El error estaba en todas las versiones publicadas.

## Pruebas de la 0.2 en PPSSPP

Con un hilo haciendo de segundo procesador (`-DME_HILO`): 19 de 19 planetas en primera visita y 19 de 19 al volver, con 60 de 60 imágenes iguales entre los dos procesadores en cada uno. Al dejarlo mudo a mitad de camino, la CPU siguió sola. Nada de esto se ha medido en una consola: falta la ganancia real y si los dos procesadores dan lo mismo ahí. `-DSIN_SEG` compila sin el encargo, para comparar.

El tramo de `snd_me_core.c` para la consola no se compila con `-DME_HILO`: armar también sin esa opción antes de publicar.

## La historia de principio a fin (`-DHISTORIA`, `-DAPARATOS`)

`junto/historia.h` cumple la condición de cada paso que abre un planeta (llegar al infobot, hablar, que caiga el jefe) y deja que el código del juego haga el resto: escenas, video y abrirlo. Los 18 pasos abren. Con `-DAPARATOS` hace lo mismo con 22 objetos que se recogen o que alguien entrega, y los 22 se consiguen. En los que piden ganar una carrera o un desafío, la victoria se pone a mano: eso no queda probado. `CARP=RATCHET work/bots.py HIS 60 5 niveles` lo corre suelto; `INT=1 work/abre_nivel.py` lo corre con la partida puesta. Borrar antes `p*0.dat`: dos niveles a la vez comparten la partida. Con el código final de la 0.2 y de la 0.2.1 se repitió todo: 18 de 18 planetas y los 20 objetos de la lista. Hacen falta 300 s en los niveles con dos pasos (1, 2, 3, 8 y 11), y Veldin solo abre Novalis con `INT=1`, porque el paso es el viaje con sus dos videos.

Falla encontrada: si un planeta se abría mientras Ratchet caía, el punto de control se guardaba en plena caída y no dejaba de morir. Ahora se guarda apenas está parado en el suelo, y `log_vuelve` conserva los planetas abiertos aunque el punto sea anterior, como en la PS2.

El robot de Kerwan de la clase 914 no tiene video: sus renglones son otros. El video de Kerwan (4) lo pide el infobot y sale.

Al volver a Veldin con otros planetas avanzados podían faltar 6 cajas: las que no son de ninguna misión (`gru` 255) leían una marca de otro planeta. Al volver a Kerwan con la misión 1 hecha faltaban 6 perros robot (573) y en Umbris un enemigo (1110): en la primera visita su dueño los borra al empezar, y con la misión hecha ese dueño ya no se crea. `regresa` ahora los repone (0.2.1).

Las voces que se cortaban antes de tiempo: el plazo se calculaba con el tono del comienzo; ahora se alarga si el juego las hace más graves (`afina`).

## La cámara congelada en las preguntas de «¿se ve?» (0.2.1, `pon_vista`)

`FastBSphereCheck` (0x200290) dice si una esfera entra en la pantalla. Su matriz (0x16cdc0) y su abertura (0x16ce00) las actualiza el dibujo de la PS2 (0x1f71c8), que el port no ejecuta: quedaban como al preparar el planeta. Pasaba en 18 de 19 planetas, en cerca del 95 % de los cuadros, y en todas las versiones hasta la 0.2.0.

El juego usa esa pregunta para no reponer cajas a la vista, y para explosiones, humo, fuego y destellos. En la carrera de Rilgar las cajas explosivas reaparecían encima de Ratchet y no salía más del choque. `pon_vista()` las escribe al comienzo de cada paso. Comparado con Aridia, que sí la actualiza sola: igual hasta 0,0005, salvo un cuadro en los cortes de cámara. La pantalla de la PSP es un tercio más ancha y eso se cuenta. Prueba: `-DVEVISTA=0|1`.

## Carreras y desafíos jugados (`junto/carrera.h`, `-DCARRERA`)

Un jugador automático para los cuatro desafíos grandes: las carreras de Rilgar y Kalebo III, el cañón de Batalia y la caza de tiburones de Aridia. Con `-DAYUDA` los rivales no cuentan vueltas, el cañón no pierde vida y cada acierto casi arranca una pieza; los tiburones se pelean igual, con la vida de Ratchet repuesta. Eso prueba que el recorrido, la meta y el premio funcionan, no la dificultad. Resultado: los cuatro se completan. Sin ayuda, el cañón llegó a dejar 2 de 4 naves. `work/car.sh` los corre.

## Llegar con una partida

`work/llega.py` entra a cada planeta con una partida empezada en otro. `-DCONNAVE=1` da la segunda nave (se tiene desde el planeta 8) y `=2` también la tercera (desde el 14). Entrar del 9 en adelante con la primera nave se cae, y es un estado que el juego no permite. Con las naves que tocan: 32 de 32 llegadas bien.

## Choques con objetos en bucles propios (0.2, `parches_log.py`, tramos O, Q y W)

- **O** (`coll_line` contra la lista de objetos, 0x1f0818) y **Q** (`coll_sphere`, 0x1f17e0 y su copia 0x1f2d50): el bucle que descarta objetos por distancia va a mano. Solo sale al código
  traducido con los objetos que sí pueden chocar.
- **W** (`eval_marked_moby_joints`, 0x255b3c): la multiplicación de matrices con `vmmul.q`. Puede cambiar el último bit.
- **Cómo se comprobó.** `VEOBJ=1` al traducir y `-DVEOBJ` al compilar: el bucle corto y el original corren a la vez y se compara el objeto que elige cada uno. En los 19 planetas, con bots
  de 75 s, cero distintos (entre 1,2 y 2,6 millones de comparaciones por planeta). El recorrido de un bot no sirve para comparar: cualquier cambio de tiempos lo altera (`-DDEMORA=n` lo demuestra).
- `moviles()` lee la clase del objeto solo si pasa la distancia: está en otra línea de caché y era la mitad del tiempo de la función.
- **Texturas.** En los registros de la consola los cambios de textura por imagen ya están en cero en los cinco planetas lentos. No queda nada que ganar ahí.

## El cielo se mueve (0.2, `junto/cielo.h`)

- Cada planeta tiene su función (`draw_level_sky`): gira capas enteras de nubes o estrellas y pone hasta 256 partículas entre una y otra. El port dibujaba las capas quietas y sin partículas.
- Ahora se traduce y corre esa función una vez por imagen (`log_cielo`). Las que mandan a la PS2 se cambian por C: dibujar una capa apunta su número y su giro, y las estrellas apuntan su lugar en el orden.
  Las direcciones de cada planeta están en `nivel_N.h` (`CIELO_*`). Los conversores dejan las capas con el número del juego y cuatro texturas de estrella al final de la lista.
- La función escribe en la lista de dibujo de la PS2. Necesita una propia: con la del marcador la pantalla se llenaba de basura en Veldin y Rilgar y cada imagen tardaba 120 ms.
- Revisadas las funciones de dibujo propias de cada nivel (92): todas pasan por puertas que el port ya reemplaza. El cielo era lo único que faltaba de los fondos.
- `-DVECIELO=45` levanta la cámara 0,45 radianes, saca fotos y anota capas y giros (`work/ve_cielo.sh`).

## Luces de punto sobre el escenario (0.2, `junto/luces.h`)

- El juego tiene 8 luces (explosiones, disparos, faroles que parpadean) que suma a los colores del terreno y los objetos fijos. El port solo las usaba en los personajes.
- Las piezas que toca cada luz se dibujan otra vez encima multiplicando lo que hay en pantalla por (1 + luz).
- **Cuentas del original (0.2.1).** Cada punto recibe `(1 - distancia / radio)` por lo que su cara mira hacia la luz (`LightTfrags`, 0x2362b0). En los objetos fijos la distancia es la de su centro (0x238688). Antes era una mancha vista desde arriba, sin altura ni inclinación.
- Hacia dónde mira cada punto va en 7 bits (128 direcciones) escondidos en los 3 más bajos de cada coordenada de textura y el más bajo del verde (`luz.Normales`). Mueve la textura 1/8 de punto como mucho y no ocupa memoria. Comparado con las caras de verdad en Batalia: 0,99 de coincidencia.
- El resultado se guarda como coordenada de una textura de una fila y la paleta pone el color, así que un farol que parpadea no repite cuentas. Hay 128 KB para esto y hasta 1.500 puntos nuevos por imagen.
- **Diferencias:** una luz puede como mucho duplicar lo que hay en pantalla, y las plantas no la reciben.
- **Costo.** Con bots hay alguna luz a la vista en el 60 % de las imágenes de Blarg, 36 % de Umbris, 32 % de Quartu, 13 % de Batalia y de 0 a 6 % en los demás. Van primero las cercanas, con un tope de 220
  piezas por imagen que baja hasta 60 cuando el GE no llega (`dib_det`). Falta medirlo en la consola: `dib_luces = 0` las apaga. `-DPRUEBALUZ` pone una fija delante del héroe y la prende y apaga.

## Explosiones a cuadritos (0.2)

Con pantalla de 16 bits el GE suma el tramado en cada pasada. Con muchas chispas encimadas el fuego quedaba como un tablero de ajedrez. `tramado()` lo apaga mientras se dibujan las partículas y las tiras.

## Giros de articulaciones, trucos y armas (0.2.2)

- **Lo que no se dibujaba.** El juego arma la pose en tres capas: los dos cuadros de la animación, las animaciones parciales (`Moby` +0x60: el brazo que apunta mientras las piernas corren) y los giros
  por articulación (+0x64: la mirada de Ratchet, las antenas y orejas, torretas que apuntan, cabezas grandes). `posa_viva` solo hacía la primera. La lógica sí las tenía todas, así que los disparos
  salían bien y solo la imagen estaba mal. Pasaba en todas las versiones anteriores.
- **Cómo.** Antes del cálculo con el VFPU se recorren las dos listas y solo los huesos tocados se calculan en C (`qx`); el resto sigue igual. Las entradas guardan la dirección de su hueso en la memoria
  rápida de la PS2 (64 bytes por hueso), que en el port es 0x02000000.
- **Comprobación.** `-DVEGIROS` le pide al juego la matriz de cada hueso (0x254fd8) y la compara con la dibujada; lo anota en `pasos.txt`. En los niveles 1, 3 y 8: error de 0,0001 a 0,002 en casi todos.
  Pasa de 0,01 en menos del 1 %, con un máximo visto de 0,04 (4 cm en una antena o un brazo). `-DSINGIROS` vuelve a lo anterior.
- **Trucos.** `gCheats` está en 0x15eeb0, un byte por truco. Cabezas grandes: dependían de lo de arriba. Niveles en espejo: el juego ya volteaba la imagen, pero la palanca iba al revés; en la PS2 el cambio
  de lado lo hace la lectura del mando, que aquí es propia (`mando()` y `log_mando`). Los menús leen los valores sin cambiar. Prueba: `-DTRUCOS=máscara -DLADOS`.
- **Armas.** `-DARMAS=clase` (`psp/junto/armas.h`) da las 19 armas y aparatos, normales y dorados, dispara cada uno frente a un blanco vivo, anota munición, usos y bajas y saca dos fotos.
- **Estelas y efectos que faltaban.** El truco de estelas largas alarga las de las naves de Rilgar y Pokitaru (de 5 a 16 tramos). No se veían ni las normales: `log_cuadros` aceptaba 200 cuadros por imagen
  y el juego pide más en 10 planetas aun sin trucos (822 en el 14, 705 en el 10, 465 en Rilgar), así que lo que venía después se perdía. Ahora `cuadro_ve` descarta lo que no entra en la cámara y el tope
  es 900 (`MAXC`, `MAXE` 1300). Van con índices (108 bytes por cuadro en vez de 144) y si la lista del GE está por llenarse se dejan de dibujar. Falta medir en la consola cuánto cuesta.
  Prueba: `-DVETOPE` anota cuántos pide, `-DVENAVE=79` mira de lado una nave de Rilgar.
- **Otros topes.** `PIDE()` (con `-DVETOPE`) anota lo máximo que se pide de cada lista: transparentes, sombras, líneas, tiras, puntos de tiras y agua. Con bots en los 19 planetas sobra lugar en todas menos dos:
  Batalia pedía más de 6.500 puntos de tiras y entraban 6.400 (ahora 9.600), y en Hoven cabían 15 estanques y el planeta tiene 17 (`AGV` 11.560, entran 20).
- **Memoria del armador.** Traducir un planeta gasta 1,9 GB de la PC. Con 8 a la vez hacían falta 15 GB y se caía con `MemoryError` en el paso 4. `together(each=2)` corre los que caben en la memoria libre y `run` reintenta de a uno.
- **Invencible con nanotech.** Con el truco la bola se recoge con la vida llena y da 10 segundos (`-DNANO=clase`, `psp/junto/trucos.h`). Estaba bien.
- **Mapa en espejo.** El juego dibuja el mapa de derecha a izquierda y la PSP, con un rectángulo así, gira la textura 90 grados en vez de voltearla. `gs.h` ordena las esquinas. Los viajes y las escenas ya
  salían bien.

## Sombras con la forma del personaje (0.2.3, `junto/sombras.h`)

- **Antes:** una mancha redonda bajo cada personaje. En la PS2 la sombra es la silueta de la pose, caída según la luz.
- **Datos.** Cada clase guarda, justo antes de su esqueleto (+0x14), tantas filas de 16 bytes como dice su +0xf: esferas (tipo 0, 32 bytes) y cápsulas (tipo 1, 48 bytes) pegadas a sus huesos. Ratchet tiene 21 cápsulas.
  La luz sale de 0x1aef00 (la fila la elige +0xbd del objeto: la de Ratchet es la 1) y las alturas del suelo de +0x84 y +0x88. Se achica en los últimos 8 metros de su alcance (+0x7f, casi siempre 24).
- **PS2.** Estira cada pieza a lo largo de la luz, cuenta caras en el alfa de la pantalla y oscurece un 25 % (32 de 128) lo que queda dentro. La pantalla de 16 bits de la PSP no tiene dónde contar.
- **Aquí.** Las siluetas se dibujan en una textura de 256 x 128 en la memoria de video (64 KB: 4 de 64 puntos y 16 de 32) y cada una va en un rectángulo sobre el suelo que multiplica lo que hay por 0,75.
  Encimar piezas no oscurece dos veces. La lógica busca con rayos el suelo bajo cada uno (`log_mira_suelo`: Ratchet en cada imagen y uno de los demás por turno, solo si se movió) y el rectángulo toma esa inclinación.
- **Diferencias:** en un escalón o un borde la sombra no se dobla.
- **Memoria:** los puntos de las siluetas van en memoria fija (12 KB; Gemlik con 16 personajes pide algo más de 2.000 puntos). Con `malloc` no salía ninguna sombra en Quartu ni en el Veldin final, porque ahí ya no queda memoria libre. Pokitaru vuelve a 6.400 puntos de tiras; los 9.600 son solo de Batalia.
- Pruebas: `-DSO_TONO=0xFF10E0E0` la pinta fuerte para verla y `-DVESOMBRA` anota el suelo y cuándo falta.

## Lo que el cuadro de la PS2 dibuja y aquí faltaba (0.2.4)

Comparando paso a paso la rutina que arma cada imagen en la PS2 (`0x1f8940`) con la del port aparecieron estas cosas que nadie dibujaba.

- **Miras de las armas** (`0x1ee2e0` las pide, hasta 3 por imagen en `0x169140`; `0x1ee3c0` las dibuja). Salen en primera persona (L): Devastator, Blaster, Pyrocitor, Morph-o-Ray, guante de bombas y llave.
- **Destello de lente** (`0x1edc00`). Se llama como en la PS2, pero en la decompilación no aparece nada que lo encienda: no se ha visto nunca.
- **Tinte azul con la cámara bajo el agua** (`0x167114`, color en `0x1612c0`), y el velo blanco (`0x15f500`) y las franjas (`0x15f40c`) de algunas escenas.
- **Sombras pintadas en el terreno** (`junto/manchas.h`): 18 mallas pegadas al suelo (plantas, arcos, árboles, una palmera) en Veldin, Novalis, Aridia y Pokitaru.
- **Destello de pantalla** (`0x15f430`, en la PS2 `0x1fa2f8`): el disparo cargado de Clank gigante y el centinela de Quartu.

Todo menos las sombras va en `log_hud_arma`, en la misma lista del marcador. La lista se lee en cuatro tramos (`log_hud_corte`): el destello de pantalla, lo que va sobre el mundo, el marcador y los velos. Solo el marcador crece con la opción de marcador grande.

Cuidados que costaron encontrar:

- El juego lleva un punto del mundo a la pantalla con la matriz de `0x166dc0`, y la actualiza `0x1f71c8`, que aquí no corría: las marcas caían en cualquier lado. Ahora se llama antes de las miras. Como la PSP muestra 4/3 más a lo ancho, las `x` de ese tramo se comprimen a 3/4 hacia el centro. Medido con `-DVEMARCA=clase`: la marca y el objeto coinciden con 1 punto de diferencia como mucho, salvo a menos de 1 m de la cámara.
- `lee_cadena` escribía una marca de fin donde acababa la lista. Con tramos seguidos, eso borraba el principio del marcador. Ahora para al llegar al final y no escribe.
- Los datos de las sombras del terreno caen en los huecos de memoria que el dibujo recicla (`HUECOS`). Se leen aparte al cargar (`log_ma`, de 5 a 31 KB según el planeta).
- El GE descarta enteros los triángulos que pasan detrás de la cámara. Si la esfera de la sombra cruza un borde de la pantalla, sus tiras pasan por `re_tira`, que los recorta.

Resultado en PPSSPP: 19 planetas en primera visita y 19 de regreso con el jugador automático, sin fallos; la versión armada abre en los 19. En la PSP falta medirlo.

Pruebas: `-DARMAS=500 -DVEMIRA=4` (mantiene L y anota qué mira pide cada arma; con `-DVEBLANCO` lo lleva junto a un blanco), `-DVEAGUA="||1"` (tinte siempre), `-DVEDESTELLO=0x40ff8040` (destello siempre), `-DMA_COL=0xFF` (sombras del terreno en rojo), `-DSINMANCHAS`. Con `-DARMAS` hay que compilar sin `-DRECORRE`: el piloto del recorrido pisa los botones y la prueba no dispara.
