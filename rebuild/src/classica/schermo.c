#define _POSIX_C_SOURCE 200809L
#include "schermo.h"
#include "caratteri.h"
#include "../monitor.h"

#include <math.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

enum {
    LARGHEZZA = 800, ALTEZZA = 600, CELLA_L = 8, CELLA_A = 16,
    CARTELLO_L = 505, CARTELLO_A = 40, CARTELLO_X = 147, CARTELLO_Y = 280,
    USCITA_X = 223, USCITA_Y = 275,
    PANNELLO_X = 88, PANNELLO_Y = 544, PANNELLO_L = 592,
    QUADRO_X = 16, FOTO_X = 200, FOTO_L = 400, FOTO_A = 300, CARTELLO_FOTO_Y = 340,
    CARTELLO_BASSO_Y = 530, TITOLO_Y = 568, TITOLO_A = 32,
    MAX_TASTI = 64, MAX_RISPOSTA = 49
};

char risposta[128];

static struct {
    SDL_Surface *tela;       /* l'immagine 800x600 su cui si scrive */
    SDL_Renderer *pennello;  /* per tracciare linee sulla tela */
    GameAudio *audio;
    MediaPlayer film;
    int italiano, esteso;
    int ritoccata;
    int riga, colonna, prima, ultima;
    uint32_t colore;
    uint32_t tasti[MAX_TASTI];
    int numero_tasti;
    int freccia[2];
    int frecce_in_coda;
    int domanda_aperta;
    int vuole_monitor;       /* e' stato premuto F1 */
    struct { SDL_Surface *tela; int riga, colonna, prima, ultima; uint32_t colore; } da_parte;
    jmp_buf uscita;
} s;

static struct { int acceso, secondo; uint32_t partenza; } tempo;
static struct { int stato; long secondo; } lampeggio;

int schermo_italiano(void) { return s.italiano; }
int schermo_esteso(void) { return s.esteso; }
void schermo_scegli(int italiano, int esteso) { s.italiano = italiano; s.esteso = esteso; }
GameAudio *schermo_audio(void) { return s.audio; }
SDL_Renderer *schermo_pennello(void) {
    SDL_SetRenderDrawColor(s.pennello, (Uint8)(s.colore >> 16), (Uint8)(s.colore >> 8), (Uint8)s.colore, 255);
    return s.pennello;
}
void schermo_ritoccato(void) { s.ritoccata = 1; }

/* ---- Finestra e tastiera ------------------------------------------------ */

static void mostra(void) {
    monitor_mostra(s.tela->pixels);
    s.ritoccata = 0;
}

static SDL_Surface *carica(const char *nome) {
    char percorso[256];
    SDL_Surface *grezza = NULL;
    if (s.italiano) {
        snprintf(percorso, sizeof(percorso), "%sGfx_it/%s.dat", media_asset_prefix(), nome);
        if (access(percorso, R_OK) == 0) grezza = SDL_LoadBMP(percorso);
    }
    if (!grezza) {
        snprintf(percorso, sizeof(percorso), "%sGfx/%s.dat", media_asset_prefix(), nome);
        grezza = SDL_LoadBMP(percorso);
    }
    if (!grezza) return NULL;
    SDL_Surface *pronta = SDL_ConvertSurface(grezza, s.tela->format, 0);
    SDL_FreeSurface(grezza);
    if (pronta) SDL_SetSurfaceBlendMode(pronta, SDL_BLENDMODE_NONE);
    return pronta;
}

/* Legge una lettera UTF-8 e sposta il puntatore a quella dopo. */
static uint32_t lettera(const char **testo) {
    const unsigned char *p = (const unsigned char *)*testo;
    uint32_t codice = *p;
    int seguito = 0;
    if (codice >= 0xf0) { codice &= 7; seguito = 3; }
    else if (codice >= 0xe0) { codice &= 15; seguito = 2; }
    else if (codice >= 0xc0) { codice &= 31; seguito = 1; }
    ++p;
    while (seguito-- > 0 && (*p & 0xc0) == 0x80) codice = codice << 6 | (*p++ & 0x3f);
    *testo = (const char *)p;
    return codice;
}

static void aggiungi_tasto(uint32_t codice) {
    if (s.numero_tasti < MAX_TASTI) s.tasti[s.numero_tasti++] = codice;
}

/* Tasto ESC: come l'originale chiede conferma, ferma i suoni e aspetta. */
static void chiedi_uscita(void) {
    if (s.domanda_aperta) return;
    s.domanda_aperta = 1;
    SDL_Surface *domanda = carica("Warquit");
    SDL_Surface *sotto = NULL;
    SDL_Rect posto = {USCITA_X, USCITA_Y, 0, 0};
    if (domanda) {
        posto.w = domanda->w; posto.h = domanda->h;
        sotto = SDL_CreateRGBSurfaceWithFormat(0, posto.w, posto.h, 32, s.tela->format->format);
        if (sotto) SDL_BlitSurface(s.tela, &posto, sotto, NULL);
        SDL_Rect dove = posto;
        SDL_BlitSurface(domanda, NULL, s.tela, &dove);
    }
    media_pause_all(s.audio, 1);
    int esito = 0; /* 1 = esci, 2 = continua */
    while (!esito) {
        mostra();
        SDL_Event e;
        while (!esito && SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) esito = 1;
            else if (e.type == SDL_TEXTINPUT) {
                char c = e.text.text[0];
                esito = c == 'y' || c == 'Y' || (s.italiano && (c == 's' || c == 'S')) ? 1 : 2;
            } else if (e.type == SDL_KEYDOWN && !e.key.repeat &&
                       (e.key.keysym.sym == SDLK_ESCAPE || e.key.keysym.sym == SDLK_RETURN))
                esito = 2;
        }
        SDL_Delay(10);
    }
    if (sotto) {
        SDL_BlitSurface(sotto, NULL, s.tela, &posto);
        SDL_FreeSurface(sotto);
    }
    if (domanda) SDL_FreeSurface(domanda);
    s.domanda_aperta = 0;
    if (esito == 1) longjmp(s.uscita, 1);
    media_pause_all(s.audio, 0);
    s.numero_tasti = 0;
    mostra();
}

/* ---- Menu del monitor (F1) ---- */

static void quadratone(int x, int y, int larga, int alta, uint32_t rgb) {
    SDL_Rect dove = {x, y, larga, alta};
    SDL_FillRect(s.tela, &dove, 0xff000000u | rgb);
}

enum { VOCE_EFFETTO = QUANTI_MONITOR, VOCE_INTERO, VOCE_CHIUDI, VOCI_MONITOR };

static void disegna_menu_monitor(int scelta) {
    enum { MENU_X = 232, MENU_Y = 176, MENU_L = 336, RIGA = 22, CHIARO = 0xffffff, SPENTO = 0x9aa4a6 };
    static const char *const voci[2][QUANTI_MONITOR] = {
        {"NORMAL DISPLAY", "GREEN PHOSPHOR", "AMBER PHOSPHOR", "COMMODORE", "COLOUR MONITOR"},
        {"DISPLAY NORMALE", "FOSFORI VERDI", "FOSFORI AMBRA", "COMMODORE", "MONITOR A COLORI"}
    };
    static const char *const effetti[2][QUANTI_EFFETTI] = {{"OFF", "LIGHT", "FULL"}, {"SPENTO", "LEGGERO", "PIENO"}};
    int it = s.italiano != 0, alta = RIGA * (VOCI_MONITOR + 3);
    quadratone(MENU_X - 2, MENU_Y - 2, MENU_L + 4, alta + 4, CHIARO);
    quadratone(MENU_X, MENU_Y, MENU_L, alta, 0x000000);
    scritta(MENU_X + 16, MENU_Y + 12, "MONITOR", CHIARO);
    for (int i = 0; i < VOCI_MONITOR; ++i) {
        char testo[64];
        int y = MENU_Y + 12 + RIGA * (i + 1) + (i >= VOCE_EFFETTO ? RIGA / 2 : 0);
        if (i < QUANTI_MONITOR)
            snprintf(testo, sizeof(testo), "%s %s", i == monitor_tipo() ? "*" : " ", voci[it][i]);
        else if (i == VOCE_EFFETTO)
            snprintf(testo, sizeof(testo), "  %s: %s", it ? "EFFETTO" : "EFFECT", effetti[it][monitor_effetto()]);
        else if (i == VOCE_INTERO)
            snprintf(testo, sizeof(testo), "  %s: %s", it ? "SCHERMO INTERO (F11)" : "FULL SCREEN (F11)",
                     monitor_schermo_intero() ? (it ? "SI" : "YES") : "NO");
        else snprintf(testo, sizeof(testo), "  %s", it ? "CHIUDI" : "CLOSE");
        if (i == scelta) quadratone(MENU_X + 8, y - 2, MENU_L - 16, RIGA - 2, CHIARO);
        scritta(MENU_X + 16, y, testo, i == scelta ? 0x000000 : i == monitor_tipo() ? CHIARO : SPENTO);
    }
}

/* Gioco e suoni aspettano. La scelta si vede subito, anche dietro al menu. */
static void menu_monitor(void) {
    SDL_Surface *sotto = SDL_ConvertSurface(s.tela, s.tela->format, 0);
    int scelta = monitor_tipo(), aperto = sotto != NULL;
    s.vuole_monitor = 0;
    media_pause_all(s.audio, 1);
    while (aperto) {
        disegna_menu_monitor(scelta);
        mostra();
        SDL_Event e;
        while (aperto && SDL_PollEvent(&e)) {
            int invio = 0;
            if (e.type == SDL_QUIT) { SDL_FreeSurface(sotto); longjmp(s.uscita, 1); }
            if (e.type != SDL_KEYDOWN) continue;
            switch (e.key.keysym.sym) {
            case SDLK_UP: scelta = (scelta + VOCI_MONITOR - 1) % VOCI_MONITOR; break;
            case SDLK_DOWN: scelta = (scelta + 1) % VOCI_MONITOR; break;
            case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE: invio = !e.key.repeat; break;
            case SDLK_F11: if (!e.key.repeat) monitor_cambia_schermo_intero(); break;
            case SDLK_F1: case SDLK_ESCAPE: if (!e.key.repeat) aperto = 0; break;
            default: break;
            }
            if (!invio) continue;
            if (scelta < QUANTI_MONITOR) monitor_scegli(scelta, monitor_effetto());
            else if (scelta == VOCE_EFFETTO) monitor_scegli(monitor_tipo(), (monitor_effetto() + 1) % QUANTI_EFFETTI);
            else if (scelta == VOCE_INTERO) monitor_cambia_schermo_intero();
            else aperto = 0;
        }
        SDL_Delay(10);
    }
    if (sotto) {
        SDL_SetSurfaceBlendMode(sotto, SDL_BLENDMODE_NONE);
        SDL_BlitSurface(sotto, NULL, s.tela, NULL);
        SDL_FreeSurface(sotto);
    }
    monitor_salva();
    media_pause_all(s.audio, 0);
    mostra();
}

/* Raccoglie gli eventi. Restituisce 1 se e' stato premuto ESC. */
static int raccogli(void) {
    SDL_Event e;
    int esc = 0;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) longjmp(s.uscita, 1);
        if (e.type == SDL_WINDOWEVENT) s.ritoccata = 1;
        if (e.type == SDL_TEXTINPUT) {
            const char *p = e.text.text;
            while (*p) aggiungi_tasto(lettera(&p));
        }
        if (e.type != SDL_KEYDOWN) continue;
        switch (e.key.keysym.sym) {
        case SDLK_ESCAPE: if (!e.key.repeat) esc = 1; break;
        case SDLK_RETURN: case SDLK_KP_ENTER:
            /* Nell'Estesa INVIO salta le attese: tenerlo premuto non vale. */
            if (!s.esteso || !e.key.repeat) aggiungi_tasto('\r');
            break;
        case SDLK_BACKSPACE: aggiungi_tasto('\b'); break;
        case SDLK_F1: if (!e.key.repeat) s.vuole_monitor = 1; break;
        case SDLK_F11:
            if (!e.key.repeat) { monitor_cambia_schermo_intero(); monitor_salva(); }
            break;
        case SDLK_UP: s.freccia[0] = 1; if (s.frecce_in_coda) aggiungi_tasto(TASTO_SU); break;
        case SDLK_DOWN: s.freccia[1] = 1; if (s.frecce_in_coda) aggiungi_tasto(TASTO_GIU); break;
        case SDLK_LEFT: if (s.frecce_in_coda) aggiungi_tasto(TASTO_SINISTRA); break;
        case SDLK_RIGHT: if (s.frecce_in_coda) aggiungi_tasto(TASTO_DESTRA); break;
        default: break;
        }
    }
    return esc;
}

static void aggiorna(void) {
    if (raccogli()) chiedi_uscita();
    if (s.vuole_monitor) menu_monitor();
    /* I monitor a fosfori si muovono sempre; il display normale solo se serve. */
    if (monitor_tipo() == MONITOR_NORMALE ? s.ritoccata : monitor_si_muove() || (s.ritoccata && monitor_effetto() == EFFETTO_SPENTO))
        mostra();
}

void svuota_tasti(void) { aggiorna(); s.numero_tasti = 0; }

uint32_t prossimo_tasto(void) {
    aggiorna();
    if (!s.numero_tasti) return 0;
    uint32_t primo = s.tasti[0];
    memmove(s.tasti, s.tasti + 1, sizeof(s.tasti[0]) * (size_t)--s.numero_tasti);
    return primo;
}

void frecce_in_coda(int si) { s.frecce_in_coda = si; }

int salta_richiesto(void) {
    if (!s.esteso) return 0;
    aggiorna();
    for (int i = 0; i < s.numero_tasti; ++i)
        if (s.tasti[i] == '\r') { s.numero_tasti = 0; return 1; }
    return 0;
}

/* Vero se la freccia e' tenuta giu' o e' stata toccata dall'ultima volta. */
int freccia_premuta(int giu) {
    const Uint8 *stato = SDL_GetKeyboardState(NULL);
    int premuta = s.freccia[giu] || stato[giu ? SDL_SCANCODE_DOWN : SDL_SCANCODE_UP];
    s.freccia[giu] = 0;
    return premuta;
}

/* ---- Attese ------------------------------------------------------------- */

static void aspetta(uint32_t ms, int accorciabile) {
    uint32_t fine = SDL_GetTicks() + ms;
    for (;;) {
        aggiorna();
        int32_t resta = (int32_t)(fine - SDL_GetTicks());
        if (resta <= 0 || (accorciabile && s.numero_tasti)) return;
        SDL_Delay(resta < 5 ? (uint32_t)resta : 5u);
    }
}

/* Le attese corte non guardano la tastiera, come nel BASIC originale. */
void pausa(uint32_t ms) { aspetta(ms, ms >= 100); }
void pausa_fissa(uint32_t ms) { aspetta(ms, 0); }

static double orologio(void) {
    struct timeval ora;
    gettimeofday(&ora, NULL);
    return (double)(ora.tv_sec % 86400) + (double)ora.tv_usec / 1e6;
}

/* L'originale arrotonda l'ora al secondo e poi conta: un'attesa di 4 secondi
   ne dura fra 3,5 e 4,5. */
void pausa_secondi(int secondi) {
    double fine = nearbyint(orologio()) + secondi;
    while (orologio() < fine && fine - orologio() < secondi + 2) {
        if (salta_richiesto()) return;
        aspetta(20, 0);
    }
}

void attendi_voce(void) {
    while (media_voice_active(s.audio)) {
        if (tempo.acceso) pannello_tempo_aggiorna(VERDE);
        aspetta(50, 0);
    }
}

void attendi_tasto(void) { while (!prossimo_tasto()) aspetta(10, 0); }

/* ---- Testo -------------------------------------------------------------- */

static const uint8_t *forma(uint32_t codice) {
    for (size_t i = 0; i < sizeof(caratteri) / sizeof(caratteri[0]); ++i)
        if (caratteri[i].codice == codice) return caratteri[i].punti;
    return caratteri[0].punti; /* lo spazio */
}

/* Come l'originale, la cella cancella sempre quello che c'era sotto. */
static void disegna_lettera(uint32_t codice, int x, int y, uint32_t rgb) {
    const uint8_t *punti = forma(codice);
    for (int dy = 0; dy < CELLA_A; ++dy) {
        if (y + dy < 0 || y + dy >= ALTEZZA || x < 0 || x + CELLA_L > LARGHEZZA) continue;
        uint32_t *linea = (uint32_t *)((uint8_t *)s.tela->pixels + (y + dy) * s.tela->pitch) + x;
        for (int dx = 0; dx < CELLA_L; ++dx)
            linea[dx] = 0xff000000u | (punti[dy] & (0x80 >> dx) ? rgb : 0u);
    }
}

void pulisci(void) {
    SDL_FillRect(s.tela, NULL, 0xff000000u);
    s.riga = s.prima; s.colonna = 1;
    s.ritoccata = 1;
}

void posiziona(int riga, int colonna) {
    if (riga > 0) s.riga = riga;
    if (colonna > 0) s.colonna = colonna;
}

int riga_corrente(void) { return s.riga; }
int colonna_corrente(void) { return s.colonna; }
void colore(uint32_t rgb) { s.colore = rgb; }

void zona_scorrimento(int prima, int ultima) {
    s.prima = prima; s.ultima = ultima;
    posiziona(prima, 1);
}

static void sali_se_serve(void) {
    while (s.riga > s.ultima) {
        int altezza = (s.ultima - s.prima) * CELLA_A;
        uint8_t *cima = (uint8_t *)s.tela->pixels + (s.prima - 1) * CELLA_A * s.tela->pitch;
        memmove(cima, cima + CELLA_A * s.tela->pitch, (size_t)(altezza * s.tela->pitch));
        SDL_Rect fondo = {0, (s.ultima - 1) * CELLA_A, LARGHEZZA, CELLA_A};
        SDL_FillRect(s.tela, &fondo, 0xff000000u);
        --s.riga;
    }
}

static void stampa(const char *testo, int a_capo) {
    while (*testo) {
        if (s.colonna > COLONNE) { s.colonna = 1; ++s.riga; }
        sali_se_serve();
        disegna_lettera(lettera(&testo), (s.colonna - 1) * CELLA_L, (s.riga - 1) * CELLA_A, s.colore);
        ++s.colonna;
    }
    if (a_capo || s.colonna > COLONNE) { s.colonna = 1; ++s.riga; }
    sali_se_serve();
    s.ritoccata = 1;
}

void scrivi(const char *testo) { stampa(testo, 0); }
void scrivi_riga(const char *testo) { stampa(testo, 1); }

void cursore(void) {
    scrivi("█");
    posiziona(0, s.colonna - 1);
}

void scrivi_a_macchina(const char *testo, int lettere_per_volta, int stessa_riga, Coda coda) {
    int canale = media_sound_loop_start(s.audio, "Wartxtsd");
    while (*testo) {
        char pezzo[256];
        const char *inizio = testo;
        for (int i = 0; i < lettere_per_volta && *testo; ++i) (void)lettera(&testo);
        snprintf(pezzo, sizeof(pezzo), "%.*s", (int)(testo - inizio), inizio);
        scrivi(pezzo);
        cursore();
        pausa(30);
    }
    if (!stessa_riga) scrivi_riga(" ");
    if (coda == CODA_SPAZIO) scrivi(" ");
    if (coda == CODA_A_CAPO_COL2 || coda == CODA_A_CAPO_COL1) {
        scrivi_riga(" ");
        if (coda == CODA_A_CAPO_COL2) scrivi(" ");
        cursore();
    }
    media_sound_stop(s.audio, canale);
}

void parla(const char *testo, const char *voce) {
    media_voice(s.audio, voce);
    while (*testo) {
        if (*testo == '^') {
            ++testo;
            scrivi_riga(" ");
            scrivi(" ");
            cursore();
        }
        if (*testo) {
            char una[5] = {0};
            const char *inizio = testo;
            (void)lettera(&testo);
            memcpy(una, inizio, (size_t)(testo - inizio));
            scrivi(una);
        }
        cursore();
        pausa(40);
        if (tempo.acceso) pannello_tempo_aggiorna(tempo.secondo ? VERDE : AZZURRO);
    }
    scrivi_riga(" ");
    scrivi_riga("");
}

/* ---- Riga scritta dal giocatore ----------------------------------------- */

static void aggiorna_lampeggio(void) {
    static const struct { int riga, colonna; const char *numero; } posti[] = {
        {10, 31, ".327846317871"}, {11, 71, ".823975485775"}, {13, 11, ".476138914618"}
    };
    if (!lampeggio.stato) return;
    int spenti = lampeggio.stato == 2;
    double durata = spenti ? 0.75 : 0.25;
    if (orologio() <= (double)lampeggio.secondo + durata &&
        orologio() > (double)lampeggio.secondo - 2) return;
    int riga = s.riga, colonna = s.colonna;
    for (int i = 0; i < 3; ++i) {
        posiziona(posti[i].riga, posti[i].colonna);
        scrivi_riga(spenti ? posti[i].numero : "             ");
    }
    posiziona(riga, colonna);
    lampeggio.stato = spenti ? 1 : 2;
    lampeggio.secondo = (long)nearbyint(orologio());
}

void numeri_lampeggianti(int acceso) { lampeggio.stato = acceso ? 1 : 0; }

static void togli_ultima_lettera(void) {
    size_t n = strlen(risposta);
    while (n && (risposta[n - 1] & 0xc0) == 0x80) --n;
    if (n) --n;
    risposta[n] = 0;
}

/* Mette in "risposta" quello che scrive il giocatore. Come nell'originale:
   la prima lettera di ogni parola diventa maiuscola, / diventa ?, si possono
   scrivere solo lettere, cifre e pochi segni, e INVIO a vuoto non fa niente
   (tranne in RIGA_ANCHE_VUOTA). */
void leggi_riga(ModoRiga modo) {
    int visto_minuscolo = 0;
    svuota_tasti();
    risposta[0] = 0;
    if (modo != RIGA_NUDA) { scrivi(" "); cursore(); }
    lampeggio.secondo = (long)nearbyint(orologio());
    int lettere = 0;
    for (;;) {
        if (tempo.acceso) pannello_tempo_aggiorna(tempo.secondo ? VERDE : AZZURRO);
        aggiorna_lampeggio();
        uint32_t c = prossimo_tasto();
        if (lettere > MAX_RISPOSTA) break;
        if (c == '\r' && (lettere || modo == RIGA_ANCHE_VUOTA)) break;
        if (c == '/') c = '?';
        int minuscola = c >= 'a' && c <= 'z';
        int accentata = s.italiano && c >= 0xc0 && c <= 0xff;
        if (minuscola) visto_minuscolo = 1;
        size_t n = strlen(risposta);
        int inizio_parola = !lettere || risposta[n - 1] == ' ';
        if (inizio_parola && visto_minuscolo && !accentata) {
            if (c != '\b') c = c > 0x20 ? c - 0x20 : 0;
            if (lettere) visto_minuscolo = 0; /* vale anche mentre si aspetta */
        } else if (accentata && inizio_parola && c >= 0xe0) c -= 0x20;
        if (c == '!' || c == ' ' || (c > 0x26 && c < 0x3a) || (c > 0x3e && c < 0x7b) || accentata) {
            char una[3] = {0};
            if (c < 0x80) una[0] = (char)c;
            else { una[0] = (char)(0xc0 | c >> 6); una[1] = (char)(0x80 | (c & 0x3f)); }
            scrivi(una);
            cursore();
            strcat(risposta, una);
            ++lettere;
        } else if (c == '\b' && lettere) {
            int riga = s.riga, colonna = s.colonna;
            posiziona(riga, colonna - 1);
            scrivi("  ");
            posiziona(riga, colonna - 1);
            cursore();
            togli_ultima_lettera();
            --lettere;
        }
        pausa(20);
    }
    if (modo != RIGA_NUDA) {
        scrivi_riga(" ");
        scrivi_riga("");
        scrivi(" ");
        cursore();
    }
}

/* ---- Pannello GAME TIME ------------------------------------------------- */

void pannello_tempo(int secondo_terminale) {
    char trattini[COLONNE * 3] = "";
    for (int i = 0; i < COLONNE - 2; ++i) strcat(trattini, "─");
    posiziona(RIGHE - 1, 2); scrivi(trattini);
    posiziona(RIGHE - 4, 2); scrivi(trattini);
    posiziona(RIGHE - 3, 12);
    scrivi(s.italiano ? "TEMPO DI GIOCO TRASCORSO                            TEMPO RESTANTE STIMATO"
                      : "GAME TIME ELAPSED                                   ESTIMATED TIME REMAINING");
    tempo.acceso = 1;
    tempo.secondo = secondo_terminale;
    tempo.partenza = SDL_GetTicks();
    pannello_tempo_aggiorna(s.colore);
}

void pannello_tempo_ferma(void) { tempo.acceso = 0; }

/* L'orologio del gioco avanza di un secondo ogni 990 millesimi. */
void pannello_tempo_aggiorna(uint32_t rgb) {
    int battiti = (int)((SDL_GetTicks() - tempo.partenza) / 990u);
    int passato = (tempo.secondo ? 55 * 3600 + 30 * 60 + 42 : 31 * 3600 + 12 * 60 + 17) + battiti;
    int resta = (tempo.secondo ? 27 * 3600 + 59 * 60 + 18 : 52 * 3600 + 17 * 60 + 43) - battiti;
    if (resta < 0) resta = 0;
    char riga[128];
    const char *ore = s.italiano ? "ORE" : "HRS";
    snprintf(riga, sizeof(riga),
             "%02d %s  %02d MIN  %02d SEC                              %02d %s  %02d MIN  %02d SEC",
             passato / 3600, ore, passato / 60 % 60, passato % 60,
             resta / 3600, ore, resta / 60 % 60, resta % 60);
    SDL_Rect striscia = {PANNELLO_X, PANNELLO_Y, PANNELLO_L, CELLA_A};
    SDL_FillRect(s.tela, &striscia, 0xff000000u);
    int x = PANNELLO_X;
    for (const char *p = riga; *p; x += CELLA_L) disegna_lettera(lettera(&p), x, PANNELLO_Y, rgb);
    s.ritoccata = 1;
}

/* ---- Immagini e filmati ------------------------------------------------- */

static void incolla(const SDL_Surface *immagine, int x, int y, int larga, int alta) {
    SDL_Rect dove = {x, y, larga, alta}, parte = {0, 0, larga, alta};
    if (immagine) SDL_BlitSurface((SDL_Surface *)immagine, &parte, s.tela, &dove);
    else SDL_FillRect(s.tela, &dove, 0xff000000u);
    s.ritoccata = 1;
}

static void mostra_cartello(const char *nome, int y) {
    SDL_Surface *immagine = nome ? carica(nome) : NULL;
    incolla(immagine, CARTELLO_X, y, CARTELLO_L, CARTELLO_A);
    if (immagine) SDL_FreeSurface(immagine);
}

void cartello(const char *nome) { mostra_cartello(nome, CARTELLO_Y); }
void cartello_basso(const char *nome) { mostra_cartello(nome, CARTELLO_BASSO_Y); }
void cartello_via(void) { mostra_cartello(NULL, CARTELLO_Y); }
void cartello_breve(const char *nome) { cartello(nome); pausa_fissa(1250); pulisci(); }
void cartello_fermo(const char *nome) { cartello(nome); pausa_secondi(4); pulisci(); }

void quadro(const char *nome) {
    SDL_Surface *immagine = carica(nome);
    incolla(immagine, QUADRO_X, 0, 768, 576);
    if (immagine) SDL_FreeSurface(immagine);
}

/* Un passo di dissolvenza: avvicina la tela all'immagine (NULL = nero). */
static void dissolvi(const SDL_Surface *immagine, SDL_Rect dove, int forza) {
    for (int y = 0; y < dove.h; ++y) {
        uint32_t *tela = (uint32_t *)((uint8_t *)s.tela->pixels + (dove.y + y) * s.tela->pitch) + dove.x;
        const uint32_t *nuovi = immagine && y < immagine->h
            ? (const uint32_t *)((const uint8_t *)immagine->pixels + y * immagine->pitch) : NULL;
        for (int x = 0; x < dove.w; ++x) {
            uint32_t arrivo = nuovi && x < immagine->w ? nuovi[x] : 0u, misto = 0xff000000u;
            for (int spostamento = 0; spostamento < 24; spostamento += 8) {
                int da = (int)(tela[x] >> spostamento & 255), a = (int)(arrivo >> spostamento & 255);
                /* Lo scorrimento a destra arrotonda in giu', anche sotto lo zero. */
                int nuovo = da + (((a - da) * (forza + 1)) >> 8);
                misto |= (uint32_t)nuovo << spostamento;
            }
            tela[x] = misto;
        }
    }
    s.ritoccata = 1;
}

enum { FORZA_PRIMA = 11, FORZA_ULTIMA = 40 };

void cartello_sfumato(const char *nome, int secondi) {
    const SDL_Rect dove = {CARTELLO_X, CARTELLO_Y, CARTELLO_L, CARTELLO_A};
    SDL_Surface *immagine = carica(nome);
    for (int f = FORZA_PRIMA; f <= FORZA_ULTIMA; ++f) { dissolvi(immagine, dove, f); pausa(40); }
    pausa_secondi(secondi);
    for (int f = FORZA_PRIMA; f <= FORZA_ULTIMA; ++f) { dissolvi(NULL, dove, f); pausa(40); }
    if (immagine) SDL_FreeSurface(immagine);
}

void foto_sfumata(const char *nome_foto, const char *nome_cartello, int secondi) {
    const SDL_Rect sopra = {FOTO_X, 0, FOTO_L, FOTO_A};
    const SDL_Rect sotto = {CARTELLO_X, CARTELLO_FOTO_Y, CARTELLO_L, CARTELLO_A};
    SDL_Surface *foto = carica(nome_foto), *scritta_sotto = carica(nome_cartello);
    for (int andata = 1; andata >= 0; --andata) {
        for (int f = FORZA_PRIMA; f <= FORZA_ULTIMA; ++f) {
            dissolvi(andata ? foto : NULL, sopra, f);
            dissolvi(andata ? scritta_sotto : NULL, sotto, f);
            pausa(40);
        }
        if (andata) pausa_secondi(secondi);
    }
    if (foto) SDL_FreeSurface(foto);
    if (scritta_sotto) SDL_FreeSurface(scritta_sotto);
}

void quadro_sfumato(const char *nome) {
    const SDL_Rect dove = {QUADRO_X, 0, 768, 567};
    SDL_Surface *immagine = nome ? carica(nome) : NULL;
    for (int f = FORZA_PRIMA; f <= FORZA_ULTIMA; ++f) { dissolvi(immagine, dove, f); pausa(40); }
    if (immagine) SDL_FreeSurface(immagine);
}

/* La scritta si mescola con lo sfondo (o esclusivo), come nell'originale. */
static void mescola(const SDL_Surface *immagine, int x, int y) {
    for (int dy = 0; dy < immagine->h; ++dy) {
        uint32_t *tela = (uint32_t *)((uint8_t *)s.tela->pixels + (y + dy) * s.tela->pitch) + x;
        const uint32_t *nuovi = (const uint32_t *)((const uint8_t *)immagine->pixels + dy * immagine->pitch);
        for (int dx = 0; dx < immagine->w; ++dx) tela[dx] = (tela[dx] ^ nuovi[dx]) | 0xff000000u;
    }
    s.ritoccata = 1;
}

void avviso_lampeggiante(const char *nome, int volte) {
    SDL_Surface *avviso = carica(nome);
    while (volte-- > 0) {
        if (avviso) mescola(avviso, 65, 500);
        pausa(150);
        incolla(NULL, 65, 500, 670, 58);
        pausa(150);
    }
    if (avviso) SDL_FreeSurface(avviso);
}

/* Lo spazio fra due parole (almeno cinque colonne scure) piu' vicino a x. */
static int spazio_vicino(const SDL_Surface *immagine, int x) {
    enum { SPAZIO = 5, SCURO = 20 };
    int migliore = x, distanza = immagine->w, scure = 0;
    for (int colonna = 0; colonna < immagine->w; ++colonna) {
        int scura = 1;
        for (int y = 0; y < immagine->h && scura; ++y) {
            uint32_t c = ((const uint32_t *)((const uint8_t *)immagine->pixels + y * immagine->pitch))[colonna];
            scura = (c >> 16 & 255) <= SCURO && (c >> 8 & 255) <= SCURO && (c & 255) <= SCURO;
        }
        scure = scura ? scure + 1 : 0;
        if (scure >= SPAZIO && abs(colonna - 1 - x) < distanza) {
            migliore = colonna - 1;
            distanza = abs(migliore - x);
        }
    }
    return migliore;
}

/* La scritta della presentazione passa da destra a sinistra in tre pezzi,
   due punti per volta. L'originale taglia sempre alle colonne 475 e 1455: qui
   si taglia nello spazio piu' vicino, perche' la scritta puo' cambiare. */
void titolo_scorrevole(const char *nome) {
    enum { SI_FERMA_A = 266 };
    SDL_Surface *titolo = carica(nome);
    if (!titolo) return;
    int tagli[4] = {0, spazio_vicino(titolo, 475), spazio_vicino(titolo, 1455), titolo->w};
    uint32_t prossimo = SDL_GetTicks();
    for (int i = 0; i < 3; ++i) {
        int larga = tagli[i + 1] - tagli[i];
        int corsa = LARGHEZZA + (i < 2 ? larga + 1 : -SI_FERMA_A);
        for (int fatta = 2; fatta <= corsa; fatta += 2) {
            SDL_Rect parte = {tagli[i], 0, larga, TITOLO_A};
            SDL_Rect dove = {LARGHEZZA - fatta, TITOLO_Y, larga, TITOLO_A};
            SDL_BlitSurface(titolo, &parte, s.tela, &dove);
            s.ritoccata = 1;
            if (salta_richiesto()) { SDL_FreeSurface(titolo); return; }
            /* Si conta dall'inizio, cosi' i ritardi non si sommano. */
            prossimo += 10;
            int32_t resta = (int32_t)(prossimo - SDL_GetTicks());
            if (resta < -200) prossimo = SDL_GetTicks();
            aspetta(resta > 0 ? (uint32_t)resta : 0u, 0);
        }
    }
    SDL_FreeSurface(titolo);
}

/* Gioca un filmato fino in fondo. ESC lo ferma e chiede se uscire. */
void filmato(const char *nome) {
    uint32_t ultimo = 0;
    int saltato = 0;
    media_stop_voice(s.audio);
    if (media_video_start(&s.film, monitor_finestra(), nome)) {
        while (!media_video_update(&s.film)) {
            if (raccogli()) {
                media_video_pause(&s.film, 1);
                chiedi_uscita();
                media_video_pause(&s.film, 0);
            }
            const void *fotogramma = media_video_frame(&s.film);
            if (s.vuole_monitor && fotogramma) {
                media_video_pause(&s.film, 1);
                menu_monitor();
                media_video_pause(&s.film, 0);
            }
            s.vuole_monitor = 0;
            /* INVIO nell'Estesa salta il filmato. */
            for (int i = 0; s.esteso && i < s.numero_tasti; ++i)
                if (s.tasti[i] == '\r') saltato = 1;
            if (saltato) { s.numero_tasti = 0; break; }
            if (fotogramma && SDL_GetTicks() - ultimo >= 16) {
                ultimo = SDL_GetTicks();
                monitor_mostra(fotogramma);
            }
            SDL_Delay(2);
        }
        media_video_stop(&s.film);
    }
    pulisci();
}

/* ---- Per i giochi dell'Estesa ------------------------------------------- */

/* Qui sotto le lettere si vede quello che c'era: servono righe fitte. */
void scritta(int x, int y, const char *testo, uint32_t rgb) {
    for (; *testo && x + CELLA_L <= LARGHEZZA; x += CELLA_L) {
        const uint8_t *punti = forma(lettera(&testo));
        for (int dy = 0; dy < CELLA_A; ++dy) {
            if (y + dy < 0 || y + dy >= ALTEZZA || x < 0) continue;
            uint32_t *linea = (uint32_t *)((uint8_t *)s.tela->pixels + (y + dy) * s.tela->pitch) + x;
            for (int dx = 0; dx < CELLA_L; ++dx)
                if (punti[dy] & (0x80 >> dx)) linea[dx] = 0xff000000u | rgb;
        }
    }
    s.ritoccata = 1;
}

void quadratino(int x, int y, uint32_t rgb) {
    SDL_Rect dove = {x, y, CELLA_L, CELLA_A};
    SDL_FillRect(s.tela, &dove, 0xff000000u | rgb);
    s.ritoccata = 1;
}

void schermo_metti_da_parte(void) {
    if (s.da_parte.tela) SDL_FreeSurface(s.da_parte.tela);
    s.da_parte.tela = SDL_ConvertSurface(s.tela, s.tela->format, 0);
    s.da_parte.riga = s.riga; s.da_parte.colonna = s.colonna;
    s.da_parte.prima = s.prima; s.da_parte.ultima = s.ultima;
    s.da_parte.colore = s.colore;
}

void schermo_riprendi(void) {
    if (!s.da_parte.tela) return;
    SDL_SetSurfaceBlendMode(s.da_parte.tela, SDL_BLENDMODE_NONE);
    SDL_BlitSurface(s.da_parte.tela, NULL, s.tela, NULL);
    SDL_FreeSurface(s.da_parte.tela);
    s.da_parte.tela = NULL;
    s.riga = s.da_parte.riga; s.colonna = s.da_parte.colonna;
    s.prima = s.da_parte.prima; s.ultima = s.da_parte.ultima;
    s.colore = s.da_parte.colore;
    s.numero_tasti = 0;
    s.ritoccata = 1;
}

/* ---- Apertura e chiusura ------------------------------------------------ */

int schermo_apri(GameAudio *audio) {
    s.audio = audio;
    s.tela = SDL_CreateRGBSurfaceWithFormat(0, LARGHEZZA, ALTEZZA, 32, SDL_PIXELFORMAT_ARGB8888);
    if (s.tela) s.pennello = SDL_CreateSoftwareRenderer(s.tela);
    if (!s.tela || !s.pennello) return 0;
    SDL_SetSurfaceBlendMode(s.tela, SDL_BLENDMODE_NONE);
    s.prima = 1; s.ultima = RIGHE;
    s.colore = AZZURRO;
    pulisci();
    return 1;
}

int schermo_gioca(void (*capitolo)(void)) {
    if (setjmp(s.uscita)) {
        media_video_stop(&s.film);
        return 0;
    }
    capitolo();
    return 1;
}

void schermo_chiudi(void) {
    if (s.da_parte.tela) SDL_FreeSurface(s.da_parte.tela);
    if (s.pennello) SDL_DestroyRenderer(s.pennello);
    if (s.tela) SDL_FreeSurface(s.tela);
    memset(&s, 0, sizeof(s));
}
