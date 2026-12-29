#ifndef WARGAME_EXTENDED_H
#define WARGAME_EXTENDED_H

/*
 * I giochi in piu' della versione Estesa. Ognuno ha tre funzioni: preparati,
 * rispondi a una riga scritta dal giocatore, disegnati. Li fa girare ponte.c,
 * che li apre sopra la storia e poi ci ritorna.
 */

#include <SDL.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    EXTRA_NESSUNO, EXTRA_BANCA, EXTRA_PANAM, EXTRA_SCACCHI,
    EXTRA_LABIRINTO, EXTRA_BLACKJACK, EXTRA_POKER
} Extra;

/* Gioca finche' il giocatore non esce, poi rimette lo schermo com'era. */
void extra_gioca(Extra quale);

typedef struct App App;

/* Quello che i giochi possono chiedere a ponte.c */
void app_draw_text(App *a, const char *text, int x, int y, SDL_Color color);
void app_draw_block_cursor(App *a, int x, int y, SDL_Color color);
void app_play_sound(App *a, const char *name);
int app_get_lang(const App *a); /* 1 = italiano */
const char *app_get_input(const App *a);
void app_leave(App *a);         /* torna alla storia */

void ext_bank_init(App *a);
void ext_bank_submit(App *a, const char *input);
void ext_bank_update(App *a);
void ext_bank_render(App *a);

void ext_panam_init(App *a);
void ext_panam_submit(App *a, const char *input);
void ext_panam_render(App *a);

void ext_chess_init(App *a);
void ext_chess_submit(App *a, const char *input);
void ext_chess_render(App *a);

void ext_maze_init(App *a);
void ext_maze_key(App *a, SDL_Keycode key);
void ext_maze_submit(App *a, const char *input);
void ext_maze_render(App *a);

void ext_cards_init(App *a, int is_poker);
void ext_cards_submit(App *a, const char *input);
void ext_cards_render(App *a);

#endif
