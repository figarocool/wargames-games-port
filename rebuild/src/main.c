/*
 * WarGames in C: apre la finestra, fa scegliere versione e lingua e gioca i
 * capitoli della storia uno dopo l'altro.
 *
 * Classica ed Estesa giocano la stessa storia (src/classica). L'Estesa in piu'
 * apre i giochi di src/extended e lascia saltare le attese con INVIO.
 */
#include <SDL.h>
#if !defined(_WIN32) && !defined(__APPLE__)
#include <X11/Xlib.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "classica/classica.h"
#include "classica/schermo.h"
#include "extended/extended.h"
#include "media.h"
#include "monitor.h"

static int scelta; /* 1-4, come nel menu */

static void menu(void) {
    enum { AZZURRINO = 0x83edf0, VERDINO = 0x69ffb8, AMBRA = 0xffbf00, BIANCO = 0xffffff };
    scritta(120, 110, "============================================================", AZZURRINO);
    scritta(120, 130, "         WARGAMES (1983/1995) - SYSTEM ARCHITECTURE         ", AMBRA);
    scritta(120, 150, "============================================================", AZZURRINO);
    scritta(140, 195, "SELECT VERSION & LANGUAGE / SCEGLI VERSIONE E LINGUA:", VERDINO);
    scritta(160, 235, "1. ITALIANO (CLASSICO)", AZZURRINO);
    scritta(160, 265, "2. ITALIANO (VERSIONE ESTESA)", BIANCO);
    scritta(160, 295, "3. ENGLISH  (CLASSIC)", AZZURRINO);
    scritta(160, 325, "4. ENGLISH  (EXTENDED)", BIANCO);
    scritta(140, 385, "ENTER CHOICE [1-4] / SCEGLI [1-4]: ", VERDINO);
    quadratino(420, 385, AZZURRINO);
    scritta(140, 441, "F1:  CAMBIA MONITOR / CHANGE MONITOR", AZZURRINO);
    scritta(140, 465, "F11: SCHERMO INTERO / FULL SCREEN", AZZURRINO);
    do {
        scelta = (int)prossimo_tasto() - '0';
        pausa_fissa(10);
    } while (scelta < 1 || scelta > 4);
    pulisci();
}

/* SDL deve usare i colori normali dello schermo, senno' l'azzurro cambia. */
static void scegli_colori_x11(void) {
#if !defined(_WIN32) && !defined(__APPLE__)
    Display *display = XOpenDisplay(NULL);
    if (!display) return;
    Visual *visual = DefaultVisual(display, DefaultScreen(display));
    char numero[32];
    snprintf(numero, sizeof(numero), "0x%lx", (unsigned long)XVisualIDFromVisual(visual));
    SDL_SetHint(SDL_HINT_VIDEO_X11_WINDOW_VISUALID, numero);
    XCloseDisplay(display);
#endif
}

/* Per le prove: WARGAME_COMPARE_START fa partire la storia da un capitolo, o
   apre direttamente un gioco dell'Estesa. */
static const struct { const char *nome; Capitolo capitolo; } partenze[] = {
    {"intro", CAPITOLO_INTRO}, {"phone-scan", CAPITOLO_SCANSIONE}, {"carriers", CAPITOLO_NUMERI},
    {"logon", CAPITOLO_LOGON}, {"network-status", CAPITOLO_RETE}, {"saluto", CAPITOLO_SALUTO},
    {"simulation", CAPITOLO_SIMULAZIONE}, {"modem", CAPITOLO_RICHIAMATA},
    {"mckittrick", CAPITOLO_MCKITTRICK}, {"norad", CAPITOLO_NORAD},
    {"final-logon", CAPITOLO_LOGON_FINALE}, {"tic-tac-toe", CAPITOLO_TRIS}, {"ending", CAPITOLO_FINALE}
};
static const struct { const char *nome; Extra gioco; } giochi[] = {
    {"bank-hack", EXTRA_BANCA}, {"panam-ext", EXTRA_PANAM}, {"chess", EXTRA_SCACCHI},
    {"maze", EXTRA_LABIRINTO}, {"blackjack", EXTRA_BLACKJACK}, {"poker", EXTRA_POKER}
};
static Extra gioco_da_provare;
static void prova_gioco(void) { extra_gioca(gioco_da_provare); }

static void gioca_storia(void) {
    const char *lingua = getenv("WARGAME_LANG"), *estesa = getenv("WARGAME_EXTENDED");
    const char *partenza = getenv("WARGAME_COMPARE_START");
    int primo = CAPITOLO_INTRO;
    if (lingua) {
        schermo_scegli(!SDL_strcasecmp(lingua, "it"), estesa && (!strcmp(estesa, "1") || !strcmp(estesa, "true")));
    } else {
        if (!schermo_gioca(menu)) return;
        schermo_scegli(scelta <= 2, scelta % 2 == 0);
    }
    media_set_language(schermo_audio(), schermo_italiano());
    classica_leggi_profilo();
    for (size_t i = 0; partenza && i < sizeof(giochi) / sizeof(giochi[0]); ++i) {
        if (strcmp(partenza, giochi[i].nome)) continue;
        gioco_da_provare = giochi[i].gioco;
        schermo_gioca(prova_gioco);
        return;
    }
    for (size_t i = 0; partenza && i < sizeof(partenze) / sizeof(partenze[0]); ++i)
        if (!strcmp(partenza, partenze[i].nome)) primo = partenze[i].capitolo;
    if (partenza && primo <= CAPITOLO_SCANSIONE) classica_senza_profilo();
    for (int capitolo = primo; capitolo < CAPITOLI; ++capitolo)
        if (!classica_gioca((Capitolo)capitolo)) return;
}

int main(int argc, char *argv[]) {
    (void)argc; (void)argv;
    static GameAudio audio;
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "SDL non parte: %s\n", SDL_GetError());
        return 1;
    }
    scegli_colori_x11();
    if (!monitor_apri() || !schermo_apri(&audio)) {
        fprintf(stderr, "Finestra non disponibile: %s\n", SDL_GetError());
        return 1;
    }
    media_audio_init(&audio);

    gioca_storia();

    SDL_StopTextInput();
    schermo_chiudi();
    media_audio_close(&audio);
    monitor_chiudi();
    SDL_Quit();
    return 0;
}
