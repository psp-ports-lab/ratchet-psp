/* Controlador de sonido: entiende las órdenes que el juego le manda a 989snd y las toca con snd_spu.c. */
int snd_abre(const char *dir);                              /* lee sonido.bin y arranca el hilo; 0 si no se pudo */
unsigned snd_orden(int orden, const int *a, int bytes);     /* devuelve lo que contestaría el procesador de sonido */
void snd_pausa(int si); void snd_calla(void);               /* calla: corta efectos y voces, la música sigue */
void snd_reinicia(void);                                    /* nivel leído de nuevo: música desde el principio */
void snd_informe(void);
void snd_bloque(short *out, int n);                         /* n muestras estéreo a 22050 Hz */
