#ifndef WARGAME_CLASSICA_H
#define WARGAME_CLASSICA_H

/* I capitoli della storia, nell'ordine dell'originale. */
typedef enum {
    CAPITOLO_INTRO,
    CAPITOLO_SCANSIONE,    /* prefissi e ricerca dei numeri */
    CAPITOLO_NUMERI,       /* lista dei numeri, banca, Pan Am */
    CAPITOLO_LOGON,        /* primo collegamento al WOPR */
    CAPITOLO_RETE,         /* le pagine che lampeggiano */
    CAPITOLO_SALUTO,       /* "Shall we play a game?" */
    CAPITOLO_SIMULAZIONE,  /* guerra termonucleare globale */
    CAPITOLO_RICHIAMATA,   /* il WOPR richiama David */
    CAPITOLO_MCKITTRICK,   /* il terminale verde */
    CAPITOLO_NORAD,
    CAPITOLO_LOGON_FINALE,
    CAPITOLO_TRIS,
    CAPITOLO_FINALE,
    CAPITOLI
} Capitolo;

/* Legge Wargames.cfg: decide se rivedere presentazione e scansione. */
void classica_leggi_profilo(void);
void classica_senza_profilo(void);

/* Gioca un capitolo intero. Restituisce 0 se il gioco deve chiudersi. */
int classica_gioca(Capitolo capitolo);

#endif
