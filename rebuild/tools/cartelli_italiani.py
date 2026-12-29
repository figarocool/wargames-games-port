#!/usr/bin/env python3
"""Disegna i cartelli italiani in Gfx_it, grandi come quelli originali (505x40).

Per cambiare una traduzione si cambia qui la frase e si rilancia il programma.
Il carattere e' Noto Sans, stirato in alto per somigliare a quello originale.
"""
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

CARATTERE = "/usr/share/fonts/truetype/noto/NotoSans-ExtraCondensedBold.ttf"
USCITA = Path(__file__).resolve().parents[2] / "Gfx_it"
FRASI = {
    "1": "Più tardi, quel pomeriggio...",
    "01": "All'improvviso, al NORAD...",
    "02": "Intanto...",
    "03": "Il giorno dopo...",
    "04": "e guardandola cominci ad avere paura...",
    "05": "Qualcosa sulla spazzatura",
    "2": "Tua madre ti chiama",
    "3": "Spegni il computer...  Premi [S]",
    "4": "La tua intrusione nel WOPR finisce al telegiornale",
    "5": "Mentre fai sparire ogni prova, squilla il telefono",
    "6": "Lo colleghi al modem  -  Premi [M]",
    "7": "Il giorno dopo l'FBI ti ferma e ti porta via per interrogarti",
    "8": "Mentre aspetti nell'ufficio di McKittrick, vai al terminale",
    "9": "TI HANNO VISTO ARMEGGIARE COL COMPUTER !!!",
    "10": "Te ne accorgi e ti scolleghi in fretta  -  Premi [Q]",
    "11": "Vieni arrestato per spionaggio e portato via",
    "12": "SEI SCAPPATO !   e più tardi, con Jennifer...",
    "13": "raggiungi Goose Island per vedere Falken",
    "14": "Insieme cercate di convincerlo ad andare al NORAD",
    "15": "e a spiegare agli altri che è tutto un gioco",
    "16": "Ma non ci riuscite, e mentre lasciate l'isola...",
    "17": "Falken vi carica in elicottero e vola verso il NORAD",
    "18": "Al vostro arrivo al NORAD ci si prepara al DEFCON 1",
    "19": "Correte dentro prima che si chiuda il portone blindato",
    "20": "Dentro, si seguono 2400 testate sovietiche in arrivo !",
    "21": "Falken cerca di spiegare la vera situazione...",
    "22": "Il generale Berenger avvisa il presidente: forse non è reale",
    "23": "Decidono di aspettare e vedere se i missili sono veri",
    "24": "TUTTI TIRANO UN SOSPIRO !!!   NESSUN CENTRO COLPITO !",
    "25": "Ma poi Falken nota che Joshua cerca i codici di lancio !",
    "26": "È una corsa per impedire a Joshua di lanciare i missili !",
    "27": "Il maggiore Lamb prova a disarmare i missili...",
    "28": "Lamb dice a McKittrick che il WOPR non lo fa più entrare",
    "29": "McKittrick prova con il suo codice...",
    "30": "Poco dopo...   Joshua ha trovato alcuni codici",
    "31": "All'improvviso capisci che vuole solo giocare",
    "32": "Ora tocca a te: prova a rientrare !",
}

# La scritta che scorre nella presentazione: tre pezzi e la colonna da cui
# partono. Il gioco li fa passare uno per volta, tagliando vicino a 475 e 1455.
TITOLO = {0: "COPYRIGHT (C) 2026 8BYTE SOFTWARE", 490: "GIOCO DI TESTO ISPIRATO AL FILM: TU SEI DAVID LIGHTMAN",
          1470: "PREPARATI A INIZIARE..."}


def titolo():
    tela = Image.new("RGB", (1771, 32), (4, 4, 4))
    inizi = [*TITOLO, tela.width]
    for (x, frase), fine in zip(TITOLO.items(), inizi[1:]):
        lettere = ImageFont.truetype(CARATTERE, 30)
        x0, y0, x1, y1 = lettere.getbbox(frase)
        pezzo = Image.new("L", (x1 - x0, y1 - y0))
        ImageDraw.Draw(pezzo).text((-x0, -y0), frase, font=lettere, fill=255)
        pezzo = pezzo.resize((fine - x - 12, 28), Image.LANCZOS)
        tela.paste((255, 255, 255), (x, 2), pezzo)
    return tela


def cartello(frase):
    lettere = ImageFont.truetype(CARATTERE, 24)
    x0, _, x1, _ = lettere.getbbox(frase)
    larga = x1 - x0
    riga = Image.new("L", (larga, 34))
    ImageDraw.Draw(riga).text((-x0, 0), frase, font=lettere, fill=255)
    riga = riga.resize((min(larga, 497), 46), Image.LANCZOS)
    tela = Image.new("RGB", (505, 40), (4, 4, 4))
    tela.paste((255, 255, 255), ((505 - riga.width) // 2, -4), riga)
    return tela


if __name__ == "__main__":
    for numero, frase in FRASI.items():
        cartello(frase).save(USCITA / f"Wartxt{numero}.dat", "BMP")
    titolo().save(USCITA / "Warints2.dat", "BMP")
    print(f"{len(FRASI)} cartelli in {USCITA}")
