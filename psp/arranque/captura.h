/* Captura para `regreso`: la memoria justo antes del primer paso de los objetos, la regla de aparición de cada uno, los enlaces entre objetos y cuáles leen lo guardado
 * al dar su primer paso. El armador pide dos: la normal y otra (FUERZA) que crea también los objetos que en la primera visita no salen; tools/regreso.py las junta. */
typedef struct { int k, clase, id, gru, reg, s6, s7, ind; } Reg_; static Reg_ rg_[4000]; static int nrg; typedef struct { u32 tipo, dir; int ind; } Enl; static Enl en_[20000]; static int nen; static u32 comun_, var_fin, grupos_;
static u32 paso_pc, paso_ra, paso_cur; static u8 *P_, *mk_; static u8 lee_[4096]; static int hijo_[4096][200], nhi_[4096]; static u32 pide_ra, pide_cur; static u32 BASE_M, init_pc, pide_pc;
static const u32 TB_[][2] = { { 0x15ee98, 4 }, { 0x15ef20, 4 }, { 0x15ef24, 4 }, { 0x13d490, 0x80 }, { 0x15eeb0, 12 }, { 0x13d510, 0x20 }, { 0x13d530, 0x94 }, { 0x13d5c8, 0x25 }, { 0x13d5f0, 0x25 }, { 0x15eed0, 12 },
    { 0x141fa0, 0x20 }, { 0x13de48, 0x14 }, { 0x13d618, 0x50 }, { 0x13d6b8, 0x790 }, { 0x141a68, 0x4a0 }, { 0x141948, 0x120 }, { 0x141820, 0x128 }, { 0x15ee8c, 12 }, { 0x15ee9c, 4 }, { 0x13e620, 0x28 }, { 0x15efa0, 4 },
    { 0x141760, 0x1c }, { 0x15eec0, 12 }, { 0x13de78, 0x94 }, { 0x13df10, 0x94 }, { 0x13dfa8, 0x94 }, { 0x15efa4, 12 }, { 0x15ef28, 8 }, { 0x141f08, 0x96 }, { 0x15ef30, 4 },
    { 0x13de60, 0x14 }, { 0x141fc0, 0xa000 }, { 0x14bfc0, 0x50 }, { 0x14c010, 0x280 }, { 0x14c290, 0x2800 }, { 0x13e040, 0x50 }, { 0x13e090, 0x50 }, { 0x13e0e0, 0x50 }, { 0x14c150, 0x140 }, { 0x15fd08, 16 } };
static int fuerza;
static void rg_mira(u32 at, u32 op)      /* antes de cada instrucción */
{
    if (at == init_pc) nrg = nen = 0; if (at == paso_pc && E32(0x160058) < 0x1000000) BASE_M = 0x160098;
    if (at == init_pc + 0xf88 && init_pc) { u32 q = W(17), sp = W(29) & 0x1ffffff; if (nrg < 4000) rg_[nrg++] = (Reg_){ nrg, (int)E32(q), (int)W(19), (int)E32(sp + 36), (int)W(16), (int)W(22), (int)W(23), (int)(E32(sp + 40) & 0x1ffffff) }; }
    if (at == init_pc + 0x14f8 && init_pc) var_fin = W(30) & 0x1ffffff; if (at == init_pc + 0x162c && init_pc) for (int i = 0; i < (int)W(19); i++) { s32 d = (s32)E32((W(16) & 0x1ffffff) + i * 4); if (d < 0) continue; u32 q = (W(20) & 0x1ffffff) + d; for (int j = 0; j < 2000 && nen < 19990; j++) { u16 x = *(u16 *)(ram + q + j * 2); en_[nen++] = (Enl){ 3 | i << 8, q, x }; if (x & 0x8000) break; } }
    if (at == init_pc + 0x163c && init_pc) grupos_ = W(17) & 0x1ffffff;
    if (init_pc && nen < 19990) { if (at == init_pc + 0x1550 && (s32)W(2) >= 0) en_[nen++] = (Enl){ 0, W(4) & 0x1ffffff, (int)W(2) }; if (at == init_pc + 0x15cc) en_[nen++] = (Enl){ 1, W(3) & 0x1ffffff, (int)(W(2) - W(4)) };
        if (at == init_pc + 0x17ac) en_[nen++] = (Enl){ 2, W(3) & 0x1ffffff, (int)(W(2) - W(18)) }, comun_ = W(18); if (at == init_pc + 0x1100 && fuerza) SG(18) = 0; }
    if (at == paso_pc && paso_pc && !P_) { P_ = malloc(RAM); memcpy(P_, ram, RAM); paso_ra = W(31) & 0x1ffffff; for (int i = 0; i < nrg; i++) rg_[i].ind = *(s16 *)(ram + rg_[i].ind); mk_ = calloc(RAM, 1); for (u32 i = 0; i < sizeof TB_ / 8; i++) memset(mk_ + TB_[i][0], i + 1, TB_[i][1]); }
    if (paso_ra) { if (at == paso_pc + 0xc8) paso_cur = W(16) & 0x1ffffff; if (at == paso_pc + 0xd0) paso_cur = 0; if (at == paso_ra) { paso_ra = 0; if (fuerza) listo = 1; }
        if (at == pide_pc && paso_cur) pide_ra = W(31) & 0x1ffffff, pide_cur = paso_cur; if (at == pide_ra && pide_cur) { u32 h = W(2) & 0x1ffffff; int i = (pide_cur - E32(BASE_M)) / 256; if (h && nhi_[i] < 200) hijo_[i][nhi_[i]++] = (h - E32(BASE_M)) / 256; pide_cur = 0; }
        u32 o = op >> 26; if (paso_cur && (o >= 32 && o <= 39 || o == 26 || o == 27 || o == 30 || o == 49 || o == 54 || o == 55)) { u32 ea = W(op >> 21 & 31) + (s16)op & 0x1ffffff; if (mk_[ea]) { int i = (paso_cur - E32(BASE_M)) / 256; if (i >= 0 && i < 4096) { lee_[i] = 1; } } } }
}
/* deja en .cap lo que tools/regreso.py necesita */
static void rg_captura(void)
{
    if (!P_) { printf("H sin captura\n"); return; } char z[600]; snprintf(z, 600, "%s.cap", sal); FILE *f = fopen(z, "wb"); u32 B = *(u32 *)(P_ + BASE_M), nst = (*(u32 *)(P_ + BASE_M + 4) - B) / 256, lo = ~0u, hi = 0;
    for (u32 i = 0; i < nst; i++) { u32 v = *(u32 *)(P_ + B + i * 256 + 0x78); if (v && v < lo) lo = v; if (v > hi) hi = v; } if (hi) hi = var_fin; else lo = 0; u32 h[9] = { 0x31504143, nrg, nen, B, nst, comun_, lo, hi - lo, grupos_ }; fwrite(h, 4, 9, f); fwrite(rg_, sizeof *rg_, nrg, f); fwrite(en_, sizeof *en_, nen, f);
    fwrite(P_ + B, 256, nst, f); for (u32 i = 0; i < nst; i++) { int x[202] = { lee_[i], nhi_[i] }; for (int k = 0; k < nhi_[i]; k++) x[2 + k] = hijo_[i][k] | *(u16 *)(ram + B + hijo_[i][k] * 256 + 0xa6) << 16; fwrite(x, 4, 202, f); } fwrite(P_ + lo, 1, hi - lo, f); fclose(f);
}
