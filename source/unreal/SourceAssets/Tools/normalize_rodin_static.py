#!/usr/bin/env python3
"""Normalize one Rodin/static photo mesh for the Ricochey Unreal pipeline."""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

import bpy
from mathutils import Vector


def arguments() -> argparse.Namespace:
    argv = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
    parser = argparse.ArgumentParser()
    parser.add_argument("--input", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--name", required=True)
    parser.add_argument("--target-height-cm", type=float, default=180.0)
    parser.add_argument("--max-triangles", type=int, default=180_000)
    return parser.parse_args(argv)


def reset_scene() -> None:
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.length_unit = "CENTIMETERS"
    scene.unit_settings.scale_length = 0.01


def import_source(path: Path) -> None:
    suffix = path.suffix.lower()
    if suffix in {".glb", ".gltf"}:
        bpy.ops.import_scene.gltf(filepath=str(path))
    elif suffix == ".fbx":
        bpy.ops.import_scene.fbx(filepath=str(path), automatic_bone_orientation=False)
    elif suffix == ".obj":
        bpy.ops.wm.obj_import(filepath=str(path))
    else:
        raise RuntimeError(f"Unsupported Rodin source: {suffix}")


def world_bounds(objects: list[bpy.types.Object]) -> tuple[Vector, Vector]:
    points = [obj.matrix_world @ Vector(corner) for obj in objects for corner in obj.bound_box]
    return (
        Vector((min(point.x for point in points), min(point.y for point in points), min(point.z for point in points))),
        Vector((max(point.x for point in points), max(point.y for point in points), max(point.z for point in points))),
    )


def join_meshes(objects: list[bpy.types.Object], name: str) -> bpy.types.Object:
    bpy.ops.object.select_all(action="DESELECT")
    for obj in objects:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.object.convert(target="MESH")
    if len(objects) > 1:
        bpy.ops.object.join()
    result = bpy.context.active_object
    result.name = name
    result.data.name = f"{name}_Mesh"
    return result


def triangle_count(obj: bpy.types.Object) -> int:
    return sum(max(0, len(polygon.vertices) - 2) for polygon in obj.data.polygons)


def normalize(obj: bpy.types.Object, target_height: float, max_triangles: int) -> None:
    minimum, maximum = world_bounds([obj])
    height = maximum.z - minimum.z
    if height <= 1e-6:
        raise RuntimeError("Source mesh has zero height")
    scale = target_height / height
    obj.scale = tuple(value * scale for value in obj.scale)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)

    minimum, maximum = world_bounds([obj])
    center = (minimum + maximum) * 0.5
    obj.location += Vector((-center.x, -center.y, -minimum.z))
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)

    before = triangle_count(obj)
    if before > max_triangles:
        modifier = obj.modifiers.new(name="RicocheyTriangleBudget", type="DECIMATE")
        modifier.decimate_type = "COLLAPSE"
        modifier.ratio = max(0.05, max_triangles / float(before))
        modifier.use_collapse_triangulate = True
        bpy.ops.object.modifier_apply(modifier=modifier.name)

    triangulate = obj.modifiers.new(name="RicocheyTriangulate", type="TRIANGULATE")
    triangulate.keep_custom_normals = True
    bpy.ops.object.modifier_apply(modifier=triangulate.name)


def export(obj: bpy.types.Object, output: Path) -> None:
    output.mkdir(parents=True, exist_ok=True)
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(
        filepath=str(output / f"{obj.name}.fbx"),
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
        path_mode="COPY",
        embed_textures=True,
    )
    bpy.ops.export_scene.gltf(
        filepath=str(output / f"{obj.name}.glb"),
        export_format="GLB",
        use_selection=True,
        export_apply=True,
        export_yup=True,
        export_materials="EXPORT",
        export_draco_mesh_compression_enable=False,
    )
    bpy.ops.wm.save_as_mainfile(filepath=str(output / f"{obj.name}.blend"))


def main() -> None:
    args = arguments()
    if not args.input.is_file():
        raise RuntimeError(f"Missing source mesh: {args.input}")
    reset_scene()
    import_source(args.input)
    meshes = [obj for obj in bpy.context.scene.objects if obj.type == "MESH"]
    armatures = [obj for obj in bpy.context.scene.objects if obj.type == "ARMATURE"]
    if armatures:
        raise RuntimeError("Rigged source detected: use the reviewed character pipeline, not static normalization")
    if not meshes:
        raise RuntimeError("No mesh found in source")
    name = args.name if args.name.startswith("SM_") else f"SM_{args.name}"
    obj = join_meshes(meshes, name)
    normalize(obj, args.target_height_cm, args.max_triangles)
    export(obj, args.output)
    dimensions = [round(float(value), 4) for value in obj.dimensions]
    (args.output / f"{name}.json").write_text(
        json.dumps(
            {
                "schema": 1,
                "source": str(args.input.resolve()),
                "name": name,
                "dimensions_cm": dimensions,
                "triangles": triangle_count(obj),
                "target_height_cm": args.target_height_cm,
            },
            indent=2,
            sort_keys=True,
        )
        + "\n",
        encoding="utf-8",
    )
    print("RICOCHEY_RODIN_STATIC_READY")


if __name__ == "__main__":
    main()
