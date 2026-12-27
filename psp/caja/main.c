/* Caja negra: módulo de kernel que atrapa los errores del procesador. No escribe nada por su cuenta: entry.S guarda los
 * registros en memoria del juego y salta a una función del juego, que anota crash.log con llamadas normales. */
#include <pspkernel.h>
#include <pspexception.h>
#include <string.h>

PSP_MODULE_INFO("ratchet_caja", 0x1007, 1, 0);

u32 crash_args[4];   /* memoria donde dejar los registros (ver entry.S), función del juego que sigue, dónde sumar los contadores y dónde dejar el muestreo */
void crash_entry(void);

/* Contadores del procesador (0xBC400000, solo se leen desde el kernel): cada segundo se suman en la memoria del juego.
 * Palabra 0: cuántas veces; 1 en adelante, en el orden de PspDebugProfilerRegs desde systemck. */
static int counters(SceSize args, void *argp) {
    volatile u32 *hw = (volatile u32 *)0xBC400000, *to = (volatile u32 *)crash_args[2];
    for (;;) {
        hw[0] = 0;
        for (int i = 1; i < 20; i++) hw[i] = 0;
        hw[0] = 1;
        sceKernelDelayThread(1000000);
        hw[0] = 0;
        for (int i = 1; i < 20; i++) to[i] += hw[i] >> 4;   /* entre 16: un minuto entero cabe en 32 bits */
        to[0]++;
    }
    return 0;
}

/* Muestreo: cada 2 ms anota en qué instrucción estaba el procesador. Palabras: activo, cuántas van, cuántas caben, y las direcciones. */
static SceUInt muestra(void *c) {
    volatile u32 *m = (volatile u32 *)crash_args[3]; u32 pc;
    __asm__ volatile("mfc0 %0, $14" : "=r"(pc));
    if (m[0] && m[1] < m[2]) { m[3 + m[1]] = pc; m[1]++; }
    return 1997;      /* que no caiga siempre en el mismo punto de la imagen */
}

int module_start(SceSize args, void *argp) {
    if (args != sizeof crash_args)
        return 1;
    memcpy(crash_args, argp, sizeof crash_args);
    SceUID t = crash_args[2] ? sceKernelCreateThread("contadores", counters, 0x10, 0x800, 0, NULL) : -1;
    if (t >= 0)
        sceKernelStartThread(t, 0, NULL);
    if (crash_args[3])
        sceKernelSetAlarm(2000, muestra, NULL);
    sceKernelDcacheWritebackAll();
    sceKernelIcacheInvalidateAll();
    return sceKernelRegisterDefaultExceptionHandler((void *)((u32)crash_entry | 0x80000000)) < 0 ? 2 : 0;   /* 2: no aceptado */
}

int module_stop(SceSize args, void *argp) { return 0; }
