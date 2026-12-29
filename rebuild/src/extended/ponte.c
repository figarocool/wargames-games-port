/* Fa girare i giochi dell'Estesa sopra lo schermo della storia. */
#include "extended.h"
#include "../classica/schermo.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

struct App {
    char scritto[128];
    int uscito;
};

static uint32_t rgb(SDL_Color c) { return (uint32_t)c.r << 16 | (uint32_t)c.g << 8 | c.b; }

void app_draw_text(App *a, const char *text, int x, int y, SDL_Color color) {
    (void)a;
    scritta(x, y, text, rgb(color));
}
void app_draw_block_cursor(App *a, int x, int y, SDL_Color color) {
    (void)a;
    quadratino(x, y, rgb(color));
}
void app_play_sound(App *a, const char *name) { (void)a; media_sound(schermo_audio(), name); }
int app_get_lang(const App *a) { (void)a; return schermo_italiano(); }
const char *app_get_input(const App *a) { return a->scritto; }
void app_leave(App *a) { a->uscito = 1; }

static void prepara(App *a, Extra quale) {
    switch (quale) {
    case EXTRA_BANCA: ext_bank_init(a); break;
    case EXTRA_PANAM: ext_panam_init(a); break;
    case EXTRA_SCACCHI: ext_chess_init(a); break;
    case EXTRA_LABIRINTO: ext_maze_init(a); break;
    case EXTRA_BLACKJACK: ext_cards_init(a, 0); break;
    case EXTRA_POKER: ext_cards_init(a, 1); break;
    case EXTRA_NESSUNO: a->uscito = 1; break;
    }
}

static void rispondi(App *a, Extra quale, const char *riga) {
    switch (quale) {
    case EXTRA_BANCA: ext_bank_submit(a, riga); break;
    case EXTRA_PANAM: ext_panam_submit(a, riga); break;
    case EXTRA_SCACCHI: ext_chess_submit(a, riga); break;
    case EXTRA_LABIRINTO: ext_maze_submit(a, riga); break;
    case EXTRA_BLACKJACK: case EXTRA_POKER: ext_cards_submit(a, riga); break;
    case EXTRA_NESSUNO: break;
    }
}

static void disegna(App *a, Extra quale) {
    pulisci();
    switch (quale) {
    case EXTRA_BANCA: ext_bank_render(a); break;
    case EXTRA_PANAM: ext_panam_render(a); break;
    case EXTRA_SCACCHI: ext_chess_render(a); break;
    case EXTRA_LABIRINTO: ext_maze_render(a); break;
    case EXTRA_BLACKJACK: case EXTRA_POKER: ext_cards_render(a); break;
    case EXTRA_NESSUNO: break;
    }
}

/* Nel labirinto ci si muove con le frecce, o con W A S D se non si sta
   scrivendo un comando. */
static int passo_nel_labirinto(App *a, uint32_t tasto) {
    static const struct { uint32_t tasto; SDL_Keycode verso; } passi[] = {
        {TASTO_SU, SDLK_UP}, {TASTO_GIU, SDLK_DOWN}, {TASTO_SINISTRA, SDLK_LEFT}, {TASTO_DESTRA, SDLK_RIGHT},
        {'w', SDLK_UP}, {'s', SDLK_DOWN}, {'a', SDLK_LEFT}, {'d', SDLK_RIGHT}
    };
    for (int i = 0; i < 8; ++i) {
        if (passi[i].tasto != tasto || (i >= 4 && a->scritto[0])) continue;
        ext_maze_key(a, passi[i].verso);
        return 1;
    }
    return 0;
}

static void tasto_premuto(App *a, Extra quale, uint32_t tasto) {
    size_t n = strlen(a->scritto);
    if (quale == EXTRA_LABIRINTO && passo_nel_labirinto(a, tasto)) return;
    if (tasto == '\r') {
        char riga[sizeof(a->scritto)];
        memcpy(riga, a->scritto, sizeof(riga));
        a->scritto[0] = 0;
        media_enter_key(schermo_audio());
        rispondi(a, quale, riga);
    } else if (tasto == '\b') {
        if (n) a->scritto[n - 1] = 0;
    } else if (tasto >= ' ' && tasto < 0x7f && n < 60) {
        a->scritto[n] = (char)tasto;
        a->scritto[n + 1] = 0;
        media_type_key(schermo_audio());
    }
}

void extra_gioca(Extra quale) {
    App a = {0};
    srand((unsigned)time(NULL)); /* carte e mosse diverse ogni volta */
    schermo_metti_da_parte();
    zona_scorrimento(1, RIGHE);
    svuota_tasti();
    frecce_in_coda(1);
    prepara(&a, quale);
    while (!a.uscito) {
        uint32_t tasto;
        while (!a.uscito && (tasto = prossimo_tasto())) tasto_premuto(&a, quale, tasto);
        if (quale == EXTRA_BANCA) ext_bank_update(&a);
        if (!a.uscito) disegna(&a, quale);
        pausa_fissa(30);
    }
    frecce_in_coda(0);
    schermo_riprendi();
}
