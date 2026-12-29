#ifndef WARGAME_SCHERMO_H
#define WARGAME_SCHERMO_H

/*
 * Lo schermo di testo del gioco originale: 100 colonne per 37 righe,
 * celle di 8x16 punti, dentro una finestra di 800x600.
 *
 * Tutto quello che il gioco scrive o disegna passa da qui, cosi' ogni lettera
 * cade per forza nella stessa griglia dell'originale.
 *
 * I capitoli sono scritti "di fila", come nel programma originale: chi chiama
 * pausa() o leggi_riga() resta fermo, e intanto qui si aggiornano finestra e
 * tastiera. Le righe e le colonne partono da 1; 0 vuol dire "lascia com'e'".
 */

#include <SDL.h>
#include <stdint.h>
#include "../media.h"

#define COLONNE 100
#define RIGHE 37

#define AZZURRO 0x83edf0u
#define VERDE 0x00d000u        /* terminale di McKittrick */
#define VERDE_CHIARO 0x00f000u /* dal NORAD in poi */

int schermo_apri(SDL_Renderer *disegno, GameAudio *audio);
void schermo_scegli(int italiano, int esteso);
/* Gioca un capitolo. Restituisce 0 se il giocatore ha chiesto di uscire. */
int schermo_gioca(void (*capitolo)(void));
void schermo_chiudi(void);
int schermo_italiano(void);
/* Vero nella versione Estesa: ci sono i giochi in piu' e INVIO salta le attese. */
int schermo_esteso(void);
GameAudio *schermo_audio(void);

/* Testo */
void pulisci(void);
void posiziona(int riga, int colonna);
int riga_corrente(void);
int colonna_corrente(void);
void zona_scorrimento(int prima, int ultima);
void colore(uint32_t rgb);
void scrivi(const char *testo);      /* resta sulla riga */
void scrivi_riga(const char *testo); /* poi va a capo */
void cursore(void);                  /* blocco pieno, senza avanzare */

/* Attese */
void pausa(uint32_t ms);        /* un tasto gia' premuto la accorcia */
void pausa_fissa(uint32_t ms);  /* dura sempre tutta */
void pausa_secondi(int secondi);
void attendi_voce(void);
void attendi_tasto(void);

/* Tastiera */
void svuota_tasti(void);
uint32_t prossimo_tasto(void);  /* 0 se non ce ne sono */
int freccia_premuta(int giu);
int salta_richiesto(void);      /* solo Estesa: e' stato premuto INVIO */
/* Con le frecce in coda, prossimo_tasto() restituisce anche questi codici. */
enum { TASTO_SU = 0xe000, TASTO_GIU, TASTO_SINISTRA, TASTO_DESTRA };
void frecce_in_coda(int si);
extern char risposta[128];      /* l'ultima riga scritta dal giocatore */

/* Come va lasciato il cursore da leggi_riga() */
typedef enum { RIGA_NUDA, RIGA_CON_CURSORE, RIGA_ANCHE_VUOTA } ModoRiga;
void leggi_riga(ModoRiga modo);

/* Scritture animate */
typedef enum { CODA_NIENTE, CODA_SPAZIO, CODA_A_CAPO_COL2, CODA_A_CAPO_COL1 } Coda;
void scrivi_a_macchina(const char *testo, int lettere_per_volta, int stessa_riga, Coda coda);
void parla(const char *testo, const char *voce); /* ^ = a capo */

/* Immagini e filmati */
SDL_Renderer *schermo_pennello(void); /* linee e punti sulla tela, nel colore in uso */
void schermo_ritoccato(void);         /* da chiamare dopo aver usato il pennello */
void cartello(const char *nome);           /* lo mostra e basta */
void cartello_basso(const char *nome);     /* in fondo; NULL lo toglie */
void cartello_via(void);
void cartello_breve(const char *nome);     /* 1,25 secondi, poi pulisce */
void cartello_fermo(const char *nome);     /* 4 secondi, poi pulisce */
void cartello_sfumato(const char *nome, int secondi);
void foto_sfumata(const char *foto, const char *cartello, int secondi);
void quadro(const char *nome);             /* immagine a tutto schermo */
void quadro_sfumato(const char *nome);     /* NULL = verso il nero */
void avviso_lampeggiante(const char *nome, int volte);
void titolo_scorrevole(const char *nome);
void filmato(const char *nome);

/* Scritte in un punto qualsiasi e a colori, per i giochi dell'Estesa */
void scritta(int x, int y, const char *testo, uint32_t rgb);
void quadratino(int x, int y, uint32_t rgb);
/* Mettono da parte e poi ridanno lo schermo che c'era prima del gioco. */
void schermo_metti_da_parte(void);
void schermo_riprendi(void);

/* Pannello GAME TIME in fondo allo schermo */
void pannello_tempo(int secondo_terminale);
void pannello_tempo_ferma(void);
void pannello_tempo_aggiorna(uint32_t rgb);

/* I tre numeri che lampeggiano mentre si aspetta il LOGON finale */
void numeri_lampeggianti(int acceso);

#endif
