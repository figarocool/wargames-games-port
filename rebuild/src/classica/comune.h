#ifndef WARGAME_COMUNE_H
#define WARGAME_COMUNE_H

/* Quello che serve a piu' di un capitolo. */
#include "classica.h"
#include "schermo.h"

/* Testo nella lingua scelta */
#define T(inglese, italiana) (schermo_italiano() ? (italiana) : (inglese))

/* Confronti con l'ultima risposta. Le parole sono separate da |; quelle
   italiane si aggiungono alle inglesi. */
int e_uguale(const char *inglesi, const char *italiane);
int comincia(const char *inglesi, const char *italiane);
int finisce(const char *inglesi, const char *italiane);
void dimentica(void);

void suona(const char *nome);
void zitto(void);
void scrivi_a(int riga, int colonna, const char *testo);
void trattini(int quanti);
void accesso_negato(void);
void fine_del_gioco(void);

/* Numeri a caso fra 0 e 1, nella stessa sequenza dell'originale. */
double caso(void);

/* Il gioco si ricorda chi e' gia' stato qui (Wargames.cfg). */
int profilo_assente(void);
int profilo_scansione_fatta(void);
int profilo_ricollegato(void); /* linea caduta da meno di due minuti */
void profilo_dimentica(void);
void profilo_scrivi_scansione(void);
void profilo_scrivi_linea_caduta(void);

/* I capitoli, nell'ordine dell'originale */
void capitolo_intro(void);
void capitolo_scansione(void);
void capitolo_rete(void);
void capitolo_simulazione(void);
void capitolo_norad(void);

#endif
