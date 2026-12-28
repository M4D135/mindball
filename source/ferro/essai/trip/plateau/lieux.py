"""Assembler les lieux de l'ouverture, puis précalculer matières et lumières.

Utiliser depuis le dossier de travail où atlas.py a préparé la chambre.
Exemple : python -B lieux.py Foret --apercu
"""
import argparse
import json
import math

import bpy
import bmesh
from mathutils import Matrix
import numpy as np

from cuisson import (CACHE, PLANS, TAILLE, compiler, cuire, dilater, enregistrer, geometrie,
                     image, lire, matin, observer, regler)

LIEUX = ("Foret", "Plage", "Cercle", "Bains")


def selection(objets):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objets:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objets[0]


def acteur(scene):
    """Retirer les accessoires de la chambre sans changer les UV de l'acteur."""
    for o in list(scene.objects):
        if o.type == "LIGHT" or o.name == "Fond":
            bpy.data.objects.remove(o, do_unlink=True)
    o = bpy.data.objects["Proche"]
    # La seconde clé a été contrôlée sur le maillage complet. Les deux poses
    # ont la même topologie une fois les objets du sol écartés.
    initiale = o.data
    detente = initiale.copy()
    o.data = detente
    repos = matin()
    o.data = initiale
    panique = np.fromfile(PLANS / "Proche.sommets", "<f4").reshape(-1, 8)
    classes = np.fromfile(PLANS / "Proche.classes", "u1")
    corps = classes.repeat(3) > 0
    for d in (initiale, detente):
        b = bmesh.new()
        b.from_mesh(d)
        # Les six premières matières de Proche sont celles du modèle humain.
        reconnus = {"Peau", "high-poly", "Émail", "Coton et jean", "Maille de tournesol", "eyebrow001"}
        enlever = [f for f in b.faces if d.materials[f.material_index].name not in reconnus]
        bmesh.ops.delete(b, geom=enlever, context="FACES")
        b.to_mesh(d)
        b.free()
        d.update()
        assert len(d.loop_triangles) == corps.sum()//3
    return (initiale, detente), (panique[corps], repos[corps]), classes[classes > 0]


def allumer(lieu, jour, lumieres):
    scene = bpy.context.scene
    for o in list(scene.objects):
        if o.type == "LIGHT":
            bpy.data.objects.remove(o, do_unlink=True)
    fond = scene.world.node_tree.nodes["Background"]
    fond.inputs["Color"].default_value = ((.36, .39, .47, 1.) if jour else (.025, .04, .08, 1.))
    fond.inputs["Strength"].default_value = 1.
    for m in bpy.data.materials:
        if "classe" not in m:
            continue
        nodes = m.node_tree.nodes
        bs = nodes["Principled BSDF"]
        bs.inputs["Emission Strength"].default_value = m["jour" if jour else "nuit"]
    lumieres(lieu, jour)
    bpy.context.view_layer.update()


def eteindre(objets):
    """Retirer les sources nocturnes avant les rayons d’ombre et de réflexion.

    Au centre du feu, un rayon traverse plus de dix surfaces. Un empilement
    de matières transparentes finirait noir même avec leur opacité à zéro.
    Les coordonnées UV des objets restants ne changent pas.
    """
    for o in objets:
        masque = {i for i, m in enumerate(o.data.materials) if m["classe"] in (61, 63)}
        if not masque:
            continue
        if len(masque) == len(o.data.materials):
            o.hide_render = True
            continue
        b = bmesh.new()
        b.from_mesh(o.data)
        bmesh.ops.delete(b, geom=[f for f in b.faces if f.material_index in masque], context="FACES")
        b.to_mesh(o.data)
        b.free()
        o.data.update()


def assembler(lieu, objets):
    """Appliquer les chanfreins et réunir les pièces sans souder les coutures."""
    selection(objets)
    bpy.ops.object.convert(target="MESH")
    objets = sorted(bpy.context.selected_objects, key=lambda o: o.name)
    for o in objets:
        if o.matrix_world != Matrix.Identity(4) or len(o.data.materials) != 1:
            raise ValueError(f"Transformation ou matière imprévue : {o.name}")
        if not o.data.polygons:
            raise ValueError(f"Objet vide : {o.name}")
        # La surface apparente prime sur la superficie réelle, en particulier
        # pour le large, le fond de la forêt et les petits objets au premier plan.
        co = lire(o.data.vertices, "co", 3)
        milieu = (co.min(0) + co.max(0)) * .5
        distance = np.linalg.norm(milieu - [.85, -2.5, .93])
        ampleur = np.ptp(co, axis=0).max()
        facteur = min(1.6, 3.8 / max(1., distance), 5. / max(1., ampleur))
        if ampleur < .18:
            facteur *= 1.8
        if o.data.materials[0]["classe"] == 60:
            facteur = .018
        o.data.attributes.new("echelle_uv", "FLOAT", "POINT").data.foreach_set(
            "value", np.full(len(co), facteur, np.float32))
    selection(objets)
    bpy.ops.object.join()
    o = bpy.context.object
    o.name = lieu
    d = o.data
    if len(d.loop_triangles) > 660000:
        raise ValueError("Budget de triangles du décor dépassé")
    print(lieu, len(objets), "objets", len(d.loop_triangles), "triangles", len(d.materials),
          "matières", flush=True)
    vertices = lire(d.vertices, "co", 3)
    echelle = lire(d.attributes["echelle_uv"].data, "value", 1)
    d.vertices.foreach_set("co", (vertices * echelle).ravel())
    d.update()
    d.uv_layers.new(name="Atlas")
    d.uv_layers.active_index = d.uv_layers.find("Atlas")
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(65.), island_margin=.00135,
                             margin_method="FRACTION", correct_aspect=False, scale_to_bounds=True)
    bpy.ops.object.mode_set(mode="OBJECT")
    d.vertices.foreach_set("co", vertices.ravel())
    d.attributes.remove(d.attributes["echelle_uv"])
    d.update()
    atlas = d.uv_layers["Atlas"]
    uv = lire(atlas.data, "uv", 2)
    if not np.isfinite(uv).all() or np.ptp(uv, axis=0).min() < .001:
        raise ValueError("UV absents")
    uv = (uv - uv.min(0)) / np.ptp(uv, axis=0)
    atlas.data.foreach_set("uv", ((uv*(TAILLE-10)+5)/TAILLE).ravel())
    d.update()
    return o


def ciel():
    """Six faces vues de l'intérieur ; l'orientation du rayon donne la couleur."""
    points = []
    for i in range(3):
        for signe in (-1, 1):
            for a, b in ((-1, -1), (-1, 1), (1, 1), (-1, -1), (1, 1), (1, -1)):
                p = np.roll([signe, a, signe*b], i)
                n = np.roll([-signe, 0, 0], i)
                points.append([*(p*100), .5, *n, .5])
    return np.asarray(points, "<f4")


def exporter(lieu, m):
    v, _ = geometrie(m)
    etiquettes = np.array([matiere["classe"] for matiere in m.materials], np.uint8)
    k = etiquettes[lire(m.loop_triangles, "material_index", 1, np.int32).ravel()]
    if not np.isin(k, [0, *range(60, 71)]).all():
        raise ValueError("Matière inconnue")
    np.vstack([v, ciel()]).astype("<f4").tofile(PLANS / (lieu+".sommets"))
    np.append(k, np.full(12, 71, "u1")).tofile(PLANS / (lieu+".classes"))
    return v, k


def construire(lieu, args, decors):
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.open_mainfile(filepath=str(CACHE / "deplie.blend"), load_ui=False, use_scripts=False)
    scene = bpy.context.scene
    regler(scene, args.ech)
    poses, corps, acteur_ids = acteur(scene)
    avant = set(scene.objects)
    getattr(decors, lieu.lower())()
    bpy.context.view_layer.update()
    objets = [o for o in scene.objects if o not in avant and o.type == "MESH"]
    if not objets:
        raise ValueError("Aucun décor")
    print(lieu, len(objets), "objets avant assemblage", flush=True)
    if not args.apercu:
        compiler()
        o = assembler(lieu, objets)
        v, k = exporter(lieu, o.data)
        indices = dilater(v)
        identites = np.concatenate([acteur_ids, k])
        bilan = {int(cl): int(n) for cl, n in zip(*np.unique(k, return_counts=True))}
        (CACHE / (lieu+".json")).write_text(json.dumps(bilan, indent=2) + "\n")
        print(lieu, bilan, flush=True)
    for jour in (False, True):
        bpy.data.objects["Proche"].data = poses[jour]
        if jour:
            eteindre(objets if args.apercu else [o])
        allumer(lieu, jour, decors.lumieres)
        nom = lieu + ("-matin" if jour else "-eclaire")
        if args.apercu:
            image(scene, nom + "-apercu", 1152, 648)
            continue
        if not jour:
            enregistrer(lieu+"-relief", cuire(o, lieu+"-relief", scene, True, indices))
        enregistrer(nom, cuire(o, nom, scene, False, indices))
        observer(scene, corps[jour], v, identites, lieu+"-", jour, args.observations)
        print(nom, "exporté", flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("lieux", nargs="+", choices=LIEUX)
    cli.add_argument("--ech", type=int, default=12)
    cli.add_argument("--observations", type=int, default=24)
    cli.add_argument("--apercu", action="store_true")
    args = cli.parse_args()
    import decors
    for lieu in args.lieux:
        construire(lieu, args, decors)
