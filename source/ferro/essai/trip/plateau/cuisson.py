"""Précalcul Cycles sur des triangles et coordonnées de texture vérifiés.

L'atelier fonctionne dans un répertoire de compilation. Les fichiers sources
Blender, les matériaux et la sauvegarde du jeu ne sont jamais modifiés.
"""
import argparse
import ctypes as ct
from pathlib import Path
import subprocess
import time

import bpy
import numpy as np
from PIL import Image

from atelier import rgb, source
from importer import PLANS

CACHE = Path("cache").resolve()
SOURCES = Path(__file__).resolve().parent
AXES = np.array([[1, 0, 0], [0, 0, 1], [0, -1, 0]], np.float32)
TAILLE = 2048


def lire(serie, nom, dim, dtype=np.float32):
    v = np.empty(len(serie)*dim, dtype)
    serie.foreach_get(nom, v)
    return v.reshape(-1, dim)


def geometrie(m):
    m.calc_loop_triangles()
    boucle = lire(m.loop_triangles, "loops", 3, np.int32).ravel()
    indices = lire(m.loops, "vertex_index", 1, np.int32).ravel()[boucle]
    co = lire(m.vertices, "co", 3)[indices] @ AXES
    normales = lire(m.corner_normals, "vector", 3)[boucle] @ AXES
    normales[np.linalg.norm(normales, axis=1) < .001] = [0, -1, 0]
    normales /= np.linalg.norm(normales, axis=1)[:, None]
    uv = lire(m.uv_layers["Atlas"].data, "uv", 2)[boucle]
    v = np.column_stack((co, uv[:, 0], normales, 1-uv[:, 1])).astype("<f4")
    if not (np.isfinite(v).all() and 0 <= uv.min() and uv.max() <= 1 and 0 < len(v) <= 2000000):
        raise ValueError("Géométrie hors format")
    return v, indices


def matin():
    """Changer la pose sur le maillage déplié, avant l'éclairage des surfaces."""
    d = bpy.data.objects["Proche"].data
    v, ids = geometrie(d)
    if v.tobytes() != (PLANS / "Proche.sommets").read_bytes():
        raise ValueError("Le maillage animé ne correspond pas aux UV de l'atelier")
    q = np.fromfile(PLANS / "Proche.pose", "i1").reshape(-1, 16)
    v[:, :3] += q[:, 8:14].copy().view("<i2") * .000025
    points = lire(d.vertices, "co", 3)
    points[ids] = v[:, :3] @ AXES.T
    if np.abs(points[ids] @ AXES - v[:, :3]).max() > .00001:
        raise ValueError("Déformation non continue sur une couture")
    d.vertices.foreach_set("co", points.ravel())
    d.update()
    return v


def allumer():
    for o in list(bpy.context.scene.objects):
        if o.type == "LIGHT":
            bpy.data.objects.remove(o, do_unlink=True)
    monde = bpy.context.scene.world.node_tree.nodes.get("Background")
    monde.inputs["Color"].default_value = (.39, .51, .73, 1.)
    monde.inputs["Strength"].default_value = .72
    for m in bpy.data.objects["Fond"].data.materials:
        if not m or not m.node_tree:
            continue
        bs = m.node_tree.nodes.get("Principled BSDF")
        if not bs:
            continue
        if m.name.startswith(("Baie ", "desk_lamp_arm_01_light", "Lave •")):
            bs.inputs["Emission Strength"].default_value *= .18
        if m.name == "Ciel":
            bs.inputs["Emission Color"].default_value = (*rgb("ffd5a2"), 1.)
            bs.inputs["Emission Strength"].default_value = 1.6
    source("Premiers rayons", (-1.58, -.74, 1.43), "ffcd91", 104, .44, (.04, .5, .19))
    source("Ciel à la fenêtre", (-1.59, -.19, 1.1), "c5dcff", 66, 1.45, (.0, .12, .5))
    source("Soleil sur le mur", (-1.36, -.8, 1.36), "ffe1b2", 62, .73, (.98, 1.44, .75))
    source("Lumière du sol", (1.57, -.69, .5), "ffe3cc", 22, 1.1, (-.35, .12, .79))
    source("Jour diffus", (.26, -1.52, 1.76), "e4eeff", 21, 1.1, (0., -.35, .52))
    source("Reflet dans le regard", (.09, -.76, .98), "fff0d1", .94, .20, (0., -.14, .73))


def regler(scene, echantillons):
    scene.render.engine = "CYCLES"
    scene.render.bake.view_from = "ACTIVE_CAMERA"
    scene.render.bake.margin_type = "EXTEND"
    scene.render.threads_mode = "FIXED"
    scene.render.threads = 4
    scene.cycles.device = "CPU"
    scene.cycles.max_bounces = 4
    scene.cycles.diffuse_bounces = 3
    scene.cycles.glossy_bounces = 3
    scene.cycles.use_denoising = True
    scene.cycles.samples = echantillons
    scene.cycles.adaptive_threshold = .05
    scene.cycles.sample_clamp_indirect = 3.
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGB"
    scene.render.image_settings.color_depth = "8"


def image(scene, nom, w, h):
    p = CACHE / (nom + ".png")
    scene.render.filepath = str(p)
    scene.render.resolution_x, scene.render.resolution_y = w, h
    bpy.ops.render.render(write_still=True)
    return np.array(Image.open(p).convert("RGB"))


def compiler():
    for nom in ("transfert", "marges"):
        src = SOURCES / (nom + ".cpp")
        entree = CACHE / ("projection.dylib" if nom == "transfert" else nom)
        if not entree.exists() or src.stat().st_mtime > entree.stat().st_mtime:
            options = ["-shared"] if nom == "transfert" else []
            subprocess.run(["c++", "-std=c++20", "-O3", *options, src, "-o", entree], check=True)


def dilater(v):
    p = subprocess.run([CACHE / "marges"], input=v.tobytes(), stdout=subprocess.PIPE, check=True)
    indices = np.frombuffer(p.stdout, np.int32)
    assert len(indices) == TAILLE**2 and 0 <= indices.min() <= indices.max() < len(indices)
    return indices


def cuire(o, nom, scene, relief, indices):
    debut = time.monotonic()
    print("Cuisson", nom, flush=True)
    bpy.ops.object.select_all(action="DESELECT")
    bpy.context.view_layer.objects.active = o
    o.select_set(True)
    im = bpy.data.images.new(nom, TAILLE, TAILLE, alpha=False, float_buffer=True, is_data=relief)
    temp = []
    for m in set(o.data.materials):
        if not m:
            continue
        nodes = m.node_tree.nodes
        for t in nodes:
            t.select = False
        t = nodes.new("ShaderNodeTexImage")
        t.image = im
        t.select = True
        nodes.active = t
        temp.append((nodes, t))
    ech = scene.cycles.samples
    if relief:
        scene.cycles.samples = 1
    bpy.ops.object.bake(type="NORMAL" if relief else "COMBINED", normal_space="OBJECT",
                        margin=4, margin_type="EXTEND", use_clear=True, uv_layer="Atlas")
    scene.cycles.samples = ech
    p = CACHE / (nom + ".png")
    if relief:
        im.filepath_raw, im.file_format = str(p), "PNG"
        im.save()
    else:
        im.save_render(str(p), scene=scene)
    for nodes, t in temp:
        nodes.remove(t)
    bpy.data.images.remove(im)
    print(nom, "achevé en", round(time.monotonic()-debut, 2), "s", flush=True)
    return np.array(Image.open(p).convert("RGB")).reshape(-1, 3)[indices].copy()


def enregistrer(nom, rgb):
    p = PLANS / (nom + ".png")
    im = Image.fromarray(rgb.reshape(TAILLE, TAILLE, 3))
    im.save(p, compress_level=6)


def observer(scene, proche, fond, classes, prefixe, jour, echantillons):
    """Deux projections de radiance sur la géométrie de référence, avec test Z."""
    grande = scene.camera
    ech = scene.cycles.samples
    scene.cycles.samples = echantillons
    vues = []
    suffixe = "-matin" if jour else ""
    for nom, cam, w, h in (("Large", grande, 1920, 1080),
                           ("Detail", bpy.data.objects["02 • La montée"], 1440, 810)):
        scene.camera = cam
        vues.append(image(scene, prefixe + nom + suffixe, w, h))
    scene.cycles.samples = ech
    scene.camera = grande
    scene.render.resolution_x, scene.render.resolution_y = 1920, 1080
    outil = ct.CDLL(str(CACHE / "projection.dylib"))
    p, i = ct.c_void_p, ct.c_int
    outil.details.argtypes = [p, p, i, i, p, p, i, i, i, i, i]
    outil.details.restype = i
    outil.transferer.argtypes = [p, p, i, i, p, p, i, i, i, i, p]
    outil.transferer.restype = i
    cams = np.fromfile(PLANS / "Cameras.bin", "<f4").reshape(-1, 20)
    z = np.zeros((TAILLE, TAILLE), "<u2")
    pixels = np.zeros((TAILLE, TAILLE, 3), "u1")
    geo = np.vstack([proche, fond])
    assert len(classes)*3 == len(geo) and classes.dtype == np.uint8 and classes.flags.c_contiguous
    for j, vue in enumerate(vues):
        h, w, _ = vue.shape
        y = j * 1100
        n = outil.details(z.ctypes.data, geo.ctypes.data, len(geo), len(proche),
                          classes.ctypes.data, cams[j].ctypes.data, w, h, y, int(bool(prefixe)), int(jour))
        assert 0 < n < w*h
        visibles = z[y:y+h, :w] > 0
        pixels[y:y+h, :w][visibles] = vue[visibles]
    enregistrer(prefixe + "Details" + suffixe, pixels)
    z.tofile(PLANS / (prefixe + "Distance" + suffixe + ".mm16"))
    return vues, cams, outil


def chambre(args):
    bpy.ops.wm.open_mainfile(filepath=str(CACHE / "deplie.blend"), load_ui=False, use_scripts=False)
    scene = bpy.context.scene
    regler(scene, args.ech)
    proche = matin()
    fond, _ = geometrie(bpy.data.objects["Fond"].data)
    if fond.tobytes() != (PLANS / "Fond.sommets").read_bytes():
        raise ValueError("Vérifier l'export du décor")
    allumer()
    bpy.context.view_layer.update()
    if args.apercu:
        image(scene, "Matin-apercu", 1152, 648)
        return
    compiler()
    classes = np.concatenate([np.zeros(len(proche)//3, "u1"),
                              np.fromfile(PLANS / "Fond.classes", "u1")])
    vues, cams, outil = observer(scene, proche, fond, classes, "", True, args.ech)
    for nom, v, autre in (("Proche", proche, fond), ("Fond", fond, proche)):
        indices = dilater(v)
        o = bpy.data.objects[nom]
        table = cuire(o, nom + "-matin", scene, False, indices)
        verts = np.vstack([v, autre])
        valide = np.zeros(TAILLE**2, np.uint8)
        for j, vue in enumerate(vues if nom == "Proche" else vues[:1]):
            h, w, _ = vue.shape
            n = outil.transferer(table.ctypes.data, verts.ctypes.data, len(v), len(verts),
                                 cams[j].ctypes.data, vue.ctypes.data, w, h, j, int(nom == "Proche"),
                                 valide.ctypes.data)
            assert n > 0
        table[valide == 0] = table[indices[valide == 0]]
        enregistrer(nom + "-matin", table)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--ech", type=int, default=12)
    cli.add_argument("--apercu", action="store_true")
    args = cli.parse_args()
    chambre(args)
