"""Séries synthétiques du lecteur. Aucun appel graphique ou accès au profil."""
import unittest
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
