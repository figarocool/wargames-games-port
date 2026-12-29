/*
 * I capitoli di dialogo della storia, uguali all'originale.
 *
 * Classica ed Estesa giocano questi stessi capitoli. Le aggiunte dell'Estesa
 * stanno in src/extended e si aprono da qui solo dopo un schermo_esteso():
 * senza quel controllo, qui va solo quello che fa il gioco originale.
 *
 * L'italiano segue le stesse regole dell'inglese: cambiano solo i testi e le
 * parole riconosciute.
 */
#include "comune.h"
#include "../extended/extended.h"

#include <math.h>
#include <string.h>

static const char SPAZI[] = "                                                    ";
static int gioco_finito;

/* ---- Confronto delle risposte ------------------------------------------- */

typedef enum { TUTTA, INIZIO, FINE } Dove;

/* Le parole sono separate da |. Quelle italiane si aggiungono alle inglesi,
   cosi' chi conosce le frasi del film puo' usarle comunque. */
static int trova(Dove dove, const char *parole) {
    size_t lunga = strlen(risposta);
    while (*parole) {
        size_t n = strcspn(parole, "|");
        if (n <= lunga && (dove != TUTTA || n == lunga) &&
            !memcmp(dove == FINE ? risposta + lunga - n : risposta, parole, n)) return 1;
        parole += n;
        if (*parole) ++parole;
    }
    return 0;
}

static int riconosci(Dove dove, const char *inglesi, const char *italiane) {
    return trova(dove, inglesi) || (schermo_italiano() && trova(dove, italiane));
}
int e_uguale(const char *en, const char *it) { return riconosci(TUTTA, en, it); }
int comincia(const char *en, const char *it) { return riconosci(INIZIO, en, it); }
int finisce(const char *en, const char *it) { return riconosci(FINE, en, it); }
void dimentica(void) { risposta[0] = 0; }

void suona(const char *nome) { media_sound(schermo_audio(), nome); }
void zitto(void) { media_sound_stop(schermo_audio(), 0); }

void scrivi_a(int riga, int colonna, const char *testo) {
    posiziona(riga, colonna);
    scrivi_riga(testo);
}

void fine_del_gioco(void) { gioco_finito = 1; }

/* ---- Aggiunte dell'Estesa ------------------------------------------------ */

static int contiene(const char *parole) {
    while (*parole) {
        char parola[32];
        size_t n = strcspn(parole, "|");
        memcpy(parola, parole, n);
        parola[n] = 0;
        if (strstr(risposta, parola)) return 1;
        parole += n;
        if (*parole) ++parole;
    }
    return 0;
}

/* Il gioco in piu' nominato nella risposta, o EXTRA_NESSUNO. */
static Extra gioco_nominato(void) {
    if (!schermo_esteso()) return EXTRA_NESSUNO;
    if (contiene("Chess|Scacchi")) return EXTRA_SCACCHI;
    if (contiene("Maze|Labirinto")) return EXTRA_LABIRINTO;
    if (contiene("Blackjack|Black Jack")) return EXTRA_BLACKJACK;
    if (contiene("Poker")) return EXTRA_POKER;
    return EXTRA_NESSUNO;
}

static int chiede_giochi(void) {
    return schermo_esteso() && (contiene("Games|Giochi") || comincia("Help", "Aiuto"));
}

/* ---- Lista dei numeri, banca e Pan Am ----------------------------------- */

static void banca(void) {
    pulisci();
    posiziona(2, 2);
    scrivi_a_macchina("TEG SYSTEM A-15 24:34:33", 7, 1, CODA_SPAZIO);
    posiziona(0, COLONNE - 16);
    scrivi_a_macchina("Y- 1293. 323", 7, 0, CODA_SPAZIO);
    scrivi_a_macchina("Union Pacific Bank - SouthWest Regional", 7, 1, CODA_SPAZIO);
    posiziona(0, COLONNE - 23);
    scrivi_a_macchina("Data Control", 7, 0, CODA_SPAZIO);
    scrivi_a_macchina("Logon:", 3, 1, CODA_SPAZIO);
    posiziona(4, 9);
    scrivi("█");
    attendi_tasto();
    /* L'originale riaggancia qui: nell'Estesa la banca risponde. */
    if (schermo_esteso()) extra_gioca(EXTRA_BANCA);
}

static void pan_am(void) {
    pulisci();
    posiziona(2, 75);
    scrivi_a_macchina(" Pan Am Reservation System", 7, 0, CODA_NIENTE);
    scrivi_a_macchina(" DTRA:2342:435:936", 15, 0, CODA_NIENTE);
    scrivi_a_macchina(" Technical Status:  Active", 7, 0, CODA_NIENTE);
    scrivi_riga("");
    scrivi_a_macchina(" 1. Flight Schedule", 15, 0, CODA_NIENTE);
    scrivi_a_macchina(" 2. Credit Check", 7, 0, CODA_NIENTE);
    scrivi_a_macchina(" 3. Passenger Information", 15, 0, CODA_NIENTE);
    scrivi_a_macchina(" 4. System Status Function", 7, 0, CODA_NIENTE);
    scrivi_a_macchina(" 6. Alternate Routine", 15, 0, CODA_NIENTE);
    posiziona(13, 0);
    scrivi_riga(" Menu Choice");
    posiziona(15, 2);
    scrivi("█");
    attendi_tasto();

    pulisci();
    scrivi_riga("");
    const char *domanda = T(" Destination: ", " Destinazione: ");
    scrivi_a_macchina(domanda, 6, 1, CODA_NIENTE);
    posiziona(2, (int)strlen(domanda) + 1);
    leggi_riga(RIGA_CON_CURSORE);
    if (!e_uguale("Paris", "Parigi")) {
        /* L'originale conosce solo Parigi e riaggancia; l'Estesa vola ovunque. */
        if (schermo_esteso()) extra_gioca(EXTRA_PANAM);
        return;
    }
    domanda = T("Place of Departure: ", "Luogo di partenza: ");
    scrivi_a_macchina(domanda, 9, 1, CODA_NIENTE);
    posiziona(4, (int)strlen(domanda) + 2);
    leggi_riga(RIGA_CON_CURSORE);
    if (!e_uguale("Chicago", "")) {
        if (schermo_esteso()) extra_gioca(EXTRA_PANAM);
        return;
    }
    domanda = T("Name of Passenger: ", "Nome del passeggero: ");
    scrivi_a_macchina(domanda, 8, 1, CODA_NIENTE);
    posiziona(6, (int)strlen(domanda) + 2);
    leggi_riga(RIGA_CON_CURSORE);

    scrivi(" ");
    posiziona(8, COLONNE - 26);
    scrivi_a_macchina("Date of Issue   08/08/84", 7, 0, CODA_NIENTE);
    posiziona(11, COLONNE - 38);
    scrivi_a_macchina("Departure Date  08/18/84  Flight: 114", 7, 0, CODA_NIENTE);
    scrivi_riga("");
    scrivi_a_macchina(" From: Chicago/Ohara", 7, 1, CODA_SPAZIO);
    posiziona(13, COLONNE - 60);
    scrivi_a_macchina("Carrier:    Flight:    Class:    Date:    Time:     Status:", 7, 0, CODA_NIENTE);
    scrivi_a_macchina(" To: Begaul/Paris", 7, 1, CODA_SPAZIO);
    posiziona(14, COLONNE - 59);
    scrivi_a_macchina("Panam        114        Q       18Aug.   08:15A      ok", 7, 0, CODA_NIENTE);
    scrivi_riga("");
    scrivi_a_macchina(" Fare   1164.10", 7, 1, CODA_SPAZIO);
    posiziona(16, COLONNE - 60);
    scrivi_a_macchina("6Jagkar    SUM  172.00  TWA   6JA", 7, 0, CODA_NIENTE);
    scrivi_a_macchina(" Tax      70.90", 7, 1, CODA_SPAZIO);
    posiziona(17, COLONNE - 59);
    scrivi_a_macchina("172.00       170.00", 7, 0, CODA_NIENTE);
    scrivi_riga("");
    scrivi_riga("");
    scrivi_a_macchina(" Total $1235.00", 7, 0, CODA_SPAZIO);
    scrivi_riga("");
    scrivi_riga("");
    scrivi_a_macchina(" Request: Spec. Data:", 7, 0, CODA_NIENTE);
    scrivi_riga("");
    posiziona(25, 2);
    scrivi_riga("█");
    attendi_tasto();
}

enum { PRIMO_NUMERO = 7, ULTIMO_NUMERO = 15, COL_FRECCIA = 38, COL_BARRA = 58 };

static void componi_numero(void) {
    suona("Warhtent");
    pausa(800);
    zitto();
}

/* I ritocchi muti che si sentono appena il WOPR risponde: solo spazi. */
static void aggancio_wopr(void) {
    static const struct { int riga, colonna, lettere; } colpi[] = {
        {2, 20, 8}, {0, 30, 10}, {0, 60, 9}, {0, 75, 10}, {3, 10, 9}, {0, 45, 10}, {0, 60, 7}
    };
    pulisci();
    pausa(500);
    for (size_t i = 0; i < sizeof(colpi) / sizeof(colpi[0]); ++i) {
        char vuoto[16];
        memset(vuoto, ' ', sizeof(vuoto));
        vuoto[colpi[i].lettere] = 0;
        posiziona(colpi[i].riga, colpi[i].colonna);
        scrivi_a_macchina(vuoto, 1, 1, CODA_SPAZIO);
    }
}

static void capitolo_numeri(void) {
    static const struct { const char *numero; int lettere_per_volta; } elenco[] = {
        {"(311) 399 2364", 14}, {"(311) 399 3582", 0}, {"(311) 437 8739", 8},
        {"(311) 437 1883", 0}, {"(311) 437 2977", 7}, {"(311) 767 7285", 0},
        {"(311) 767 3795", 10}, {"(311) 936 3923", 0}, {"(311) 936 1493", 14}
    };
    if (profilo_ricollegato()) return; /* si torna subito al WOPR */
    for (;;) {
        pulisci();
        posiziona(4, 17);
        scrivi_a_macchina(T("          NUMBERS FOR SPECIFIC CARRIER TONES WERE DETECTED:",
                            "        SONO STATI RILEVATI NUMERI CON TONI SPECIFICI:"), 15, 0, CODA_NIENTE);
        posiziona(PRIMO_NUMERO, 43);
        for (int i = 0; i < 9; ++i) {
            posiziona(0, 43);
            if (elenco[i].lettere_per_volta)
                scrivi_a_macchina(elenco[i].numero, elenco[i].lettere_per_volta, 0, CODA_NIENTE);
            else scrivi_riga(elenco[i].numero);
        }
        posiziona(18, 14);
        scrivi_a_macchina(T("      Please select a number and then press (RETURN) to begin dialing",
                            "         Seleziona un numero e poi premi (INVIO) per comporre"), 15, 0, CODA_NIENTE);

        int scelta = PRIMO_NUMERO, confermato = 0;
        uint32_t giro = SDL_GetTicks();
        scrivi_a(scelta, COL_BARRA, "███████");
        while (!confermato) {
            /* La freccia sta accesa mezzo secondo e spenta mezzo. */
            uint32_t passati = SDL_GetTicks() - giro;
            scrivi_a(scelta, COL_FRECCIA, passati <= 500u ? "===>" : "    ");
            if (passati > 1000u) giro += 1000u;

            if (prossimo_tasto() == '\r' && scelta <= PRIMO_NUMERO + 2) confermato = 1;
            int verso = freccia_premuta(1) ? 1 : freccia_premuta(0) ? -1 : 0;
            if (verso && !confermato) {
                scrivi_a(scelta, COL_FRECCIA, "    ");
                scrivi_a(scelta, COL_BARRA, "       ");
                scelta += verso;
                if (scelta > ULTIMO_NUMERO) scelta = PRIMO_NUMERO;
                if (scelta < PRIMO_NUMERO) scelta = ULTIMO_NUMERO;
                scrivi_a(scelta, COL_FRECCIA, "===>");
                scrivi_a(scelta, COL_BARRA, "███████");
                giro = SDL_GetTicks();
                pausa_fissa(150);
            }
            pausa(20);
        }
        componi_numero();
        if (scelta == PRIMO_NUMERO) banca();
        else if (scelta == PRIMO_NUMERO + 1) pan_am();
        else { aggancio_wopr(); return; }
    }
}

/* ---- Primo LOGON -------------------------------------------------------- */

static void riga_logon(const char *testo, int stessa_riga) {
    scrivi_a_macchina(testo, 1, stessa_riga, CODA_A_CAPO_COL2);
}

static void elenco_giochi(void) {
    static const struct { const char *inglese, *italiana; int stessa_riga, dopo; } giochi[] = {
        {"FALKEN'S MAZE", "LABIRINTO DI FALKEN", 1, 750},
        {"BLACKJACK", "BLACKJACK", 1, 750},
        {"GIN RUMMY", "GIN RAMINO", 1, 750},
        {"HEARTS", "CUORI", 1, 900},
        {"BRIDGE", "BRIDGE", 1, 900},
        {"CHECKERS", "DAMA", 1, 850},
        {"CHESS", "SCACCHI", 1, 900},
        {"POKER", "POKER", 1, 900},
        {"FIGHTER COMBAT", "COMBATTIMENTO AEREO", 1, 750},
        {"GUERILLA ENGAGEMENT", "GUERRIGLIA", 1, 750},
        {"DESERT WARFARE", "GUERRA NEL DESERTO", 1, 750},
        {"AIR-TO-GROUND ACTION", "AZIONI ARIA-TERRA", 1, 750},
        {"THEATERWIDE TACTICAL WARFARE", "GUERRA TATTICA TEATRALE", 1, 750},
        {"THEATERWIDE BIOTOXIC AND CHEMICAL WARFARE", "GUERRA CHIMICA E BIOTOSSICA TEATRALE", 0, 1000}
    };
    pausa_fissa(1000);
    for (size_t i = 0; i < sizeof(giochi) / sizeof(giochi[0]); ++i) {
        riga_logon(T(giochi[i].inglese, giochi[i].italiana), giochi[i].stessa_riga);
        pausa_fissa((uint32_t)giochi[i].dopo);
    }
    scrivi_a_macchina(T("GLOBAL THERMONUCLEAR WAR", "GUERRA TERMONUCLEARE GLOBALE"), 1, 0, CODA_NIENTE);
    pausa_fissa(1500);
    int canale = media_sound_loop_start(schermo_audio(), "Wartxtsd");
    scrivi_riga("");
    scrivi(" ");
    scrivi("█");
    pausa(30);
    media_sound_stop(schermo_audio(), canale);
    attendi_tasto();
    pulisci();
    posiziona(8, 2);
}

static void capitolo_logon(void) {
    posiziona(4, 2);
    for (;;) {
        scrivi_riga(" ");
        scrivi(" ");
        scrivi_a_macchina("LOGON:", 1, 1, CODA_NIENTE);
        leggi_riga(RIGA_ANCHE_VUOTA);
        if (e_uguale("Joshua", "")) break;

        int aiuto = e_uguale("Help", "Aiuto");
        int giochi = finisce("Games", "Giochi");
        int elenco = comincia("List", "Lista|Elenco|Elenca") && giochi;
        int franco = e_uguale("Franco", "");
        int stefano = schermo_esteso() && e_uguale("Stefano|Stefano Basile|Basile", "");
        if (stefano) {
            pausa(1000);
            riga_logon("**STEFANO BASILE**", 1);
            pausa(1000);
            riga_logon(T("PORTED & REWRITTEN FROM FRANCO TOGLIATTO'S FREEBASIC TO NATIVE C",
                         "PORTING E REWRITING DAL FREEBASIC DI FRANCO TOGLIATTO IN C NATIVO"), 1);
            pausa(500);
            riga_logon("EMAIL: STEFANOBASILE@USA.COM", 0);
        }
        if (franco) {
            pausa(1000);
            riga_logon("**FRANCO TOGLIATTO**", 1);
            pausa(1000);
            riga_logon("SYSTEM INDICATES USER (AKA FALCON) ORIGINATOR OF THE PROGRAM", 1);
            pausa(500);
            riga_logon("CURENTLY LIVING IN AUSTRALIA INVOLVED IN STOCKMARKET TRADING", 0);
        }
        if (aiuto) riga_logon(T("HELP NOT AVAILABLE.", "AIUTO NON DISPONIBILE."), 0);
        if (e_uguale("Games", "Giochi") || (comincia("Help", "Aiuto") && giochi)) {
            riga_logon(T("'GAMES' REFERS TO MODELS, SIMULATIONS AND GAMES",
                         "'GIOCHI' SI RIFERISCE A MODELLI, SIMULAZIONI E GIOCHI"), 1);
            pausa(100);
            riga_logon(T("WHICH HAVE TACTICAL AND STRATEGIC APPLICATIONS.",
                         "CHE HANNO APPLICAZIONI TATTICHE E STRATEGICHE."), 0);
        }
        if (elenco) elenco_giochi();
        if (!aiuto && !giochi && !comincia("List ", "Lista |Elenco |Elenca ") && !franco && !stefano) {
            riga_logon(T("CONNECTION NOT RECOGNIZED BY SYSTEM .....",
                         "CONNESSIONE NON RICONOSCIUTA DAL SISTEMA ....."), 1);
            pausa(1000);
            scrivi_a_macchina(T("-- CONNECTION TERMINATED -- ", "-- CONNESSIONE TERMINATA -- "),
                              1, 1, CODA_NIENTE);
            profilo_scrivi_linea_caduta();
            pausa(2000);
            fine_del_gioco();
            return;
        }
    }
    pausa_secondi(3);
    pulisci();
}

/* ---- Primo dialogo con Joshua ------------------------------------------- */

static int chiede_il_tris(void);
static void capitolo_tris(void);

static void capitolo_saluto(void) {
    enum { SALUTO, COME_STAI, ERRORI, GIOCHIAMO, GIOCHIAMO_SUBITO, SCACCHI } punto = SALUTO;
    int insistenze = 0; /* risposte non capite: alla prima Joshua taglia corto */
    pulisci();
    posiziona(5, 2);
    cursore();
    scrivi_a_macchina(T("GREETINGS PROFESSOR FALKEN.", "SALUTI PROFESSOR FALKEN."), 1, 0, CODA_A_CAPO_COL1);
    for (;;) {
        leggi_riga(RIGA_CON_CURSORE);
        scrivi_riga(" ");
        scrivi(" ");
        if (punto == SALUTO && (!comincia("How", "Come") || !finisce("?", ""))) {
            punto = COME_STAI;
            dimentica();
            scrivi_a_macchina(T("HOW ARE YOU TODAY?", "COME STA OGGI?"), 1, 0, CODA_A_CAPO_COL1);
        }
        if (punto == COME_STAI && (comincia("I|Ho|G", "Bene|Sto|Tutto|Non|Male|Molto|Abbastanza|Ok") ||
                                   finisce("?", ""))) {
            --insistenze;
            punto = ERRORI;
            dimentica();
            parla(T("EXCELLENT,  IT'S BEEN A LONG TIME.^CAN YOU EXPLAIN THE REMOVAL OF YOUR USER ACCOUNT ON 6/23/73?",
                    "ECCELLENTE,  È PASSATO MOLTO TEMPO.^PUÒ SPIEGARE L'ELIMINAZIONE DEL SUO ACCOUNT IL 23/6/73?"),
                  "Waribalt");
        }
        if (punto == ERRORI && comincia("Peo", "Le Pers|La Gente|Gente|Persone|Gli|Tutti|Si Comm|Si Sb|Sbagli|A Volte|Error|Errar|Cap")) {
            punto = GIOCHIAMO;
            dimentica();
            parla(T("YES THEY DO.", "SÌ, LO FANNO."), "Warytd");
            posiziona(0, 2);
            cursore();
            pausa(1000);
            parla(T("SHALL WE PLAY A GAME?", "GIOCHIAMO A QUALCOSA?"), "Warswpag");
        }
        /* Estesa: i giochi della lista si giocano davvero, poi Joshua
           ripropone la domanda. Chi risponde con la guerra segue la storia. */
        Extra gioco = gioco_nominato();
        if (gioco == EXTRA_NESSUNO && punto == SCACCHI && schermo_esteso() &&
            e_uguale("Yes|Ok|Yes Please|Sure", "Si|Sì|Certo|Va Bene")) gioco = EXTRA_SCACCHI;
        int tris = schermo_esteso() && chiede_il_tris();
        if (gioco != EXTRA_NESSUNO || tris || (punto >= ERRORI && chiede_giochi())) {
            punto = GIOCHIAMO_SUBITO;
            if (tris) {
                schermo_metti_da_parte();
                capitolo_tris();
                schermo_riprendi();
            } else if (gioco != EXTRA_NESSUNO) extra_gioca(gioco);
            else {
                scrivi_a_macchina(T("CHESS, FALKEN'S MAZE, BLACKJACK, POKER, TIC TAC TOE, GLOBAL THERMONUCLEAR WAR.",
                                    "SCACCHI, LABIRINTO DI FALKEN, BLACKJACK, POKER, TRIS, GUERRA TERMONUCLEARE GLOBALE."),
                                  1, 0, CODA_A_CAPO_COL2);
            }
            dimentica();
            insistenze = 0;
            parla(T("SHALL WE PLAY A GAME?", "GIOCHIAMO A QUALCOSA?"), "Warswpag");
            continue;
        }
        if (punto < GIOCHIAMO && insistenze) {
            punto = GIOCHIAMO_SUBITO;
            dimentica();
            parla(T("SHALL WE PLAY A GAME?", "GIOCHIAMO A QUALCOSA?"), "Warswpag");
        }
        if (punto < SCACCHI && finisce("Chess|Chess?", "Scacchi|Scacchi?")) {
            punto = SCACCHI;
            dimentica();
            parla(T("SORRY, I DO NOT REALLY PLAY CHESS IN THIS PROGRAM",
                    "MI DISPIACE, NON GIOCO DAVVERO A SCACCHI IN QUESTO PROGRAMMA"), "Wardnpc");
        }
        if ((punto == GIOCHIAMO || punto == GIOCHIAMO_SUBITO) &&
            comincia("Lov|Let|Ye", "Si|Sì|Vol|Cert|Giochiamo|Mi Pia|Con Pia|D'a|Ok|Facci")) {
            punto = SCACCHI;
            dimentica();
            parla(T("WOULDN'T YOU PREFER A GOOD GAME OF CHESS?",
                    "NON PREFERISCE UNA BELLA PARTITA A SCACCHI?"), "Warggoc");
        }
        if (risposta[0] && punto >= GIOCHIAMO) break;
        if (risposta[0]) {
            scrivi(" ");
            posiziona(riga_corrente() - 2, 1);
            scrivi(SPAZI);
            posiziona(0, 1);
        }
        ++insistenze;
    }
    parla(T("FINE", "BENE"), "Warfine");
    scrivi(" ");
    scrivi_riga("█");
    pausa(1500);
    pulisci();
}

/* ---- Il WOPR richiama --------------------------------------------------- */

/* Una risposta non capita sparisce e si riprova sulla stessa riga. */
static void cancella_risposta(void) {
    if (!risposta[0]) return;
    scrivi(" ");
    int riga = riga_corrente() - 3;
    posiziona(riga, 1);
    scrivi(SPAZI);
    posiziona(riga, 1);
}

static void capitolo_richiamata(void) {
    pulisci();
    media_stop_voice(schermo_audio());
    pausa_secondi(2);
    cartello_sfumato("Wartxt03", 1);
    cartello_fermo("Wartxt4");
    cartello_fermo("Wartxt04");
    cartello("Wartxt5");
    pausa(1000);
    svuota_tasti();
    for (int squilli = 1;; ++squilli) {
        media_phone_ring(schermo_audio());
        if (squilli == 1) pausa(500);
        if (squilli == 2) cartello("Wartxt6");
        if (prossimo_tasto() == 'm') break;
        svuota_tasti();
        pausa_secondi(1);
    }
    media_stop_voice(schermo_audio());
    pulisci();
    pannello_tempo(0);
    posiziona(3, 2);
    parla(T("GREETINGS PROFESSOR FALKEN.", "SALUTI PROFESSOR FALKEN."), "Wargpf1");
    for (int punto = 0;;) {
        leggi_riga(RIGA_CON_CURSORE);
        scrivi_riga(" ");
        scrivi(" ");
        if (punto == 0 && (comincia("I", "Non|Sono|No|È M|E' M|Falken È|Falken E'") || finisce("ad", "orto"))) {
            punto = 1;
            dimentica();
            parla(T("SORRY TO HEAR THAT, PROFESSOR.^YESTERDAYS GAME WAS INTERRUPTED.^"
                    "ALTHOUGH PRIMARY GOAL HAS NOT YET BEEN ACHIEVED.^SOLUTION IS NEAR.",
                    "MI DISPIACE SENTIRLO, PROFESSORE.^LA PARTITA DI IERI È STATA INTERROTTA.^"
                    "SEBBENE L'OBIETTIVO PRIMARIO NON SIA STATO ANCORA RAGGIUNTO.^LA SOLUZIONE È VICINA."),
                  "Warsin");
        }
        if (punto == 1 && (comincia("What", "Qual|Cosa|Che") || finisce("?", ""))) {
            punto = 2;
            dimentica();
            parla(T("YOU SHOULD KNOW PROFESSOR.^YOU PROGRAMMED ME.",
                    "DOVREBBE SAPERLO PROFESSORE.^MI HA PROGRAMMATO LEI."), "Warypgme");
        }
        if (punto == 2 && comincia("What", "Qual|Cosa|Che")) break;
        cancella_risposta();
    }
    parla(T("TO WIN THE GAME.", "PER VINCERE LA PARTITA."), "Wartwtg");
    /* Il tempo scorre a scatti finche' non si preme un tasto. */
    while (!prossimo_tasto()) {
        pausa(990);
        pannello_tempo_aggiorna(AZZURRO);
        suona("Wargtr");
    }
    pannello_tempo_ferma();
    pulisci();
    pausa(1000);
}

/* ---- Il terminale verde di McKittrick ----------------------------------- */

static void stato_terminale(void) {
    static const char *const righe[] = {
        "  D:.  34::36:73        5:5  PROC  2435.45.8456      ACC+P    STATUS: PC-455",
        "  ACTIVE  PORTS: 24.53.25.54                            CP:   TX 05E3:  23:43",
        "  25: 24: 33     ALT MODE FUNCT:  PC-E-61245           STATUS:   MODE ACTIVE",
        "  1547.5: 4     0969 283     0628 . 397    0899.293   0924.989       025:.372"
    };
    for (int i = 0; i < 4; ++i) scrivi_a(2 + i, 12, righe[i]);
    posiziona(10, 7);
    scrivi("LOGON: ");
    scrivi("█");
}

static void aspetta_col_tempo(uint32_t ms) {
    pausa_fissa(ms);
    pannello_tempo_aggiorna(VERDE);
}

void trattini(int quanti) {
    for (int i = 0; i < quanti; ++i) scrivi("─");
}

static void stime_vittime(void) {
    static const struct { const char *inglese, *italiana; } righe[] = {
        {"      68%                       BOMBERS", "      68%                       BOMBARDIERI"},
        {"      54%                       ICBM'S", "      54%                       ICBM"},
        {"      12%                       ATTACK SUBS", "      12%                       SOTTOMARINI D'ATTACCO"},
        {"      39%                       TACTICAL AIRCRAFT", "      39%                       AEREI TATTICI"},
        {"      58%                       GROUND FORCES", "      58%                       FORZE DI TERRA"},
        {"  UNITED STATES", "  STATI UNITI"},
        {" UNITS DESTROYED                CIVILIAN ASSETS", " UNITA' DISTRUTTE               BENI CIVILI"},
        {"      69%                       HOUSING", "      69%                       ABITAZIONI"},
        {"      22%                       COMMUNICATION", "      22%                       COMUNICAZIONI"},
        {"      45%                       TRANSPORTATION", "      45%                       TRASPORTI"},
        {"      70%                       FOOD STOCKPILES", "      70%                       SCORTE ALIMENTARI"},
        {"      89%                       HOSPITALS", "      89%                       OSPEDALI"}
    };
    scrivi_riga(T("  UNITED STATES", "  STATI UNITI"));
    aspetta_col_tempo(200);
    scrivi_riga(T(" UNITS DESTROYED                MILITARY FORCES", " UNITA' DISTRUTTE               FORZE MILITARI"));
    posiziona(0, 2); trattini(17);
    posiziona(0, 31); trattini(17); scrivi_riga("");
    aspetta_col_tempo(200);
    for (size_t i = 0; i < sizeof(righe) / sizeof(righe[0]); ++i) {
        scrivi_riga(T(righe[i].inglese, righe[i].italiana));
        if (i == 6) { trattini(48); scrivi_riga(""); }
        else aspetta_col_tempo(200);
    }
    scrivi_riga(T("  UNITED STATES                 HUMAN RESOURCES", "  STATI UNITI                   RISORSE UMANE"));
    trattini(48); scrivi_riga("");
    scrivi_riga(T("   49 MILLION                   NON-FATAL INJURED", "   49 MILIONI                   FERITI NON MORTALI"));
    aspetta_col_tempo(200);
    scrivi_riga(T("   72 MILLION                   POPULATION DEATHS", "   72 MILIONI                   MORTI TRA LA POPOLAZIONE"));
    scrivi_riga("");
}

static void capitolo_mckittrick(void) {
    pulisci();
    cartello_sfumato("Wartxt7", 4);
    cartello_sfumato("Wartxt8", 4);
    colore(VERDE);
    svuota_tasti();
    stato_terminale();
    for (;;) {
        posiziona(10, 7);
        scrivi("LOGON: ");
        cursore();
        leggi_riga(RIGA_NUDA);
        if (e_uguale("Joshua", "")) break;
        scrivi(" ");
        posiziona(0, 14);
        scrivi(SPAZI);
    }
    pulisci();
    suona("Warlot1");
    pausa(250);
    pannello_tempo(1);
    posiziona(3, 2);
    cursore();
    parla(T("GREETINGS PROFESSOR FALKEN.", "SALUTI PROFESSOR FALKEN."), "Wargpf2");
    for (int punto = 0;;) {
        /* Il testo scorre solo sopra il pannello del tempo. */
        int riga = riga_corrente(), colonna = colonna_corrente();
        if (riga > RIGHE - 9) {
            scrivi_riga("");
            scrivi_riga("");
            riga -= 2;
        }
        zona_scorrimento(1, RIGHE);
        posiziona(riga, colonna);
        leggi_riga(RIGA_CON_CURSORE);
        riga = riga_corrente(); colonna = colonna_corrente();
        zona_scorrimento(1, RIGHE - 6);
        posiziona(riga, colonna);
        scrivi_riga(" ");
        scrivi(" ");
        if (punto == 0 && ((comincia("He", "") && !e_uguale("Hello", "")) ||
                           comincia("Ar", "Stai|Sta |Gioc|Ancora|Sei "))) {
            punto = 1;
            dimentica();
            parla(T("OF COURSE, I SHOULD REACH DEFCON 1^AND LAUNCH MY MISSILES IN 28 HOURS.^"
                    "WOULD YOU lIKE TO SEE SOME PROJECTED KILL RATIOS?",
                    "CERTO, DOVREI RAGGIUNGERE IL DEFCON 1^E LANCIARE I MIEI MISSILI TRA 28 ORE.^"
                    "VUOLE VEDERE ALCUNE PREVISIONI SULLE PERCENTUALI DI VITTIME?"), "Warpkr");
            scrivi_riga("");
            scrivi(" ");
            scrivi_riga("█");
            posiziona(riga_corrente() - 1, 2);
            attendi_voce();
            stime_vittime();
        }
        if (punto == 1 && (comincia("Is", "È|E' |E Un|Questo") || finisce("?", ""))) {
            punto = 2;
            dimentica();
            parla(T("WHAT'S THE DIFFERENCE?", "CHE DIFFERENZA FA?"), "Warwtd");
            scrivi(" ");
            scrivi_riga("█");
            posiziona(riga_corrente() - 2, 2);
            for (int i = 0; i < 10; ++i) aspetta_col_tempo(200);
            parla(T("^YOU ARE A HARD MAN TO REACH. COULD NOT FIND^YOU IN SEATTLE AND NO TERMINAL IS IN^"
                    "OPERATION AT YOUR CLASSIFIED ADDRESS.",
                    "^È UN UOMO DIFFICILE DA RAGGIUNGERE. NON SONO RIUSCITO^A TROVARLA A SEATTLE E NESSUN TERMINALE È IN^"
                    "FUNZIONE AL SUO INDIRIZZO RISERVATO."), "Warcladd");
        }
        if (punto == 2 && (comincia("Wh", "Do|Qual|Chi|Che") || finisce("?", ""))) break;
        cancella_risposta();
    }
    parla(T("DOD PENSION FILES INDICATE^CURRENT MAILING AS:^DR.ROBERT HUME (A.K.A STEPHEN.W.FALKEN.)^"
            "5 TALL CEDAR ROAD^GOOSE ISLAND, OREGON 97014",
            "I FILE PENSIONISTICI DEL DOD INDICANO^COME INDIRIZZO ATTUALE:^DR.ROBERT HUME (A.K.A STEPHEN.W.FALKEN.)^"
            "5 TALL CEDAR ROAD^GOOSE ISLAND, OREGON 97014"), "War5tcr");
    scrivi(" ");
    scrivi_riga("█");
    scrivi_riga("");
    scrivi_riga("");
    posiziona(0, 2);
    attendi_voce();
    zona_scorrimento(1, RIGHE);
    suona("Warstwt");
    for (int i = 0; i < 6; ++i) {
        cartello("Wartxt9");
        pausa(250);
        pannello_tempo_aggiorna(VERDE);
        cartello_via();
        pausa(250);
        pannello_tempo_aggiorna(VERDE);
    }
    cartello("Wartxt10");
    while (prossimo_tasto() != 'q') { pausa(50); pannello_tempo_aggiorna(VERDE); }
    pannello_tempo_ferma();
    pulisci();
    stato_terminale();
    pausa(250);
    cartello_sfumato("Wartxt11", 4);
    pulisci();
    pausa_secondi(3);
}

/* ---- LOGON finale ------------------------------------------------------- */

static void ripeti_riga(const char *simbolo, int volte) {
    for (int i = 0; i < volte; ++i) scrivi(simbolo);
    scrivi_riga("");
}

void accesso_negato(void) {
    for (int i = 0; i < 6; ++i) {
        scrivi_a(16, 33, T("** IDENTIFICATION NOT RECOGNIZED **", "** IDENTITA' NON RICONOSCIUTA **"));
        posiziona(0, 33);
        ripeti_riga("─", 35);
        scrivi_riga("");
        posiziona(0, 41);
        suona("Waracdnd");
        scrivi(T("** ACCESS DENIED **", "** ACCESSO NEGATO **"));
        pausa(275);
        zitto();
        posiziona(0, 41);
        scrivi("                    ");
        pausa(200);
    }
    for (int riga = 16; riga <= 17; ++riga) scrivi_a(riga, 33, "                                   ");
}

static void partita_in_corso(void) {
    for (int i = 0; i < 5; ++i) {
        suona("Wargrr");
        posiziona(14, 36);
        scrivi(T("** GAME ROUTINE RUNNING **", "** PARTITA IN ESECUZIONE **"));
        pausa_fissa(250);
        zitto();
        posiziona(0, 36);
        scrivi("                           ");
        pausa_fissa(200);
    }
    scrivi_a(16, 38, T("** IMPROPER REQUEST **", "** RICHIESTA ERRATA **"));
    posiziona(0, 38);
    ripeti_riga("─", 22);
    scrivi_riga("");
    posiziona(0, 30);
    suona("Waracdnd");
    scrivi(T("** ROUTINE MUST COMPLETE BEFORE RESET **", "** ATTENDERE LA FINE PRIMA DEL RESET  **"));
    scrivi_riga("");
    scrivi_riga("");
    posiziona(0, 40);
    suona("Waracdnd");
    scrivi(T("** ACCESS DENIED **", "** ACCESSO NEGATO **"));
    pausa_fissa(275);
    zitto();
    posiziona(0, 40);
    scrivi("                    ");
    pausa_fissa(200);
    for (int riga = 16; riga <= 17; ++riga) scrivi_a(riga, 38, "                            ");
    scrivi_a(19, 30, "                                        ");
}

static void lista_finale(void) {
    static const struct { const char *inglese, *italiana; } giochi[] = {
        {"FALKEN'S MAZE", "LABIRINTO DI FALKEN"}, {"BLACKJACK", "BLACKJACK"}, {"GIN RUMMY", "GIN RAMINO"},
        {"HEARTS", "CUORI"}, {"BRIDGE", "BRIDGE"}, {"CHECKERS", "DAMA"}, {"CHESS", "SCACCHI"},
        {"POKER", "POKER"}, {"FIGHTER COMBAT", "COMBATTIMENTO AEREO"},
        {"GUERILLA ENGAGEMENT", "GUERRIGLIA"}, {"DESERT WARFARE", "GUERRA NEL DESERTO"},
        {"AIR-TO-GROUND ACTIONS", "AZIONI ARIA-TERRA"},
        {"THEATERWIDE TACTICAL WARFARE", "GUERRA TATTICA TEATRALE"},
        {"THEATERWIDE BIOTOXIC AND CHEMICAL WARFARE", "GUERRA CHIMICA E BIOTOSSICA TEATRALE"},
        {"GLOBAL THERMONUCLEAR WAR", "GUERRA TERMONUCLEARE GLOBALE"}
    };
    suona("Warlstgm");
    pausa(500);
    dimentica();
    for (int i = 0; i < 15; ++i) scrivi_a(11 + i, 11, T(giochi[i].inglese, giochi[i].italiana));
}

static void mostra_partita(int globale, const char *nome_filmato) {
    if (globale) partita_in_corso(); else accesso_negato();
    cartello_breve("Wartxt02");
    filmato(nome_filmato);
}

static int chiede_il_tris(void) { return e_uguale("Tic Tac Toe|Tic-tac-toe", "Tris"); }

static void capitolo_logon_finale(void) {
    static const struct { int riga, colonna; const char *testo; } intestazione[] = {
        {2, 39, "Attention To Consoles"}, {3, 39, "Inrt  06/592  STS Chk4"},
        {4, 34, "PBCD 92  MANUAL LONG, LOOP RESET"}, {5, 41, "To Consoles  14-17"},
        {7, 38, "Resp: TFT 06/592  575 4"}, {8, 35, "Timeref:  INT 05 # 321 615 454"},
        {10, 11, ".013810373477       .327846317871       .232434563279       .782131782461"},
        {11, 11, ".394872661983       .843721394893       .214286785472       .823975485775"},
        {12, 11, ".120348525025       .410340148434       .124004741213       .631138127487"},
        {13, 11, ".476138914618       .831368599119       .234459642113       .917491015343"}
    };
    int scacchi = 0, poker = 0, guerra = 0;
    colore(VERDE_CHIARO); /* da qui alla fine l'originale non torna piu' azzurro */
    pulisci();
    for (size_t i = 0; i < sizeof(intestazione) / sizeof(intestazione[0]); ++i)
        scrivi_a(intestazione[i].riga, intestazione[i].colonna, intestazione[i].testo);
    posiziona(21, 11);
    numeri_lampeggianti(1);
    for (int giro = 1;; ++giro) {
        int colonna = colonna_corrente();
        scrivi(SPAZI);
        posiziona(0, colonna);
        cursore();
        leggi_riga(RIGA_NUDA);
        numeri_lampeggianti(0);
        if (giro == 1) pulisci();
        if (!scacchi && comincia("Chess", "Scacc")) {
            scacchi = 1;
            mostra_partita(0, "War5");
            if (!schermo_esteso()) dimentica();
        }
        if (!poker && comincia("Poker", "")) {
            poker = 1;
            mostra_partita(0, "War7");
            if (!schermo_esteso()) dimentica();
        }
        if (!guerra && (comincia("Global", "Guerra Te|Guerra Gl") || finisce("War", ""))) {
            guerra = 1;
            mostra_partita(1, "War6");
            dimentica();
        }
        /* Estesa: dopo la risposta dell'originale, il gioco si apre davvero. */
        Extra gioco = gioco_nominato();
        if (gioco != EXTRA_NESSUNO) {
            extra_gioca(gioco);
            pulisci();
            dimentica();
        }
        if (e_uguale("List Games", "Lista Giochi|Elenco Giochi|Elenca Giochi")) lista_finale();
        if (chiede_il_tris()) break;
        if (risposta[0]) {
            int riga = riga_corrente();
            scrivi_riga(" ");
            posiziona(riga - 2, 1);
            scrivi(SPAZI);
            posiziona(riga - 2, 11);
            accesso_negato();
        }
        scrivi_a(9, 11, "LOGON:");
        posiziona(28, 11);
    }
    suona("Wartttsc");
}

/* ---- Tris --------------------------------------------------------------- */

enum { COL_DOMANDE = 26 };
static const int riga_casella[3] = {6, 12, 18};
static const int colonna_casella[3] = {32, 50, 69};

static void linea(float x1, float y1, float x2, float y2) {
    SDL_RenderDrawLine(schermo_pennello(), (int)lroundf(x1), (int)lroundf(y1),
                       (int)lroundf(x2), (int)lroundf(y2));
}

static void libera_casella(int numero) {
    posiziona(riga_casella[(numero - 1) / 3], colonna_casella[(numero - 1) % 3]);
    scrivi(" ");
}

static void disegna_x(int numero) {
    static const float x[3][2] = {{800 / 3.75f, 800 / 2.75f}, {800 / 2.25f, 800 / 1.85f}, {800 / 1.575f, 800 / 1.365f}};
    static const float y[3][2] = {{15, 600 / 6.75f}, {600 / 5.26f, 600 / 3.15f}, {600 / 2.8f, 600 / 2.06f}};
    const float *cx = x[(numero - 1) % 3], *cy = y[(numero - 1) / 3];
    /* La casella 6 nell'originale parte appena piu' in alto della 5. */
    float alto = numero == 6 ? 600 / 5.28f : cy[0];
    suona("Warxttt");
    libera_casella(numero);
    for (int i = 0; i < 3; ++i) linea(cx[0] + (float)i, alto, cx[1] + (float)i, cy[1]);
    for (int i = 0; i < 3; ++i) linea(cx[1] + (float)i, alto, cx[0] + (float)i, cy[1]);
    SDL_RenderFlush(schermo_pennello());
    schermo_ritoccato();
}

static void disegna_o(int numero, float centro_x, float centro_y) {
    int cx = (int)lroundf(centro_x), cy = (int)lroundf(centro_y);
    suona("Warottt");
    libera_casella(numero);
    SDL_Renderer *p = schermo_pennello();
    /* E' il modo in cui il BASIC traccia i cerchi: sale o si stringe di un punto
       alla volta. Un cerchio "normale" avrebbe qualche punto fuori posto. */
    for (int giro = 0; giro < 3; ++giro) {
        float raggio = 800 / 20.5f + (float)giro;
        int sinistra = (int)((float)cx - raggio), destra = (int)((float)cx + raggio);
        int sopra = cy, sotto = cy;
        long long quadrato = (long long)(raggio * raggio);
        long long passo = quadrato * 2, resto = (long long)(raggio * (float)quadrato);
        long long verso_dentro = resto * 2, verso_fuori = 0;
        SDL_RenderDrawPoint(p, sinistra, cy);
        SDL_RenderDrawPoint(p, destra, cy);
        for (int mancano = (int)raggio; mancano > 0;) {
            if (resto > 0) { ++sotto; --sopra; verso_fuori += passo; resto -= verso_fuori; }
            if (resto <= 0) { --mancano; ++sinistra; --destra; verso_dentro -= passo; resto += verso_dentro; }
            const int punti[4][2] = {{sinistra, sopra}, {destra, sopra}, {sinistra, sotto}, {destra, sotto}};
            for (int i = 0; i < 4; ++i) SDL_RenderDrawPoint(p, punti[i][0], punti[i][1]);
        }
    }
    SDL_RenderFlush(p);
    schermo_ritoccato();
}

static void disegna_griglia(void) {
    for (int i = 0; i < 2; ++i) {
        linea(320.0f + (float)i, 0, 320.0f + (float)i, 300);
        linea(480.0f + (float)i, 0, 480.0f + (float)i, 300);
        linea(200, 100.0f + (float)i, 600, 100.0f + (float)i);
        linea(200, 200.0f + (float)i, 600, 200.0f + (float)i);
    }
    SDL_RenderFlush(schermo_pennello());
    for (int i = 0; i < 9; ++i) {
        const char numero[2] = {(char)('1' + i), 0};
        scrivi_a(riga_casella[i / 3], colonna_casella[i % 3], numero);
    }
}

/* Le frasi del tris compaiono due lettere per volta, quasi di colpo. */
static void scrivi_svelto(const char *testo) {
    while (*testo) {
        char due[3] = {testo[0], testo[1], 0};
        testo += testo[1] ? 2 : 1;
        scrivi(due);
        pausa(1);
    }
    scrivi_riga("");
}

static void chiedi_a_colonna(int riga) {
    posiziona(riga, COL_DOMANDE);
    cursore();
    leggi_riga(RIGA_NUDA);
}

static void capitolo_tris(void) {
    static const char mosse[] = "53861";
    static const struct { int casella; float x, y; } contromosse[] = {
        {9, 800 / 1.46f, 600 / 2.35f}, {7, 800 / 3.15f, 600 / 2.35f},
        {2, 800 / 2.0f, 600 / 13.0f}, {4, 800 / 3.15f, 600 / 4.0f}
    };
    colore(VERDE_CHIARO);
    suona("Wartttsc");
    for (;;) {
        pulisci();
        pausa(500);
        disegna_griglia();
        scrivi_riga("");
        scrivi_a(0, 42, T("ONE OR TWO PLAYERS?", "UNO O DUE GIOCATORI?"));
        scrivi_a(0, 36, T("PLEASE ENTER NUMBER OF PLAYERS.", "INSERIRE IL NUMERO DI GIOCATORI."));
        scrivi_riga("");
        scrivi_riga("");
        for (;;) {
            chiedi_a_colonna(0);
            if (e_uguale("Zero|0", "")) return;
            if (e_uguale("1|One", "Uno")) break;
            if (!e_uguale("2|Two", "Due")) { pulisci(); return; }
            scrivi(" ");
            posiziona(0, COL_DOMANDE);
            scrivi("                                                  ");
        }
        scrivi_riga(" ");
        scrivi_riga("");
        posiziona(0, COL_DOMANDE);
        cursore();
        suona("Warxor0");
        scrivi_svelto(T("X or O?", "X o O?"));
        pausa(50);
        scrivi_riga("");
        zitto();
        chiedi_a_colonna(0);
        if (!e_uguale("X|O", "")) { pulisci(); dimentica(); return; }
        scrivi_a(0, COL_DOMANDE, "X ");
        scrivi_riga("");
        posiziona(0, COL_DOMANDE);
        suona("Wartttsc");
        scrivi_svelto(T("PLEASE SELECT A NUMBER:", "SELEZIONA UN NUMERO:"));
        scrivi_riga("");
        zitto();
        int riga = riga_corrente();
        for (int mossa = 0;;) {
            chiedi_a_colonna(riga);
            if (risposta[0] < '1' || risposta[0] > '9') { pulisci(); return; }
            if (risposta[0] == mosse[mossa] && !risposta[1]) {
                disegna_x(mosse[mossa] - '0');
                pausa(750);
                if (mossa == 4) break;
                disegna_o(contromosse[mossa].casella, contromosse[mossa].x, contromosse[mossa].y);
                pausa(750);
                ++mossa;
            }
            posiziona(riga, COL_DOMANDE);
            scrivi("                                                  ");
        }
        posiziona(riga, COL_DOMANDE);
        suona("Wartttsc");
        scrivi_svelto(T("STALEMATE.", "PATTA."));
        posiziona(0, COL_DOMANDE);
        scrivi_svelto(T("WANT TO PLAY AGAIN?", "VUOI GIOCARE ANCORA?"));
        zitto();
        scrivi_riga("");
        chiedi_a_colonna(0);
        if (!comincia("Y", "S")) break;
        pulisci();
        suona("Wartttsc");
    }
    pulisci();
}

/* ---- Finale ------------------------------------------------------------- */

static void capitolo_finale(void) {
    while (!e_uguale("Zero|0", "")) {
        accesso_negato();
        posiziona(28, 11);
        scrivi("                                                  ");
        scrivi_a(9, 11, "LOGON:");
        posiziona(28, 11);
        leggi_riga(RIGA_CON_CURSORE);
        scrivi(" ");
        if (chiede_il_tris()) capitolo_tris();
    }
    colore(VERDE_CHIARO);
    pulisci();
    pausa(400);
    pausa_secondi(2);
    filmato("War1");
    pausa_secondi(5);
    posiziona(5, 2);
    parla(T("GREETINGS PROFESSOR FALKEN", "SALUTI PROFESSOR FALKEN"), "Wargpf3");
    leggi_riga(RIGA_ANCHE_VUOTA);
    pausa_fissa(1000);
    parla(T("A STRANGE GAME.^THE ONLY WINNING MOVE IS^NOT TO PLAY.^",
            "UNA STRANA PARTITA.^L'UNICA MOSSA VINCENTE È^NON GIOCARE.^"), "Warasgam");
    pausa_fissa(5000);
    parla(T(" HOW ABOUT A NICE GAME OF CHESS?", " NON PREFERISCE UNA BELLA PARTITA A SCACCHI?"), "Warngoc");
    pausa_fissa(3000);
    parla("", "Warend");
    svuota_tasti();
    attendi_tasto();
    fine_del_gioco();
}

/* ------------------------------------------------------------------------- */

int classica_gioca(Capitolo capitolo) {
    static void (*const capitoli[CAPITOLI])(void) = {
        capitolo_intro, capitolo_scansione, capitolo_numeri, capitolo_logon, capitolo_rete,
        capitolo_saluto, capitolo_simulazione, capitolo_richiamata, capitolo_mckittrick,
        capitolo_norad, capitolo_logon_finale, capitolo_tris, capitolo_finale
    };
    gioco_finito = 0;
    return schermo_gioca(capitoli[capitolo]) && !gioco_finito;
}
