#!/usr/bin/env python3
"""Fautes volontaires dans sortie_mac.rs et sortie_win.rs, sur une copie temporaire.

Après env.sh et comparer-sorties.sh, dont les programmes d'origine servent de
référence. Une faute est détectée si le flux diffère, si le programme échoue ou
s'il ne finit pas.
"""
import os, pathlib, shutil, subprocess as sp, sys, tempfile

PORT, DEST = pathlib.Path(__file__).resolve().parent.parent, pathlib.Path(os.environ["SORTIES"]) / "sorties"
FAUTES = {
    "mac": [
        ("rappel actif après fermeture", "if !c.actif.load(SeqCst) {\n            return;\n        }", ""),
        ("remise en file sans relire actif", "if c.actif.load(SeqCst) {\n            AudioQueueEnqueue", "if true {\n            AudioQueueEnqueue"),
        ("marqueur du bloc suivant publié", "c.source.publier_phase_jouee(joue);\n        c.remplir(tampon);", "c.remplir(tampon);\n        let _ = joue;\n        c.source.publier_phase_jouee((*(*tampon).client.cast::<AtomicU64>()).load(Relaxed));"),
        ("taille du bloc non écrite", "(*tampon).octets = OCTETS;", ""),
        ("format entier au lieu de flottant", "= 1 | 8;", "= 4 | 8;"),
        ("file douteuse gardée après une panne", "if etat != 0 {\n            self.file = null_mut();", "if etat != 0 {"),
        ("phase non remise à zéro", "c.source.publier_phase_jouee(0);", ""),
        ("arrêt avant publication", "c.source.publier_phase_jouee(0);\n        c.source.arreter();", "c.source.arreter();\n        c.source.publier_phase_jouee(0);"),
        ("panne d'allocation ignorée", "&mut tampon) != 0 {\n                    return false;", "&mut tampon) != 0 {\n                    break;"),
        ("panne de départ ignorée", "AudioQueueStart(self.file, null()) == 0", "AudioQueueStart(self.file, null()) == 0 || true"),
        ("arrêt différé", "AudioQueueStop(self.file, 1)", "AudioQueueStop(self.file, 0)"),
        ("activation après le départ", "c.actif.store(true, SeqCst);\n        // SAFETY: file ouverte.\n        unsafe { AudioQueueStart(self.file, null()) == 0 }", "let r = unsafe { AudioQueueStart(self.file, null()) == 0 };\n        c.actif.store(r, SeqCst);\n        r"),
        ("marqueur commun aux trois tampons", "std::ptr::from_ref(marqueur)", "{ let _ = marqueur; std::ptr::from_ref(&c.marqueurs[0]) }"),
        ("ouverture déjà faite non reconnue", "if !self.file.is_null() {\n            return true;", "if !self.file.is_null() {\n            return false;"),
        ("destruction avant l'arrêt", "AudioQueueStop(self.file, 1);\n                AudioQueueDispose(self.file, 1);", "AudioQueueDispose(self.file, 1);\n                AudioQueueStop(self.file, 1);"),
        ("fermeture muette sans file", "c.actif.store(false, SeqCst);\n        if", "c.actif.store(false, SeqCst);\n        if self.file.is_null() {\n            return;\n        }\n        if"),
        ("démarrage du mélangeur avant la file", "let client = Arc::as_ptr", "unsafe { self.contexte.source.demarrer(&mut *self.contexte.lecteur.get()) };\n        let client = Arc::as_ptr"),
        ("allocation dans le rappel", "c.source.publier_phase_jouee(joue);", "c.source.publier_phase_jouee(*std::hint::black_box(Box::new(joue)));"),
    ],
    "win": [
        ("deux tampons au plus par réveil", "for _ in 0..TAMPONS {\n                    let drapeaux", "for _ in 0..2 {\n                    let drapeaux"),
        ("quatre tampons par réveil", "for _ in 0..TAMPONS {\n                    let drapeaux", "for _ in 0..4 {\n                    let drapeaux"),
        ("marqueur du bloc suivant publié", "self.source.publier_phase_jouee(marqueur);\n                    if !self.remplir(p.sortie, joue) {", "let ecrit = self.remplir(p.sortie, joue);\n                    let _ = marqueur;\n                    self.source.publier_phase_jouee((*self.marqueurs.get())[joue]);\n                    if !ecrit {"),
        ("écriture refusée sans arrêt", "self.actif.store(false, SeqCst);\n                        break;", "break;"),
        ("actif non relu après l'attente", "if !self.actif.load(SeqCst) {\n                    break;\n                }", ""),
        ("tampon refusé compté préparé", "TAILLE) != 0 {\n                    return false;\n                }\n                self.prepares += 1;", "TAILLE) != 0 {\n                    self.prepares += 1;\n                    return false;\n                }\n                self.prepares += 1;"),
        ("compte des préparés gardé", "self.prepares = 0;\n            if", "if"),
        ("en-tête non remis à zéro", "..Entete::vide()\n", "..c.entete(i).read()\n"),
        ("poignée douteuse gardée", "if etat != 0 {\n            self.poignees.sortie = null_mut();", "if etat != 0 {"),
        ("arrêt du son avant waveOutClose", "waveOutClose(sortie);\n", "c.source.arreter();\n                waveOutClose(sortie);\n"),
        ("réveil oublié à la fermeture", "SetEvent(reveil);", ""),
        ("événement jamais rendu", "CloseHandle(reveil);", ""),
        ("attente de 20 ms", "WaitForSingleObject(p.reveil, 50)", "WaitForSingleObject(p.reveil, 20)"),
        ("tampon suivant même si l'actuel joue", "if drapeaux & TERMINE == 0 {\n                        break;", "if drapeaux & TERMINE == 0 {\n                        joue = (joue + 1) % TAMPONS;\n                        continue;"),
        ("premier tampon attendu à chaque réveil", "for _ in 0..TAMPONS {\n                    let drapeaux", "joue = 0;\n                for _ in 0..TAMPONS {\n                    let drapeaux"),
        ("libération avant la remise à zéro", "waveOutReset(sortie);\n                for i in 0..self.prepares {\n                    waveOutUnprepareHeader(sortie, c.entete(i), TAILLE);\n                }", "for i in 0..self.prepares {\n                    waveOutUnprepareHeader(sortie, c.entete(i), TAILLE);\n                }\n                waveOutReset(sortie);"),
        ("phase remise à zéro comme sur Mac", "c.source.arreter();\n", "c.source.publier_phase_jouee(0);\n                c.source.arreter();\n"),
        ("publication après une écriture refusée seulement si elle passe", "self.source.publier_phase_jouee(marqueur);\n                    if !self.remplir(p.sortie, joue) {", "let ecrit = self.remplir(p.sortie, joue);\n                    if ecrit {\n                        self.source.publier_phase_jouee(marqueur);\n                    }\n                    if !ecrit {"),
        ("débit en octets faux", "FREQUENCE * 8", "FREQUENCE * 4"),
        ("sortie gardée après un refus du fil", "self.travail.is_some()", "true"),
        ("deuxième ouverture non reconnue", "if !self.poignees.sortie.is_null() {\n            return true;", "if !self.poignees.sortie.is_null() {\n            return false;"),
    ],
}
APPLE = [x for f in ("Cocoa", "Metal", "IOKit", "CoreFoundation", "GameController", "Security") for x in ("-framework", f)]

# Chaque compilation prend son tour dans la file de l'équipe, s'il y en a une.
FILE = ["lourd"] if shutil.which("lourd") else []


def executer(programme):
    try:
        r = sp.run([programme], stdout=sp.PIPE, stderr=sp.PIPE, timeout=60, env={**os.environ, "LLVM_PROFILE_FILE": "/dev/null"})
        return (r.returncode, r.stdout)
    except sp.TimeoutExpired:
        return ("bloqué", b"")


with tempfile.TemporaryDirectory(prefix="fautes-") as d:
    d = pathlib.Path(d)
    shutil.copytree(PORT, d / "rust", ignore=shutil.ignore_patterns(".git", "target"))
    env = {**os.environ, "CARGO_TARGET_DIR": str(d / "cible")}
    temoins = {"mac": os.environ["C1_MAC_TEMOIN"], "win": os.environ["C1_WIN_TEMOIN"]}
    manquees = 0
    for s in ("mac", "win"):
        reference = executer(DEST / f"{s}-original")
        assert reference[0] == 0, reference
        f = pathlib.Path(temoins[s]) / "source/ferro"
        banc = d / f"{s}.o"
        sp.run(["xcrun", "clang++", "-arch", "arm64", "-std=c++20", "-O2", "-DBANC_RUST", f"-DBANC_OUVRIR=banc_ouvrir_{s}",
                f"-DBANC_FERMER=banc_fermer_{s}", f"-I{f}", f"-I{f}/heritage/moteur/Public", "-c", PORT / f"controles/sorties-{s}.cpp", "-o", banc], check=True)
        cible = d / f"rust/ricochey/src/sortie_{s}.rs"
        intact = cible.read_text()
        for nom, avant, apres in [("aucune faute", "", ""), *FAUTES[s]]:
            if avant:
                assert intact.count(avant) == 1, (s, nom, intact.count(avant))
                cible.write_text(intact.replace(avant, apres))
            sp.run([*FILE, "cargo", "build", "-q", "--release", "--locked", "-p", "ricochey", "--example", "sorties"], cwd=d / "rust", env=env, check=True, stderr=sp.DEVNULL if avant else None)
            sp.run(["xcrun", "clang++", "-arch", "arm64", banc, d / "cible/release/examples/libsorties.a", "-Wl,-dead_strip", *APPLE, "-o", d / "essai"], check=True)
            obtenu = executer(d / "essai")
            pareil = obtenu == reference
            manquees += pareil == bool(avant)
            etat = "identique" if pareil else f"détectée (fin {obtenu[0]})"
            print(f"{s} : {nom} : {etat}", flush=True)
        cible.write_text(intact)
sys.exit(manquees != 0)
