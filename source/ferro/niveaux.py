#!/usr/bin/env python3
"""Intègre les trois JSON et les règles C++ d'origine, sans l'éditeur Unreal."""
import json
import math
from pathlib import Path
import struct
import sys

UNREAL = Path(__file__).resolve().parents[1] / "unreal"
SOURCE = UNREAL / "Source/Ricochey/Private/RicocheyLevelData.cpp"
DONNEES = UNREAL / "Content/Ricochey/Data"


def regles():
    """Conserve le code de jeu et change uniquement les accès aux objets JSON."""
    texte = SOURCE.read_text(encoding="utf-8")

    def extrait(debut, fin):
        i = texte.index(debut)
        j = texte.index(fin, i)
        return f'#line {1 + texte.count(chr(10), 0, i)} "{SOURCE.name}"\n' + texte[i:j]

    lecture = extrait("    const TArray<TSharedPtr<FJsonValue>>* Levels =", "    UE_LOG(LogTemp, Display")
    lecture = (lecture.replace("const TArray<TSharedPtr<FJsonValue>>*", "const auto")
               .replace("TSharedPtr<FJsonObject>", "Objet")
               .replace("TSharedPtr<FJsonValue>", "Champ")
               .replace("Levels == nullptr", "!Levels")
               .replace("Levels->IsEmpty()", "Levels->empty()")
               .replace("Levels->Num()", "static_cast<int32>(Levels->size())"))
    lecture = "".join(l for l in lecture.splitlines(keepends=True) if "UE_LOG(" not in l)
    return (extrait("int32 RicocheyMovingHoleBudget", "float Number(")
            + extrait("bool IsOfficialEpisodeOnePack", "bool FRicocheyLevelPack::LoadBundledEpisodeOne()")
            + extrait("float FRicocheyLevelPack::StageStart", "FString FRicocheyLevelPack::BundledEpisodeOnePath()")
            + extrait("FLinearColor FRicocheyLevelPack::ParseHexColor",
                      "FRicocheyPassabilityReport FRicocheyLevelPack::AuditStagePassability")
            + "\nbool FRicocheyLevelPack::LoadBundledEpisode(int32 numero) {\n"
              "    if (!IsEpisodeAvailable(numero)) return false;\n"
              "    const Objet Root = JsonObject(episodes[numero - 1]);\n"
            + lecture + "    return true;\n}\n")


def donnees():
    # Les enfants directs de chaque objet sont consécutifs. Une seule table de
    # chaînes pour toutes les occurrences des clés et des noms de matériaux.
    chaines = {}
    champs = []

    def indice(texte):
        if "\0" in texte:
            raise ValueError("NUL dans une chaîne")
        return chaines.setdefault(texte, len(chaines))

    def encoder(cle, valeur):
        nom = indice(cle)
        if isinstance(valeur, str):
            return nom, 1, indice(valeur)
        if isinstance(valeur, bool):
            return nom, 2, int(valeur)
        if isinstance(valeur, (int, float)) and math.isfinite(valeur):
            return nom, 0, struct.unpack("<I", struct.pack("<f", valeur))[0]
        if not isinstance(valeur, (dict, list)) or len(valeur) > 65532:
            raise ValueError(f"Champ de niveau invalide : {cle}")
        debut = len(champs)
        champs.extend([None] * len(valeur))
        elements = valeur.items() if isinstance(valeur, dict) else (("", v) for v in valeur)
        for i, (k, v) in enumerate(elements):
            champs[debut + i] = encoder(k, v)
        return nom, 3 + len(valeur), debut

    episodes = []
    for numero in (1, 2, 3):
        chemin = DONNEES / f"episode{numero}.json"
        pack = json.loads(chemin.read_text(encoding="utf-8-sig"))
        if (pack["version"] != 1 or pack["title"] != f"Ricochey Episode {numero}"
                or len(pack["levels"]) != 50):
            raise ValueError(f"Pack incompatible : {chemin}")
        episodes.append(encoder("", {"title": pack["title"], "levels": pack["levels"]}))

    def tableau(nom, elements):
        lignes = ("{%d,%d,%du}" % v for v in elements)
        return f"constexpr Champ {nom}[] = {{\n" + ",\n".join(lignes) + "\n};\n"

    if len(chaines) > 65536:
        raise ValueError("Trop de chaînes pour la table des niveaux")
    textes = ",\n".join(json.dumps(s, ensure_ascii=False) for s in chaines)
    return ('constexpr const char *textes[] = {\n' + textes + '\n};\n'
            + tableau("champs", champs) + tableau("episodes", episodes))


def portes():
    chemin = SOURCE.with_name("RicocheyGateGeometry.cpp")
    texte = chemin.read_text(encoding="utf-8")
    debut = texte.index("namespace\n{")
    fin = texte.index("UProceduralMeshComponent* FRicocheyGateGeometry::CreateWallComponent")
    # Conserver la géométrie et ses constantes, ôter seulement les composants UE.
    code = texte[debut:fin].replace("namespace\n{", "", 1)
    code = code.replace("} // namespace", "", 1) if "} // namespace" in code else code.replace(
        "}\n\nvoid FRicocheyGateMeshData::Reset", "\nvoid FRicocheyGateMeshData::Reset", 1)
    code = code.replace("{WallBounds.Min.Y, WallBounds.Max.Y}", "{float(WallBounds.Min.Y), float(WallBounds.Max.Y)}")
    return '#line %d "%s"\n' % (1 + texte.count("\n", 0, debut), chemin.name) + code


def progression():
    chemin = SOURCE.with_name("RicocheyProgress.cpp")
    texte = chemin.read_text(encoding="utf-8")
    debut = texte.index("// Index interne pour les modes")
    fin = texte.index("void FRicocheyProgress::Load()")
    suite = texte.index("void FRicocheyProgress::ResetAll()")
    return "namespace {\n" + texte[debut:fin] + texte[suite:]


def main():
    if len(sys.argv) != 2:
        raise SystemExit("Usage : python3 niveaux.py DOSSIER_DE_COMPILATION")
    sortie = Path(sys.argv[1])
    sortie.mkdir(parents=True, exist_ok=True)
    for nom, contenu in (("Packs.inc", donnees()), ("Regles.inc", regles()), ("Portes.inc", portes()), ("Progression.inc", progression())):
        chemin = sortie / nom
        if not chemin.exists() or chemin.read_text(encoding="utf-8") != contenu:
            chemin.write_text(contenu, encoding="utf-8")


if __name__ == "__main__":
    main()
