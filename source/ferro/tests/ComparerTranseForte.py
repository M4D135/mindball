"""Contrôle v41 vs deux transes ciblées, à la géométrie réelle du moteur."""
import sys
import tempfile
from pathlib import Path
from ComparerMirage import pixels
from ComparerRefraction import region, sas_central, stats
from ComparerTranseVolume import taux


if __name__ == "__main__":
    d = Path(sys.argv[1])
    with tempfile.TemporaryDirectory() as temporaire:
        bmp = str(Path(temporaire)/"image.bmp")
        def lire(angle,capsule,phase):
            return pixels(d/f"{angle}-{capsule}-{phase}"/"Pose-Unreal.png",bmp)
        for angle in ("paysage","compact"):
            assert lire(angle,"glue","confort-sec")==lire(angle,"glue","confort-actif"),(angle,"Confort")
            for capsule in ("glue","fog"):
                a,v,t,f,g,g0=(lire(angle,capsule,p) for p in
                    ("avant","pic","temoin","fin","volume","volume-temoin"))
                assert a==f,(angle,capsule,"retour")
                for cible in ((.5,.5),(.141,.241),(.864,.746)):
                    assert region(v,cible,8)==region(g,cible,8),(angle,capsule,cible,"bille")
                assert sas_central(v)==sas_central(g),(angle,capsule,"sas réfracté")
                amplification=stats(v,t)
                changementPeau=taux(g,g0)
                # En portrait le sas proche occupe bien davantage de l'image ;
                # ses bandes protégées ne doivent pas compter comme régression.
                seuilOptique,seuilPeau=(.23,.17) if angle=="paysage" else (.12,.08)
                assert amplification>seuilOptique and changementPeau>seuilPeau,(angle,capsule,amplification,changementPeau)
                print(f"{angle}/{capsule} : évolution forte de {amplification:.1%} de la bordure ; "
                      f"peau seule {changementPeau:.1%} de l'image ; billes et sas préservés.")
        print("Confort et retour à l’image initiale exacts sur les deux formats.")
