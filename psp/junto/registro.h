/* Registros en segundo plano. Abrir, escribir y cerrar un archivo en la tarjeta por cada línea detenía el juego: hasta 13 ms más por imagen en las peleas.
 * Las líneas se guardan en memoria y un hilo de prioridad baja las escribe cada 2 s, o antes si hay 4 KB. Hasta que empieza el juego se escribe al momento,
 * para que una falla al arrancar quede anotada. Si el juego se cae de golpe se pierden como máximo los últimos 2 s. */
#define REG_TAM 16384
static struct { const char *nombre; char b[REG_TAM]; volatile int n; } reg[2] = { { "junto.txt" }, { "logica.txt" } };
static SceUID reg_sema = -1; static volatile int reg_fondo;
static void reg_directo(int q, const char *t, int n)
{
    char p[256]; snprintf(p, sizeof p, "%s%s", reg_dir, reg[q].nombre); SceUID f = sceIoOpen(p, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777); if (f >= 0) { sceIoWrite(f, t, n); sceIoClose(f); }
}
void reg_vacia(void)      /* escribe todo lo pendiente antes de volver */
{
    static char t[REG_TAM]; if (reg_sema < 0) return; sceKernelWaitSema(reg_sema, 1, 0);
    for (int q = 0; q < 2; q++) { int i = sceKernelCpuSuspendIntr(), n = reg[q].n; memcpy(t, reg[q].b, n); reg[q].n = 0; sceKernelCpuResumeIntr(i); if (n) reg_directo(q, t, n); }
    sceKernelSignalSema(reg_sema, 1);
}
void reg_escribe(int q, const char *t, int n)
{
    if (reg_fondo) for (int k = 0; k < 2; k++) {
        int i = sceKernelCpuSuspendIntr(), ok = reg[q].n + n <= REG_TAM; if (ok) { memcpy(reg[q].b + reg[q].n, t, n); reg[q].n += n; } sceKernelCpuResumeIntr(i);
        if (ok) return; reg_vacia();
    }
    reg_directo(q, t, n);
}
static int reg_hilo(SceSize n, void *p)
{
    for (int k = 0;; k++) { sceKernelDelayThread(250000); if (reg[0].n + reg[1].n > 4096 || k >= 7) { reg_vacia(); k = 0; } }
}
static void reg_empieza(void)
{
    if (reg_fondo) return; reg_sema = sceKernelCreateSema("registro", 0, 1, 1, 0); SceUID h = sceKernelCreateThread("registro", reg_hilo, 0x1f, 0x1000, PSP_THREAD_ATTR_USER, 0);
    if (reg_sema >= 0 && h >= 0 && sceKernelStartThread(h, 0, 0) >= 0) reg_fondo = 1;
}
