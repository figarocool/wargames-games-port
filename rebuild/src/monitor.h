#ifndef WARGAME_MONITOR_H
#define WARGAME_MONITOR_H

/* La finestra del gioco e il finto monitor a fosfori.
 *
 * Il gioco prepara sempre la stessa immagine di 800x600 punti. Col display
 * normale arriva in finestra cosi' com'e', identica all'originale. Con gli
 * altri monitor la disegna la scheda grafica, con lo stesso effetto di
 * Netshacker: vetro curvo, righe, alone e scia dei fosfori. */
#include <SDL.h>

enum { MONITOR_NORMALE, MONITOR_VERDE, MONITOR_AMBRA, MONITOR_COMMODORE, MONITOR_NERO, QUANTI_MONITOR };
enum { EFFETTO_SPENTO, EFFETTO_LEGGERO, EFFETTO_PIENO, QUANTI_EFFETTI };

int monitor_apri(void);
void monitor_chiudi(void);
SDL_Window *monitor_finestra(void);

/* punti: 800x600, formato ARGB8888. */
void monitor_mostra(const void *punti);
/* Vero se e' ora di ridisegnare anche a immagine ferma (l'effetto si muove). */
int monitor_si_muove(void);

int monitor_tipo(void);
int monitor_effetto(void);
int monitor_schermo_intero(void);
/* Restituiscono 0 se la scheda grafica non ce la fa: resta il display normale. */
int monitor_scegli(int tipo, int effetto);
void monitor_cambia_schermo_intero(void);
void monitor_salva(void);

#endif
