"""Animer le personnage de la chambre II à partir du rig MakeHuman.

Usage : python -B acteur.py chemin/Trip-Chambre-II.blend
Blender 5.2.5 (bpy), NumPy et SciPy. Ne modifie jamais le fichier source.
"""
import argparse
from math import radians, sqrt
from pathlib import Path

import bpy
from mathutils import Matrix, Vector
import numpy as np
from scipy.sparse import coo_matrix, csgraph
from scipy.spatial import cKDTree

from importer import MODELE, PLANS, verifier


def axes(p):
    return p[:, [0, 2, 1]] * [1, -1, 1]


def sommets(objet):
    o = objet.evaluated_get(bpy.context.evaluated_depsgraph_get())
    v = np.empty((len(o.data.vertices), 3), dtype=np.float32)
    o.data.vertices.foreach_get("co", v.ravel())
    m = np.array(o.matrix_world)
    return v @ m[:3, :3].T + m[:3, 3]


def tourner(os, degres, axe="X"):
    origine = Matrix.Translation(os.head)
    os.matrix = origine @ Matrix.Rotation(radians(degres), 4, axe) @ origine.inverted() @ os.matrix
    bpy.context.view_layer.update()


def viser(os, direction):
    v = os.tail - os.head
    origine = Matrix.Translation(os.head)
    r = v.rotation_difference(Vector(direction)).to_matrix().to_4x4()
    os.matrix = origine @ r @ origine.inverted() @ os.matrix
    bpy.context.view_layer.update()


def repos(rig):
    """Libérer les tempes ; poser chaque avant-bras au-dessus de sa cuisse."""
    os = rig.pose.bones
    tourner(os["spine02"], -11)
    tourner(os["spine01"], -8)
    tourner(os["head"], 8)
    for s, cote in [(1, ".L"), (-1, ".R")]:
        a, b, c = [os[n + cote] for n in ("upperarm01", "lowerarm01", "wrist")]
        cible = rig.matrix_world.inverted() @ Vector((s * .152, -.451, .440 if s == 1 else .388))
        v = cible - a.head
        d = v.normalized()
        pole = Vector((s * .82, -.35, -.53))
        p = (pole - d * pole.dot(d)).normalized()
        u, l = (b.head - a.head).length, (c.head - b.head).length
        milieu = (u*u - l*l + v.length_squared) / (2 * v.length)
        coude = milieu * d + sqrt(max(0., u*u - milieu*milieu)) * p
        for haut, bas, trajet in [(a, b, coude), (b, c, v - coude)]:
            origine = Matrix.Translation(haut.head)
            rot = (bas.head - haut.head).rotation_difference(trajet)
            haut.matrix = origine @ rot.to_matrix().to_4x4() @ origine.inverted() @ haut.matrix
            bpy.context.view_layer.update()
        viser(c, (-.15*s, -1., -.41))
        for doigt in range(1, 6):
            for phalange in range(1, 4):
                ph = os[f"finger{doigt}-{phalange}" + cote]
                vise = ((3-doigt)*s*.106, -1., -.35-phalange*.34)
                if doigt == 1:
                    vise = (-.55*s, -.62, -.58)
                viser(ph, vise)
        tourner(os["orbicularis03" + cote], 11)
        tourner(os["orbicularis04" + cote], -3)
        tourner(os["eye" + cote], 5)
    tourner(os["jaw"], -1.2)


def jouer(rig, pose):
    os = rig.pose.bones
    if pose == "souffle":
        tourner(os["spine02"], -1.6)
        tourner(os["spine01"], -.65)
        tourner(os["spine01"], 1.1, "Z")
    elif pose == "sursaut":
        tourner(os["spine01"], -5.6)
        tourner(os["spine01"], -3.8, "Z")
        tourner(os["jaw"], 9)
        for cote in (".L", ".R"):
            tourner(os["eye" + cote], -5, "Z")
            tourner(os["oculi01" + cote], -6)
            tourner(os["orbicularis03" + cote], -3)
    elif pose == "repos":
        repos(rig)
    elif pose == "paupiere":
        for cote in (".L", ".R"):
            tourner(os["orbicularis03" + cote], 28)
            tourner(os["orbicularis04" + cote], -14)


def mouvements(modele):
    verifier(modele, MODELE)
    bpy.ops.wm.open_mainfile(filepath=str(modele.resolve()), load_ui=False, use_scripts=False)
    objets = bpy.data.objects
    rig = objets["Human.rig"]
    corps = objets["Human"]
    habit = objets["Human.male_casualsuit06"]
    next(m for m in corps.modifiers if m.type == "SUBSURF").levels = 1
    bpy.context.view_layer.update()
    base = {b.name: b.matrix_basis.copy() for b in rig.pose.bones}
    avant = {b.name: (rig.matrix_world @ b.matrix).inverted() for b in rig.pose.bones}
    # Les trois maillages animés ont été exportés à l'identique. Les coutures
    # des UV créent plusieurs copies d'un même point dans le flux de triangles.
    acteurs = [corps, objets["Human.high-poly"], objets["Human.eyebrow001"]]
    dents = sorted((o for o in objets if o.name.startswith("Incisive")), key=lambda o: o.name)
    origine = [sommets(o) for o in acteurs + dents]
    points = np.vstack(origine)
    identite = np.repeat([1, 5, 4] + [6] * len(dents), list(map(len, origine)))
    habilles = sommets(habit)
    poids = np.zeros((len(habilles), len(habit.vertex_groups)))
    for v in habit.data.vertices:
        for g in v.groups:
            poids[v.index, g.group] = g.weight
    poids /= np.maximum(poids.sum(axis=1, keepdims=True), .0001)
    # Le t-shirt et le jean ont été décimés après sculpture. Réinterpoler les
    # poids sur les sommets restants, sans jamais déplacer la jambe avec le bras.
    v = np.fromfile(PLANS / "Proche.sommets", "<f4").reshape(-1, 8)
    q = v[:, :3][:, [0, 2, 1]].astype(float) * [1, 1, -1]
    u, w = v[:, 3] * 2048, (1-v[:, 7]) * 2048
    peau = ((u < 1110) & (w < 1170)) | ((u > 1598) & (w > 1918))
    vet = (u > 1110) & (w < 1170)
    distance, ids = cKDTree(points).query(q[peau])
    if distance.max() > .00005:
        raise ValueError("La topologie du personnage a changé")
    tissu, permutation = np.unique(q[vet], axis=0, return_inverse=True)
    d, voisin = cKDTree(habilles).query(tissu, k=4)
    coef = 1. / (1e-12 + d*d)
    coef /= coef.sum(axis=1, keepdims=True)
    influences = np.einsum("ijk,ij->ik", poids[voisin], coef)
    # À la taille, la chemise vient exactement contre le pantalon. Retrouver
    # les deux pièces par leur topologie et le bas du jean par la cheville.
    faces = permutation.reshape(-1, 3)
    a, b = np.vstack((faces[:, :2], faces[:, 1:])).T
    graphe = coo_matrix((np.ones(len(a)), (a, b)), shape=(len(tissu),) * 2)
    nombre, groupes = csgraph.connected_components(graphe, directed=False)
    assert nombre == 2
    jean = groupes == groupes[tissu[:, 1].argmin()]
    tags = np.zeros(len(v), dtype="u1")
    tags[peau] = identite[ids]
    tags[vet] = np.where(jean[permutation], 3, 2)
    triangles = tags.reshape(-1, 3)
    assert np.all(triangles[:, 0:1] == triangles)
    print("Classes", np.unique(tags, return_counts=True))

    code = np.zeros((len(v), 16), dtype="u1")
    for nom, pas in (("souffle", .0002), ("sursaut", .0005), ("repos", .000025), ("paupiere", .0002)):
        for b in rig.pose.bones:
            b.matrix_basis = base[b.name]
        bpy.context.view_layer.update()
        jouer(rig, nom)
        matrices = {b.name: np.array(rig.matrix_world @ b.matrix @ avant[b.name]) for b in rig.pose.bones}
        anime = [sommets(o) for o in acteurs]
        for i, p in enumerate(origine[len(acteurs):]):
            m = matrices["head" if i % 2 else "jaw"]
            anime.append(p @ m[:3, :3].T + m[:3, 3])
        delta = np.zeros_like(q)
        delta[peau] = (np.vstack(anime) - points)[ids]
        matrices_habit = np.array([matrices[g.name] for g in habit.vertex_groups]) - np.eye(4)
        mat = (influences @ matrices_habit.reshape(len(matrices_habit), -1)).reshape(-1, 4, 4)
        depl = np.einsum("ijk,ik->ij", mat[:, :3, :3], tissu) + mat[:, :3, 3]
        depl[jean] = 0.
        delta[vet] = depl[permutation]
        quantifie = np.rint(axes(delta) / pas)
        maximum = np.abs(quantifie).max()
        print(nom, "déplacement maximal en mètres", np.abs(delta).max(), "unités", maximum)
        if maximum > (32767 if nom == "repos" else 127):
            raise ValueError("Amplitude hors format")
        if nom == "repos":
            code[:, 8:14] = np.ascontiguousarray(quantifie, "<i2").view("u1").reshape(-1, 6)
        else:
            colonnes = {"souffle": [0, 1, 2], "sursaut": [4, 5, 6], "paupiere": [3, 7, 14]}[nom]
            code[:, colonnes] = quantifie.astype("i1").view("u1")
    code.tofile(PLANS / "Proche.pose")
    triangles[:, 0].tofile(PLANS / "Proche.classes")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("modele", type=Path)
    mouvements(p.parse_args().modele)
