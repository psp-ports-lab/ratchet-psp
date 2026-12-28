/* La tarjeta de memoria de la PS2, hecha con una carpeta de la Memory Stick: <juego>/tarjeta. El juego guarda y carga con su propio código (cinco
 * ranuras, avisos y comprobaciones); aquí solo están las funciones de la biblioteca que hablaban con la tarjeta. Cada una termina al momento y deja su
 * respuesta para sce_mc_sync, que el juego consulta una vez por paso. */
static int mc_op, mc_res, mc_fd[4] = { -1, -1, -1, -1 };
static const char *mc_ruta(const char *n)      /* "BESCES-.../archivo" -> tarjeta/archivo; los nombres largos caben en la Memory Stick */
{
    static char z[320]; if (*n == '/') n++; const char *b = strchr(n, '/'); snprintf(z, sizeof z, "%s../tarjeta%s%s", reg_dir, b ? "/" : "", b ? b + 1 : ""); return z;
}
static u32 mc_fin(int rr)
{
#ifdef VETARJETA
    { static int n; const u32 c = 0x13d390; if (n++ < 60) anota("tarjeta: da %d | estado %d parte %d trabajo %d error %d elegida %d partida %d pide %d usados %d", rr, (int)E32(c + 0xdc), (int)E32(c + 0xe0), (int)E32(c + 0xe4), (int)E32(c + 0xec), (int)E32(c + 0xc8), (int)E32(c + 0x14), (int)E32(c + 0xb0), (int)E32(c + 0xac)); }
#endif
    mc_op = 1; mc_res = rr; return 0; }
u32 sust_001236f0(void) { return 0; }
u32 sust_00123f30(u32 modo, u32 cmd, u32 res) { if (!mc_op) return -1; if (cmd) E32(cmd) = mc_op; if (res) E32(res) = mc_res; mc_op = 0; return 1; }
u32 sust_00124068(u32 pto, u32 ran, u32 tipo, u32 libre, u32 forma)
{
    if (tipo) E32(tipo) = 2; if (forma) E32(forma) = 1;
    if (libre) E32(libre) = 8000;      /* la tarjeta de la PS2 vacía. No se pregunta el espacio real: en una de 256 GB la PSP recorre toda la tabla y se congela 13,7 s. Si está llena, falla al escribir y el juego lo avisa */
    return mc_fin(0);
}
u32 sust_001241f0(u32 pto, u32 ran, u32 nombre, u32 modo, u32 n, u32 tab)
{
    char *ast = strchr((char *)ram + nombre, '*'); char z[320]; snprintf(z, sizeof z, "%s../tarjeta", reg_dir); SceUID dd = sceIoDopen(z); if (dd < 0) return mc_fin(-4); int hay = 0; if (!ast) { sceIoDclose(dd); return mc_fin(1); }
    static SceIoDirent ent; for (int i = 0; i < 2 && hay < (int)n; i++, hay++) if (tab) { u8 *qq = ram + tab + hay * 64; memset(qq, 0, 64); *(u16 *)(qq + 20) = 0x8427; strcpy((char *)qq + 32, i ? ".." : "."); }
    while (hay < (int)n && (memset(&ent, 0, sizeof ent), sceIoDread(dd, &ent) > 0)) { if (ent.d_name[0] == '.' || FIO_S_ISDIR(ent.d_stat.st_mode)) continue; if (tab) { u8 *qq = ram + tab + hay * 64; memset(qq, 0, 64); *(u32 *)(qq + 16) = ent.d_stat.st_size; *(u16 *)(qq + 20) = 0x8417; strncpy((char *)qq + 32, ent.d_name, 31); if (strlen(ent.d_name) <= 12) for (char *w = (char *)qq + 32; *w; w++) if (*w >= 'A' && *w <= 'Z') *w += 32;      /* los nombres cortos vuelven en mayúsculas */ } hay++; }
    sceIoDclose(dd); return mc_fin(hay);
}
u32 sust_001239d8(u32 pto, u32 ran, u32 n) { char z[320]; snprintf(z, sizeof z, "%s../tarjeta", reg_dir); int rr = sceIoMkdir(z, 0777); return mc_fin(rr == (int)0x80010011 ? -4 : rr < 0 ? -5 : 0); }
u32 sust_001238b0(u32 pto, u32 ran, u32 n, u32 modo)
{
    int k = 0; while (k < 4 && mc_fd[k] >= 0) k++; if (k == 4) return mc_fin(-7); int m = (modo & 3) == 1 ? PSP_O_RDONLY : (modo & 3) == 2 ? PSP_O_WRONLY : PSP_O_RDWR; if (modo & 0x200) m |= PSP_O_CREAT;
    const char *z = mc_ruta((char *)ram + n); int fd = sceIoOpen(z, m, 0777); if (fd < 0) { anota("tarjeta: no abre %s (%08x)", z, fd); return mc_fin(-4); } mc_fd[k] = fd; return mc_fin(k);
}
u32 sust_00123a10(u32 fd) { if (fd >= 4 || mc_fd[fd] < 0) return mc_fin(-4); sceIoClose(mc_fd[fd]); mc_fd[fd] = -1; return mc_fin(0); }
u32 sust_00123ac8(u32 fd, u32 dd, u32 de) { return mc_fin(fd < 4 && mc_fd[fd] >= 0 ? sceIoLseek32(mc_fd[fd], dd, de) : -4); }
u32 sust_00123c30(u32 fd, u32 a, u32 n) { return mc_fin(fd < 4 && mc_fd[fd] >= 0 ? sceIoRead(mc_fd[fd], ram + (a & 0x1ffffff), n) : -4); }
u32 sust_00123d48(u32 fd, u32 a, u32 n) { int rr = fd < 4 && mc_fd[fd] >= 0 ? sceIoWrite(mc_fd[fd], ram + (a & 0x1ffffff), n) : -4; if (rr != (int)n) anota("tarjeta: escribe %d de %d", rr, (int)n); return mc_fin(rr < 0 && rr != -4 ? -3 : rr); }
u32 sust_00124340(u32 pto, u32 ran) { return mc_fin(0); }
u32 sust_00124528(u32 pto, u32 ran) { return mc_fin(-5); }
u32 sust_00124410(u32 pto, u32 ran, u32 n) { const char *z = mc_ruta((char *)ram + n); int rr = strchr((char *)ram + n + 1, '/') ? sceIoRemove(z) : sceIoRmdir(z); return mc_fin(rr < 0 ? -4 : 0); }
/* La fecha de la partida: el reloj de la PSP, ya en hora local. En la PS2: estado, segundo, minuto, hora, nada, día, mes, año, en BCD. */
int sceRtcGetCurrentClockLocalTime(ScePspDateTime *);
u32 sust_00121a80(u32 a) { ScePspDateTime h; memset(&h, 0, sizeof h); sceRtcGetCurrentClockLocalTime(&h); int v[8] = { 0, h.second, h.minute, h.hour, 0, h.day, h.month, h.year % 100 }; for (int i = 0; i < 8; i++) ram[(a & 0x1ffffff) + i] = v[i] / 10 << 4 | v[i] % 10; return 1; }
u32 sust_0012d818(u32 a) { return 0; }
/* La primera vez en cada nivel: la tarjeta está puesta y hay que buscar partidas (lo que la PS2 hace al arrancar). */
static void mc_empieza(void) { static int ya; const u32 c = 0x13d390; if (ya) return; ya = 1; E32(c + 8) = 2; E32(c + 16) = 1; E32(c + 28) = E32(c + 0xb0) = E32(c + 0xd4) = E32(c + 0xe0) = E32(c + 0xe8) = E32(c + 0xec) = 0; E32(c + 0xdc) = 2; E32(c + 0xe4) = 7; }
