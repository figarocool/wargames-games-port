/* Dalla fuga da McKittrick al NORAD: foto, cartelli, filmati e due LOGON. */
#include "comune.h"

#include <string.h>

/* Qualcuno al NORAD prova a entrare: la parola si scrive da sola. */
static void prova_ad_entrare(const char *parola, uint32_t ritmo) {
    scrivi_a(12, 2, "LOGON:");
    posiziona(28, 2);
    cursore();
    for (const char *p = parola; *p; ++p) {
        const char una[2] = {*p, 0};
        pausa(ritmo);
        scrivi(una);
        cursore();
    }
    pausa(1000);
    posiziona(0, 2);
    scrivi("█");
}

static void modifiche_bloccate(void) {
    for (int i = 0; i < 6; ++i) {
        scrivi_a(14, 41, T("CHANGES LOCKED OUT", "MODIFICHE BLOCCATE"));
        posiziona(0, 41);
        trattini(18);
        scrivi_riga("");
        scrivi_riga("");
        scrivi_riga("");
        scrivi_a(0, 39, T("** IMPROPER REQUEST **", "** RICHIESTA ERRATA **"));
        posiziona(0, 39);
        trattini(22);
        scrivi_riga("");
        scrivi_riga("");
        posiziona(0, 41);
        suona("Waracdnd");
        scrivi(T("** ACCESS DENIED **", "** ACCESSO NEGATO **"));
        pausa(275);
        zitto();
        scrivi_a(0, 41, "                    ");
        scrivi_a(14, 40, "                      ");
        pausa(200);
    }
    pulisci();
}

void capitolo_norad(void) {
    static const struct { const char *foto, *cartello; int secondi; } viaggio[] = {
        {"Wargisld", "Wartxt13", 4}, {"Warpswde", "Wartxt14", 4}, {NULL, "Wartxt15", 4},
        {NULL, "Wartxt16", 4}, {"Warhelic", "Wartxt17", 4}, {"Wardefc1", "Wartxt18", 4},
        {"Wargate", "Wartxt19", 4}, {"War2400", "Wartxt20", 4}, {"Warexpl", "Wartxt21", 4},
        {"Wargenbg", "Wartxt22", 4}, {NULL, "Wartxt23", 4}
    };
    colore(VERDE_CHIARO); /* da qui alla fine non si torna piu' azzurri */
    pausa_secondi(4);
    cartello_fermo("Wartxt12");
    for (size_t i = 0; i < sizeof(viaggio) / sizeof(viaggio[0]); ++i) {
        if (viaggio[i].foto) foto_sfumata(viaggio[i].foto, viaggio[i].cartello, viaggio[i].secondi);
        else cartello_sfumato(viaggio[i].cartello, viaggio[i].secondi);
    }
    pausa_secondi(2);
    filmato("War2");
    pausa_secondi(4);
    cartello_fermo("Wartxt24");
    cartello_fermo("Wartxt25");
    filmato("War3");
    cartello_fermo("Wartxt26");
    cartello_fermo("Wartxt27");

    prova_ad_entrare("proc", 125);
    scrivi_riga("          ");
    modifiche_bloccate();
    cartello_fermo("Wartxt28");
    cartello_fermo("Wartxt29");
    prova_ad_entrare("7KQ 201 McKittrick", 100);
    scrivi_riga("                  ");
    accesso_negato();
    pulisci();
    cartello_fermo("Wartxt30");
    filmato("War4");
    cartello_fermo("Wartxt31");
    cartello_fermo("Wartxt32");
}
