"""Import generated Ricochey PBR maps and enforce texture settings."""

import sys
from pathlib import Path

import unreal

SCRIPT_PATH = Path(__file__).resolve()
SCRIPT_DIR = SCRIPT_PATH.parent
if str(SCRIPT_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPT_DIR))

from ricochey_asset_state import fingerprint_files, state_matches, write_state


PROJECT_ROOT = Path(unreal.Paths.project_dir()).resolve()
SOURCE_ROOT = PROJECT_ROOT / "SourceAssets" / "Surfaces" / "Generated"
DESTINATION = "/Game/Ricochey/Art/Surfaces"
DESTINATION_ROOT = PROJECT_ROOT / "Content" / "Ricochey" / "Art" / "Surfaces"
STATE_FILE = PROJECT_ROOT / "SourceAssets" / "ImportState" / "surfaces.json"
STATE_HELPER = SCRIPT_DIR / "ricochey_asset_state.py"


def set_if_supported(value, name, setting):
    try:
        value.set_editor_property(name, setting)
    except Exception as error:
        unreal.log_warning(f"Ricochey surface import: {name} unsupported: {error}")


def import_task(source, destination):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", str(source))
    task.set_editor_property("destination_path", destination)
    task.set_editor_property("destination_name", source.stem)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("replace_existing_settings", True)
    task.set_editor_property("save", True)
    return task


def configure_texture(asset_path, suffix):
    texture = unreal.EditorAssetLibrary.load_asset(asset_path)
    if not isinstance(texture, unreal.Texture2D):
        raise RuntimeError(f"Imported asset is not Texture2D: {asset_path}")
    set_if_supported(texture, "lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
    set_if_supported(texture, "never_stream", False)
    set_if_supported(texture, "virtual_texture_streaming", False)
    if suffix == "N":
        set_if_supported(texture, "srgb", False)
        set_if_supported(texture, "compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
    elif suffix == "ORME":
        set_if_supported(texture, "srgb", False)
        set_if_supported(texture, "compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    else:
        # CORRECTIF 03/08 : les cartes BaseColor sont ecrites en valeurs
        # LINEAIRES par generate_surface_textures.py (save_map fait
        # simplement array * 255). Les importer en srgb=True faisait subir a
        # ces valeurs un decodage sRGB->lineaire qu'elles n'auraient jamais du
        # subir : l'acier ecrit a 0.50 etait echantillonne a 0.21, le chrome
        # ecrit a 0.78 tombait a 0.57 au lieu de 0.95. A lui seul cet ecart
        # coutait un facteur 2 a 3 sur la reflectance de TOUTES les familles
        # metalliques — c'est la cause de fond du rendu pale et delave.
        # REVERT 03/08 : passer les BaseColor en srgb=False a DELAVE
        # l image au lieu de la corriger (murs quasi blancs). Le rendu pale
        # ne venait donc pas de la, mais d une SUREXPOSITION accumulee.
        set_if_supported(texture, "srgb", True)
        set_if_supported(texture, "compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
    unreal.EditorAssetLibrary.save_loaded_asset(texture, only_if_is_dirty=False)


if not SOURCE_ROOT.is_dir():
    raise RuntimeError(f"Missing generated surface directory: {SOURCE_ROOT}")

manifest = SOURCE_ROOT / "manifest.json"
if not manifest.is_file():
    raise RuntimeError(f"Missing generated surface manifest: {manifest}")

specifications = []
source_files = [manifest]
output_files = []
for style_dir in sorted(path for path in SOURCE_ROOT.iterdir() if path.is_dir()):
    destination = f"{DESTINATION}/{style_dir.name}"
    for suffix in ("BC", "N", "ORME"):
        source = style_dir / f"T_{style_dir.name}_{suffix}.png"
        if not source.is_file():
            raise RuntimeError(f"Missing generated map: {source}")
        asset_path = f"{destination}/{source.stem}"
        output_file = DESTINATION_ROOT / style_dir.name / f"{source.stem}.uasset"
        specifications.append((source, destination, asset_path, suffix))
        source_files.append(source)
        output_files.append(output_file)

input_identity = {
    "asset_count": len(specifications),
    "engine": unreal.SystemLibrary.get_engine_version(),
    "fingerprint_sha256": fingerprint_files(
        [SCRIPT_PATH, STATE_HELPER, *source_files],
        PROJECT_ROOT,
    ),
    "importer": "RicocheySurfaces",
    "schema": 1,
}

if state_matches(STATE_FILE, input_identity, output_files, PROJECT_ROOT):
    unreal.log(f"RICOCHEY_SURFACES_UP_TO_DATE count={len(specifications)}")
else:
    tasks = []
    assets = []
    for source, destination, asset_path, suffix in specifications:
        unreal.EditorAssetLibrary.make_directory(destination)
        tasks.append(import_task(source, destination))
        assets.append((asset_path, suffix))

    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    for asset_path, suffix in assets:
        configure_texture(asset_path, suffix)
    write_state(STATE_FILE, input_identity, output_files, PROJECT_ROOT)
    unreal.log(f"RICOCHEY_SURFACES_IMPORTED count={len(assets)}")
