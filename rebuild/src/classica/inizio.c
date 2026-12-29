/* Presentazione, ricerca dei numeri e profilo salvato. */
#define _POSIX_C_SOURCE 200809L
#include "comune.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* ---- Profilo ------------------------------------------------------------ */

/* Wargames.cfg ha una riga: "parola","MM-GG-AAAA".
   nfsctwd  = la scansione e' gia' stata fatta
   cnrbs-ct = il WOPR ha chiuso la linea; segue l'ora in secondi */
static const char SCANSIONE_FATTA[] = "nfsctwd", LINEA_CADUTA[] = "cnrbs-ct";
enum { GIORNI_VALIDI = 7, SECONDI_PER_RICHIAMARE = 120 };
static char profilo[32];

static void percorso_profilo(char *dove, size_t spazio) {
    snprintf(dove, spazio, "%sWargames.cfg", media_asset_prefix());
}

static void oggi(char data[16]) {
    time_t ora = time(NULL);
    struct tm *locale = localtime(&ora);
    if (!locale || !strftime(data, 16, "%m-%d-%Y", locale)) data[0] = 0;
}

static double secondi_da_mezzanotte(void) {
    time_t ora = time(NULL);
    struct tm *locale = localtime(&ora);
    return locale ? locale->tm_hour * 3600.0 + locale->tm_min * 60.0 + locale->tm_sec : 0.0;
}

static void scrivi_profilo(const char *parola) {
    char percorso[256], data[16];
    percorso_profilo(percorso, sizeof(percorso));
    oggi(data);
    FILE *f = fopen(percorso, "w");
    if (!f) return;
    fprintf(f, "\"%s\",\"%s\"\n", parola, data);
    fclose(f);
}

void classica_senza_profilo(void) { profilo[0] = 0; }

void classica_leggi_profilo(void) {
    char percorso[256], data[16] = "", adesso[16];
    profilo[0] = 0;
    percorso_profilo(percorso, sizeof(percorso));
    FILE *f = fopen(percorso, "r");
    if (!f) return;
    if (fscanf(f, " \"%31[^\"]\" , \"%15[^\"]\"", profilo, data) != 2) data[0] = 0;
    fclose(f);
    if (!profilo[0]) return;
    /* Dopo una settimana si ricomincia dalla presentazione. Mese e giorno si
       guardano separati, come nell'originale. */
    oggi(adesso);
    if (atoi(adesso) > atoi(data) + GIORNI_VALIDI ||
        (strlen(data) > 3 && atoi(adesso + 3) > atoi(data + 3) + GIORNI_VALIDI)) {
        remove(percorso);
        profilo[0] = 0;
    }
}

int profilo_assente(void) { return !profilo[0]; }
int profilo_scansione_fatta(void) { return !strcmp(profilo, SCANSIONE_FATTA); }
int profilo_ricollegato(void) {
    size_t n = strlen(LINEA_CADUTA);
    return !strncmp(profilo, LINEA_CADUTA, n) &&
           secondi_da_mezzanotte() < atof(profilo + n) + SECONDI_PER_RICHIAMARE;
}
void profilo_dimentica(void) { profilo[0] = 0; }
void profilo_scrivi_scansione(void) { scrivi_profilo(SCANSIONE_FATTA); }
void profilo_scrivi_linea_caduta(void) {
    char parola[32];
    /* Sempre cinque cifre, perche' l'originale ne rilegge cinque. */
    snprintf(parola, sizeof(parola), "%s%05d", LINEA_CADUTA, (int)secondi_da_mezzanotte());
    scrivi_profilo(parola);
}

/* ---- Presentazione ------------------------------------------------------ */

void capitolo_intro(void) {
    if (!profilo_assente()) return;
    parla("", "Warintro");
    quadro_sfumato("Warintsc");
    titolo_scorrevole("Warints2");
    quadro_sfumato(NULL);
    media_stop_voice(schermo_audio());
    pulisci();
    pausa(1000);
}

/* ---- Ricerca dei numeri ------------------------------------------------- */

static int compila_da_solo; /* Estesa: INVIO scrive da solo i prefissi */

static void aspetta_cifra(char cifra) {
    for (;;) {
        if (compila_da_solo) return;
        uint32_t c = prossimo_tasto();
        if (c == (uint32_t)cifra) return;
        if (c == '\r' && schermo_esteso()) compila_da_solo = 1;
        else pausa_fissa(5);
    }
}

/* Scrive un gruppo di cifre: ognuna aspetta il suo tasto. */
static void campo(int colonna, const char *prima, const char *cifre, const char *dopo) {
    posiziona(10, colonna + 2);
    cursore();
    for (int i = 0; cifre[i]; ++i) {
        char testo[8];
        int ultima = !cifre[i + 1];
        aspetta_cifra(cifre[i]);
        snprintf(testo, sizeof(testo), "%s%c%s", i ? "" : prima, cifre[i], ultima ? dopo : "");
        scrivi_a_macchina(testo, 1, !ultima, CODA_NIENTE);
    }
}

/* Il numero compare quando la voce sta per finire. */
static void voce_al_telefono(const char *numero, const char *voce, uint32_t anticipo) {
    uint32_t inizio = SDL_GetTicks(), durata = media_voice_length(voce);
    int scritto = 0;
    media_voice(schermo_audio(), voce);
    for (;;) {
        uint32_t passati = SDL_GetTicks() - inizio;
        if (salta_richiesto()) passati = durata;
        if (!scritto && passati + anticipo >= durata) {
            posiziona(0, 2);
            scrivi(numero);
            scrivi("█");
            pausa(50);
            posiziona(0, 16);
            scrivi_riga(" ");
            scritto = 1;
        }
        if (passati >= durata) break;
        posiziona(0, 2);
        scrivi("█");
        pausa_fissa(10);
    }
}

static void numero_provato(int riga, int colonna, const char *prefisso, int numero) {
    char testo[24];
    snprintf(testo, sizeof(testo), "%s%04d", prefisso, numero % 10000);
    scrivi_a(riga, colonna, testo);
}

void capitolo_scansione(void) {
    enum { PRIMO = 9977, ULTIMO = 10000, RIGA_ZERO = 9967 };
    static const char *const prefissi[] = {"(311) 399-", "(311) 437-", "(311) 767-", "(311) 936-"};
    static const int colonne[] = {2, 29, 56, 83};
    if (profilo_scansione_fatta()) return;
    if (profilo_ricollegato()) { posiziona(5, 2); return; }

    compila_da_solo = 0;
    posiziona(4, 12);
    scrivi_a_macchina(T("                   TO SCAN FOR CARRIER TONES, PLEASE LIST",
                        "                   PER CERCARE I TONI, ELENCARE I PREFISSI"), 35, 0, CODA_NIENTE);
    posiziona(0, 12);
    scrivi_a_macchina(T("                       DESIRED AREA CODES AND PREFIXES",
                        "                         E I DISTRETTI DESIDERATI"), 23, 0, CODA_NIENTE);
    scrivi_riga("");
    scrivi_a_macchina("  AREA                       AREA                       AREA                       AREA",
                      45, 0, CODA_NIENTE);
    scrivi_a_macchina(T("  CODE PRFX NUMBER           CODE PRFX NUMBER           CODE PRFX NUMBER           CODE PRFX NUMBER",
                        "  COD. PREF NUMERO           COD. PREF NUMERO           COD. PREF NUMERO           COD. PREF NUMERO"),
                      35, 0, CODA_NIENTE);
    posiziona(8, 100);
    scrivi(" ");
    posiziona(9, 2);
    scrivi(" ");
    trattini(97);

    static const char *const distretti[] = {"399", "437", "767", "936"};
    for (int i = 0; i < 4; ++i) {
        campo(27 * i, "(", "311", ")");
        campo(27 * i + 6, "", distretti[i], "-");
    }
    pausa_secondi(1);
    scrivi_a(10, 2, "(311) 399-0001");
    voce_al_telefono("(311) 399-0002", "Warhello", 437);
    voce_al_telefono("(311) 399-0003", "Warsfm", 625);
    svuota_tasti();
    pausa_secondi(1);
    cartello_sfumato("Wartxt1", 4);
    pausa_secondi(1);
    for (int colonna = 0; colonna < 3; ++colonna)
        for (int n = PRIMO; n <= (colonna < 2 ? ULTIMO : ULTIMO - 6); ++n)
            numero_provato(n - RIGA_ZERO, colonne[colonna], prefissi[colonna], n);

    /* Gli ultimi numeri arrivano uno per volta, ogni 3-10 secondi.
       INVIO chiude la ricerca. */
    int colonna = 2, numero = ULTIMO - 5;
    for (;;) {
        numero_provato(numero - RIGA_ZERO, colonne[colonna], prefissi[colonna], numero);
        suona("Warnocmp");
        pausa((uint32_t)floor(caso() * 7000.0) + 3000u);
        if (numero == ULTIMO) {
            if (colonna == 3) break;
            colonna = 3;
            numero = PRIMO - 1;
        }
        ++numero;
        if (prossimo_tasto() == '\r') break;
    }
    zitto();
    profilo_scrivi_scansione();
    profilo_dimentica();
}
