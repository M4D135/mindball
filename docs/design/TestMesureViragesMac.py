"""Séries synthétiques du lecteur. Aucun appel graphique ou accès au profil."""
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import MesureViragesMac as mesure


class Notifications(unittest.TestCase):
    def setUp(self):
        self.lignes = ["PASS 521 + 1497 pas", "PASS menu", "METAL largeur=1280 hauteur=828 file_pleine=0 indisponibles=0 cache=1"]
        self.lignes.extend(["AMORCE 1 9.0 0", "AMORCE 2 9.1 9.2"])
        self.lignes.extend(["TRACE témoin"] * 2018)
        for i in range(1013):
            pas = 0 if i in [0, 1, 1012] else 1 if i in [262, 1011] else 2
            self.lignes.append(f"PRESENTATION {i} {pas} {10+i*.016} {10.005+i*.016}")

    @patch("builtins.print")
    def test_serie(self, sortie):
        _, taille, ms = mesure.bilan(self.lignes, 1)
        self.assertEqual(taille, ("1280", "828"))
        self.assertEqual(len(ms), 1010)
        self.assertAlmostEqual(ms[261], 16)
        self.assertEqual(sum(t > 1000/60 for t in ms), 0)

    @patch("builtins.print")
    def test_lecture_equilibree(self, sortie):
        for condition in "AB":
            rangs = [i for i, nom in enumerate(mesure.ORDRE) if nom.startswith(condition)]
            self.assertEqual(len(rangs), 4)
            self.assertEqual(sum(rangs), 14)
            self.assertEqual(sum(i % 2 == 0 for i in rangs), 2)
        with tempfile.TemporaryDirectory() as d, patch.object(sys, "argv", ["test", "--relire", "--dossier", d]):
            ordre = Path(d) / "ordre.txt"
            ordre.write_text("\n".join(mesure.ORDRE))
            for i, nom in enumerate(mesure.ORDRE):
                def ajuster(ligne):
                    if ligne.startswith(("AMORCE ", "PRESENTATION ")):
                        debut, a, b = ligne.rsplit(" ", 2)
                        return f"{debut} {float(a)+30*i} {float(b)+30*i if float(b) else 0}"
                    return ligne.replace("cache=1", "cache=0") if nom[0] == "A" else ligne
                (Path(d) / (nom + ".log")).write_text("\n".join(map(ajuster, self.lignes)))
            mesure.principal()
            a, b = Path(d) / "A1.log", Path(d) / "A2.log"
            a.write_text(b.read_text())
            with self.assertRaisesRegex(ValueError, "superposés"):
                mesure.principal()
            ordre.write_text("A1\nB1\n")
            with self.assertRaisesRegex(ValueError, "incomplet"):
                mesure.principal()

    def test_rejets(self):
        def rejeter(lignes, cache=1):
            with self.assertRaises(ValueError):
                mesure.bilan(lignes, cache)

        rejeter(self.lignes, 0)
        rejeter(self.lignes[:-1])
        rejeter(self.lignes[1:])
        rejeter([l for l in self.lignes if not l.startswith("AMORCE ")])
        rejeter([l for l in self.lignes if not l.startswith("AMORCE 2 ")])
        rejeter([l.replace("9.1 9.2","9.1 11.0") for l in self.lignes])
        for mauvais in ("PRESENTATION 1012 0 25.1 0", "PRESENTATION 1012 0 25.1 nan",
                        "PRESENTATION 1012 0 25.1 25.2", "PRESENTATION 1011 0 26.2 26.3",
                        "PRESENTATION 1012 2 26.2 26.3"):
            rejeter(self.lignes[:-1]+[mauvais])


if __name__ == "__main__":
    unittest.main()
