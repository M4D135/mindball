"""Import deterministic Blender meshes and enforce Unreal production settings."""

import sys
from pathlib import Path

import unreal

SCRIPT_PATH = Path(__file__).resolve()
SCRIPT_DIR = SCRIPT_PATH.parent
if str(SCRIPT_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPT_DIR))

from ricochey_asset_state import fingerprint_files, state_matches, write_state


PROJECT_ROOT = Path(unreal.Paths.project_dir()).resolve()
SOURCE_ROOT = PROJECT_ROOT / "SourceAssets" / "RicocheyKit" / "Generated"
DESTINATION = "/Game/Ricochey/Art/Production"
DESTINATION_ROOT = PROJECT_ROOT / "Content" / "Ricochey" / "Art" / "Production"
STATE_FILE = PROJECT_ROOT / "SourceAssets" / "ImportState" / "geometry.json"
STATE_HELPER = SCRIPT_DIR / "ricochey_asset_state.py"
ASSETS = (
    "SM_RicocheyBall",
    "SM_RicocheyPaddleBeam",
    "SM_RicocheyPickup",
    "SM_RicocheyCylinder",
    "SM_RicocheyCone",
    "SM_RicocheyPyramid",
    "SM_RicocheyMagnetBody",
    "SM_RicocheyMagnetTips",
    "SM_RicocheyPickupLife",
    "SM_RicocheyPickupShield",
    "SM_RicocheyPickupX2",
    "SM_RicocheyPickupGeneric",
    "SM_RicocheyBumper",
    "SM_RicocheyBrick",
    "SM_RicocheyFinish",
)


def set_if_supported(value, name, setting):
    try:
        value.set_editor_property(name, setting)
    except Exception as error:
        unreal.log_warning(f"Ricochey 3D import: {name} unsupported: {error}")


def import_task(name):
    source = SOURCE_ROOT / f"{name}.fbx"
    if not source.is_file():
        raise RuntimeError(f"Missing generated source mesh: {source}")

    options = unreal.FbxImportUI()
    set_if_supported(options, "import_mesh", True)
    set_if_supported(options, "import_as_skeletal", False)
    set_if_supported(options, "import_materials", False)
    set_if_supported(options, "import_textures", False)
    set_if_supported(options, "mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    static_data = options.get_editor_property("static_mesh_import_data")
    set_if_supported(static_data, "combine_meshes", True)
    set_if_supported(static_data, "generate_lightmap_u_vs", False)
    set_if_supported(static_data, "auto_generate_collision", False)
    set_if_supported(static_data, "convert_scene", True)
    set_if_supported(static_data, "convert_scene_unit", True)

    task = unreal.AssetImportTask()
    task.set_editor_property("filename", str(source))
    task.set_editor_property("destination_path", DESTINATION)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("replace_existing_settings", True)
    task.set_editor_property("save", True)
    task.set_editor_property("options", options)
    return task


def enforce_mesh_settings(name):
    asset_path = f"{DESTINATION}/{name}"
    mesh = unreal.EditorAssetLibrary.load_asset(asset_path)
    if not isinstance(mesh, unreal.StaticMesh):
        raise RuntimeError(f"Imported asset is not a StaticMesh: {asset_path}")

    nanite = mesh.get_editor_property("nanite_settings")
    nanite.set_editor_property("enabled", True)
    mesh.set_editor_property("nanite_settings", nanite)
    verified = mesh.get_editor_property("nanite_settings")
    if not verified.get_editor_property("enabled"):
        raise RuntimeError(f"Nanite was not enabled for {asset_path}")

    unreal.EditorAssetLibrary.save_loaded_asset(mesh, only_if_is_dirty=False)
    bounds = mesh.get_bounds()
    if min(bounds.box_extent.x, bounds.box_extent.y, bounds.box_extent.z) <= 0.1:
        raise RuntimeError(f"Invalid bounds for {asset_path}: {bounds.box_extent}")
    unreal.log(f"RICOCHEY_3D_IMPORTED {asset_path} extent={bounds.box_extent}")


source_files = [SOURCE_ROOT / f"{name}.fbx" for name in ASSETS]
for source_file in source_files:
    if not source_file.is_file():
        raise RuntimeError(f"Missing generated source mesh: {source_file}")
output_files = [DESTINATION_ROOT / f"{name}.uasset" for name in ASSETS]
input_identity = {
    "asset_count": len(ASSETS),
    "engine": unreal.SystemLibrary.get_engine_version(),
    "fingerprint_sha256": fingerprint_files(
        [SCRIPT_PATH, STATE_HELPER, *source_files],
        PROJECT_ROOT,
    ),
    "importer": "RicocheyGeometry",
    "schema": 1,
}

if state_matches(STATE_FILE, input_identity, output_files, PROJECT_ROOT):
    unreal.log(f"RICOCHEY_3D_UP_TO_DATE count={len(ASSETS)}")
else:
    unreal.EditorAssetLibrary.make_directory(DESTINATION)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(
        [import_task(name) for name in ASSETS]
    )
    for asset_name in ASSETS:
        enforce_mesh_settings(asset_name)
    write_state(STATE_FILE, input_identity, output_files, PROJECT_ROOT)
    unreal.log("RICOCHEY_3D_IMPORT_READY")
