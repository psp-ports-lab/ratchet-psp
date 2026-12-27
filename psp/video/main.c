/* Abre los 4 MB de memoria de video. La PSP-2000 y las siguientes los tienen, pero los juegos arrancan con 2; pedirlos es una
 * función del controlador del GE que solo se alcanza desde el kernel. Va aparte de la caja negra: si este módulo no carga, el
 * juego sigue con 2 MB y lo demás no se entera. No queda residente: hace el pedido, anota el resultado y se descarga. */
#include <pspkernel.h>
unsigned int sctrlHENFindFunction(const char *modulo, const char *libreria, unsigned int nid);      /* sysctrl.S */

PSP_MODULE_INFO("ratchet_video", 0x1007, 1, 0);

#define NID_EDRAM_SET_SIZE 0x5BAA5439

int module_start(SceSize args, void *argp) {
    if (args == sizeof(int *)) {
        volatile int *out = *(volatile int **)argp;   /* 0: resultado del controlador; 1: 1 si se encontró la función */
        u32 f = sctrlHENFindFunction("sceGE_Manager", "sceGe_driver", NID_EDRAM_SET_SIZE);
        if (f >= 0x88000000u) {   /* en un emulador la búsqueda no existe y devuelve cualquier cosa */
            out[0] = ((int (*)(int))f)(0x400000);
            out[1] = 1;
        }
    }
    return 1;   /* no residente */
}

int module_stop(SceSize args, void *argp) { return 0; }
