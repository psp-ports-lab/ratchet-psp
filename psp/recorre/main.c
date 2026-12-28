/* Recorrido de prueba: lanza los 19 planetas uno tras otro (nivelN/EBOOT.PBP, hechos con -DRECORRE) y al final muestra el resumen. avance.bin dice cuál
 * sigue y se escribe antes de lanzarlo: si la consola se apaga en uno, al abrirlo otra vez continúa con el siguiente. lista.txt, si está, dice qué
 * planetas recorrer ("12 17 8"). */
#include <pspkernel.h>
#include <pspdebug.h>
#include <pspctrl.h>
#include <psppower.h>
#include <pspdisplay.h>
#include <string.h>
#include "../cine/partida.h"
PSP_MODULE_INFO("ratchet_recorre", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER);
PSP_HEAP_SIZE_KB(256);
#define P pspDebugScreenPrintf
static int salir(int a, int b, void *c) { sceKernelExitGame(); return 0; }
static int avisos(SceSize n, void *a) { sceKernelRegisterExitCallback(sceKernelCreateCallback("salir", salir, 0)); sceKernelSleepThreadCB(); return 0; }
static void borra(void) { sceIoRemove(ruta_de("avance.bin", 0)); sceIoRemove(ruta_de("resumen.txt", 0)); sceIoRemove(ruta_de("informe.txt", 0)); sceIoRemove(ruta_de("perfil.bin", 0)); }
int main(int c, char **v)
{
    const char *b = strrchr(v[0], '/'); if (b) snprintf(base, sizeof base, "%.*s", (int)(b - v[0]) + 1, v[0]); sceKernelStartThread(sceKernelCreateThread("avisos", avisos, 0x11, 0x1000, 0, 0), 0, 0); pspDebugScreenInit(); sceIoMkdir(ruta_de("fotos", 0), 0777);
    int q[NNIV], cu = 0; { static char l[256]; int k = lee_todo(ruta_de("lista.txt", 0), l, sizeof l - 1); l[k > 0 ? k : 0] = 0; for (char *z = l; *z && cu < NNIV;) { if (*z < '0' || *z > '9') { z++; continue; } int x = 0; while (*z >= '0' && *z <= '9') x = x * 10 + *z++ - '0'; if (x < NNIV) q[cu++] = x; } if (!cu) for (; cu < NNIV; cu++) q[cu] = cu; }
    for (;;) {
        int n = 0; if (lee_todo(ruta_de("avance.bin", 0), &n, 4) != 4 || n < 0 || n > cu) n = 0; pspDebugScreenClear(); P("\n  Ratchet: recorrido de prueba\n\n");
        if (n < cu) {
            if (!n) borra(); P("  Planeta %d de %d. Dura unos %d minutos en total.\n  Dejala enchufada y no toques nada.\n  Para salir: HOME.", n + 1, cu, (cu * 7 + 3) / 4); sceKernelDelayThread(2500000); n++; escribe_todo(ruta_de("avance.bin", 0), &n, 4, 0, 0);
            int x = lanza(ORD_NIVEL, q[n - 1], 0, 0, 0); P("\n\n  No se pudo lanzar: %08x", x); sceKernelDelayThread(4000000); continue; }
        static char t[4096]; int l = lee_todo(ruta_de("resumen.txt", 0), t, sizeof t - 1); t[l > 0 ? l : 0] = 0; P("%s\n  Listo. Conecta la PSP a la PC.\n  START: repetir. HOME: salir.", t);
        for (SceCtrlData p;;) { sceCtrlReadBufferPositive(&p, 1); if (p.Buttons & PSP_CTRL_START) break; sceDisplayWaitVblankStart(); } borra(); }
}
