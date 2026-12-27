/* Arranca el segundo procesador de la PSP (Media Engine) con una función del juego: psp/src/snd_me_core.c.
 *
 * Reemplaza el programa de Sony que corre ahí, así que desde ese momento no hay decodificadores de video ni ATRAC por
 * hardware hasta salir del juego. El controlador de Sony (SceMeRpc) le habla a su programa cuando la consola se duerme y se
 * quedaría esperando la respuesta para siempre: se lo retira y en su lugar va power_event, que solo apaga el procesador.
 * Al volver, el juego pide encenderlo de nuevo. */
#include <pspkernel.h>
#include <pspsysevent.h>
#include <string.h>
#define ME_KERNEL
#include "snd_me.h"

PSP_MODULE_INFO("ratchet_me", 0x1007, 1, 0);

#define REG(a) (*(volatile u32 *)(a))
#define RESET REG(0xBC10004C)
#define CLOCKS REG(0xBC100050)
#define ME_VME 0x14   /* bits del Media Engine y del VME en RESET */

extern u32 me_boot[], me_boot_end[];
static volatile me_link *g_link;

static void core_off(void) {
    RESET |= ME_VME;
    __asm__ volatile("sync");
}

/* Antes de dormir y apenas despierta la consola: el procesador queda apagado hasta que el juego pida encenderlo. */
static int power_event(int id, char *name, void *param, int *result) {
    if (id == 0x4005 || id == 0x10005) {
        g_link->asleep = 1;
        core_off();
    }
    /* La memoria interna se pierde al dormir y el juego tiene código ahí: se repone antes de que corra. Va en cada aviso del
     * despertar porque en los primeros la RAM puede no estar lista. */
    if ((id & 0xFFFF0000) == 0x10000 && g_link->inner) {
        const u32 *s = (const u32 *)(g_link->inner | 0xA0000000);
        volatile u32 *d = (volatile u32 *)0xA0010000;
        for (u32 n = g_link->inner_n / 4; n--;) *d++ = *s++;
        __asm__ volatile("sync");
    }
    return 0;
}
static PspSysEventHandler g_power = { .size = sizeof(PspSysEventHandler), .name = "RatchetMe", .type_mask = 0x01FFFF00, .handler = power_event };

static int take(void) {
    PspSysEventHandler *p = sceKernelReferSysEventHandler();
    while (p && (!p->name || strcmp(p->name, "SceMeRpc")))
        p = p->next;
    if (!p)   /* otro programa ya usa el ME */
        return -1;
    if (sceKernelUnregisterSysEventHandler(p) < 0)
        return -2;
    if (sceKernelRegisterSysEventHandler(&g_power) < 0) {
        sceKernelRegisterSysEventHandler(p);
        return -3;
    }
    return 1;
}

static void boot(void) {
    int k = sceKernelCpuSuspendIntr();
    g_link->taken = 1;
    g_link->asleep = 0;
    core_off();
    volatile u32 *to = (volatile u32 *)0xBFC00040;
    for (u32 *s = me_boot; s < me_boot_end; s++)
        *to++ = *s;
    REG(0xBFC00600) = g_link->entry | 0x80000000;
    REG(0xBFC00604) = (u32)g_link;
    sceKernelDcacheWritebackInvalidateAll();
    __asm__ volatile("sync");
    CLOCKS |= 0x0F;
    RESET &= ~ME_VME;
    __asm__ volatile("sync");
    sceKernelCpuResumeIntr(k);
}

/* El juego pide encendidos subiendo g_link->want; la primera vez también se toma el procesador. */
static int watch(SceSize args, void *argp) {
    u32 seen = 0;
    int own = 0;
    for (;;) {
        u32 w = g_link->want;
        if (w != seen) {
            if (own != 1)
                own = take();
            if (own == 1)
                boot();
            seen = w;
            g_link->status = own;
        }
        sceKernelDelayThread(100000);
    }
    return 0;
}

int module_start(SceSize args, void *argp) {
    if (args != sizeof(void *))
        return 1;
    g_link = *(volatile me_link **)argp;
    SceUID t = sceKernelCreateThread("ratchet_me", watch, 0x12, 0x800, 0, NULL);
    return t < 0 || sceKernelStartThread(t, 0, NULL) < 0;
}

int module_stop(SceSize args, void *argp) {
    return 1;   /* se queda hasta salir del juego: power_event no puede desaparecer */
}
