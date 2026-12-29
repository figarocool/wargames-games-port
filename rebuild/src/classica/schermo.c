#define _POSIX_C_SOURCE 200809L
#include "schermo.h"

#include <math.h>
#include <setjmp.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

enum {
    LARGHEZZA = 800, ALTEZZA = 600, CELLA_L = 8, CELLA_A = 16,
    CARTELLO_L = 505, CARTELLO_A = 40, CARTELLO_X = 147, CARTELLO_Y = 280,
    USCITA_X = 223, USCITA_Y = 275,
    PANNELLO_X = 88, PANNELLO_Y = 544, PANNELLO_L = 592,
    BLOCCO_PIENO = 0x2588,
    MAX_TASTI = 64, MAX_FORME = 256, MAX_RISPOSTA = 49
};

char risposta[128];

static struct {
    SDL_Renderer *disegno;   /* la finestra */
    SDL_Texture *vetro;      /* copia della tela mandata alla finestra */
    SDL_Surface *tela;       /* l'immagine 800x600 su cui si scrive */
    SDL_Renderer *pennello;  /* per tracciare linee sulla tela */
    TTF_Font *carattere;
    GameAudio *audio;
    int italiano;
    int ritoccata;
    int riga, colonna, prima, ultima;
    uint32_t colore;
    uint32_t tasti[MAX_TASTI];
    int numero_tasti;
    int freccia[2];
    int domanda_aperta;
    jmp_buf uscita;
} s;

/* Forme delle lettere gia' disegnate: un bit per punto. */
static struct { uint32_t codice; uint8_t punti[CELLA_A]; } forme[MAX_FORME];
static int numero_forme;

static struct { int acceso, secondo; uint32_t partenza; } tempo;
static struct { int stato; long secondo; } lampeggio;

int schermo_italiano(void) { return s.italiano; }
GameAudio *schermo_audio(void) { return s.audio; }
SDL_Renderer *schermo_pennello(void) {
    SDL_SetRenderDrawColor(s.pennello, (Uint8)(s.colore >> 16), (Uint8)(s.colore >> 8), (Uint8)s.colore, 255);
    return s.pennello;
}
void schermo_ritoccato(void) { s.ritoccata = 1; }

/* ---- Finestra e tastiera ------------------------------------------------ */

static void mostra(void) {
    SDL_UpdateTexture(s.vetro, NULL, s.tela->pixels, s.tela->pitch);
    SDL_SetRenderDrawColor(s.disegno, 0, 0, 0, 255);
    SDL_RenderClear(s.disegno);
    SDL_RenderCopy(s.disegno, s.vetro, NULL, NULL);
    SDL_RenderPresent(s.disegno);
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
        case SDLK_RETURN: case SDLK_KP_ENTER: aggiungi_tasto('\r'); break;
        case SDLK_BACKSPACE: aggiungi_tasto('\b'); break;
        case SDLK_UP: s.freccia[0] = 1; break;
        case SDLK_DOWN: s.freccia[1] = 1; break;
        default: break;
        }
    }
    return esc;
}

static void aggiorna(void) {
    if (raccogli()) chiedi_uscita();
    if (s.ritoccata) mostra();
}

void svuota_tasti(void) { aggiorna(); s.numero_tasti = 0; }

uint32_t prossimo_tasto(void) {
    aggiorna();
    if (!s.numero_tasti) return 0;
    uint32_t primo = s.tasti[0];
    memmove(s.tasti, s.tasti + 1, sizeof(s.tasti[0]) * (size_t)--s.numero_tasti);
    return primo;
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
    struct timespec ora;
    clock_gettime(CLOCK_REALTIME, &ora);
    return (double)(ora.tv_sec % 86400) + (double)ora.tv_nsec / 1e9;
}

/* L'originale arrotonda l'ora al secondo e poi conta: un'attesa di 4 secondi
   ne dura fra 3,5 e 4,5. */
void pausa_secondi(int secondi) {
    double fine = nearbyint(orologio()) + secondi;
    while (orologio() < fine && fine - orologio() < secondi + 2) aspetta(20, 0);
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
    for (int i = 0; i < numero_forme; ++i)
        if (forme[i].codice == codice) return forme[i].punti;
    static uint8_t vuota[CELLA_A];
    if (numero_forme == MAX_FORME) return vuota;
    forme[numero_forme].codice = codice;
    uint8_t *punti = forme[numero_forme++].punti;
    memset(punti, codice == BLOCCO_PIENO ? 0xff : 0, CELLA_A);
    if (codice == BLOCCO_PIENO || codice == ' ') return punti;
    char testo[5] = {0};
    if (codice < 0x80) testo[0] = (char)codice;
    else if (codice < 0x800) {
        testo[0] = (char)(0xc0 | codice >> 6);
        testo[1] = (char)(0x80 | (codice & 0x3f));
    } else {
        testo[0] = (char)(0xe0 | codice >> 12);
        testo[1] = (char)(0x80 | (codice >> 6 & 0x3f));
        testo[2] = (char)(0x80 | (codice & 0x3f));
    }
    SDL_Surface *disegnata = TTF_RenderUTF8_Solid(s.carattere, testo, (SDL_Color){255, 255, 255, 255});
    if (!disegnata) return punti;
    for (int y = 0; y < CELLA_A && y < disegnata->h; ++y)
        for (int x = 0; x < CELLA_L && x < disegnata->w; ++x)
            if (((uint8_t *)disegnata->pixels)[y * disegnata->pitch + x]) punti[y] |= (uint8_t)(0x80 >> x);
    SDL_FreeSurface(disegnata);
    return punti;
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

void cartello(const char *nome) {
    SDL_Surface *immagine = carica(nome);
    if (!immagine) return;
    SDL_Rect dove = {CARTELLO_X, CARTELLO_Y, 0, 0};
    SDL_Rect parte = {0, 0, CARTELLO_L, CARTELLO_A};
    SDL_BlitSurface(immagine, &parte, s.tela, &dove);
    SDL_FreeSurface(immagine);
    s.ritoccata = 1;
}

void cartello_via(void) {
    SDL_Rect dove = {CARTELLO_X, CARTELLO_Y, CARTELLO_L, CARTELLO_A};
    SDL_FillRect(s.tela, &dove, 0xff000000u);
    s.ritoccata = 1;
}

void cartello_breve(const char *nome) { cartello(nome); pausa_fissa(1250); pulisci(); }
void cartello_fermo(const char *nome) { cartello(nome); pausa_secondi(4); pulisci(); }

/* Un passo di dissolvenza: avvicina la tela all'immagine (NULL = nero). */
static void dissolvi(const SDL_Surface *immagine, int forza) {
    for (int y = 0; y < CARTELLO_A; ++y) {
        uint32_t *tela = (uint32_t *)((uint8_t *)s.tela->pixels + (CARTELLO_Y + y) * s.tela->pitch) + CARTELLO_X;
        const uint32_t *nuovi = immagine && y < immagine->h
            ? (const uint32_t *)((const uint8_t *)immagine->pixels + y * immagine->pitch) : NULL;
        for (int x = 0; x < CARTELLO_L; ++x) {
            uint32_t arrivo = nuovi && x < immagine->w ? nuovi[x] : 0u, misto = 0xff000000u;
            for (int spostamento = 0; spostamento < 24; spostamento += 8) {
                int da = (int)(tela[x] >> spostamento & 255), a = (int)(arrivo >> spostamento & 255);
                int nuovo = da + (int)floor((a - da) * (forza + 1) / 256.0);
                misto |= (uint32_t)nuovo << spostamento;
            }
            tela[x] = misto;
        }
    }
    s.ritoccata = 1;
}

void cartello_sfumato(const char *nome, int secondi) {
    SDL_Surface *immagine = carica(nome);
    for (int forza = 11; forza <= 40; ++forza) { dissolvi(immagine, forza); pausa(40); }
    pausa_secondi(secondi);
    for (int forza = 11; forza <= 40; ++forza) { dissolvi(NULL, forza); pausa(40); }
    if (immagine) SDL_FreeSurface(immagine);
}

/* Gioca un filmato fino in fondo. ESC chiede se uscire, come altrove. */
void filmato(const char *nome) {
    MediaPlayer lettore;
    media_stop_voice(s.audio);
    if (media_video_start(&lettore, s.disegno, nome)) {
        while (!media_video_update(&lettore)) {
            if (raccogli()) {
                /* La domanda puo' chiudere il gioco: prima si ferma il filmato. */
                media_video_stop(&lettore);
                pulisci();
                chiedi_uscita();
                break;
            }
            media_video_draw(&lettore, s.disegno);
            SDL_Delay(2);
        }
    }
    pulisci();
}

/* ---- Apertura e chiusura ------------------------------------------------ */

int schermo_gioca(SDL_Renderer *disegno, TTF_Font *carattere, GameAudio *audio,
                  int italiano, void (*capitolo)(void)) {
    if (!s.tela) {
        s.disegno = disegno;
        s.carattere = carattere;
        s.tela = SDL_CreateRGBSurfaceWithFormat(0, LARGHEZZA, ALTEZZA, 32, SDL_PIXELFORMAT_ARGB8888);
        s.vetro = SDL_CreateTexture(disegno, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                                    LARGHEZZA, ALTEZZA);
        if (s.tela) s.pennello = SDL_CreateSoftwareRenderer(s.tela);
        if (!s.tela || !s.vetro || !s.pennello) {
            fprintf(stderr, "Schermo della Classica non disponibile: %s\n", SDL_GetError());
            return 0;
        }
        s.prima = 1; s.ultima = RIGHE;
        s.colore = AZZURRO;
        pulisci();
    }
    s.audio = audio;
    s.italiano = italiano;
    s.numero_tasti = 0;
    s.freccia[0] = s.freccia[1] = 0;
    s.ritoccata = 1;
    if (setjmp(s.uscita)) return 0;
    capitolo();
    return 1;
}

void schermo_chiudi(void) {
    if (s.pennello) SDL_DestroyRenderer(s.pennello);
    if (s.vetro) SDL_DestroyTexture(s.vetro);
    if (s.tela) SDL_FreeSurface(s.tela);
    memset(&s, 0, sizeof(s));
}
