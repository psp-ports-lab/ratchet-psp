/* Lo propio de la PSP: la página "PSP" dentro de Opciones, los botones de la consola en los textos y la cámara asistida.
 * La página es una más del juego: se copia la de Cámara (una lista de opciones con varios valores) y se agrega su fila en Opciones, en la pausa y en el título.
 * Las direcciones se buscan al cargar, porque cambian en cada planeta. Los números entre 0x15ed80 y 0x300000 los cambia reubica.py: los propios se escriben como cuentas. */
#define XT_TAM (48 * 1024)
#define XP_TAM 3072
#define TXP 25000
enum { OP_MANDO, OP_CAMARA, OP_TEX, OP_REND, OP_CUADROS, OP_MARCADOR, OP_VER, OPS, OP_BOT = OPS, OP_ZONA = OPS + 4, OP_SOSTEN, OP_SUBT, OPT };
int log_modo(void); static u8 *xt; static u32 xp_val, xp_pag[2][2], xp_lis[4][2]; static u32 xp_sub; static int xp_n, xp_nl;      /* textos y tablas propios, dentro de la memoria del juego */
int dib_grande, dib_ver, log_mando_modo, op_cuadros, op_zona = 32, dib_subt; static int op_igual = 1;
typedef const char *Id5[5];      /* inglés, francés, alemán, español, italiano */
static Id5 PT[] = { { "PSP", "PSP", "PSP", "PSP", "PSP" }, { "PSP", "PSP", "PSP", "PSP", "PSP" },
    { "Controls", "Commandes", "Steuerung", "Controles", "Comandi" }, { "Classic", "Classiques", "Klassisch", "Clásicos", "Classici" }, { "Camera on L/R", "Caméra sur L/R", "Kamera auf L/R", "Cámara en L/R", "Camera su L/R" }, { "L/R swapped", "L/R inversés", "L/R getauscht", "L/R al revés", "L/R invertiti" },
    { "Camera assist", "Aide caméra", "Kamerahilfe", "Cámara asistida", "Aiuto camera" }, { "Off", "Non", "Aus", "No", "No" }, { "Gentle", "Douce", "Sanft", "Suave", "Dolce" }, { "Quick", "Rapide", "Schnell", "Rápida", "Rapida" },
    { "Textures", "Textures", "Texturen", "Texturas", "Texture" }, { "Sharp", "Nettes", "Scharf", "Nítidas", "Nitide" }, { "Medium", "Moyennes", "Mittel", "Medias", "Medie" }, { "Soft", "Douces", "Weich", "Suaves", "Morbide" },
    { "Performance", "Performances", "Leistung", "Rendimiento", "Prestazioni" }, { "Off", "Non", "Aus", "No", "No" }, { "On", "Oui", "Ein", "Sí", "Sì" },
    { "Frame rate", "Images/s", "Bilder/s", "Cuadros/s", "Fotogrammi/s" }, { "Up to 50", "Jusqu'à 50", "Bis zu 50", "Hasta 50", "Fino a 50" }, { "Steady 25", "25 fixes", "Fest 25", "25 fijos", "25 fissi" }, { "Free", "Libres", "Frei", "Libre", "Liberi" }, { "Steady 30", "30 fixes", "Fest 30", "30 fijos", "30 fissi" },
    { "Game display", "Affichage", "Anzeige", "Marcador", "Indicatori" }, { "Original", "Original", "Original", "Original", "Originali" }, { "Large", "Grand", "Groß", "Grande", "Grandi" },
    { "Show", "Afficher", "Zeigen", "Mostrar", "Mostra" }, { "Nothing", "Rien", "Nichts", "Nada", "Niente" }, { "FPS", "FPS", "FPS", "FPS", "FPS" }, { "Battery", "Batterie", "Akku", "Batería", "Batteria" }, { "Both", "Les deux", "Beides", "Ambos", "Entrambi" },
    { "Accessibility", "Accessibilité", "Bedienhilfen", "Accesibilidad", "Accessibilità" }, { "Accessibility", "Accessibilité", "Bedienhilfen", "Accesibilidad", "Accessibilità" },
    { "Cross", "Croix", "Kreuz", "Equis", "Croce" }, { "Circle", "Cercle", "Kreis", "Círculo", "Cerchio" }, { "Square", "Carré", "Quadrat", "Cuadrado", "Quadrato" }, { "Triangle", "Triangle", "Dreieck", "Triángulo", "Triangolo" },
    { "Jump", "Sauter", "Springen", "Saltar", "Salta" }, { "Gadget", "Gadget", "Gadget", "Arma", "Gadget" }, { "Wrench", "Clé", "Schlüssel", "Llave", "Chiave" }, { "Select", "Sélection", "Auswahl", "Elegir", "Selezione" },
    { "Stick dead zone", "Zone morte", "Stick-Totzone", "Zona muerta", "Zona morta" }, { "Normal", "Normale", "Normal", "Normal", "Normale" }, { "Small", "Petite", "Klein", "Chica", "Piccola" }, { "Large", "Grande", "Groß", "Grande", "Grande" },
    { "Look and crouch", "Viser, s'accroupir", "Zielen, Ducken", "Mirar y agacharse", "Mira e abbassati" }, { "Hold", "Maintenir", "Halten", "Mantener", "Tieni" }, { "Tap", "Appuyer", "Tippen", "Un toque", "Tocca" },
    { "Subtitles", "Sous-titres", "Untertitel", "Subtítulos", "Sottotitoli" }, { "Original", "Original", "Original", "Original", "Originali" }, { "Large", "Grands", "Groß", "Grandes", "Grandi" }, { "High contrast", "Contrastés", "Kontrast", "Con fondo", "Contrasto" },
    { "Buttons, stick and subtitles made easier", "Boutons, stick et sous-titres plus faciles", "Tasten, Stick und Untertitel leichter gemacht", "Botones, palanca y subtítulos más cómodos", "Pulsanti, levetta e sottotitoli più comodi" },
    { "Controls, camera, picture and speed on the PSP", "Commandes, caméra, image et vitesse sur la PSP", "Steuerung, Kamera, Bild und Tempo auf der PSP", "Controles, cámara, imagen y velocidad en la PSP", "Comandi, camera, immagine e velocità sulla PSP" } };
enum { TA = 30 };      /* donde empiezan los textos de Accesibilidad en PT */
static const u8 FI[OPT][3] = { { 2, 3, 3 }, { 6, 3, 7 }, { 10, 3, 11 }, { 14, 2, 15 }, { 17, 4, 18 }, { 22, 2, 23 }, { 25, 4, 26 },      /* texto de la fila, cuántos valores y el primero */
    { TA + 2, 4, TA + 6 }, { TA + 3, 4, TA + 6 }, { TA + 4, 4, TA + 6 }, { TA + 5, 4, TA + 6 }, { TA + 10, 3, TA + 11 }, { TA + 14, 2, TA + 15 }, { TA + 17, 3, TA + 18 } };
static Id5 CRUZ = { "the D-pad", "la croix", "das Steuerkreuz", "la cruceta", "la croce" }, ARRIBA = { "D-pad up", "croix haut", "Steuerkreuz oben", "cruceta arriba", "croce su" }, MAPA = { "D-pad", "Croix", "Kreuz", "Cruceta", "Croce" }, IZQ = { "D-pad left", "croix gauche", "Steuerkreuz links", "cruceta izquierda", "croce sinistra" }, DER = { "D-pad right", "croix droite", "Steuerkreuz rechts", "cruceta derecha", "croce destra" };
/* La memory card de la PS2 aquí es la Memory Stick */
static const struct { int id; Id5 t; } CT[] = {
    { 20397, { "There is no Ratchet and Clank save data on the Memory Stick.\1\1Would you like to create a save file?", "Il n'y a pas de sauvegarde de Ratchet et Clank sur le Memory Stick.\1\1Voulez-vous créer un fichier de sauvegarde?", "Auf dem Memory Stick sind keine Spieldaten von Ratchet und Clank.\1\1Möchtest du eine Speicherdatei anlegen?", "No hay partidas de Ratchet y Clank en la Memory Stick.\1\1¿Quieres crear un archivo de partidas?", "Non ci sono salvataggi di Ratchet e Clank sulla Memory Stick.\1\1Vuoi creare un file di salvataggio?" } },
    { 20398, { "There is no Ratchet and Clank save data on the Memory Stick.\1\1If you do not create a save file, you will not be able to save.", "Il n'y a pas de sauvegarde de Ratchet et Clank sur le Memory Stick.\1\1Sans fichier de sauvegarde, vous ne pourrez pas sauvegarder.", "Auf dem Memory Stick sind keine Spieldaten von Ratchet und Clank.\1\1Ohne Speicherdatei kannst du nicht speichern.", "No hay partidas de Ratchet y Clank en la Memory Stick.\1\1Si no creas un archivo, no podrás guardar.", "Non ci sono salvataggi di Ratchet e Clank sulla Memory Stick.\1\1Senza un file di salvataggio non potrai salvare." } },
    { 20402, { "There is already a saved game here.\1\1Do you wish to overwrite it?", "Il y a déjà une partie sauvegardée ici.\1\1Voulez-vous la remplacer?", "Hier gibt es schon einen Spielstand.\1\1Möchtest du ihn überschreiben?", "Ya hay una partida guardada aquí.\1\1¿Quieres reemplazarla?", "Qui c'è già una partita salvata.\1\1Vuoi sostituirla?" } },
    { 20405, { "Saving...\1\1Please do not remove the Memory Stick or turn off the PSP.", "Sauvegarde...\1\1Ne retirez pas le Memory Stick et n'éteignez pas la PSP.", "Speichern...\1\1Bitte den Memory Stick nicht entfernen und die PSP nicht ausschalten.", "Guardando...\1\1No saques la Memory Stick ni apagues la PSP.", "Salvataggio...\1\1Non rimuovere la Memory Stick e non spegnere la PSP." } },
    { 20406, { "Loading...\1\1Please do not remove the Memory Stick or turn off the PSP.", "Chargement...\1\1Ne retirez pas le Memory Stick et n'éteignez pas la PSP.", "Laden...\1\1Bitte den Memory Stick nicht entfernen und die PSP nicht ausschalten.", "Cargando...\1\1No saques la Memory Stick ni apagues la PSP.", "Caricamento...\1\1Non rimuovere la Memory Stick e non spegnere la PSP." } },
    { 20408, { "Creating save file...\1\1Please do not remove the Memory Stick or turn off the PSP.", "Création du fichier...\1\1Ne retirez pas le Memory Stick et n'éteignez pas la PSP.", "Speicherdatei wird angelegt...\1\1Bitte den Memory Stick nicht entfernen und die PSP nicht ausschalten.", "Creando el archivo...\1\1No saques la Memory Stick ni apagues la PSP.", "Creazione del file...\1\1Non rimuovere la Memory Stick e non spegnere la PSP." } },
    { 20409, { "Checking the Memory Stick...\1\1Please do not remove the Memory Stick or turn off the PSP.", "Vérification du Memory Stick...\1\1Ne retirez pas le Memory Stick et n'éteignez pas la PSP.", "Memory Stick wird geprüft...\1\1Bitte den Memory Stick nicht entfernen und die PSP nicht ausschalten.", "Revisando la Memory Stick...\1\1No saques la Memory Stick ni apagues la PSP.", "Controllo della Memory Stick...\1\1Non rimuovere la Memory Stick e non spegnere la PSP." } },
    { 20411, { "Load failed!\1\1Please check the Memory Stick and try again.", "Échec du chargement!\1\1Vérifiez le Memory Stick et réessayez.", "Laden fehlgeschlagen!\1\1Bitte den Memory Stick prüfen und erneut versuchen.", "¡No se pudo cargar!\1\1Revisa la Memory Stick e inténtalo de nuevo.", "Caricamento non riuscito!\1\1Controlla la Memory Stick e riprova." } },
    { 20412, { "Save failed!\1\1Please check the Memory Stick and try again.", "Échec de la sauvegarde!\1\1Vérifiez le Memory Stick et réessayez.", "Speichern fehlgeschlagen!\1\1Bitte den Memory Stick prüfen und erneut versuchen.", "¡No se pudo guardar!\1\1Revisa la Memory Stick e inténtalo de nuevo.", "Salvataggio non riuscito!\1\1Controlla la Memory Stick e riprova." } },
    { 20413, { "Save failed! Auto-save is now off.\1\1Please check the Memory Stick and try again.", "Échec de la sauvegarde! La sauvegarde automatique est désactivée.\1\1Vérifiez le Memory Stick et réessayez.", "Speichern fehlgeschlagen! Automatisches Speichern ist jetzt aus.\1\1Bitte den Memory Stick prüfen und erneut versuchen.", "¡No se pudo guardar! El guardado automático quedó apagado.\1\1Revisa la Memory Stick e inténtalo de nuevo.", "Salvataggio non riuscito! Il salvataggio automatico è disattivato.\1\1Controlla la Memory Stick e riprova." } },
    { 20417, { "Reading the Memory Stick", "Lecture du Memory Stick", "Memory Stick wird gelesen", "Leyendo la Memory Stick", "Lettura della Memory Stick" } },
    { 20011, { "When this icon appears, your progress is being saved.\1\1Please do not remove the Memory Stick or turn off the PSP.", "Quand cette icône apparaît, votre progression est sauvegardée.\1\1Ne retirez pas le Memory Stick et n'éteignez pas la PSP.", "Wenn dieses Symbol erscheint, wird dein Fortschritt gespeichert.\1\1Bitte den Memory Stick nicht entfernen und die PSP nicht ausschalten.", "Cuando aparece este icono, se está guardando tu partida.\1\1No saques la Memory Stick ni apagues la PSP.", "Quando appare questa icona, i tuoi progressi vengono salvati.\1\1Non rimuovere la Memory Stick e non spegnere la PSP." } } };
static int id5(void) { return aj.idioma ? aj.idioma - 1 : 0; }
/* De UTF-8 a las letras del juego */
static u32 xt_pone(u32 q, const char *s)
{
    static const u8 L[][2] = { {0xe1,0x84},{0xe9,0x8c},{0xed,0x94},{0xf3,0x9c},{0xfa,0xa4},{0xf1,0xa9},{0xfc,0xa7},{0xf6,0x9f},{0xe4,0x87},{0xdf,0xac},{0xe0,0x85},{0xe8,0x8d},{0xec,0x95},{0xf2,0x9d},{0xf9,0xa5},{0xea,0x8e},{0xe2,0x86},{0xee,0x96},{0xf4,0x9e},{0xe7,0xab},{0xc9,0x88},{0xa1,0xae},{0xbf,0xaf} };
    for (; *s; s++) { u32 c = (u8)*s; if (c == 0xc2 || c == 0xc3) { c = ((u8)*++s & 63) | (c == 0xc3 ? 0xc0 : 0x80); for (u32 i = 0; i < sizeof L / 2; i++) if (L[i][0] == c) { c = L[i][1]; break; } } ram[q++] = c; }
    return q;
}
static u32 xt_dice(u32 q, const char *s) { ram[q++] = 12; q = xt_pone(q, s); ram[q++] = 8; return q; }      /* resaltado, como los nombres de los objetos */
/* Copia la tabla de textos al espacio propio, cambia los íconos de L1, L2, R1, R2 y de la segunda palanca por lo que hay que apretar aquí, y agrega los textos de la página. */
static void xt_textos(void)
{
    if (!xt) return; u32 g = xt - ram, viejo = E32(0x15f740), n = E32(0x17953c), q, fin = g + XT_TAM - XP_TAM; xp_n = sizeof PT / sizeof *PT; if (viejo == g || (n + xp_n) * 16 + 4096 > XT_TAM) return;
    memcpy(xt, ram + viejo, n * 16); q = g + (n + xp_n) * 16; int l = id5(), m = aj.op[OP_MANDO], camb = 0; const char *mira = m == 1 ? ARRIBA[l] : m == 2 ? "R" : "L", *agacha = m == 1 ? "L+R" : m == 2 ? "L" : "R";
    for (u32 i = 0; i < n; i++) {
        u32 *f = (u32 *)(xt + i * 16), id = f[1], p = f[0]; if (p >= RAM) continue; const u8 *s = ram + p; int hay = 0, cara = !op_igual && (id < 20017 || (id >= 20237 && id <= 20249) || (id >= 20339 && id <= 20365) || (id >= 21480 && id <= 21505));      /* los pies de los menús no: ahí los botones no cambian */
        if (id == 20011 || (id >= 20397 && id <= 20417)) { u32 z = 0; while (z < sizeof CT / sizeof *CT && CT[z].id != (int)id) z++; if (z < sizeof CT / sizeof *CT && q + 400 < fin) { f[0] = q; q = xt_pone(q, CT[z].t[l]); ram[q++] = 0; continue; } } for (const u8 *t = s; *t; t++) if ((*t >= 0x14 && *t <= 0x18) || (cara && *t >= 0x10 && *t < 0x14)) { hay = 1; break; } if (!hay) continue; if (q + strlen((char *)s) + 160 > fin) { anota("textos: sin sitio para los botones"); break; }
        int fijo = id == 20205 || id == 20218 || id == 20219 || id == 20220 || id == 20309 || id == 20310, tabla = id == 20292; f[0] = q; camb++;
        for (; *s; s++) { int c = *s;
            if (cara && c >= 0x10 && c < 0x14) { static const u8 AC[4] = { 0, 1, 3, 2 }; int k = 0; while (k < 3 && aj.op[OP_BOT + k] != AC[c - 0x10]) k++; ram[q++] = 0x10 + AC[k]; }      /* equis, círculo, triángulo y cuadrado: el que ahora hace eso */
            else if (c < 0x14 || c > 0x18) ram[q++] = c;
            else if (c == 0x18) q = xt_dice(q, fijo ? MAPA[l] : m == 1 ? "L / R" : CRUZ[l]);
            else if (tabla) q = xt_dice(q, c == 0x14 ? "L" : c == 0x15 ? "R" : c == 0x16 ? IZQ[l] : DER[l]);
            else { int k = c & 1; q = xt_dice(q, fijo ? k ? "R" : "L" : k ? agacha : mira); for (int j = 1; j < 9 && s[j]; j++) if (s[j] == c + 2) { s += j; break; } else if (s[j] == '.' || s[j] < 32) break; } }      /* "R1 o R2" queda en uno solo */
        ram[q++] = 0;
    }
    for (int i = 0; i < xp_n; i++) { u32 *f = (u32 *)(xt + (n + i) * 16); f[0] = q; f[1] = TXP + i; f[2] = f[3] = 0; q = xt_pone(q, PT[i][l]); ram[q++] = 0; }
    E32(0x15f740) = g; E32(0x17953c) = n + xp_n; anota("textos: %d con botones de la PSP, quedan %d bytes", camb, (int)(fin - q));
}
/* La página. Una fila de lista ocupa 12 bytes: texto y acción (3 = ir a la página del segundo número). */
static void xt_pagina(void)
{
    if (!xt) return; const u32 A = 0x60000 * 4, B = 0x88000 * 4; u32 cam = 0, w = (xt - ram) + XT_TAM - XP_TAM; for (u32 a = A; a < B; a += 4) if (E32(a) == (3 << 16 | 0x4f23)) { cam = E32(a + 4); break; }
    xp_sub = 0; for (u32 a = A; a < B && !xp_sub; a += 4) if (E32(a) == (3 << 16 | 0x4f24)) { u32 q = E32(a + 4); for (int i = 0; i < 14 && q < RAM - 256; i++) { u32 z = E32(q + 0x44 + i * 4), t = z && z < RAM - 64 ? E32(z + 0x34) : 0; if (t > 65536 && t < RAM - 64 && E32(t) == 0x4f24 && E32(t + 4) < RAM) { xp_sub = E32(t + 4); break; } } }      /* el interruptor de subtítulos del juego */
#ifdef SUBTITULOS
    if (xp_sub) ram[xp_sub] = 1; anota("subtitulos en %x", (unsigned)xp_sub);
#endif
    if (!cam) { anota("pagina PSP: no aparece la de camara"); return; } int hechas = 0, np = 0; xp_val = w; for (int i = 0; i < OPT; i++) ram[w + i] = aj.op[i]; w += 16;
    u32 ops[2] = { w, 0 }; for (int i = 0; i < OPT; i++, w += 24) { if (i == OPS) { memset(ram + w, 0, 24); w += 24; ops[1] = w; } E32(w) = TXP + FI[i][0]; E32(w + 4) = xp_val + i; for (int k = 0; k < 4; k++) E32(w + 8 + k * 4) = k < FI[i][1] ? TXP + FI[i][2] + k : 0; } memset(ram + w, 0, 24); w += 24; xp_nl = 0;
    for (u32 a = A; a < B; a += 4) { if (E32(a) != (3 << 16 | 0x4f22)) continue;
        u32 ini = a; while (E32(ini - 12) & 0xffff && (E32(ini - 12) & 0xffff) - 20000 < 2000 && E32(ini - 12) >> 16 < 16) ini -= 12; int n = 0; while (E32(ini + n * 12) & 0xffff) n++; u32 vuelve = E32(E32(a + 4) + 0x38), pa[2] = { 0, 0 }; if (n > 11) continue;
        for (int i = 0; i < np; i++) if (E32(xp_pag[i][0] + 0x38) == vuelve) pa[0] = xp_pag[i][0], pa[1] = xp_pag[i][1];
        if (!pa[0] && np < 2) { np++; for (int z = 0; z < 2; z++) { u32 pg = pa[z] = xp_pag[np - 1][z] = w; memcpy(ram + w, ram + cam, 0x88); w += 0x90; E32(pg + 0x38) = vuelve;
            u32 alta = cam + 0x20d0, vac = E32(cam + 0x48), bot = E32(cam + 0x54); if (E32(alta + 0x3c) == 38 && E32(alta) == 153) { memcpy(ram + pg, ram + alta, 0x38); E32(pg + 0x48) = E32(pg + 0x40); E32(pg + 0x4c) = bot; E32(pg + 0x50) = E32(pg + 0x54) = vac; }      /* los paneles de la página de trucos: el del medio es alto */
            for (int i = 0; i < 14; i++) { u32 s = E32(pg + 0x44 + i * 4), nu = 0; if (!s) continue; if (E32(s + 0x34) == 0x4f42) { nu = w; memcpy(ram + w, ram + s, 0x58); E32(nu + 0x34) = TXP + (z ? TA + 1 : 1); w += 0x60; } else if (E32(E32(s + 0x34) & (RAM - 4)) == 0x4fa2) { nu = w; memcpy(ram + w, ram + s, 0x40); E32(nu + 0x34) = ops[z]; w += 0x40; }
                if (nu) { if (E32(pg + 0x40) == s) E32(pg + 0x40) = nu; if (E32(pg + 0x80) == s) E32(pg + 0x80) = nu; E32(pg + 0x44 + i * 4) = nu; } } } }
        if (!pa[0]) continue; if (n == 7) for (int i = 0; i < 14; i++) { u32 s = E32(vuelve + 0x44 + i * 4), t = s ? E32(s + 0x34) : 0; if (s && E32(s + 0x30) == 0x90 && t < RAM - 64) { memmove(ram + w, ram + t, 28); E32(w + 28) = TXP + xp_n - 1; E32(w + 32) = TXP + xp_n - 2; E32(w + 36) = 0; E32(s + 0x34) = w; w += 48; } }      /* la descripción de al lado */
        if (n == 7) for (int i = 0; i < 14; i++) { u32 s = E32(vuelve + 0x44 + i * 4), t = s ? E32(s + 0x30) : 0; if (s && E32(s + 0x34) == 32 && t > 65536 && t < RAM - 64) { memmove(ram + w, ram + t, 56); memcpy(ram + w + 56, ram + w + 4 * 8, 8); memcpy(ram + w + 64, ram + w + 4 * 8, 8); E32(s + 0x30) = w; w += 80; } }      /* y su imagen: la de Cámara. La tabla del juego sigue con otras cosas en la fila 8 */
        u32 li = w; int k = 0, puesta = 0; for (int i = 0; i <= n; i++) { u32 o = ini + i * 12; if (!puesta && i == n) { for (int z = 0; z < 2; z++, w += 12) { E32(w) = 3 << 16 | (TXP + (z ? TA : 0)); E32(w + 4) = pa[z]; E32(w + 8) = 0; } puesta = 1; } memcpy(ram + w, ram + o, 12); w += 12; k++; } w = (w + 15) & ~15;
        for (u32 s = A; s < B; s += 4) if (E32(s) == ini) { E32(s) = li; hechas++; } if (xp_nl < 4) { xp_lis[xp_nl][0] = ini; xp_lis[xp_nl++][1] = li; } }
    anota("pagina PSP: %d paginas, %d listas, usa %u de %d bytes", np, hechas, (unsigned)(w - xp_val), XP_TAM);
}
static void op_aplica(void) { dib_nit = aj.nit = aj.op[OP_TEX]; dib_rend = aj.rend = aj.op[OP_REND]; dib_grande = aj.op[OP_MARCADOR]; dib_ver = aj.op[OP_VER]; log_mando_modo = aj.op[OP_MANDO]; op_cuadros = aj.op[OP_CUADROS]; op_zona = aj.op[OP_ZONA] == 1 ? 18 : aj.op[OP_ZONA] == 2 ? 46 : 32; dib_subt = aj.op[OP_SUBT];
    { u32 v = 0; for (int i = 0; i < 4; i++) v |= 1 << aj.op[OP_BOT + i]; if (v != 15) for (int i = 0; i < 4; i++) aj.op[OP_BOT + i] = i; op_igual = 1; for (int i = 0; i < 4; i++) op_igual &= aj.op[OP_BOT + i] == i; }      /* cada acción en un solo botón; un archivo viejo trae ceros */
#ifdef RECORRE      /* las medidas se comparan siempre con las mismas opciones, sin importar las del jugador */
    dib_nit = 1; dib_rend = 1; dib_ver = 0;
#endif
#ifdef CUADROS
    op_cuadros = CUADROS;      /* prueba */
#endif
}
static void op_carga(void) { aj.op[OP_TEX] = aj.nit; aj.op[OP_REND] = aj.rend; if (aj.op[15] != 1) { memset(aj.op, 0, sizeof aj.op); aj.op[OP_TEX] = aj.nit; aj.op[OP_REND] = aj.rend; aj.op[OP_CAMARA] = 1; aj.op[OP_MARCADOR] = 1; aj.op[15] = 1; } for (int i = 0; i < OPT; i++) if (aj.op[i] >= FI[i][1]) aj.op[i] = 0; op_aplica(); }
/* Con el menú abierto: mira si cambió algo en la página */
static void op_mira(void)
{
    { u32 pg = E32(0x1ba070 + 4), f = pg && pg < RAM ? E32(pg + 0x40) : 0; if (f && f < RAM - 64) for (int i = 0; i < xp_nl; i++) if (E32(f + 0x34) == xp_lis[i][0]) E32(f + 0x34) = xp_lis[i][1]; }      /* el título elige su lista al abrirse */
    if (!xt || !xp_val || !memcmp(ram + xp_val, aj.op, OPT)) return; int m = aj.op[OP_MANDO], camb = 0; u8 *vn = ram + xp_val;
    for (int i = OP_BOT; i < OP_BOT + 4; i++) if (vn[i] != aj.op[i]) { for (int j = OP_BOT; j < OP_BOT + 4; j++) if (j != i && vn[j] == vn[i]) vn[j] = aj.op[i]; camb = 1; break; }      /* el botón que tenía esa acción se queda con la otra */
    if (vn[OP_SUBT] != aj.op[OP_SUBT] && vn[OP_SUBT] && xp_sub) ram[xp_sub] = 1;      /* elegir su tamaño los enciende */
    memcpy(aj.op, vn, OPT); op_aplica(); if (camb) anota("botones: %d %d %d %d", aj.op[OP_BOT], aj.op[OP_BOT + 1], aj.op[OP_BOT + 2], aj.op[OP_BOT + 3]); anota("accesibilidad: zona %d un toque %d subtitulos %d", op_zona, aj.op[OP_SOSTEN], dib_subt); anota("opciones PSP: mando %d camara %d texturas %d rendimiento %d cuadros %d marcador %d ver %d", aj.op[0], aj.op[1], aj.op[2], aj.op[3], aj.op[4], aj.op[5], aj.op[6]); aj_guarda(); if (m != aj.op[OP_MANDO] || camb) tx_pone(0);
}
/* Botones. L y R valen por los dos gatillos de cada lado; en el hoverboard cada truco usa uno distinto y los de abajo pasan a la cruceta. */
/* Los cuatro botones de la derecha, según Accesibilidad. En los menús, la tienda y las escenas quedan como siempre. */
u32 log_cara(u32 b)
{
    static const u32 F[4] = { PSP_CTRL_CROSS, PSP_CTRL_CIRCLE, PSP_CTRL_SQUARE, PSP_CTRL_TRIANGLE }, A[4] = { 0x40, 0x20, 0x80, 0x10 }; u32 o = 0; int igual = op_igual || E32(0x15f6a8); for (int i = 0; i < 4; i++) if (b & F[i]) o |= A[igual ? i : aj.op[OP_BOT + i]]; return o;
}
void log_botones(u32 b, float *rx, float *ry, u32 *sal)
{
    int L = !!(b & PSP_CTRL_LTRIGGER), R = !!(b & PSP_CTRL_RTRIGGER), iz = !!(b & PSP_CTRL_LEFT), de = !!(b & PSP_CTRL_RIGHT), ar = !!(b & PSP_CTRL_UP), ab = !!(b & PSP_CTRL_DOWN); u32 e = E32(0x13f450 + 0x2084), o = 0; static float vx, vy; float tx = 0, ty = 0;
    if (e >= 0x6b && e <= 0x6f) { if (L) o |= 4; if (R) o |= 8; if (iz) o |= 1; if (de) o |= 2; }
    else if (log_mando_modo == 1) { if (L && R) o |= 0xa; else tx = R - L; if (ar) o |= 5; if (ab) o |= 0xa; if (iz | de) tx = de - iz; }
    else { if (log_mando_modo == 2) { int t = L; L = R; R = t; } if (L) o |= 5; if (R) o |= 0xa; tx = de - iz; ty = ab - ar; }
    { static u32 pego, ag, saltos; u32 g = (o & 5 ? 1 : 0) | (o & 10 ? 2 : 0), nu = g & ~ag; ag = g; if (!aj.op[OP_SOSTEN] || log_modo() || (e >= 0x6b && e <= 0x6f)) pego = saltos = 0;      /* mirar y agacharse con un toque: otro toque lo suelta, y agacharse también se suelta al saltar */
      else { pego ^= nu; if (*sal & 0x40 && pego & 2) saltos++; else if (saltos) saltos = 0, pego &= ~2; if (saltos > 15) saltos = 0, pego &= ~2; o = (pego & 1 ? 5 : 0) | (pego & 2 ? 10 : 0); } }
    /* la cruceta no tiene medias tintas: empieza despacio y llega a todo en un cuarto de segundo, así se puede corregir un poco */
    if (!tx) vx = 0; else { if (vx * tx <= 0) vx = tx * .35f; vx += (tx - vx) * .16f; } if (!ty) vy = 0; else { if (vy * ty <= 0) vy = ty * .35f; vy += (ty - vy) * .16f; } *rx = vx; *ry = vy; *sal |= o;
}
/* Cámara asistida: mientras Ratchet corre hacia un lado, la gira de a pocos detrás de él. Se aparta un segundo cuando el jugador la mueve, y no hace nada si corre hacia la cámara. */
void log_camara_sigue(float x, float y, float *rx, float ry, u32 b)
{
    static float hx, hy, v; static int libre; float ax = EF(HEROE), ay = EF(HEROE + 4), dx = ax - hx, dy = ay - hy, d = sqrtf(dx * dx + dy * dy); hx = ax; hy = ay; u32 e = E32(0x13f450 + 0x2084); int modo = aj.op[OP_CAMARA];
    if (*rx || ry || b & 0xf) libre = 0; else if (libre < 1000) libre++; float t = 0;
    if (modo && libre > 50 && x * x + y * y > .3f && d > .02f && d < 1 && (e == 2 || (e >= 6 && e <= 0x11))) {
        float cx = ax - EF(0x166ec0), cy = ay - EF(0x166ec0 + 4), c = sqrtf(cx * cx + cy * cy); if (c > .5f && c < 30) { float cr = (cx * dy - cy * dx) / (c * d), co = (cx * dx + cy * dy) / (c * d); if (co > -.7f && fabsf(cr) > .25f) { t = cr * (modo == 2 ? .8f : .4f); if (!(E32(0x15eee0) & 0xff)) t = -t; } }
    }
    v += (t - v) * .08f; if (fabsf(v) < .02f) v = 0; if (!*rx) *rx = v;
#ifdef VECAM
    { static int n; if (++n % 25 == 0) anota("camara: v %.2f t %.2f heroe %.1f %.1f cam %.1f %.1f d %.3f estado %x rx %.2f", v, t, ax, ay, EF(0x166ec0), EF(0x166ec0 + 4), d, (unsigned)e, *rx); }
#endif
}
int log_en_mapa(void) { return E32(0x1ba070) == 11; }
