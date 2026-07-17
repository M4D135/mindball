"""Import generated Ricochey PBR maps and enforce texture settings."""

from pathlib import Path

import unreal


SOURCE_ROOT = Path(unreal.Paths.project_dir()) / "SourceAssets" / "Surfaces" / "Generated"
DESTINATION = "/Game/Ricochey/Art/Surfaces"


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
        set_if_supported(texture, "srgb", True)
        set_if_supported(texture, "compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
    unreal.EditorAssetLibrary.save_loaded_asset(texture, only_if_is_dirty=False)


if not SOURCE_ROOT.is_dir():
    raise RuntimeError(f"Missing generated surface directory: {SOURCE_ROOT}")

tasks = []
assets = []
for style_dir in sorted(path for path in SOURCE_ROOT.iterdir() if path.is_dir()):
    destination = f"{DESTINATION}/{style_dir.name}"
    unreal.EditorAssetLibrary.make_directory(destination)
    for suffix in ("BC", "N", "ORME"):
        source = style_dir / f"T_{style_dir.name}_{suffix}.png"
        if not source.is_file():
            raise RuntimeError(f"Missing generated map: {source}")
        tasks.append(import_task(source, destination))
        assets.append((f"{destination}/{source.stem}", suffix))

unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for asset_path, suffix in assets:
    configure_texture(asset_path, suffix)
unreal.log(f"RICOCHEY_SURFACES_IMPORTED count={len(assets)}")
