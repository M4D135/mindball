#!/usr/bin/env python3
"""Generate the deterministic native Ricochey gameplay mesh kit in Blender."""

from __future__ import annotations

import argparse
import hashlib
import json
import math
import sys
from pathlib import Path

import bpy
from mathutils import Vector


def arguments() -> argparse.Namespace:
    argv = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=Path, required=True)
    return parser.parse_args(argv)


def reset_scene() -> None:
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    for datablocks in (bpy.data.meshes, bpy.data.curves, bpy.data.materials):
        for datablock in list(datablocks):
            if datablock.users == 0:
                datablocks.remove(datablock)

    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.length_unit = "CENTIMETERS"
    scene.unit_settings.scale_length = 0.01


def material(name: str, color: tuple[float, float, float, float], metallic: float, roughness: float):
    value = bpy.data.materials.new(name)
    value.diffuse_color = color
    value.use_nodes = True
    node = value.node_tree.nodes.get("Principled BSDF")
    if node is not None:
        node.inputs["Base Color"].default_value = color
        node.inputs["Metallic"].default_value = metallic
        node.inputs["Roughness"].default_value = roughness
    return value


def select_only(objects: list[bpy.types.Object]) -> None:
    bpy.ops.object.select_all(action="DESELECT")
    for obj in objects:
        obj.hide_render = False
        obj.hide_set(False)
        obj.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]


def smart_uv(obj: bpy.types.Object) -> None:
    """Create stable tangents for Unreal PBR materials on authored meshes."""
    select_only([obj])
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(66.0), island_margin=0.02)
    bpy.ops.object.mode_set(mode="OBJECT")


def join_meshes(
    objects: list[bpy.types.Object],
    name: str,
    *,
    apply_location: bool = False,
    force_smooth: bool = True,
) -> bpy.types.Object:
    select_only(objects)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.object.join()
    result = bpy.context.active_object
    result.name = name
    result.data.name = f"{name}_Mesh"
    bpy.ops.object.transform_apply(location=apply_location, rotation=True, scale=True)
    if force_smooth:
        for polygon in result.data.polygons:
            polygon.use_smooth = True
    return result


def recalc_normals(obj: bpy.types.Object) -> None:
    """Make hand-authored closed solids export consistent outward normals."""
    select_only([obj])
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.normals_make_consistent(inside=False)
    bpy.ops.object.mode_set(mode="OBJECT")


def add_ico(name: str, radius: float, subdivisions: int, mat) -> bpy.types.Object:
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=subdivisions, radius=radius, location=(0.0, 0.0, 0.0))
    obj = bpy.context.active_object
    obj.name = name
    obj.data.materials.append(mat)
    return obj


def add_torus(
    name: str,
    major_radius: float,
    minor_radius: float,
    rotation: tuple[float, float, float],
    mat,
    major_segments: int = 96,
    minor_segments: int = 12,
) -> bpy.types.Object:
    bpy.ops.mesh.primitive_torus_add(
        align="WORLD",
        major_segments=major_segments,
        minor_segments=minor_segments,
        location=(0.0, 0.0, 0.0),
        rotation=rotation,
        major_radius=major_radius,
        minor_radius=minor_radius,
    )
    obj = bpy.context.active_object
    obj.name = name
    obj.data.materials.append(mat)
    return obj


def create_ball(mat) -> bpy.types.Object:
    # Godot reference: one smooth chrome sphere, with no hoops, seams or
    # emissive ornaments.  Radius 50 is scaled to the gameplay radius 40 in UE.
    bpy.ops.mesh.primitive_uv_sphere_add(
        segments=96,
        ring_count=48,
        radius=50.0,
        location=(0.0, 0.0, 0.0),
    )
    obj = bpy.context.active_object
    obj.name = "SM_RicocheyBall"
    obj.data.name = "SM_RicocheyBall_Mesh"
    obj.data.materials.append(mat)
    for polygon in obj.data.polygons:
        polygon.use_smooth = True
    return obj


def create_beam(mat) -> bpy.types.Object:
    # The original paddle is four perfectly straight flat bars.  A chamfered
    # production beam changed its silhouette and must not be reintroduced.
    bpy.ops.mesh.primitive_cube_add(size=100.0, location=(0.0, 0.0, 0.0))
    obj = bpy.context.active_object
    obj.name = "SM_RicocheyPaddleBeam"
    obj.data.name = "SM_RicocheyPaddleBeam_Mesh"
    obj.data.materials.append(mat)
    smart_uv(obj)
    for polygon in obj.data.polygons:
        polygon.use_smooth = False
    return obj


def create_pickup(mat) -> bpy.types.Object:
    rotation = (math.pi * 0.5, 0.0, 0.0)
    pieces = [add_torus("PickupOuter", 36.0, 7.0, rotation, mat, 128, 16)]
    pieces.append(add_torus("PickupInner", 20.0, 3.0, rotation, mat, 96, 10))
    pieces.append(add_ico("PickupCore", 12.0, 3, mat))
    return join_meshes(pieces, "SM_RicocheyPickup")


def create_longitudinal_cylinder(mat) -> bpy.types.Object:
    """Cylinder whose authored axis becomes Unreal +X (corridor depth)."""
    bpy.ops.mesh.primitive_cylinder_add(
        vertices=48,
        radius=50.0,
        depth=100.0,
        end_fill_type="NGON",
        location=(0.0, 0.0, 0.0),
        rotation=(math.pi * 0.5, 0.0, 0.0),
    )
    obj = bpy.context.active_object
    obj.name = "SM_RicocheyCylinder"
    obj.data.name = "SM_RicocheyCylinder_Mesh"
    obj.data.materials.append(mat)
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    for polygon in obj.data.polygons:
        polygon.use_smooth = len(polygon.vertices) == 4
    return obj


def create_longitudinal_cone(mat) -> bpy.types.Object:
    """Cone pointing toward the player, as in Godot's _shape3d()."""
    bpy.ops.mesh.primitive_cone_add(
        vertices=48,
        radius1=0.0,
        radius2=50.0,
        depth=100.0,
        end_fill_type="NGON",
        location=(0.0, 0.0, 0.0),
        rotation=(math.pi * 0.5, 0.0, 0.0),
    )
    obj = bpy.context.active_object
    obj.name = "SM_RicocheyCone"
    obj.data.name = "SM_RicocheyCone_Mesh"
    obj.data.materials.append(mat)
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    for polygon in obj.data.polygons:
        polygon.use_smooth = len(polygon.vertices) == 3
    return obj


def create_longitudinal_pyramid(mat) -> bpy.types.Object:
    """Four-sided Godot pyramid, point toward the player, 100 cm bounds."""
    # Build it explicitly: applying a second Euler rotation to Cone(4) also
    # tilts its longitudinal axis.  These vertices preserve a strict 100 cm
    # cube of bounds and put the apex on Blender +Y, exported as Unreal -X.
    mesh = bpy.data.meshes.new("SM_RicocheyPyramid_Mesh")
    mesh.from_pydata(
        [
            (0.0, 50.0, 0.0),
            (-50.0, -50.0, -50.0),
            (50.0, -50.0, -50.0),
            (50.0, -50.0, 50.0),
            (-50.0, -50.0, 50.0),
        ],
        [],
        [(0, 1, 2), (0, 2, 3), (0, 3, 4), (0, 4, 1), (1, 4, 3, 2)],
    )
    mesh.update()
    obj = bpy.data.objects.new("SM_RicocheyPyramid", mesh)
    bpy.context.collection.objects.link(obj)
    obj.name = "SM_RicocheyPyramid"
    obj.data.materials.append(mat)
    smart_uv(obj)
    for polygon in obj.data.polygons:
        polygon.use_smooth = False
    return obj


def append_box_geometry(vertices, faces, x0, x1, y0, y1, z0, z1) -> None:
    """Append a closed box without changing the object's authored pivot."""
    base = len(vertices)
    vertices.extend(
        [
            (x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0),
            (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1),
        ]
    )
    faces.extend(
        [
            (base + 0, base + 3, base + 2, base + 1),
            (base + 4, base + 5, base + 6, base + 7),
            (base + 0, base + 1, base + 5, base + 4),
            (base + 1, base + 2, base + 6, base + 5),
            (base + 2, base + 3, base + 7, base + 6),
            (base + 3, base + 0, base + 4, base + 7),
        ]
    )


def append_prism_geometry(vertices, faces, profile, half_thickness: float) -> None:
    """Append a closed prism extruded along Y from an X-Z profile polygon.

    The profile lives in the pickup plane (Blender X-Z faces the player after
    the FBX axis conversion) and the prism keeps its authored pivot, so every
    caller stays centred on the gameplay origin.  Winding is normalised later
    by recalc_normals(), which keeps these tables easy to audit.
    """
    base = len(vertices)
    count = len(profile)
    vertices.extend((x, -half_thickness, z) for x, z in profile)
    vertices.extend((x, half_thickness, z) for x, z in profile)
    faces.append(tuple(base + index for index in range(count)))
    faces.append(tuple(base + count + index for index in reversed(range(count))))
    for index in range(count):
        next_index = (index + 1) % count
        faces.append(
            (base + index, base + next_index, base + count + next_index, base + count + index)
        )


def mesh_object(name: str, vertices, faces, mat, bevel_width: float) -> bpy.types.Object:
    mesh = bpy.data.meshes.new(f"{name}_Mesh")
    mesh.from_pydata(vertices, [], faces)
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(mat)
    smart_uv(obj)
    bevel = obj.modifiers.new("Production bevel", "BEVEL")
    bevel.width = bevel_width
    bevel.segments = 3
    bevel.limit_method = "ANGLE"
    return obj


def create_magnet_body(mat) -> bpy.types.Object:
    """Curved, extruded Godot horseshoe body; pivot remains at gameplay origin."""
    vertices = []
    faces = []
    outer = 84.0
    inner = 46.0
    center_depth = 30.0
    arm = 62.0
    half_thickness = 22.0
    segments = 16

    # The Unreal FBX importer preserves these authored axes: X is corridor
    # depth, Y is screen-horizontal and Z is the extruded local vertical.
    for index in range(segments + 1):
        angle = math.pi * index / segments
        for radius in (outer, inner):
            x = center_depth + math.sin(angle) * radius
            y = math.cos(angle) * radius
            vertices.extend([(x, y, -half_thickness), (x, y, half_thickness)])
    for index in range(segments):
        a = index * 4
        b = (index + 1) * 4
        # outer/inner walls, then the two broad lacquered faces
        faces.extend(
            [
                (a + 0, b + 0, b + 1, a + 1),
                (a + 2, a + 3, b + 3, b + 2),
                (a + 1, b + 1, b + 3, a + 3),
                (a + 0, a + 2, b + 2, b + 0),
            ]
        )
    faces.extend([(0, 1, 3, 2), (segments * 4, segments * 4 + 2, segments * 4 + 3, segments * 4 + 1)])
    # Two straight arms overlap the arc by one centimetre so no light leak
    # appears at grazing ray-traced angles.
    for sign in (-1.0, 1.0):
        append_box_geometry(
            vertices,
            faces,
            center_depth - arm,
            center_depth + 1.0,
            min(sign * inner, sign * outer),
            max(sign * inner, sign * outer),
            -half_thickness,
            half_thickness,
        )
    return mesh_object("SM_RicocheyMagnetBody", vertices, faces, mat, 2.2)


def create_magnet_tips(mat) -> bpy.types.Object:
    """White pole caps as a second PBR mesh sharing the body's exact pivot."""
    vertices = []
    faces = []
    outer = 84.0
    inner = 46.0
    center_depth = 30.0
    arm = 62.0
    tip = 26.0
    half_thickness = 22.0
    for sign in (-1.0, 1.0):
        append_box_geometry(
            vertices,
            faces,
            center_depth - arm - tip,
            center_depth - arm,
            min(sign * inner, sign * outer),
            max(sign * inner, sign * outer),
            -half_thickness,
            half_thickness,
        )
    return mesh_object("SM_RicocheyMagnetTips", vertices, faces, mat, 2.8)


# ---------------------------------------------------------------------------
# Pickup variants.  All of them follow the SM_RicocheyPickup conventions: the
# readable silhouette lives in the Blender X-Z plane (facing the player after
# the FBX conversion), the mesh stays thin along Y, fits the ~86 cm pickup
# footprint and keeps its pivot on the gameplay origin.  The pawn scales them
# with the same FVector(92)/100 factor as the legacy ring pickup.
# ---------------------------------------------------------------------------


def create_pickup_life(mat) -> bpy.types.Object:
    """Bevelled low-poly heart: one extruded 16-point profile, point down."""
    profile = [
        (0.0, -40.0), (18.0, -22.0), (32.0, -6.0), (40.0, 10.0),
        (38.0, 24.0), (28.0, 34.0), (16.0, 36.0), (6.0, 30.0),
        (0.0, 22.0),
        (-6.0, 30.0), (-16.0, 36.0), (-28.0, 34.0), (-38.0, 24.0),
        (-40.0, 10.0), (-32.0, -6.0), (-18.0, -22.0),
    ]
    vertices: list[tuple[float, float, float]] = []
    faces: list[tuple[int, ...]] = []
    append_prism_geometry(vertices, faces, profile, 12.0)
    obj = mesh_object("SM_RicocheyPickupLife", vertices, faces, mat, 3.0)
    recalc_normals(obj)
    return obj


def create_pickup_shield(mat) -> bpy.types.Object:
    """Point-up hexagonal shield: raised border ring around a domed panel."""

    def hexagon(radius: float) -> list[tuple[float, float]]:
        return [
            (radius * math.cos(math.radians(90.0 + 60.0 * step)),
             radius * math.sin(math.radians(90.0 + 60.0 * step)))
            for step in range(6)
        ]

    outer = hexagon(43.0)
    inner = hexagon(35.0)
    dome = hexagon(18.0)
    vertices: list[tuple[float, float, float]] = []
    # Ring layout: 0-5 back outer, 6-11 front outer, 12-17 border inner
    # plateau, 18-23 recessed panel edge, 24-29 dome mid ring, 30 apex.
    vertices.extend((x, -13.0, z) for x, z in outer)
    vertices.extend((x, 13.0, z) for x, z in outer)
    vertices.extend((x, 13.0, z) for x, z in inner)
    vertices.extend((x, 6.0, z) for x, z in inner)
    vertices.extend((x, 11.0, z) for x, z in dome)
    vertices.append((0.0, 15.0, 0.0))
    faces: list[tuple[int, ...]] = [tuple(range(6))]  # flat back cap
    for ring in range(4):  # outer wall, border plateau, recess wall, panel
        start = ring * 6
        for index in range(6):
            next_index = (index + 1) % 6
            faces.append(
                (start + index, start + next_index,
                 start + 6 + next_index, start + 6 + index)
            )
    for index in range(6):  # dome fan onto the apex
        faces.append((24 + index, 24 + (index + 1) % 6, 30))
    obj = mesh_object("SM_RicocheyPickupShield", vertices, faces, mat, 2.2)
    recalc_normals(obj)
    return obj


def create_pickup_x2(mat) -> bpy.types.Object:
    """Two thick '>>' chevrons: one prism object, two closed islands."""

    def chevron(offset: float) -> list[tuple[float, float]]:
        return [
            (-43.0 + offset, 40.0), (-5.0 + offset, 0.0), (-43.0 + offset, -40.0),
            (-27.0 + offset, -40.0), (11.0 + offset, 0.0), (-27.0 + offset, 40.0),
        ]

    vertices: list[tuple[float, float, float]] = []
    faces: list[tuple[int, ...]] = []
    append_prism_geometry(vertices, faces, chevron(0.0), 11.0)
    append_prism_geometry(vertices, faces, chevron(32.0), 11.0)
    obj = mesh_object("SM_RicocheyPickupX2", vertices, faces, mat, 2.4)
    recalc_normals(obj)
    return obj


def create_pickup_generic(mat) -> bpy.types.Object:
    """Faceted octahedral gem for bigger/smaller/fog and other bonuses."""
    # Brut surdimensionne (+22 %) : le bevel a facettes de 6.0 rabote ~20 %
    # sur les pointes de l'octaedre ; vise ~63x63x87 apres taille.
    vertices = [
        (37.5, 0.0, 0.0), (-37.5, 0.0, 0.0),
        (0.0, 37.5, 0.0), (0.0, -37.5, 0.0),
        (0.0, 0.0, 53.0), (0.0, 0.0, -53.0),
    ]
    faces = [
        (0, 2, 4), (2, 1, 4), (1, 3, 4), (3, 0, 4),
        (2, 0, 5), (1, 2, 5), (3, 1, 5), (0, 3, 5),
    ]
    # The wide bevel is the facet cut: 3 chamfer segments per edge turn the
    # raw octahedron into the gem while clamp_overlap keeps it watertight.
    obj = mesh_object("SM_RicocheyPickupGeneric", vertices, faces, mat, 6.0)
    recalc_normals(obj)
    return obj


def create_bumper(mat) -> bpy.types.Object:
    """Domed cylindrical stud with a raised torus collar, 100 cm bounds.

    The stud axis follows the corridor convention of SM_RicocheyCylinder
    (authored Blender Y becomes Unreal X) with the dome facing the player.
    """
    bpy.ops.mesh.primitive_cylinder_add(
        vertices=48,
        radius=38.0,
        depth=84.0,
        end_fill_type="NGON",
        location=(0.0, -8.0, 0.0),
        rotation=(math.pi * 0.5, 0.0, 0.0),
    )
    body = bpy.context.active_object
    body.name = "BumperBody"
    body.data.materials.append(mat)
    for polygon in body.data.polygons:
        polygon.use_smooth = len(polygon.vertices) == 4
    # Dome cap: front half bulges from the rim (y=34) to the 50 cm bound;
    # the rear half hides inside the body shell like the pickup core.
    bpy.ops.mesh.primitive_uv_sphere_add(
        segments=48, ring_count=24, radius=38.0, location=(0.0, 34.0, 0.0)
    )
    dome = bpy.context.active_object
    dome.name = "BumperDome"
    dome.scale = (1.0, 16.0 / 38.0, 1.0)
    dome.data.materials.append(mat)
    for polygon in dome.data.polygons:
        polygon.use_smooth = True
    # Collar: inner radius 36 sinks 2 cm into the body so no tangent seam
    # shimmers, outer radius 50 defines the 100 cm silhouette.
    collar = add_torus("BumperCollar", 43.0, 7.0, (math.pi * 0.5, 0.0, 0.0), mat, 96, 12)
    collar.location = (0.0, 18.0, 0.0)
    for polygon in collar.data.polygons:
        polygon.use_smooth = True
    return join_meshes(
        [body, dome, collar],
        "SM_RicocheyBumper",
        apply_location=True,
        force_smooth=False,
    )


def create_brick(mat) -> bpy.types.Object:
    """Chamfered breakable slab with three engraved fracture grooves.

    Built as one straight extrusion of a notched plan profile: two vertical
    grooves score the player-facing face (Blender +Y) and one scores the
    right side, so the impact-crack material has anchors to grow from while
    the mesh stays a clean 100 cm obstacle block.
    """
    profile = [
        (-50.0, -50.0), (50.0, -50.0),
        (50.0, -20.0), (44.0, -20.0), (44.0, -11.0), (50.0, -11.0),  # side groove
        (50.0, 50.0),
        (17.0, 50.0), (17.0, 45.0), (9.0, 45.0), (9.0, 50.0),        # front groove B
        (-13.0, 50.0), (-13.0, 44.0), (-22.0, 44.0), (-22.0, 50.0),  # front groove A
        (-50.0, 50.0),
    ]
    count = len(profile)
    vertices = [(x, y, -50.0) for x, y in profile]
    vertices.extend((x, y, 50.0) for x, y in profile)
    faces: list[tuple[int, ...]] = [
        tuple(reversed(range(count))),
        tuple(range(count, 2 * count)),
    ]
    for index in range(count):
        next_index = (index + 1) % count
        faces.append((index, next_index, count + next_index, count + index))
    obj = mesh_object("SM_RicocheyBrick", vertices, faces, mat, 2.5)
    recalc_normals(obj)
    return obj


def create_finish(mat) -> bpy.types.Object:
    """Finish-line gantry: two bevelled uprights under a full-width lintel.

    Thin along the corridor axis (authored Y) so the frame reads as a flat
    arrival portal; the boxes overlap by one centimetre like the magnet arms
    to avoid coplanar shells.
    """
    vertices: list[tuple[float, float, float]] = []
    faces: list[tuple[int, ...]] = []
    append_box_geometry(vertices, faces, -50.0, -38.0, -6.0, 6.0, -50.0, 43.0)
    append_box_geometry(vertices, faces, 38.0, 50.0, -6.0, 6.0, -50.0, 43.0)
    append_box_geometry(vertices, faces, -50.0, 50.0, -6.0, 6.0, 42.0, 50.0)
    obj = mesh_object("SM_RicocheyFinish", vertices, faces, mat, 1.8)
    recalc_normals(obj)
    return obj


def triangles(obj: bpy.types.Object) -> int:
    return sum(max(0, len(polygon.vertices) - 2) for polygon in obj.data.polygons)


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def export_asset(obj: bpy.types.Object, output: Path) -> dict[str, object]:
    select_only([obj])
    fbx_path = output / f"{obj.name}.fbx"
    glb_path = output / f"{obj.name}.glb"
    bpy.ops.export_scene.fbx(
        filepath=str(fbx_path),
        use_selection=True,
        object_types={"MESH"},
        use_mesh_modifiers=True,
        use_triangles=True,
        mesh_smooth_type="FACE",
        add_leaf_bones=False,
        axis_forward="-Y",
        axis_up="Z",
        apply_unit_scale=True,
        apply_scale_options="FBX_SCALE_UNITS",
        bake_space_transform=False,
        path_mode="AUTO",
    )
    bpy.ops.export_scene.gltf(
        filepath=str(glb_path),
        export_format="GLB",
        use_selection=True,
        export_apply=True,
        export_yup=True,
        export_materials="EXPORT",
        export_draco_mesh_compression_enable=False,
    )
    dimensions = tuple(round(float(value), 4) for value in obj.dimensions)
    return {
        "name": obj.name,
        "dimensions_cm": dimensions,
        "vertices": len(obj.data.vertices),
        "triangles": triangles(obj),
        "materials": len(obj.data.materials),
        "fbx": {"file": fbx_path.name, "sha256": sha256(fbx_path), "bytes": fbx_path.stat().st_size},
        "glb": {"file": glb_path.name, "sha256": sha256(glb_path), "bytes": glb_path.stat().st_size},
    }


def point_camera(camera: bpy.types.Object, target: Vector) -> None:
    camera.rotation_euler = (target - camera.location).to_track_quat("-Z", "Y").to_euler()


def preview(objects: list[bpy.types.Object], output: Path, floor_mat) -> None:
    positions = [
        (x, y, 52.0)
        for y in (315.0, 105.0, -105.0, -315.0)
        for x in (-300.0, -100.0, 100.0, 300.0)
    ]
    if len(objects) > len(positions):
        raise SystemExit("preview grid is too small for the kit")
    for original, location in zip(objects, positions):
        duplicate = original.copy()
        duplicate.data = original.data.copy()
        duplicate.name = f"Preview_{original.name}"
        duplicate.location = location
        bpy.context.collection.objects.link(duplicate)
        original.hide_render = True

    bpy.ops.mesh.primitive_plane_add(size=1600.0, location=(0.0, 0.0, 0.0))
    floor = bpy.context.active_object
    floor.name = "PreviewFloor"
    floor.data.materials.append(floor_mat)

    bpy.ops.object.light_add(type="AREA", location=(-300.0, -360.0, 460.0))
    key = bpy.context.active_object
    key.data.energy = 11000.0
    key.data.color = (0.10, 0.65, 1.0)
    key.data.shape = "DISK"
    key.data.size = 340.0
    point_camera(key, Vector((0.0, 0.0, 45.0)))

    bpy.ops.object.light_add(type="AREA", location=(360.0, 60.0, 340.0))
    rim = bpy.context.active_object
    rim.data.energy = 8200.0
    rim.data.color = (1.0, 0.05, 0.55)
    rim.data.size = 300.0
    point_camera(rim, Vector((20.0, 0.0, 45.0)))

    bpy.ops.object.camera_add(location=(480.0, -1120.0, 520.0))
    camera = bpy.context.active_object
    camera.data.lens = 46.0
    point_camera(camera, Vector((0.0, 0.0, 30.0)))

    scene = bpy.context.scene
    scene.camera = camera
    try:
        scene.render.engine = "BLENDER_EEVEE_NEXT"
    except TypeError:
        scene.render.engine = "BLENDER_EEVEE"
    scene.render.resolution_x = 1280
    scene.render.resolution_y = 720
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.filepath = str(output / "RicocheyKit_preview.png")
    scene.render.film_transparent = False
    scene.world.color = (0.001, 0.002, 0.008)
    bpy.ops.wm.save_as_mainfile(filepath=str(output / "RicocheyKit_preview.blend"))
    bpy.ops.render.render(write_still=True)


def main() -> None:
    args = arguments()
    args.output.mkdir(parents=True, exist_ok=True)
    reset_scene()

    shell = material("RicocheyShellPreview", (0.025, 0.18, 0.62, 1.0), 0.78, 0.16)
    magnet_red = material("RicocheyMagnetRedPreview", (0.92, 0.015, 0.008, 1.0), 0.55, 0.12)
    magnet_white = material("RicocheyMagnetWhitePreview", (0.86, 0.90, 1.0, 1.0), 0.78, 0.07)
    life_green = material("RicocheyLifePreview", (0.05, 0.72, 0.22, 1.0), 0.35, 0.30)
    shield_blue = material("RicocheyShieldPreview", (0.04, 0.52, 0.95, 1.0), 0.62, 0.18)
    boost_pink = material("RicocheyBoostPreview", (0.96, 0.16, 0.55, 1.0), 0.50, 0.22)
    gem_violet = material("RicocheyGemPreview", (0.52, 0.18, 0.95, 1.0), 0.42, 0.14)
    bumper_orange = material("RicocheyBumperPreview", (0.95, 0.30, 0.04, 1.0), 0.66, 0.18)
    brick_amber = material("RicocheyBrickPreview", (0.82, 0.55, 0.13, 1.0), 0.28, 0.42)
    finish_green = material("RicocheyFinishPreview", (0.30, 0.98, 0.60, 1.0), 0.55, 0.16)
    floor = material("RicocheyFloorPreview", (0.004, 0.008, 0.02, 1.0), 0.86, 0.23)
    objects = [
        create_ball(shell),
        create_beam(shell),
        create_pickup(shell),
        create_longitudinal_cylinder(shell),
        create_longitudinal_cone(shell),
        create_longitudinal_pyramid(shell),
        create_magnet_body(magnet_red),
        create_magnet_tips(magnet_white),
        create_pickup_life(life_green),
        create_pickup_shield(shield_blue),
        create_pickup_x2(boost_pink),
        create_pickup_generic(gem_violet),
        create_bumper(bumper_orange),
        create_brick(brick_amber),
        create_finish(finish_green),
    ]
    manifest = {
        "schema": 1,
        "units": "centimetres",
        "forward": "Unreal +X / Blender export -Y",
        "assets": [export_asset(obj, args.output) for obj in objects],
    }
    (args.output / "asset_manifest.json").write_text(
        json.dumps(manifest, indent=2, sort_keys=True) + "\n",
        encoding="utf-8",
    )
    preview(objects, args.output, floor)
    print("RICOCHEY_BLENDER_KIT_READY")


if __name__ == "__main__":
    main()
