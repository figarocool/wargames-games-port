#ifndef WARGAME_CLASSICA_H
#define WARGAME_CLASSICA_H

#include <SDL.h>
#include <SDL_ttf.h>
#include "../media.h"

/* I capitoli di testo della versione Classica, nell'ordine dell'originale. */
typedef enum {
    CAPITOLO_NUMERI,       /* lista dei numeri, banca, Pan Am */
    CAPITOLO_LOGON,        /* primo collegamento al WOPR */
    CAPITOLO_SALUTO,       /* "Shall we play a game?" */
    CAPITOLO_RICHIAMATA,   /* il WOPR richiama David */
    CAPITOLO_MCKITTRICK,   /* il terminale verde */
    CAPITOLO_LOGON_FINALE,
    CAPITOLO_TRIS,
    CAPITOLO_FINALE
} Capitolo;

/* Gioca un capitolo intero. Restituisce 0 se il gioco deve chiudersi. */
int classica_gioca(Capitolo capitolo, SDL_Renderer *disegno, TTF_Font *carattere,
                   GameAudio *audio, int italiano);

#endif
