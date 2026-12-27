/* Explorador de niveles (-DEXPLORA): dibuja un nivel convertido sin la lógica del juego. Mide 4 vistas en cada estación, con los personajes animados en su
 * sitio, y después deja volar. No reserva la copia de la memoria de la PS2, así que entran niveles que con el juego completo todavía no caben. */
static u32 vuela_n, vuela_ms[2], vuela_tope; static float vuela_t;
static int vuela(int k, float t)      /* arma la imagen k mientras el GE dibuja la otra; devuelve lo que tardó la CPU */
{
    u32 a = us(); dib_arma_quieto(k, t); u32 b = us(); static u32 envio; dib_espera(); if (envio) vuela_ms[1] = dib_t_fin - envio; dib_muestra(k ^ 1); envio = us(); dib_manda(k); vuela_ms[0] = b - a; vuela_n++; return b - a;
}
static void orden3(float *v, int n) { for (int i = 1; i < n; i++) for (int j = i; j && v[j] < v[j - 1]; j--) { float x = v[j]; v[j] = v[j - 1]; v[j - 1] = x; } }
static void explora(void)
{
    static float cpu[256], ge[256]; int k = 0, nv = 0, ne = dib_estaciones(0, 0); float p[3];
    for (int vuelta = 0; vuelta < 2; vuelta++) {      /* la primera solo cuenta qué texturas se usan, para elegir las que van a video */
        nv = 0; for (int e = 0; e < ne; e++) for (int g = 0; g < 4; g++) {
            dib_estaciones(e, p); dib_camara(p, g * 1.5708f + .4f, -.12f); float c = 0, x = 0; int q = vuelta ? 8 : 1;
            for (int i = 0; i < q + 2; i++) { vuela(k, vuela_t += .5f); k ^= 1; if (i > 1) c += vuela_ms[0], x += vuela_ms[1]; }
            if (!vuelta) continue; cpu[nv] = c / q / 1000; ge[nv] = x / q / 1000;
            apunta("vista %d (estacion %d, giro %d, %.0f %.0f %.0f): CPU %.1f GE %.1f, objetos %u, personajes %u, vertices %u, piezas %u", nv, e, g, p[0], p[1], p[2], cpu[nv], ge[nv], (unsigned)dib_objetos, (unsigned)dib_poses, (unsigned)dib_vert, (unsigned)dib_piezas);
            if (g == (e & 3)) { char f[32]; snprintf(f, sizeof f, "vista_%02d", e); dib_espera(); dib_foto(f, k ^ 1); }
            nv++;
        }
        if (!vuelta) { dib_espera(); dib_texturas(1); }
    }
    float sc = 0, sg = 0; for (int i = 0; i < nv; i++) sc += cpu[i], sg += ge[i]; orden3(cpu, nv); orden3(ge, nv);
    extern u32 dib_lista; apunta("lista mas larga: %u palabras", (unsigned)dib_lista);
    apunta("MEDIDA %d vistas: CPU media %.1f, peor 10%% %.1f, maximo %.1f | GE media %.1f, peor 10%% %.1f, maximo %.1f ms", nv, sc / nv, cpu[nv * 9 / 10], cpu[nv - 1], sg / nv, ge[nv * 9 / 10], ge[nv - 1]); reg_vacia();
    /* vuelo libre: palanca avanza y se mueve de lado, cruz gira, X sube, cuadrado baja, R va rápido, L y START cambian de estación, SELECT foto */
    int e = 0, nf = 0; float yaw = .4f, pit = -.12f; dib_estaciones(0, p); u32 ant = 0, t0 = us(), ini = t0, n = 0; float mc = 0, mg = 0; char txt[80] = "";
    for (;;) {
        SceCtrlData c; sceCtrlPeekBufferPositive(&c, 1); u32 h = us(); float dt = (h - t0) / 1e6f; t0 = h; if (dt > .1f) dt = .1f; u32 b = c.Buttons, nue = b & ~ant; ant = b;
        float x = (c.Lx - 128) / 128.f, y = (c.Ly - 128) / 128.f; if (x * x + y * y < .09f) x = y = 0; float v = dt * (b & PSP_CTRL_RTRIGGER ? 40 : 12);
        yaw += dt * 1.8f * (!!(b & PSP_CTRL_LEFT) - !!(b & PSP_CTRL_RIGHT)); pit += dt * 1.2f * (!!(b & PSP_CTRL_UP) - !!(b & PSP_CTRL_DOWN)); if (pit > 1.4f) pit = 1.4f; if (pit < -1.4f) pit = -1.4f;
        p[0] += (-y * cosf(yaw) + x * sinf(yaw)) * v; p[1] += (-y * sinf(yaw) - x * cosf(yaw)) * v; p[2] += v * .7f * (!!(b & PSP_CTRL_CROSS) - !!(b & PSP_CTRL_SQUARE));
        if (nue & (PSP_CTRL_START | PSP_CTRL_LTRIGGER)) { e = (e + (nue & PSP_CTRL_START ? 1 : ne - 1)) % ne; dib_estaciones(e, p); }
        if (nue & PSP_CTRL_SELECT) { char f[32]; snprintf(f, sizeof f, "captura_%d", nf++ % 10); dib_espera(); dib_foto(f, k ^ 1); apunta("%s: %.1f %.1f %.1f giro %.2f %.2f", f, p[0], p[1], p[2], yaw, pit); }
        dib_camara(p, yaw, pit); vuela(k, vuela_t += dt * 15); k ^= 1; mc += vuela_ms[0]; mg += vuela_ms[1]; dib_repara(0);
        if (++n == 60) { float ms = (us() - ini) / 60000.f; apunta("volando: %.1f ms por imagen, CPU %.1f, GE %.1f, en %.0f %.0f %.0f", ms, mc / 60000, mg / 60000, p[0], p[1], p[2]); n = 0; mc = mg = 0; ini = us(); }
#ifdef CORTO
        if (vuela_n > 1400) { apunta("LISTO"); reg_vacia(); for (;;) sceKernelDelayThread(100000); }
#endif
    }
}
