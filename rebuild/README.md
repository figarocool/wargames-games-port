# WarGames in C: com'è fatto

Riscrittura in C (C11 + SDL2) del gioco per PC *WarGames*, fatto in FreeBASIC da
**Franco Togliatto** e riscritto ed esteso da **Stefano Basile** per
**8Byte Software** (2026).

## Classica ed Estesa

Le due versioni giocano la **stessa storia**, con lo stesso codice:

- la **Classica** è uguale all'originale, senza aggiunte;
- l'**Estesa** è la Classica con più cose: la banca e la Pan Am rispondono
  davvero, scacchi, labirinto, blackjack, poker e tris si giocano quando si
  nominano a Joshua (`games` li elenca), INVIO salta filmati e attese lunghe.

L'italiano segue le stesse regole con i testi tradotti, e accetta anche le
risposte inglesi del film.

## Il codice

| File | Cosa contiene |
| --- | --- |
| `src/main.c` | finestra, menu iniziale, capitoli uno dopo l'altro |
| `src/classica/schermo.c` | lo schermo di testo 100×37: ogni lettera, attesa, tasto e immagine passa da qui |
| `src/classica/caratteri.h` | la forma delle lettere, uguale su ogni computer |
| `src/classica/inizio.c` | presentazione, ricerca dei numeri, profilo salvato |
| `src/classica/classica.c` | numeri, LOGON, dialoghi, tris, finale |
| `src/classica/simulazione.c` | pagine di rete e guerra termonucleare globale |
| `src/classica/norad.c` | dalla fuga al NORAD |
| `src/extended/` | i giochi in più; `ponte.c` li apre sopra la storia |
| `src/monitor.c` | la finestra e il monitor a fosfori |
| `src/media.c` | suoni, voci e filmati |

Le aggiunte si aprono dalla storia solo dopo un controllo `schermo_esteso()`:
senza quel controllo, in `src/classica` va solo quello che fa l'originale.

## Monitor (F1)

F1 apre in qualsiasi momento il menu del monitor: display normale, fosfori verdi,
fosfori ambra, Commodore e monitor a colori, con effetto pieno, leggero o spento.
F11 passa da schermo intero a finestra. Le scelte restano in `monitor.cfg`.
La prima volta parte coi fosfori verdi, come Netshacker; il display normale è
identico all'originale. I fosfori usano la
scheda grafica (OpenGL 2.1): se non c'è, resta il display normale.

## Compilare e avviare

```sh
sudo apt install build-essential pkg-config libsdl2-dev libsdl2-mixer-dev libx11-dev libgl-dev ffmpeg
make
./wargame-c
```

Le immagini e i suoni stanno nelle cartelle sorelle `Gfx/`, `Snd/`, `Vid/` e
`Wopr/`. Su Linux e Mac i filmati usano il programma `ffmpeg`; su Windows il
lettore di Windows. Se manca, il gioco va avanti senza filmato.

`Wargames.cfg` ricorda chi ha già visto presentazione e ricerca dei numeri: dopo
una settimana si rivedono, oppure basta cancellarlo. Se il WOPR chiude la linea,
riaprendo entro due minuti si torna subito al LOGON.

## Controllo automatico con l'originale

```sh
python3 tools/confronto.py prova              # circa tre minuti
python3 tools/confronto.py prova --estesa     # la stessa storia, versione Estesa
python3 tools/confronto.py prova tris finale  # solo alcune scene
python3 tools/confronto.py prova partita-classica partita-estesa  # partite intere
python3 tools/confronto.py cattura            # rifà i riferimenti (Wargames.exe e Wine)
```

Gioca le scene di `scene_classica.json` su schermi virtuali e senza audio.
Confronta punto per punto le schermate ferme, e ordine e durata delle immagini
nelle parti che scorrono da sole, con quelle dell'originale in `riferimenti/`.
Le differenze finiscono in `evidence/ultima-prova/`. Servono `xvfb`, `xdotool`,
`python3-numpy` e `python3-pil`.

Non controlla: suoni e voci, i fotogrammi dei filmati, le singole posizioni della
scritta che scorre nella presentazione, le schermate italiane e quelle aggiunte
dall'Estesa (senza originale: le foto sono da guardare a occhio).

I cartelli italiani si rifanno con `python3 tools/cartelli_italiani.py`.

`WARGAME_COMPARE_START` fa partire da un capitolo (i nomi sono in `src/main.c`),
`WARGAME_LANG=it|en` salta il menu, `WARGAME_EXTENDED=1` sceglie l'Estesa,
`WARGAME_WINDOWED=1` evita lo schermo intero.

Gli altri programmi in `tools/`, `scenarios/`, `evidence/` e `PORTING_AUDIT.md`
riguardano il vecchio motore e non funzionano più con questo.

## Licenza

Codice: [GPLv3](../LICENSE). Le forme delle lettere vengono dal carattere
*Px IBM VGA8* di VileR ([int10h.org](https://int10h.org/oldschool-pc-fonts/)),
licenza CC BY-SA 4.0.
