"""Modélisation des lieux dans Blender 5.2. Mesures en mètres, Z vertical.

Les objets sont créés directement par les données de maillage : pas de
changement de sélection ou de dépendance à une fenêtre Blender. Les lumières
et les matières restent éditables dans les fichiers de travail.
"""
from math import cos, pi, sin, tau

import bpy
from mathutils import Euler, Vector


def rgb(code):
    code = code.lstrip("#")
    if len(code) != 6:
        raise ValueError(code)
    def canal(i):
        v = int(code[i:i+2], 16) / 255.
        return v / 12.92 if v <= .04045 else ((v + .055) / 1.055) ** 2.4
    return tuple(canal(i) for i in (0, 2, 4))


def mat(nom, couleur, rug=.54, metal=0., bruit=0., grain=0., autre=None,
        lueur=0., jour=None, classe=0):
    """Le même grain en coordonnées réelles sur les objets d'une matière."""
    m = bpy.data.materials.new(nom)
    m.use_nodes = True
    m["classe"] = classe
    m["nuit"] = float(lueur)
    m["jour"] = float(jour if jour is not None else lueur)
    nodes = m.node_tree.nodes
    lien = m.node_tree.links.new
    bs = nodes.get("Principled BSDF")
    base = rgb(couleur)
    m.diffuse_color = (*base, 1.)
    bs.inputs["Base Color"].default_value = (*base, 1.)
    bs.inputs["Roughness"].default_value = rug
    bs.inputs["Metallic"].default_value = metal
    bs.inputs["Emission Color"].default_value = (*base, 1.)
    bs.inputs["Emission Strength"].default_value = lueur
    if bruit > 0 or grain > 0:
        pos = nodes.new("ShaderNodeNewGeometry")
        pos.location = (-1180, 300)
        noise = nodes.new("ShaderNodeTexNoise")
        noise.location = (-960, 300)
        noise.inputs["Scale"].default_value = bruit or 50.
        noise.inputs["Detail"].default_value = 4.
        noise.inputs["Roughness"].default_value = .63
        lien(pos.outputs["Position"], noise.inputs["Vector"])
        gamme = nodes.new("ShaderNodeValToRGB")
        gamme.location = (-670, 360)
        a, b = gamme.color_ramp.elements
        a.position, b.position = .23, .77
        sombre = rgb(autre) if autre else tuple(x * .7 for x in base)
        a.color, b.color = (*sombre, 1.), (*base, 1.)
        lien(noise.outputs["Fac"], gamme.inputs["Fac"])
        lien(gamme.outputs["Color"], bs.inputs["Base Color"])
        if grain > 0:
            relief = nodes.new("ShaderNodeBump")
            relief.location = (-540, -5)
            relief.inputs["Strength"].default_value = .63
            relief.inputs["Distance"].default_value = grain
            lien(noise.outputs["Fac"], relief.inputs["Height"])
            lien(relief.outputs["Normal"], bs.inputs["Normal"])
    return m


def placer(nom, donnees):
    o = bpy.data.objects.new(nom, donnees)
    bpy.context.scene.collection.objects.link(o)
    return o


def objet(nom, points, faces, m, doux=False):
    d = bpy.data.meshes.new(nom)
    d.from_pydata(points, [], faces, shade_flat=not doux)
    d.materials.append(m)
    d.update()
    return placer(nom, d)


def monde(points, p, rot):
    orientation = Euler(rot).to_matrix()
    centre = Vector(p)
    return [centre + orientation @ Vector(q) for q in points]


def boite(nom, p, taille, m, bord=0., rot=(0., 0., 0.)):
    x, y, z = (d * .5 for d in taille)
    co = [(-x, -y, h) for h in (-z, z)]
    points = [(u, v, h) for _, _, h in co for u, v in ((-x, -y), (x, -y), (x, y), (-x, y))]
    faces = [(3, 2, 1, 0), (4, 5, 6, 7)]
    faces.extend((i, (i+1) % 4, 4+(i+1) % 4, 4+i) for i in range(4))
    o = objet(nom, monde(points, p, rot), faces, m)
    if bord > 0:
        b = o.modifiers.new("Chants", "BEVEL")
        b.width = min(bord, min(x, y, z) * .98)
        b.segments = 3 if bord > .008 else 2
        b.harden_normals = True
        o.modifiers.new("Normales", "WEIGHTED_NORMAL")
    return o


def ruban(a, b):
    """Relier deux sections, y compris un pôle sans triangle dégénéré."""
    n = max(len(a), len(b))
    for i in range(n):
        j = (i + 1) % n
        if len(a) == 1:
            yield a[0], b[j], b[i]
        elif len(b) == 1:
            yield a[i], a[j], b[0]
        else:
            yield a[i], a[j], b[j], b[i]


def revolution(nom, profil, n, m, transformer):
    co, faces, avant = [], [], []
    for rayon, z in profil:
        debut = len(co)
        if rayon < 1e-8:
            co.append(transformer(0., 0., z))
        else:
            co.extend(transformer(rayon*cos(tau*i/n), rayon*sin(tau*i/n), z) for i in range(n))
        section = range(debut, len(co))
        if avant and (len(avant) > 1 or len(section) > 1):
            faces.extend(ruban(avant, section))
        avant = section
    return objet(nom, co, faces, m, True)


def tours(nom, p, profil, m, n=24, rot=(0., 0., 0.)):
    r = Euler(rot).to_matrix()
    centre = Vector(p)
    return revolution(nom, profil, n, m, lambda x, y, z: centre + r @ Vector((x, y, z)))


def ovale(nom, p, rayons, m, rot=(0., 0., 0.), n=16, h=8):
    co = Vector(p)
    r = Euler(rot).to_matrix()
    a, b, c = rayons
    profil = [(sin(i*pi/h), -cos(i*pi/h)) for i in range(h+1)]
    return revolution(nom, profil, n, m, lambda x, y, z: co + r @ Vector((a*x, b*y, c*z)))


def tube(nom, a, b, rayon, m, fin=None, n=12):
    dz = Vector(b) - Vector(a)
    if dz.length < .000001:
        raise ValueError(f"{nom} : tube de longueur nulle")
    fin = rayon if fin is None else fin
    profil = [(0., 0.), (rayon, 0.), (fin, dz.length), (0., dz.length)]
    o = tours(nom, a, profil, m, n, dz.to_track_quat("Z", "Y").to_euler())
    # Les disques aux deux extrémités doivent rester plats.
    if fin > 0. and rayon > 0.:
        for f in o.data.polygons:
            f.use_smooth = len(f.vertices) == 4
    return o


def trait(nom, points, rayon, m, n=7, ferme=False):
    """Transporter la section le long de la ligne sans torsion aux coudes."""
    p = []
    for q in points:
        if not p or (Vector(q) - p[-1]).length > .000001:
            p.append(Vector(q))
    if ferme and (p[0]-p[-1]).length < .000001:
        p.pop()
    if len(p) < (3 if ferme else 2):
        raise ValueError(f"{nom} : ligne incomplète")
    co, faces = [], []
    axe = None
    for i, q in enumerate(p):
        a = p[i-1] if i or ferme else q
        b = p[(i+1) % len(p)] if i+1 < len(p) or ferme else q
        t = ((q-a).normalized() + (b-q).normalized()).normalized()
        if axe is not None:
            axe = axe - t * t.dot(axe)
        if axe is None or axe.length < .01:
            axe = t.orthogonal()
        axe.normalize()
        v = t.cross(axe)
        co.extend(q + rayon * (axe*cos(tau*k/n) + v*sin(tau*k/n)) for k in range(n))
        if i:
            faces.extend(ruban(range((i-1)*n, i*n), range(i*n, (i+1)*n)))
    if ferme:
        dernier = len(co) - n
        j = min(range(n), key=lambda k: (co[k]-co[dernier]).length)
        faces.extend(ruban(range(dernier, len(co)), [(j+k) % n for k in range(n)]))
    else:
        faces.extend([tuple(reversed(range(n))), tuple(range(len(co)-n, len(co)))])
    return objet(nom, co, faces, m, True)


def source(nom, p, couleur, watts, taille=.2, vers=None):
    l = bpy.data.lights.new(nom, "AREA" if vers is not None else "POINT")
    l.color = rgb(couleur)
    l.energy = watts
    o = placer(nom, l)
    o.location = p
    if vers is not None:
        o.rotation_euler = (Vector(vers)-o.location).to_track_quat("-Z", "Y").to_euler()
        l.shape, l.size = "DISK", taille
    else:
        l.shadow_soft_size = taille
    return o
