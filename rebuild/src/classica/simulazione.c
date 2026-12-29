/* Le pagine di rete e la guerra termonucleare globale. */
#include "comune.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* ---- Numeri a caso ------------------------------------------------------ */

/* Il generatore del BASIC (Mersenne Twister) parte sempre da zero, quindi le
   coordinate sono le stesse a ogni partita. */
static uint32_t mescola(uint32_t a, uint32_t b, uint32_t lontano) {
    uint32_t y = (a & 0x80000000u) | (b & 0x7fffffffu);
    return lontano ^ (y >> 1) ^ ((y & 1u) ? 0x9908b0dfu : 0u);
}

double caso(void) {
    enum { N = 624, M = 397 };
    static uint32_t stato[N];
    static int posto = -1;
    if (posto < 0) {
        for (int i = 1; i < N; ++i) stato[i] = stato[i - 1] * 0x19660du + 0x3c6ef35fu;
        posto = N;
    }
    if (posto == N) {
        for (int i = 0; i < N; ++i)
            stato[i] = mescola(stato[i], stato[(i + 1) % N], stato[(i + M) % N]);
        posto = 0;
    }
    uint32_t y = stato[posto++];
    y ^= y >> 11;
    y ^= (y << 7) & 0x9d2c5680u;
    y ^= (y << 15) & 0xefc60000u;
    y ^= y >> 18;
    return (double)y / 4294967296.0;
}

static unsigned a_caso(int quanti, int da) { return (unsigned)floor(caso() * quanti) + (unsigned)da; }

/* ---- Pagine di rete ----------------------------------------------------- */

static void blocchi(int quanti, int a_capo) {
    while (quanti-- > 0) scrivi("█");
    if (a_capo) scrivi_riga("");
}

static void batti(void) { media_sound_loop_start(schermo_audio(), "Wartxtsd"); }

static void via_pagina(uint32_t buio) {
    pulisci();
    zitto();
    if (buio) pausa_fissa(buio);
}

void capitolo_rete(void) {
    pausa_fissa(500);
    posiziona(4, 1);
    batti();
    scrivi_riga("     145      11455         11283       11333       #-11972       11315");
    scrivi_riga("     PRT CON. 3.4.5.  SECTRAN 9.4.3.                PORT  STAT:  58-345");
    scrivi_riga("     (311):835-7385");
    scrivi("     ");
    blocchi(25, 1);
    pausa(120);
    via_pagina(500);

    posiziona(27, 5);
    batti();
    scrivi_riga("    (311)935-3532");
    pausa(80);
    via_pagina(500);

    posiziona(14, 1);
    batti();
    scrivi_riga("    (311) 767-8735");
    scrivi_riga("    (311) 936-2364");
    scrivi_riga("    -           PRT. STAT.                                  CRT. DEF.");
    scrivi_riga("    :::::##:::::##:::::##:::::#::::#:::##:::::#::::##:::##:::##::##:");
    scrivi_riga("                    3453                                        3594");
    scrivi_riga("    FKN DNS: SYSTEM: SBF:5.:                            :KSD  SKFJJ: S:KF::J:");
    posiziona(18, 5);
    scrivi("    ");
    blocchi(25, 0);
    posiziona(20, 0);
    scrivi_riga("    FKN DNS: SYSTEM: SBF:5.:                            :KSD  SKFJJ: S:KF::J:");
    scrivi_riga("    SYSPROC FUNCT READY                           ALT NET READY");
    scrivi_riga("    CPU PATH OK-345 ::3         SYSCOMP STATUS:   ALL PORTS ACTIVE");
    scrivi_riga("    22/24534. 92/3289                                        ||CY3-3984-39498");
    scrivi_riga("    (311) 936-2364");
    scrivi("    ");
    blocchi(66, 1);
    scrivi_riga("    (311) 936-3562");
    scrivi_riga("    22/34534. 32/3289                                        ||CY3-3984-39498");
    pausa_fissa(250);
    via_pagina(750);

    batti();
    posiziona(12, 0);
    scrivi_riga("  :2934-43-4221: CONTL PRT");
    scrivi_riga("  (311) 767-1833");
    scrivi_riga("       FLD CRS: 33.34.543  -235: 34/56/67/83/  STATUS FLT  034/324");
    pausa(90);
    via_pagina(500);

    batti();
    posiziona(18, 5);
    scrivi("    ");
    blocchi(25, 1);
    scrivi_riga("    ::5.4.56.3.5:                    WOPR STATUS:   TRAK OFF    PRON  ACTIVE");
    scrivi_riga("    :.5:.5:.5::WCT: 45/29/01    DCOMP:             TCOMP:34929342 2COM P:343925834");
    scrivi("       ");
    blocchi(90, 1);
    scrivi_riga("               PRT.    STAT.                                   CRT. DEF.");
    scrivi_riga("    ::::#:::#:::#:::#:::#:::#:::#::::#::::#::::##:::##:::##:::##:::##:");
    scrivi_riga("                    3453                                          3594");
    posiziona(24, 0);
    scrivi("    (311) 532-3532");
    pausa(180);
    via_pagina(900);

    batti();
    posiziona(4, 1);
    scrivi_riga("       ALT4:TH11   BX33   :511  P290    5182    FP83    2143    D:33");
    scrivi_riga("  REF TRACK: :3.45342.349");
    scrivi_riga("  SYSPROC FUNC READY                       ALT  NET  READY");
    scrivi_riga("  CPUPATH OK-345-4:3         SYSCOMP STATUS: ALL PORTS..");
    pausa(120);
    via_pagina(1750);

    batti();
    posiziona(27, 1);
    scrivi_riga("      936-2364");
    scrivi_riga("    ******************************************************");
    scrivi("    45-F6-3456");
    blocchi(67, 1);
    scrivi_riga("    0030DOFK30FION0D0FOD0FKF030DOFK30FION0D0FOD0FKF030DOFK30FION0D0FOD0FK");
    pausa(50);
    via_pagina(0);
    pausa_secondi(4);

    batti();
    posiziona(5, 2);
    cursore();
    pausa(60);
    zitto();
    pausa_fissa(940);
}

/* ---- Mappa, scelta e bersagli ------------------------------------------- */

static const char *const mappa[] = {
    "                                                                  _    ",
    "  __________________                                           __/ \\",
    " /                  \\___        _                           __/     /  /\\   _",
    "{                       \\_   __/ |                       __/        `-'  \\_/ \\",
    "/                         \\_/   /                _    __/                      `~-~~._",
    "\\                              /                | \\__/                                \\",
    "|                             /                /                                    /\\/",
    "(                           _/                {                              _   __/  ",
    " |                      ___/                  |                           __/ \\ /   ",
    "  `~_                  /                      |                         _/    ) }   ",
    "     \\__     __  __   /                       (             ___   ,-._  \\    / /      ",
    "        \\   /  \\/  \\  \\                        \\_        _ /   \\_/    / /    \\/",
    "         \\_/        \\_/                           \\_   _/            (_/",
    "                                                    \\_/"
};
enum { RIGHE_MAPPA = 14, MARGINE = 6 };

static void etichetta(int riga, int colonna, const char *testo) {
    posiziona(riga, colonna);
    scrivi_a_macchina(testo, 1, 0, CODA_SPAZIO);
}

static void scelta_della_parte(void) {
    posiziona(2, MARGINE);
    for (int i = 0; i < RIGHE_MAPPA; ++i) {
        posiziona(0, MARGINE);
        for (const char *p = mappa[i]; *p; ++p) {
            const char una[2] = {*p, 0};
            scrivi(una);
            if (*p != ' ') pausa(20);
        }
        scrivi_riga("");
    }
    scrivi_riga("");
    etichetta(17, 10, T("UNITED STATES", "STATI UNITI"));
    etichetta(17, 59, T("SOVIET UNION", "UNIONE SOVIETICA"));
    posiziona(20, MARGINE);
    parla(T("WHICH SIDE DO YOU WANT?", "DA CHE PARTE VUOI STARE?"), "Warwsdyw");
    attendi_voce();
    etichetta(22, 8, T("1.    UNITED STATES", "1.    STATI UNITI"));
    etichetta(23, 8, T("2.    SOVIET UNION", "2.    UNIONE SOVIETICA"));
    posiziona(25, MARGINE);
    const char *domanda = T("PLEASE CHOOSE ONE:  ", "SCEGLIERE UNA DELLE DUE: ");
    scrivi_a_macchina(domanda, 1, 1, CODA_NIENTE);
    while (prossimo_tasto() != '2') pausa_fissa(5);
    scrivi("2");
    scrivi("█");
    for (int i = 0; i < 3; ++i) {
        posiziona(23, 14);
        scrivi(T("            ", "                "));
        pausa(150);
        posiziona(23, 14);
        scrivi(T("SOVIET UNION", "UNIONE SOVIETICA"));
        pausa(150);
    }
    posiziona(25, MARGINE + (int)strlen(domanda) + 1);
    scrivi_riga(" ");
}

static void scelta_dei_bersagli(void) {
    etichetta(28, MARGINE, T("AWAITING FIRST STRIKE COMMAND", "IN ATTESA DEL COMANDO DI PRIMO ATTACCO"));
    posiziona(29, MARGINE);
    trattini(T(29, 38));
    posiziona(32, MARGINE);
    parla(T("PLEASE LIST PRIMARY TARGETS", "ELENCARE I BERSAGLI PRIMARI"), "Warplpt");
    attendi_voce();
    etichetta(33, MARGINE, T("BY CITY AND/OR COUNTY NAME:", "PER NOME DI CITTA' E/O CONTEA:"));
    posiziona(35, MARGINE);
    scrivi("█");
    posiziona(35, MARGINE);
    enum { NESSUNA, LAS_VEGAS, SEATTLE } prima = NESSUNA;
    for (;;) {
        leggi_riga(RIGA_NUDA);
        int vegas = e_uguale("Las Vegas", ""), seattle = e_uguale("Seattle", "");
        if ((prima == LAS_VEGAS && seattle) || (prima == SEATTLE && vegas)) break;
        if (prima == NESSUNA && (vegas || seattle)) {
            prima = seattle ? SEATTLE : LAS_VEGAS;
            scrivi(" ");
        }
        int riga = prima == NESSUNA ? 35 : 36;
        posiziona(riga, MARGINE);
        scrivi("█");
        scrivi("                                                   ");
        posiziona(riga, MARGINE);
    }
    scrivi(" ");
    pausa_fissa(500);
    pulisci();
}

/* ---- Attacco e traiettorie ---------------------------------------------- */

static void attacco(void) {
    cartello_breve("Wartxt01");
    quadro("Warmiwn1");
    pausa_secondi(1);
    quadro("Warmiwn2");
    media_sound_loop_start(schermo_audio(), "Warmiswn");
    avviso_lampeggiante("Warmitxt", 6);
    zitto();
    quadro("Wararro1"); pausa_fissa(500);
    quadro("Wararro2"); pausa_secondi(1);
    quadro("Warusam1"); pausa_fissa(500);
    quadro("Warusam2"); pausa_secondi(1);
    quadro("Warselvg"); pausa_secondi(1);
    pulisci();
    cartello_breve("Wartxt02");
}

static void puntini(int accesi) {
    static const struct { int riga, colonna, doppio; } posti[] = {
        {2, 39, 0}, {3, 40, 1}, {4, 41, 0}, {11, 38, 0}, {11, 6, 0},
        {12, 37, 0}, {13, 36, 1}, {13, 3, 1}, {14, 5, 0}, {14, 35, 1}
    };
    for (size_t i = 0; i < sizeof(posti) / sizeof(posti[0]); ++i)
        scrivi_a(posti[i].riga, posti[i].colonna,
                 posti[i].doppio ? (accesi ? ". ." : "   ") : (accesi ? "." : " "));
}

/* La scia dei missili si allunga a certi giri. */
static void scie(int giro) {
    switch (giro) {
    case 16:
        for (int riga = 2; riga <= 4; ++riga) {
            scrivi_a(riga, riga + 3, "\\\\\\\\");
            scrivi_a(riga, 21 - riga, "////");
        }
        scrivi_a(5, 8, "^^^^");
        scrivi_a(5, 16, "^^^^");
        break;
    case 20: scrivi_a(6, 8, "^^^^^"); scrivi_a(5, 16, "////"); scrivi_a(6, 15, "^^^^"); break;
    case 25: scrivi_a(6, 15, "////"); scrivi_a(7, 14, "^^^^"); break;
    case 30: scrivi_a(7, 14, "////"); scrivi_a(8, 13, "^^^^"); break;
    case 35: scrivi_a(9, 12, "^^^^^"); break;
    default: break;
    }
}

static void ticchettio(void) {
    suona("Wargtr");
    pausa(70);
    zitto();
    pausa(180);
}

static int riga_buona(unsigned riga) { return riga < 27 || riga > 28; }

static void traiettorie(void) {
    static const char *const tabella[] = {
        "3-3478-A 234 765        4-2864-A 336 498        6-4524-A 984 846        6-5528 A 454 318",
        "       B 954 390               B 475 390               B 193 322               B 398 423",
        "       C 423 482               C 629 746               C 439 577               C 098 774",
        "       D 732 866               D 522 684               D 732 463               D 134 552",
        "       E 534 624               E 238 144               E 694 733               E 744 896",
        "",
        "9-6684-A 489 319        3-8524-A 673 542        3-3889-A 235 472        8-6422 A 475 572",
        "       B 245 107               B 341 221               B 469 854               B 213 633",
        "       C 657 584               C 328 854               C 238 783               C 636 234",
        "       D 576 324               D 892 218               D 373 437               D 389 238",
        "       E 438 587               E 574 758               E 485 288               E 567 742"
    };
    static const int colonne[] = {14, 38, 62, 86};
    enum { PRIMO_GIRO = 16, ULTIMO_GIRO = 250 };
    for (int i = 0; i < RIGHE_MAPPA; ++i) scrivi_a(2 + i, MARGINE, mappa[i]);
    scrivi_a(20, 5, T("TRAJECTORY HEADING      TRAJECTORY HEADING      TRAJECTORY HEADING      TRAJECTORY HEADING",
                      "ROTTA TRAIETTORIA       ROTTA TRAIETTORIA       ROTTA TRAIETTORIA       ROTTA TRAIETTORIA"));
    for (int i = 0; i < 4; ++i) {
        posiziona(21, 5 + 24 * i);
        for (int n = 0; n < 18; ++n) scrivi("▀");
    }
    for (int i = 0; i < 11; ++i) {
        posiziona(22 + i, 5);
        scrivi(tabella[i]);
    }
    for (int giro = PRIMO_GIRO; giro <= ULTIMO_GIRO; ++giro) {
        puntini(1);
        ticchettio();
        puntini(0);
        scie(giro);
        if (giro == 36 || giro == 37) cartello_basso("Wartxt2");
        if (giro == 38) cartello_basso("Wartxt05");
        if (giro == 40) cartello_basso("Wartxt3");
        if (prossimo_tasto() == 's') break;

        unsigned riga[2], colonna[2], valore[4];
        do {
            riga[0] = a_caso(9, 23);
            riga[1] = a_caso(9, 23);
        } while (!riga_buona(riga[0]) || !riga_buona(riga[1]));
        for (int i = 0; i < 2; ++i) colonna[i] = a_caso(4, 0);
        for (int i = 0; i < 4; ++i) valore[i] = a_caso(899, 100);
        uint32_t attesa = a_caso(600, 250);
        for (int i = 0; i < 2; ++i) scrivi_a((int)riga[i], colonne[colonna[i]], "       ");
        ticchettio();
        pausa(attesa);
        for (int i = 0; i < 2; ++i) {
            char testo[24];
            snprintf(testo, sizeof(testo), "%u %u", valore[2 * i], valore[2 * i + 1]);
            scrivi_a((int)riga[i], colonne[colonna[i]], testo);
        }
        if (giro == 36 || giro == 37) cartello_basso(NULL);
        if (prossimo_tasto() == 's') break;
        svuota_tasti();
    }
    pulisci();
}

static void spegnimento(void) {
    quadro("Warswoff"); pausa(500);
    suona("Warswoff");
    quadro("Warswof2"); pausa(500);
    zitto();
    quadro("Warswof3"); pausa(100);
    suona("Warswof2");
    quadro("Warswof4"); pausa(100);
    quadro("Warswof5"); pausa(100);
    quadro("Warswof6"); pausa(100);
    quadro("Warswof7"); pausa(500);
    zitto();
    pulisci();
}

void capitolo_simulazione(void) {
    scelta_della_parte();
    scelta_dei_bersagli();
    attacco();
    traiettorie();
    spegnimento();
}
