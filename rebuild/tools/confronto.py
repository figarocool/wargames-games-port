#!/usr/bin/env python3
"""Confronta la Classica con il gioco originale, punto per punto.

  confronto.py cattura [scena ...]   fotografa Wargames.exe e salva i riferimenti
  confronto.py prova   [scena ...]   gioca le stesse scene col porting e confronta

Tutto avviene su schermi virtuali e su un'uscita audio finta: non si vede e non
si sente niente. "prova" non ha bisogno di Wine ne' di Wargames.exe: usa le foto
salvate in rebuild/riferimenti. Le scene stanno in rebuild/scene_classica.json.

"prova --estesa" rigioca le scene con la versione Estesa: nella storia deve
essere identica alla Classica, quindi i riferimenti sono gli stessi.

Un passo "foto" confronta una schermata ferma; un passo "segui" registra per un
certo tempo tutto quello che passa sullo schermo e confronta ordine e durate.

Lo schermo si fotografa quando e' fermo, non dopo un tempo fisso: cosi' piccole
differenze di velocita' non falsano il confronto delle immagini.
"""

import argparse
import json
import mmap
import os
import shutil
import signal
import struct
import subprocess
import sys
import tempfile
import threading
import time
import zlib
from concurrent.futures import ThreadPoolExecutor
from difflib import SequenceMatcher
from pathlib import Path

import numpy as np
from PIL import Image

REBUILD = Path(__file__).resolve().parents[1]
GIOCO = REBUILD.parent
RIFERIMENTI = REBUILD / "riferimenti"
ESITI = REBUILD / "evidence" / "ultima-prova"
MAGAZZINO = Path.home() / ".cache" / "wargame-confronto" / "prefisso"
DATI = ("Gfx", "Gfx_it", "Snd", "Vid", "Wopr", "Wopr_it", "fmod.dll")
USCITA_MUTA = f"wargame_muto_{os.getpid()}"

# Le chiamate ai capitoli dentro l'originale, in ordine. Per partire da un
# capitolo si annullano quelle prima, in una copia usa e getta del programma.
CAPITOLI = {
    "intro": 0x412428, "scansione": 0x412432, "numeri": 0x412437, "logon": 0x41243C,
    "rete": 0x412441, "saluto": 0x412446, "simulazione": 0x41244B, "richiamata": 0x412450,
    "mckittrick": 0x412455, "norad": 0x41245A, "logon-finale": 0x41245F, "tris": 0x412464,
    "finale": 0x412469,
}
FILMATO = 0x411800
PULISCI = 0x425350
COLORE_INIZIALE = (0x410E70, 0x410F00)

avviati: list[subprocess.Popen] = []


def avvia(comando, **altro):
    processo = subprocess.Popen(comando, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                                start_new_session=True, **altro)
    avviati.append(processo)
    return processo


def ferma(processo):
    if processo.poll() is None:
        try:
            os.killpg(processo.pid, signal.SIGTERM)
            processo.wait(3)
        except subprocess.TimeoutExpired:
            os.killpg(processo.pid, signal.SIGKILL)
            processo.wait()
        except ProcessLookupError:
            pass


def trova_wineserver():
    for posto in (shutil.which("wineserver"), "/usr/lib/x86_64-linux-gnu/wine/wineserver",
                  "/usr/lib/wine/wineserver", "/opt/wine-stable/bin/wineserver"):
        if posto and Path(posto).exists():
            return posto
    sys.exit("wineserver non trovato: installa Wine")


class Schermo:
    """Uno schermo virtuale 800x600 di cui si legge direttamente la memoria."""

    def __init__(self, cartella):
        lettura, scrittura = os.pipe()
        self.processo = avvia(["Xvfb", "-displayfd", str(scrittura), "-screen", "0", "800x600x24",
                               "-nolisten", "tcp", "-ac", "-fbdir", str(cartella)], pass_fds=[scrittura])
        os.close(scrittura)
        with os.fdopen(lettura) as numero:
            self.nome = ":" + numero.readline().strip()  # la riga puo' arrivare a pezzi
        with open(cartella / "Xvfb_screen0", "rb") as f:
            self.memoria = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
        testa = struct.unpack(">25I", self.memoria[:100])
        self.inizio, self.passo = testa[0] + testa[19] * 12, testa[12]

    def foto(self):
        punti = np.frombuffer(self.memoria, np.uint8, self.passo * 600, self.inizio)
        return punti.reshape(600, self.passo)[:, :3200].reshape(600, 800, 4)[:, :, 2::-1].copy()


def copri(immagine, maschere):
    for x, y, larga, alta in maschere:
        immagine[y:y + alta, x:x + larga] = 0
    return immagine


class Partita:
    TASTI = {" ": "space", "'": "apostrophe", "?": "question", ".": "period", ",": "comma",
             "-": "minus", "!": "exclam", "è": "egrave"}

    def __init__(self, scena, schermo, ambiente, processo):
        self.scena, self.schermo, self.processo = scena, schermo, processo
        self.ambiente = ambiente
        self.foto = {}
        self.film = {}
        self.ultima = np.zeros((600, 800, 3), np.uint8)  # si parte dal nero

    def xdotool(self, *argomenti):
        return subprocess.run(["xdotool", *argomenti], env=self.ambiente, capture_output=True,
                              text=True).stdout.split()

    def aspetta_finestra(self):
        limite = time.time() + 40
        while time.time() < limite:
            trovate = self.xdotool("search", "--onlyvisible", "--name", "^(Prova|Wargames - C.*)$")
            if trovate:
                self.xdotool("windowfocus", trovate[-1])
                return
            time.sleep(0.2)
        raise RuntimeError("la finestra del gioco non si e' aperta")

    def tasto(self, nome):
        self.xdotool("keydown", nome)
        time.sleep(0.07)
        self.xdotool("keyup", nome)
        time.sleep(0.05)

    def guarda(self):
        return copri(self.schermo.foto(), self.scena.get("maschere", []))

    def segui(self, passo):
        """Le immagini passate sullo schermo: [impronta, inizio, durata] in millesimi."""
        minimo, fine = passo.get("minimo", 90), time.time() + passo["segui"]
        maschere = self.scena.get("maschere", []) + passo.get("maschere", [])
        inizio = time.time()
        fila, prima, da, immagine = [], None, 0, None
        if "premi" in passo:  # mentre si registra, per non perdere l'inizio
            threading.Thread(target=self.tasto, args=[passo["premi"]]).start()
        while True:
            foto = copri(self.schermo.foto(), maschere)
            impronta, ora = zlib.crc32(foto), int((time.time() - inizio) * 1000)
            finito = time.time() > fine
            if impronta != prima or finito:
                if prima is not None and ora - da >= minimo:
                    fila.append([prima, da, ora - da])
                    self.foto[f"{passo['nome']}-{len(fila):03}"] = immagine
                prima, da, immagine = impronta, ora, foto
            if finito:
                break
            time.sleep(0.008)
        self.film[passo["nome"]] = fila
        self.ultima = self.guarda()

    def aspetta_fermo(self, quanto, massimo):
        limite = time.time() + massimo
        prima, da = self.guarda(), time.time()
        while time.time() - da < quanto:
            if time.time() > limite:
                raise RuntimeError("lo schermo non si ferma mai")
            time.sleep(0.05)
            ora = self.guarda()
            if not np.array_equal(ora, prima):
                prima, da = ora, time.time()
        return prima

    def gioca(self):
        self.aspetta_finestra()
        for passo in self.scena["passi"]:
            if "attendi" in passo:
                time.sleep(passo["attendi"])
            if "scrivi" in passo:
                for lettera in passo["scrivi"]:
                    self.tasto(self.TASTI.get(lettera, lettera))
                time.sleep(0.15)
                self.ultima = self.guarda()
                self.tasto("Return")
            if "tasto" in passo:
                self.ultima = self.guarda()
                self.tasto(passo["tasto"])
            if "segui" in passo:
                self.segui(passo)
            if "foto" in passo:
                # Prima deve cambiare qualcosa, poi lo schermo deve fermarsi.
                limite = time.time() + passo.get("entro", 45)
                while np.array_equal(self.guarda(), self.ultima):
                    if time.time() > limite:
                        raise RuntimeError(f"prima di '{passo['foto']}' non e' cambiato niente")
                    time.sleep(0.03)
                self.ultima = self.aspetta_fermo(passo.get("ferma", 1.3), passo.get("entro", 45))
                self.foto[passo["foto"]] = self.ultima
                if self.scena.get("lunga"):
                    print(f"       {self.scena['nome']}: {passo['foto']}", flush=True)


def prepara_cartella(cartella, profilo):
    for nome in DATI:
        if (GIOCO / nome).exists():
            (cartella / nome).symlink_to(GIOCO / nome)
    # Il confronto con l'originale si fa col display normale, senza fosfori.
    (cartella / "monitor.cfg").write_text("monitor=0 effetto=2 intero=0\n")
    # Un profilo valido: salta presentazione e scansione, come dopo la prima volta.
    if profilo:
        (cartella / "Wargames.cfg").write_text(f'"nfsctwd","{time.strftime("%m-%d-%Y")}"\r\n')


def prepara_originale(scena, destinazione):
    dati = bytearray((GIOCO / "Wargames.exe").read_bytes())
    pe = struct.unpack_from("<I", dati, 0x3C)[0]
    quante = struct.unpack_from("<H", dati, pe + 6)[0]
    tabella = pe + 24 + struct.unpack_from("<H", dati, pe + 20)[0]
    sezioni = [struct.unpack_from("<4I", dati, tabella + 40 * i + 8) for i in range(quante)]

    def posto(indirizzo):
        for _, virtuale, grande, nel_file in sezioni:
            if virtuale <= indirizzo - 0x400000 < virtuale + grande:
                return indirizzo - 0x400000 - virtuale + nel_file
        raise ValueError(hex(indirizzo))

    for nome, chiamata in CAPITOLI.items():
        if nome == scena["da"]:
            break
        dati[posto(chiamata):posto(chiamata) + 5] = b"\x90" * 5
    # Wine non sa mostrare questi filmati: si saltano da tutte e due le parti.
    # Resta solo la pulizia dello schermo che l'originale fa alla fine.
    salto = struct.pack("<i", PULISCI - (FILMATO + 10))
    corpo = b"\x68\x00\x00\xFF\xFF\xE8" + salto + b"\xC2\x04\x00"
    dati[posto(FILMATO):posto(FILMATO) + len(corpo)] = corpo
    if scena.get("verde"):
        # Nella partita intera qui si arriva gia' in verde, impostato al NORAD.
        inizio, fine = map(posto, COLORE_INIZIALE)
        dove = dati.index(bytes.fromhex("f0ed8300"), inizio, fine)
        dati[dove:dove + 4] = bytes.fromhex("00f00000")
    destinazione.write_bytes(dati)


def magazzino_wine():
    """Il prefisso Wine di partenza. Le copie sono collegamenti, non pesano."""
    if not (MAGAZZINO / "system.reg").exists():
        print("Preparo Wine (solo la prima volta)...", flush=True)
        MAGAZZINO.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory() as cartella:
            schermo = Schermo(Path(cartella))
            ambiente = ambiente_muto(schermo.nome, WINEPREFIX=str(MAGAZZINO))
            subprocess.run(["wineboot", "-i"], env=ambiente, stdout=subprocess.DEVNULL,
                           stderr=subprocess.DEVNULL, timeout=300)
            subprocess.run([trova_wineserver(), "-w"], env=ambiente, timeout=120)
            ferma(schermo.processo)


def ambiente_muto(display, **altro):
    ambiente = {k: v for k, v in os.environ.items()
                if k not in ("WAYLAND_DISPLAY",) and not k.startswith("WARGAME_")}
    ambiente.update(DISPLAY=display, PULSE_SINK=USCITA_MUTA, SDL_VIDEODRIVER="x11",
                    SDL_AUDIODRIVER="dummy", WINEDEBUG="-all",
                    WINEDLLOVERRIDES="winemenubuilder.exe,mscoree,mshtml=d", **altro)
    return ambiente


def gioca_scena(scena, originale, estesa=False):
    with tempfile.TemporaryDirectory(prefix="wargame-") as temporanea:
        cartella = Path(temporanea)
        (cartella / "video").mkdir()
        gioco = cartella / "gioco"
        gioco.mkdir()
        prepara_cartella(gioco, scena.get("profilo", True))
        schermo = Schermo(cartella / "video")
        ambiente = ambiente_muto(schermo.nome)
        processo = None
        try:
            if originale:
                prefisso = cartella / "prefisso"
                subprocess.run(["cp", "-al", str(MAGAZZINO), str(prefisso)], check=True)
                ambiente["WINEPREFIX"] = str(prefisso)
                prepara_originale(scena, gioco / "Prova.exe")
                processo = avvia(["wine", "Prova.exe"], cwd=gioco, env=ambiente)
            else:
                if not scena.get("filmati"):
                    finto = cartella / "programmi"
                    finto.mkdir()
                    (finto / "ffmpeg").write_text("#!/bin/sh\nexit 1\n")
                    (finto / "ffmpeg").chmod(0o755)
                    ambiente["PATH"] = f"{finto}:{ambiente['PATH']}"
                ambiente.update(WARGAME_WINDOWED="1", WARGAME_LANG=scena.get("lingua", "en"),
                                WARGAME_EXTENDED="1" if estesa or scena.get("solo_estesa") else "0",
                                WARGAME_COMPARE_START=scena["c"])
                processo = avvia([str(REBUILD / "wargame-c")], cwd=gioco, env=ambiente)
            partita = Partita(scena, schermo, ambiente, processo)
            errore = None
            try:
                partita.gioca()
                if scena.get("si_chiude"):
                    try:
                        if processo.wait(8) != 0:
                            errore = f"il gioco e' uscito con codice {processo.returncode}"
                    except subprocess.TimeoutExpired:
                        errore = "il gioco doveva chiudersi da solo"
            except RuntimeError as problema:
                errore = str(problema)
                partita.foto["_errore"] = schermo.foto()
            return partita, errore
        finally:
            if originale:
                subprocess.run([trova_wineserver(), "-k"], env=ambiente, stderr=subprocess.DEVNULL)
            if processo:
                ferma(processo)
            ferma(schermo.processo)


def senza_originale(scena):
    return scena.get("lingua") == "it" or scena.get("solo_estesa") or scena.get("lunga")


def fermi(scena):
    return {p["foto"] for p in scena["passi"] if "foto" in p}


def confronta_film(atteso, visto):
    """Le differenze fra due registrazioni, come frasi. Lista vuota = uguali."""
    problemi = []
    a, b = [x[0] for x in atteso], [x[0] for x in visto]
    for cosa, a1, a2, b1, b2 in SequenceMatcher(None, a, b, autojunk=False).get_opcodes():
        if cosa != "equal":
            # Un'immagine rimasta poco puo' sfuggire o entrare per un soffio.
            # In fondo si puo' vedere un pezzetto in piu' o in meno: chi e' piu'
            # lento dell'uno per cento, a fine registrazione, e' rimasto indietro.
            coda = sum(x[2] for x in atteso[a1:a2]), sum(x[2] for x in visto[b1:b2])
            if (a2, b2) == (len(a), len(b)) and max(coda) <= atteso[-1][1] * 0.015:
                continue
            if max([x[2] for x in atteso[a1:a2] + visto[b1:b2]], default=0) < 130:
                continue
            problemi.append(f"originale {a1 + 1}-{a2} ({[x[2] for x in atteso[a1:a2]][:6]} ms), "
                            f"porting {b1 + 1}-{b2} ({[x[2] for x in visto[b1:b2]][:6]} ms)")
            continue
        for x, y in zip(atteso[a1:a2][:-1], visto[b1:b2][:-1]):
            if abs(x[2] - y[2]) > max(120, x[2] * 0.1) + 1000 * (x[2] > 900):
                problemi.append(f"durata: originale {x[2]} ms, porting {y[2]} ms (immagine {y[1]} ms)")
    return problemi


def salva(foto, cartella):
    shutil.rmtree(cartella, ignore_errors=True)
    cartella.mkdir(parents=True)
    for nome, immagine in foto.items():
        Image.fromarray(immagine).save(cartella / f"{nome}.png", optimize=True)


def cattura(scene, insieme):
    if not (GIOCO / "Wargames.exe").exists():
        sys.exit("Serve Wargames.exe originale nella cartella del gioco")
    magazzino_wine()
    falliti = 0

    def una(scena):
        partita, errore = gioca_scena(scena, True)
        foto = partita.foto
        if errore is None:
            # Dei passaggi seguiti si tengono solo le impronte: le immagini
            # sarebbero troppe. Restano in evidence per chi deve guardarle.
            salva({n: f for n, f in foto.items() if n in fermi(scena)}, RIFERIMENTI / scena["nome"])
            salva({n: f for n, f in foto.items() if n not in fermi(scena)}, ESITI.parent / "originale" / scena["nome"])
            for nome, fila in partita.film.items():
                (RIFERIMENTI / scena["nome"] / f"{nome}.json").write_text(json.dumps(fila))
        else:
            salva(foto, ESITI / f"cattura-{scena['nome']}")
        return scena["nome"], len(foto), errore

    with ThreadPoolExecutor(insieme) as squadra:
        for nome, quante, errore in squadra.map(una, scene):
            print(f"{'ERRORE' if errore else 'ok':7}{nome:22}{errore or f'{quante} foto'}", flush=True)
            falliti += errore is not None
    return falliti


def prova(scene, insieme, estesa=False):
    falliti = totale = 0
    with ThreadPoolExecutor(insieme) as squadra:
        for scena, (partita, errore) in zip(scene, squadra.map(lambda s: gioca_scena(s, False, estesa), scene)):
            nome, foto = scena["nome"], partita.foto
            salva(foto, ESITI / nome)
            if errore:
                print(f"ERRORE {nome}: {errore}", flush=True)
                falliti += 1
            if senza_originale(scena):
                print(f"{'':7}{nome:22}{len(foto)} foto da guardare (nessun originale)", flush=True)
                continue
            for titolo, fila in partita.film.items():
                totale += 1
                riferimento = RIFERIMENTI / nome / f"{titolo}.json"
                problemi = confronta_film(json.loads(riferimento.read_text()), fila) \
                    if riferimento.exists() else ["riferimento da catturare"]
                print(f"{'DIVERSO' if problemi else 'uguale'}{nome + '/' + titolo:>40}  ({len(fila)} immagini)", flush=True)
                for problema in problemi[:12]:
                    print(f"          {problema}")
                falliti += bool(problemi)
            for passo in scena["passi"]:
                titolo = passo.get("foto")
                if titolo not in foto:
                    continue
                totale += 1
                riferimento = RIFERIMENTI / nome / f"{titolo}.png"
                if not riferimento.exists():
                    print(f"MANCA  {nome}/{titolo}: riferimento da catturare")
                    falliti += 1
                    continue
                atteso = np.asarray(Image.open(riferimento).convert("RGB"))
                diversi = (atteso != foto[titolo]).any(axis=2)
                quanti = int(diversi.sum())
                if quanti > passo.get("tolleranza", 0):
                    righe, colonne = np.where(diversi)
                    dove = f"x {colonne.min()}-{colonne.max()}, y {righe.min()}-{righe.max()}"
                    print(f"DIVERSA{nome + '/' + titolo:>40}{quanti:8} punti  ({dove})", flush=True)
                    Image.fromarray(np.hstack([atteso, foto[titolo]])).save(
                        ESITI / nome / f"{titolo}_originale_e_porting.png")
                    falliti += 1
                else:
                    print(f"uguale {nome + '/' + titolo:>40}", flush=True)
    print(f"\n{totale} schermate, {falliti} problemi. Foto in {ESITI}")
    return falliti


def main():
    lettore = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    lettore.add_argument("azione", choices=("cattura", "prova"))
    lettore.add_argument("scene", nargs="*")
    lettore.add_argument("--insieme", type=int, default=16, help="quante scene per volta")
    lettore.add_argument("--estesa", action="store_true", help="prova la versione Estesa")
    scelte = lettore.parse_args()
    scene = json.loads((REBUILD / "scene_classica.json").read_text())
    if scelte.scene:
        ignote = set(scelte.scene) - {s["nome"] for s in scene}
        if ignote:
            sys.exit(f"Scene sconosciute: {', '.join(sorted(ignote))}")
        scene = [s for s in scene if s["nome"] in scelte.scene]
    else:  # le partite intere durano parecchi minuti: solo chiamandole per nome
        scene = [s for s in scene if not s.get("lunga")]
    if scelte.azione == "cattura":
        scene = [s for s in scene if not senza_originale(s)]
    if scelte.estesa:
        # Dove si apre un gioco in piu' le due versioni si separano apposta.
        scene = [{**s, "passi": [p for p in s["passi"] if not p.get("solo_classica")]}
                 for s in scene if s.get("estesa", True)]
    modulo = subprocess.run(["pactl", "load-module", "module-null-sink", f"sink_name={USCITA_MUTA}"],
                            capture_output=True, text=True).stdout.strip()
    if scelte.azione == "cattura" and not modulo:
        sys.exit("Non riesco a creare l'uscita audio muta: mi fermo per non far rumore")
    try:
        if scelte.azione == "cattura":
            return cattura(scene, scelte.insieme)
        return prova(scene, scelte.insieme, scelte.estesa)
    finally:
        for processo in avviati:
            ferma(processo)
        if modulo:
            subprocess.run(["pactl", "unload-module", modulo])


if __name__ == "__main__":
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(1))
    sys.exit(1 if main() else 0)
