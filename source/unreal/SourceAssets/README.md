# Ricochey 3D source assets

This directory is the editable source side of the Unreal art pipeline. Unreal
runtime assets stay under `Content/Ricochey/Art`.

## Layout

- `RicocheyKit/`: deterministic Blender-generated gameplay meshes.
- `Incoming/<asset>/reference/`: source photos owned by David, or photos for
  which every identifiable person has explicitly consented to 3D processing.
- `Incoming/<asset>/rodin/`: raw GLB/FBX downloaded from Rodin/Hyper3D.
- `Incoming/<asset>/working/`: Blender cleanup and retopology files.
- `Incoming/<asset>/export/`: normalized files ready for Unreal import.

Never overwrite the raw Rodin download. Keep it as provenance, then normalize a
copy with `Scripts/prepare_rodin_static.sh`.

## Reference kit

Generate the native Ricochey ball, paddle beam and pickup on david-pc:

```bash
Scripts/build_3d_assets.sh
```

The command writes FBX, GLB, a Blender scene, a manifest and a visual preview to
`SourceAssets/RicocheyKit/Generated/`.

## Rodin / photo workflow

1. Put the authorized photos in `Incoming/<asset>/reference/`.
2. Generate the source mesh in Rodin and download GLB or FBX to
   `Incoming/<asset>/rodin/`.
3. Normalize a static prop with Blender:

```bash
Scripts/prepare_rodin_static.sh \
  SourceAssets/Incoming/<asset>/rodin/source.glb \
  <asset> \
  180
```

The last argument is the target height in centimetres. Character rigging,
facial work and animation are a separate reviewed stage; the static intake
script deliberately does not invent or destroy a skeleton.

Before commercial use, retain the source-photo authorization and verify the
license attached to the generated model.
