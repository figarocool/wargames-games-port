#!/usr/bin/env python3
"""Confronta la Classica con il gioco originale, punto per punto.

  confronto.py cattura [scena ...]   fotografa Wargames.exe e salva i riferimenti
  confronto.py prova   [scena ...]   gioca le stesse scene col porting e confronta

Tutto avviene su schermi virtuali e su un'uscita audio finta: non si vede e non
si sente niente. "prova" non ha bisogno di Wine ne' di Wargames.exe: usa le foto
salvate in rebuild/riferimenti. Le scene stanno in rebuild/scene_classica.json.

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
import time
from concurrent.futures import ThreadPoolExecutor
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
            if "foto" in passo:
                # Prima deve cambiare qualcosa, poi lo schermo deve fermarsi.
                limite = time.time() + passo.get("entro", 45)
                while np.array_equal(self.guarda(), self.ultima):
                    if time.time() > limite:
                        raise RuntimeError(f"prima di '{passo['foto']}' non e' cambiato niente")
                    time.sleep(0.03)
                self.ultima = self.aspetta_fermo(passo.get("ferma", 1.3), passo.get("entro", 45))
                self.foto[passo["foto"]] = self.ultima


def prepara_cartella(cartella):
    for nome in DATI:
        if (GIOCO / nome).exists():
            (cartella / nome).symlink_to(GIOCO / nome)
    # Un profilo valido: salta presentazione e scansione, come dopo la prima volta.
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
    dati[posto(FILMATO):posto(FILMATO) + 3] = b"\xC2\x04\x00"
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


def gioca_scena(scena, originale):
    with tempfile.TemporaryDirectory(prefix="wargame-") as temporanea:
        cartella = Path(temporanea)
        (cartella / "video").mkdir()
        gioco = cartella / "gioco"
        gioco.mkdir()
        prepara_cartella(gioco)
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
                finto = cartella / "programmi"
                finto.mkdir()
                (finto / "ffmpeg").write_text("#!/bin/sh\nexit 1\n")
                (finto / "ffmpeg").chmod(0o755)
                ambiente.update(PATH=f"{finto}:{ambiente['PATH']}", WARGAME_WINDOWED="1",
                                WARGAME_LANG=scena.get("lingua", "en"),
                                WARGAME_COMPARE_START=scena["c"])
                processo = avvia([str(REBUILD / "wargame-c")], cwd=gioco, env=ambiente)
            partita = Partita(scena, schermo, ambiente, processo)
            errore = None
            try:
                partita.gioca()
            except RuntimeError as problema:
                errore = str(problema)
                partita.foto["_errore"] = schermo.foto()
            return partita.foto, errore
        finally:
            if originale:
                subprocess.run([trova_wineserver(), "-k"], env=ambiente, stderr=subprocess.DEVNULL)
            if processo:
                ferma(processo)
            ferma(schermo.processo)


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
        foto, errore = gioca_scena(scena, True)
        if errore is None:
            salva(foto, RIFERIMENTI / scena["nome"])
        else:
            salva(foto, ESITI / f"cattura-{scena['nome']}")
        return scena["nome"], len(foto), errore

    with ThreadPoolExecutor(insieme) as squadra:
        for nome, quante, errore in squadra.map(una, scene):
            print(f"{'ERRORE' if errore else 'ok':7}{nome:22}{errore or f'{quante} foto'}", flush=True)
            falliti += errore is not None
    return falliti


def prova(scene, insieme):
    falliti = totale = 0
    with ThreadPoolExecutor(insieme) as squadra:
        for scena, (foto, errore) in zip(scene, squadra.map(lambda s: gioca_scena(s, False), scene)):
            nome = scena["nome"]
            salva(foto, ESITI / nome)
            if errore:
                print(f"ERRORE {nome}: {errore}", flush=True)
                falliti += 1
            if scena.get("lingua") == "it":
                print(f"{'':7}{nome:22}{len(foto)} foto da guardare (nessun originale italiano)")
                continue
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
    scelte = lettore.parse_args()
    scene = json.loads((REBUILD / "scene_classica.json").read_text())
    if scelte.scene:
        ignote = set(scelte.scene) - {s["nome"] for s in scene}
        if ignote:
            sys.exit(f"Scene sconosciute: {', '.join(sorted(ignote))}")
        scene = [s for s in scene if s["nome"] in scelte.scene]
    elif scelte.azione == "cattura":
        scene = [s for s in scene if s.get("lingua", "en") == "en"]
    modulo = subprocess.run(["pactl", "load-module", "module-null-sink", f"sink_name={USCITA_MUTA}"],
                            capture_output=True, text=True).stdout.strip()
    if scelte.azione == "cattura" and not modulo:
        sys.exit("Non riesco a creare l'uscita audio muta: mi fermo per non far rumore")
    try:
        return (cattura if scelte.azione == "cattura" else prova)(scene, scelte.insieme)
    finally:
        for processo in avviati:
            ferma(processo)
        if modulo:
            subprocess.run(["pactl", "unload-module", modulo])


if __name__ == "__main__":
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(1))
    sys.exit(1 if main() else 0)
