/* Agua de Novalis. Se incluye en logica.h (AGUA_LOGICA) y en efectos.h. La lógica pide dibujar estanques con olas (rejilla de 17 x 17) y capas
 * (tiras de triángulos); aquí se guardan como mallas y se dibujan antes de los efectos. Cada malla lleva dos texturas con mezcla fija. */
#if NIVEL == 12      /* Hoven tiene 17 estanques de dos mallas de 289 puntos: con 8.800 entraban 15 */
#define AGV 11560
#else
#define AGV 8800
#endif
#define AG_CONO 0.95f      /* tangente de media diagonal de la vista, con holgura */
#define AGI 15500
#define AGM 700
typedef struct { float u, v; u32 c; float x, y, z; } VAgua; typedef struct { short vi, nv, ii, ni; u8 tex, gr; } MAgua;
#ifdef AGUA_LOGICA
VAgua ag_v[AGV]; u16 ag_i[AGI]; MAgua ag_m[AGM]; int ag_nv, ag_ni, ag_nm, ag_falta; static float ag_paso;
static void ag_inicia(void) { static u32 antes; u32 t_ = sceKernelGetSystemTimeLow(); ag_paso = (t_ - antes) * (60 / 1e6f); if (ag_paso > 4) ag_paso = 4; antes = t_; ag_nv = ag_ni = ag_nm = 0; }
static float ag_vuelta(float x_) { return x_ > 1 ? x_ - 1 : x_ < -1 ? x_ + 1 : x_; }
static int ag_lejos(float x_, float y_, float z_, float r_)
{
    const float *o_ = &EF(AG_OJO); const float *f_ = &EF(AG_FRENTE); float a_ = x_ - o_[0], b_ = y_ - o_[1], c_ = z_ - o_[2], d = a_ * f_[0] + b_ * f_[1] + c_ * f_[2]; if (d < -r_ || d > 400 + r_) return 1;
    float l = a_ * a_ + b_ * b_ + c_ * c_ - d * d; l = l > 0 ? sqrtf(l) : 0; return (l - d * AG_CONO) > r_ * sqrtf(1 + AG_CONO * AG_CONO);      /* fuera del cono que encierra la pantalla */
}
/* abre una malla y_ devuelve sus vértices; con ii >= 0 comparte los índices de otra */
static VAgua *ag_abre(int tex, int nv, int ni, int ii)
{
    PIDE("mallas de agua", ag_nm + 1, AGM); PIDE("puntos de agua", ag_nv + nv, AGV); PIDE("indices de agua", ag_ni + (ii < 0 ? ni : 0), AGI);
    if (ag_nm >= AGM || ag_nv + nv > AGV || ag_ni + (ii < 0 ? ni : 0) > AGI) { ag_falta++; return 0; }
    MAgua *m_ = &ag_m[ag_nm++]; m_->vi = ag_nv; m_->nv = nv; m_->ii = ii < 0 ? ag_ni : ii; m_->ni = ni; m_->tex = tex; m_->gr = 0; VAgua *v_ = ag_v + ag_nv; ag_nv += nv; if (ii < 0) ag_ni += ni; return v_;
}
static u32 ag_alfa(int a_, u32 c_) { a_ *= 2; return (u32)(a_ > 255 ? 255 : a_) << 24 | (c_ & 0xFFFFFF); }
/* estanques: render_water_grids(fichas, cuántas) */
u32 SUSTC(AG_ESTANQUE)(u32 t_, u32 n_)
{
    static float h_[19][19]; int bu = E32(AG_CUAL); if (bu > 2u || n_ > 64) return 0; PIDE("estanques del planeta", n_, AGV / 578);
    for (; n_--; t_ += 0x1190) {
        u32 bl = E32(t_ + 0x1c) >> 16; if (!bl) continue; float *q_ = &EF(t_), sp = ag_paso;
        for (int k_ = 0; k_ < 2; k_++) { float s_ = q_[8 + k_] + q_[10 + k_] * sp; s_ -= floorf(s_); q_[8 + k_] = s_; float a_ = q_[12 + k_] + q_[14 + k_] * sp; if (a_ > 3.14159265f) a_ -= 6.2831853f; if (a_ < -3.14159265f) a_ += 6.2831853f; q_[12 + k_] = a_; }
        if (ag_lejos(q_[0], q_[1], q_[2], 12)) continue;
        /* solo los puntos de los cuadros con agua; reservar siempre los 289 llenaba el espacio y los últimos estanques desaparecían */
        static short cu_[289]; memset(cu_, -1, sizeof cu_); int act = 0, np_ = 0; for (int b_ = 0; b_ < 16; b_++) if (bl >> b_ & 1) { act++; for (int r_ = 0; r_ < 5; r_++) for (int c_ = 0; c_ < 5; c_++) cu_[((b_ >> 2) * 4 + r_) * 17 + (b_ & 3) * 4 + c_] = 0; }
        if (!act) continue; for (int k_ = 0; k_ < 289; k_++) if (!cu_[k_]) cu_[k_] = np_++;
        int ii = ag_ni; VAgua *v_ = ag_abre(E32(t_ + 0x18), np_, act * 48, -1), *w_ = v_ ? ag_abre(E32(t_ + 0x14), np_, act * 48, ii) : 0; if (!w_) return 0;
        u16 *o_ = ag_i + ii;
        for (int b_ = 0; b_ < 16; b_++) if (bl >> b_ & 1) for (int r_ = 0; r_ < 4; r_++) { int p_ = ((b_ >> 2) * 4 + r_) * 17 + (b_ & 3) * 4; *o_++ = cu_[p_]; for (int c_ = 0; c_ < 5; c_++) *o_++ = cu_[p_ + c_], *o_++ = cu_[p_ + c_ + 17]; *o_++ = cu_[p_ + 21]; }
        const float *H_ = &EF(t_ + 0x50 + bu * 23 * 64); u32 pl = E32(t_ + 0x44);
        for (int r_ = 0; r_ < 17; r_++) for (int c_ = 0; c_ < 17; c_++) {
            float z_ = r_ < 16 ? c_ < 16 ? H_[r_ * 16 + c_] : H_[19 * 16 + r_] : c_ < 16 ? H_[18 * 16 + c_] : H_[22 * 16 + 7];
            if (pl & 1 && !r_ || pl & 2 && c_ == 16 || pl & 4 && r_ == 16 || pl & 8 && !c_) z_ = 0; h_[r_ + 1][c_ + 1] = z_;
        }
        for (int k_ = 0; k_ < 19; k_++) h_[0][k_] = h_[1][k_], h_[18][k_] = h_[17][k_]; for (int k_ = 0; k_ < 19; k_++) h_[k_][0] = h_[k_][1], h_[k_][18] = h_[k_][17];
        const float *L_ = &EF(AG_TABLA), *ba = &EF(AG_TABLA2), *ojo_ = &EF(AG_OJO); float wo[2][2]; for (int k_ = 0; k_ < 2; k_++) wo[k_][0] = q_[8] + cosf(q_[12 + k_]) * q_[16], wo[k_][1] = q_[9] + sinf(q_[12 + k_]) * q_[16];
        int a_ = E32(t_ + 0x1c) >> 8 & 255, a2 = E32(t_ + 0x1c) & 255;
        for (int r_ = 0; r_ < 17; r_++) for (int c_ = 0; c_ < 17; c_++) { if (cu_[r_ * 17 + c_] < 0) continue;
            const float *b_ = ba + ((r_ & 3) * 12 + (c_ & 3) * 2) * 2, *g_ = wo[(r_ + c_) & 1]; float dx = h_[r_ + 1][c_] - h_[r_ + 1][c_ + 2], dy = h_[r_][c_ + 1] - h_[r_ + 2][c_ + 1], z_ = h_[r_ + 1][c_ + 1];
            v_->u = b_[0] + (c_ >> 2) + g_[0]; v_->v = b_[1] + (r_ >> 2) + g_[1]; v_->x = w_->x = q_[0] + L_[2] + c_ * L_[4]; v_->y = w_->y = q_[1] + L_[3] + r_ * L_[5]; v_->z = w_->z = q_[2] + z_;
            float m_ = 1 / sqrtf(dx * dx + dy * dy + 4), nx = dx * m_, ny = dy * m_, nz = 2 * m_, ex = v_->x - ojo_[0], ey = v_->y - ojo_[1], ez = v_->z - ojo_[2], e = 1 / sqrtf(ex * ex + ey * ey + ez * ez + 1e-6f); ex *= e; ey *= e; ez *= e;
            float d = 2 * (nx * ex + ny * ey + nz * ez), rx = ex - d * nx, ry = ey - d * ny, rz = ez - d * nz + 1; m_ = .5f / sqrtf(rx * rx + ry * ry + rz * rz + 1e-6f); w_->u = .5f + rx * m_; w_->v = .5f + ry * m_;
            int l_ = 128 + (dx + dy) * 90; l_ = l_ < 60 ? 60 : l_ > 220 ? 220 : l_; u32 co = l_ * 0x10101; v_->c = ag_alfa(a_, co); w_->c = ag_alfa(a2, co); v_++; w_++;
        }
    }
    return 0;
}
#ifdef AG_CAPAS
/* capas: update_and_draw_scrolling_overlay_layers(cuántas, capas). Los cuadros grandes se parten: la PSP descarta entero lo que se sale mucho de la pantalla */
u32 SUSTC(AG_CAPAS)(u32 n_, u32 l_)
{
    if (n_ > 32) return 0;
    for (; n_--; l_ += 0x60) {
        float *q_ = &EF(l_); for (int k_ = 0; k_ < 2; k_++) { q_[16 + k_] = ag_vuelta(q_[16 + k_] + q_[8 + k_] * q_[4] * ag_paso); q_[18 + k_] = ag_vuelta(q_[18 + k_] + q_[10 + k_] * q_[5] * ag_paso); }
        E32(l_ + 0x50) = (E32(l_ + 0x50) + (int)(E32(l_ + 0x1c) * ag_paso + .5f)) & 0xFFFFFF; u32 bo = E32(l_ + 8), ve = E32(l_), uv = E32(l_ + 4); int nv = E32(l_ + 12); if (nv < 4 || nv > 128 || ve - 0x100000 >= 0x1f00000 || uv - 0x100000 >= 0x1f00000) continue;
        if (bo - 0x100000 < 0x1f00000) { const float *b_ = &EF(bo); if (ag_lejos(b_[0], b_[1], b_[2], b_[3])) continue; }
        const float *V_ = &EF(ve), *U_ = &EF(uv), *oj = &EF(AG_OJO); float mx = q_[0x5c / 4]; u32 col = E32(l_ + 0x30);
        for (int i_ = 0; i_ + 3 < nv; i_ += 2) {
            float P_[4][5], far = 1e9f, la = 0; for (int k_ = 0; k_ < 4; k_++) { const float *p_ = V_ + (i_ + k_) * 4; P_[k_][0] = p_[0]; P_[k_][1] = p_[1]; P_[k_][2] = p_[2] * mx + p_[3] * (1 - mx); P_[k_][3] = U_[(i_ + k_) * 2]; P_[k_][4] = U_[(i_ + k_) * 2 + 1]; float x_ = p_[0] - oj[0], y_ = p_[1] - oj[1]; x_ = x_ * x_ + y_ * y_; if (x_ < far) far = x_; }
            for (int k_ = 0; k_ < 4; k_++) { static const u8 A_[4] = { 0, 0, 1, 2 }, B_[4] = { 1, 2, 3, 3 }; float s_ = 0; for (int j = 0; j < 3; j++) { float d = P_[A_[k_]][j] - P_[B_[k_]][j]; s_ += d * d; } if (s_ > la) la = s_; }
            la = sqrtf(la); int s_ = far > 6400 + la * la ? la / 20 + 1 : la / 6 + 1; if (s_ > 8) s_ = 8; int nu = (s_ + 1) * (s_ + 1), ni = s_ * (2 * s_ + 4), ii = ag_ni;
            VAgua *v_ = ag_abre(E32(l_ + 0x34), nu, ni, -1), *w_ = v_ ? ag_abre(E32(l_ + 0x38), nu, ni, ii) : 0; if (!w_) return 0; ag_m[ag_nm - 2].gr = ag_m[ag_nm - 1].gr = 1; u16 *o_ = ag_i + ii;
            for (int r_ = 0; r_ < s_; r_++) { int p_ = r_ * (s_ + 1); *o_++ = p_; for (int c_ = 0; c_ <= s_; c_++) *o_++ = p_ + c_, *o_++ = p_ + c_ + s_ + 1; *o_++ = p_ + 2 * s_ + 1; }
            for (int r_ = 0; r_ <= s_; r_++) for (int c_ = 0; c_ <= s_; c_++, v_++, w_++) {
                float f_ = (float)r_ / s_, g_ = (float)c_ / s_, X_[5]; for (int k_ = 0; k_ < 5; k_++) X_[k_] = (P_[0][k_] * (1 - g_) + P_[1][k_] * g_) * (1 - f_) + (P_[2][k_] * (1 - g_) + P_[3][k_] * g_) * f_;
                float an = ((E32(l_ + 0x50) & 0x3FFF) + ((int)((X_[0] + X_[1]) * 8) & 255) * 64) * (6.2831853f / 16384), cu = cosf(an) * q_[6], su = sinf(an) * q_[6];
                v_->x = w_->x = X_[0]; v_->y = w_->y = X_[1]; v_->z = w_->z = X_[2]; v_->u = X_[3] + q_[16] + cu; v_->v = X_[4] + q_[17] + su; w_->u = X_[3] + q_[18] - cu; w_->v = X_[4] + q_[19] - su; v_->c = ag_alfa(E32(l_ + 0x3c) & 255, col); w_->c = ag_alfa(E32(l_ + 0x3c) >> 8 & 255, col);
            }
        }
    }
    return 0;
}
#endif
#else
extern VAgua ag_v[]; extern u16 ag_i[]; extern MAgua ag_m[]; extern int ag_nv, ag_ni, ag_nm, ag_falta;
static void agua(void)
{
    static int av, mx; if (ag_falta && av++ < 20) anota("agua: no entraron %d mallas", ag_falta); ag_falta = 0; if (ag_nv > mx + 300) { mx = ag_nv; anota("agua: %d mallas, %d puntos, %d índices", ag_nm, ag_nv, ag_ni); }
    if (!ag_nm) return; if (ag_nm > dib_agua) dib_agua = ag_nm;
    /* qué se ve de cada malla: 0 entera, 1 una parte, 2 nada. Las dos capas de un par tienen los mismos puntos */
    static u8 ve[AGM]; int vis = 0; for (int i = 0; i < ag_nm; i++) { const MAgua *m = ag_m + i; if (i & 1 && m[-1].nv == m->nv && m[-1].ii == m->ii) ve[i] = ve[i - 1]; else ve[i] = re_caja((const VTira *)(ag_v + m->vi), m->nv); vis += ve[i] < 2; } if (!vis) return;
    static const float ID[12] = { 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0 }; modelo(ID); sceGuDisable(GU_ALPHA_TEST); sceGuDisable(GU_CULL_FACE); sceGuEnable(GU_BLEND); sceGuEnable(GU_TEXTURE_2D); sceGuDepthMask(1); sceGuEnable(GU_FRAGMENT_2X); sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGB);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0); sceGuTexFilter(GU_LINEAR, GU_LINEAR); sceGuTexScale(1, 1); sceGuTexOffset(0, 0); sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0); sceGuTexMode(GU_PSM_T8, 0, 0, 1); sceGuTexWrap(GU_REPEAT, GU_REPEAT);
    /* las mallas vienen de a pares (textura que se desliza y reflejo); las seguidas con el mismo par van primero todas con una textura y luego con la otra */
    for (int i = 0, pu = -1, ul = 0, ub = 0; i < ag_nm;) { int e = i + 2; while (e + 1 < ag_nm && ag_m[e].tex == ag_m[i].tex && ag_m[e + 1].tex == ag_m[i + 1].tex) e += 2; if (e > ag_nm) e = ag_nm;
        for (int d = 0; d < 2; d++) {      /* lo visible de cada textura va en una sola tira: las mallas se unen repitiendo índices */
            int nv = 0, ni = 0, corta = 0, t = nep + ag_m[i + d].tex; if (t >= nep + nee) continue; for (int k = i + d; k < e; k += 2) { if (ve[k] > 1) continue; if (ag_m[k].gr && ve[k]) { corta = 1; continue; } nv += ag_m[k].nv; ni += ag_m[k].ni + 2; }
            if (!nv && !corta) continue; if (t != pu) { pu = t; sceGuClutLoad(32, ef + te[t].pal); sceGuTexImage(0, te[t].w, te[t].h, te[t].w, ef + te[t].img); }
            if (nv) {
                VAgua *v = sceGuGetMemory(nv * sizeof *v); u16 *x = sceGuGetMemory((ni * 2 + 3) & ~3), *o = x; int b = 0;
                for (int k = i + d; k < e; k += 2) { const MAgua *m = ag_m + k; if (ve[k] > 1 || (m->gr && ve[k])) continue; const u16 *q = ag_i + m->ii; memcpy(v + b, ag_v + m->vi, m->nv * sizeof *v); if (b) { *o++ = ag_i[ul] + ub; *o++ = q[0] + b; } for (int z = 0; z < m->ni; z++) *o++ = q[z] + b; ul = m->ii + m->ni - 1; ub = b; b += m->nv; }
                sceGuDrawArray(GU_TRIANGLE_STRIP, GU_INDEX_16BIT | GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, o - x, x, v);
            }
            if (corta) for (int k = i + d; k < e; k += 2) { const MAgua *m = ag_m + k; if (!m->gr || ve[k] != 1 || re_tira((const VTira *)(ag_v + m->vi), 0, ag_i + m->ii, m->ni, 0)) continue;
                VAgua *v = sceGuGetMemory(m->nv * sizeof *v); u16 *x = sceGuGetMemory((m->ni * 2 + 3) & ~3); memcpy(v, ag_v + m->vi, m->nv * sizeof *v); memcpy(x, ag_i + m->ii, m->ni * 2); sceGuDrawArray(GU_TRIANGLE_STRIP, GU_INDEX_16BIT | GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, m->ni, x, v); }
        }
        i = e; }
    sceGuDisable(GU_FRAGMENT_2X); sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA); sceGuDepthMask(0); sceGuTexFilter(GU_LINEAR_MIPMAP_NEAREST, GU_LINEAR);
}
#endif
