import os
import sys
from pathlib import Path

import unreal

SCRIPT_PATH = Path(__file__).resolve()
SCRIPT_DIR = SCRIPT_PATH.parent
if str(SCRIPT_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPT_DIR))

from ricochey_asset_state import fingerprint_files, state_matches, write_state


PROJECT_ROOT = Path(unreal.Paths.project_dir()).resolve()
ROOT = "/Game/Materials"
STATE_FILE = PROJECT_ROOT / "SourceAssets" / "ImportState" / "materials.json"
STATE_HELPER = SCRIPT_DIR / "ricochey_asset_state.py"
MATERIAL_NAMES = (
    "M_RicocheyNeon",
    "M_RicocheyBall",
    "M_RicocheyPaddle",
    "M_RicocheyGlass",
    "M_RicocheyShell",
    "M_RicocheySurface",
)

def reset_asset(name):
    path = f"{ROOT}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        if not unreal.EditorAssetLibrary.delete_asset(path):
            raise RuntimeError(f"Unable to replace {path}")
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        name,
        ROOT,
        unreal.Material,
        unreal.MaterialFactoryNew(),
    )


def vector_parameter(material, name, value, x, y):
    expression = unreal.MaterialEditingLibrary.create_material_expression(
        material,
        unreal.MaterialExpressionVectorParameter,
        node_pos_x=x,
        node_pos_y=y,
    )
    expression.set_editor_property("parameter_name", name)
    expression.set_editor_property("default_value", value)
    return expression


def scalar_parameter(material, name, value, x, y):
    expression = unreal.MaterialEditingLibrary.create_material_expression(
        material,
        unreal.MaterialExpressionScalarParameter,
        node_pos_x=x,
        node_pos_y=y,
    )
    expression.set_editor_property("parameter_name", name)
    expression.set_editor_property("default_value", value)
    return expression


def texture_parameter(material, name, texture, sampler_type, x, y):
    expression = unreal.MaterialEditingLibrary.create_material_expression(
        material,
        unreal.MaterialExpressionTextureSampleParameter2D,
        node_pos_x=x,
        node_pos_y=y,
    )
    expression.set_editor_property("parameter_name", name)
    expression.set_editor_property("texture", texture)
    expression.set_editor_property("sampler_type", sampler_type)
    return expression


def cube_texture_parameter(material, name, texture, sampler_type, x, y):
    expression = unreal.MaterialEditingLibrary.create_material_expression(
        material,
        unreal.MaterialExpressionTextureSampleParameterCube,
        node_pos_x=x,
        node_pos_y=y,
    )
    expression.set_editor_property("parameter_name", name)
    expression.set_editor_property("texture", texture)
    expression.set_editor_property("sampler_type", sampler_type)
    return expression


def multiply(material, a, a_output, b, b_output, x, y):
    expression = unreal.MaterialEditingLibrary.create_material_expression(
        material,
        unreal.MaterialExpressionMultiply,
        node_pos_x=x,
        node_pos_y=y,
    )
    unreal.MaterialEditingLibrary.connect_material_expressions(a, a_output, expression, "A")
    unreal.MaterialEditingLibrary.connect_material_expressions(b, b_output, expression, "B")
    return expression


def connect_output(expression, output_name, material_property):
    if not unreal.MaterialEditingLibrary.connect_material_property(
        expression,
        output_name,
        material_property,
    ):
        raise RuntimeError(f"Unable to connect {material_property}")


def connect_nodes(source, source_output, target, target_input):
    if not unreal.MaterialEditingLibrary.connect_material_expressions(
        source,
        source_output,
        target,
        target_input,
    ):
        raise RuntimeError(
            f"Unable to connect {source.get_name()}:{source_output} "
            f"to {target.get_name()}:{target_input}"
        )


def add(material, a, a_output, b, b_output, x, y):
    expression = unreal.MaterialEditingLibrary.create_material_expression(
        material,
        unreal.MaterialExpressionAdd,
        node_pos_x=x,
        node_pos_y=y,
    )
    unreal.MaterialEditingLibrary.connect_material_expressions(a, a_output, expression, "A")
    unreal.MaterialEditingLibrary.connect_material_expressions(b, b_output, expression, "B")
    return expression


def subtract(material, a, a_output, b, b_output, x, y):
    expression = unreal.MaterialEditingLibrary.create_material_expression(
        material,
        unreal.MaterialExpressionSubtract,
        node_pos_x=x,
        node_pos_y=y,
    )
    unreal.MaterialEditingLibrary.connect_material_expressions(a, a_output, expression, "A")
    unreal.MaterialEditingLibrary.connect_material_expressions(b, b_output, expression, "B")
    return expression


def maximum(material, a, a_output, b, b_output, x, y):
    expression = unreal.MaterialEditingLibrary.create_material_expression(
        material,
        unreal.MaterialExpressionMax,
        node_pos_x=x,
        node_pos_y=y,
    )
    unreal.MaterialEditingLibrary.connect_material_expressions(a, a_output, expression, "A")
    unreal.MaterialEditingLibrary.connect_material_expressions(b, b_output, expression, "B")
    return expression


def create_neon():
    material = reset_asset("M_RicocheyNeon")
    material.set_editor_property("used_with_instanced_static_meshes", True)
    material.set_editor_property("used_with_nanite", True)
    # Default Lit conserve l'emission mais rend enfin la surface visible par
    # Lumen Hit Lighting, les ombres RT et les reflets metalliques du couloir.
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    color = vector_parameter(
        material,
        "Color",
        unreal.LinearColor(0.02, 0.75, 1.0, 1.0),
        -700,
        -80,
    )
    strength = scalar_parameter(material, "EmissiveStrength", 32.0, -700, 120)
    multiply = unreal.MaterialEditingLibrary.create_material_expression(
        material,
        unreal.MaterialExpressionMultiply,
        node_pos_x=-350,
        node_pos_y=-40,
    )
    unreal.MaterialEditingLibrary.connect_material_expressions(color, "RGB", multiply, "A")
    unreal.MaterialEditingLibrary.connect_material_expressions(strength, "", multiply, "B")
    connect_output(multiply, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    connect_output(color, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    connect_output(
        scalar_parameter(material, "Roughness", 0.055, -350, 180),
        "",
        unreal.MaterialProperty.MP_ROUGHNESS,
    )
    connect_output(
        scalar_parameter(material, "Metallic", 0.50, -350, 270),
        "",
        unreal.MaterialProperty.MP_METALLIC,
    )
    errors = unreal.MaterialEditingLibrary.recompile_material(material)
    if errors:
        raise RuntimeError("M_RicocheyNeon: " + " | ".join(errors))
    unreal.EditorAssetLibrary.save_loaded_asset(material, only_if_is_dirty=False)


def create_ball():
    """Polished mirror ball with a runtime cubemap path for mobile."""
    material = reset_asset("M_RicocheyBall")
    material.set_editor_property("used_with_nanite", True)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    color = vector_parameter(
        material,
        "Color",
        # Oracle Godot : chrome blanc, metallic 1, roughness 0. La cubemap
        # mobile est traitee separement et ne doit pas teinter l'albedo PBR.
        unreal.LinearColor(0.96, 0.97, 1.0, 1.0),
        -420,
        -120,
    )
    connect_output(color, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    connect_output(
        scalar_parameter(material, "Metallic", 1.0, -420, 20),
        "",
        unreal.MaterialProperty.MP_METALLIC,
    )
    connect_output(
        scalar_parameter(material, "Roughness", 0.006, -420, 110),
        "",
        unreal.MaterialProperty.MP_ROUGHNESS,
    )
    connect_output(
        scalar_parameter(material, "Specular", 1.0, -420, 200),
        "",
        unreal.MaterialProperty.MP_SPECULAR,
    )
    # Metallic materials have no diffuse response. This tiny floor only keeps
    # the silhouette legible before the first runtime cube capture arrives.
    ambient = scalar_parameter(material, "AmbientEmission", 0.0, -420, 300)
    ambient_color = unreal.MaterialEditingLibrary.create_material_expression(
        material,
        unreal.MaterialExpressionMultiply,
        node_pos_x=-120,
        node_pos_y=290,
    )
    unreal.MaterialEditingLibrary.connect_material_expressions(color, "RGB", ambient_color, "A")
    unreal.MaterialEditingLibrary.connect_material_expressions(ambient, "", ambient_color, "B")

    # A very low Fresnel edge lift keeps the contour readable without painting
    # a fake white highlight over the environment reflection.
    fresnel = unreal.MaterialEditingLibrary.create_material_expression(
        material,
        unreal.MaterialExpressionFresnel,
        node_pos_x=-360,
        node_pos_y=430,
    )
    edge_strength = scalar_parameter(material, "EdgeLift", 0.004, -420, 540)
    edge = unreal.MaterialEditingLibrary.create_material_expression(
        material,
        unreal.MaterialExpressionMultiply,
        node_pos_x=-120,
        node_pos_y=450,
    )
    unreal.MaterialEditingLibrary.connect_material_expressions(fresnel, "", edge, "A")
    unreal.MaterialEditingLibrary.connect_material_expressions(edge_strength, "", edge, "B")
    readable_chrome = unreal.MaterialEditingLibrary.create_material_expression(
        material,
        unreal.MaterialExpressionAdd,
        node_pos_x=80,
        node_pos_y=350,
    )
    unreal.MaterialEditingLibrary.connect_material_expressions(ambient_color, "", readable_chrome, "A")
    unreal.MaterialEditingLibrary.connect_material_expressions(edge, "", readable_chrome, "B")

    # iOS has neither Lumen nor HW ray tracing. A SceneCaptureCube follows the
    # ball at runtime and replaces this engine fallback through MirrorCube.
    # ReflectionVectorWS gives true spherical environment mapping; the result
    # remains combined with the regular metallic BRDF on desktop.
    default_cube = unreal.load_object(
        None, "/Engine/EngineResources/DefaultTextureCube.DefaultTextureCube"
    )
    if not isinstance(default_cube, unreal.TextureCube):
        default_cube = unreal.load_object(
            None, "/Engine/Engine_MI_Shaders/T_Cubemap_01.T_Cubemap_01"
        )
    if not isinstance(default_cube, unreal.TextureCube):
        raise RuntimeError("Default engine cubemap unavailable")
    reflection = unreal.MaterialEditingLibrary.create_material_expression(
        material,
        unreal.MaterialExpressionReflectionVectorWS,
        node_pos_x=-700,
        node_pos_y=720,
    )
    mirror_cube = cube_texture_parameter(
        material,
        "MirrorCube",
        default_cube,
        unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,
        -420,
        700,
    )
    # MaterialEditingLibrary uses the graph's shortened pin label in UE 5.8.
    connect_nodes(reflection, "", mirror_cube, "UVs")
    mirror_tint_color = vector_parameter(
        material,
        "MirrorTint",
        unreal.LinearColor(0.95, 0.97, 1.0, 1.0),
        -420,
        840,
    )
    mirror_tint = multiply(
        material, mirror_cube, "RGB", mirror_tint_color, "RGB", -100, 700
    )
    # Lift the black point before increasing contrast. This prevents pale
    # corridor walls from washing the whole sphere while preserving HDR neon.
    mirror_black_point = scalar_parameter(
        material, "MirrorBlackPoint", 0.12, -420, 980
    )
    mirror_floor = scalar_parameter(material, "MirrorFloor", 0.0, -420, 1080)
    mirror_rebased = subtract(
        material, mirror_tint, "", mirror_black_point, "", 120, 690
    )
    mirror_clamped = maximum(
        material, mirror_rebased, "", mirror_floor, "", 330, 690
    )
    mirror_contrast = scalar_parameter(
        material, "MirrorContrast", 1.35, -180, 980
    )
    mirror_contrasted = multiply(
        material, mirror_clamped, "", mirror_contrast, "", 530, 700
    )
    # Une cubemap parfaite peut se confondre avec le fond et paraitre
    # transparente. Le centre conserve 100 % du reflet ; le bord tombe a 42 %
    # avant qu'un fin eclat PBR ne redessine la silhouette du chrome.
    edge_falloff = scalar_parameter(
        material, "MirrorEdgeFalloff", -0.58, 340, 1130
    )
    shaped_edge = multiply(
        material, fresnel, "", edge_falloff, "", 550, 1050
    )
    shape_base = scalar_parameter(material, "MirrorShapeBase", 1.0, 550, 1190)
    reflection_shape = add(
        material, shaped_edge, "", shape_base, "", 750, 1030
    )
    mirror_shaped = multiply(
        material, mirror_contrasted, "", reflection_shape, "", 760, 700
    )
    mirror_strength = scalar_parameter(
        material, "MirrorStrength", 0.76, 790, 1180
    )
    mirror_color = multiply(
        material, mirror_shaped, "", mirror_strength, "", 970, 720
    )
    final_chrome = add(
        material, readable_chrome, "", mirror_color, "", 1170, 470
    )
    connect_output(final_chrome, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    errors = unreal.MaterialEditingLibrary.recompile_material(material)
    if errors:
        raise RuntimeError("M_RicocheyBall: " + " | ".join(errors))
    unreal.EditorAssetLibrary.save_loaded_asset(material, only_if_is_dirty=False)


def create_glass():
    material = reset_asset("M_RicocheyGlass")
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    material.set_editor_property("two_sided", True)
    # Le verre participe au depth test : il ne doit plus apparaitre par-dessus
    # la raquette ou les portes situees devant lui. Son BRDF reste entierement
    # eclaire et reflechissant sur la voie Linux Lumen/HWRT.
    material.set_editor_property("disable_depth_test", False)
    color = vector_parameter(
        material,
        "Color",
        unreal.LinearColor(0.55, 0.72, 0.95, 1.0),
        -500,
        -80,
    )
    connect_output(color, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)

    opacity = scalar_parameter(material, "Opacity", 0.08, -500, 100)
    fresnel = unreal.MaterialEditingLibrary.create_material_expression(
        material,
        unreal.MaterialExpressionFresnel,
        node_pos_x=-500,
        node_pos_y=450,
    )
    edge_opacity = scalar_parameter(material, "EdgeOpacity", 0.32, -500, 560)
    fresnel_opacity = multiply(
        material, fresnel, "", edge_opacity, "", -220, 450
    )
    shaped_opacity = add(
        material, opacity, "", fresnel_opacity, "", 40, 270
    )
    connect_output(shaped_opacity, "", unreal.MaterialProperty.MP_OPACITY)
    connect_output(
        scalar_parameter(material, "Roughness", 0.055, -260, 100),
        "",
        unreal.MaterialProperty.MP_ROUGHNESS,
    )
    connect_output(
        scalar_parameter(material, "Metallic", 0.0, -260, 260),
        "",
        unreal.MaterialProperty.MP_METALLIC,
    )
    connect_output(
        scalar_parameter(material, "Specular", 1.0, -260, 260),
        "",
        unreal.MaterialProperty.MP_SPECULAR,
    )
    connect_output(
        scalar_parameter(material, "Refraction", 1.02, -260, 360),
        "",
        unreal.MaterialProperty.MP_REFRACTION,
    )
    errors = unreal.MaterialEditingLibrary.recompile_material(material)
    if errors:
        raise RuntimeError("M_RicocheyGlass: " + " | ".join(errors))
    unreal.EditorAssetLibrary.save_loaded_asset(material, only_if_is_dirty=False)


def create_paddle():
    material = reset_asset("M_RicocheyPaddle")
    material.set_editor_property("used_with_nanite", True)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    material.set_editor_property("two_sided", True)
    material.set_editor_property("disable_depth_test", False)
    color = vector_parameter(
        material,
        "Color",
        unreal.LinearColor(0.30, 0.748, 1.0, 1.0),
        -500,
        -80,
    )
    connect_output(color, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    emissive_strength = scalar_parameter(
        material, "EmissiveStrength", 2.2, -500, 100
    )
    emissive = multiply(
        material, color, "RGB", emissive_strength, "", -180, 20
    )
    connect_output(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    connect_output(
        scalar_parameter(material, "Roughness", 0.055, -500, 210),
        "",
        unreal.MaterialProperty.MP_ROUGHNESS,
    )
    connect_output(
        scalar_parameter(material, "Metallic", 0.72, -500, 300),
        "",
        unreal.MaterialProperty.MP_METALLIC,
    )
    connect_output(
        scalar_parameter(material, "Specular", 1.0, -500, 390),
        "",
        unreal.MaterialProperty.MP_SPECULAR,
    )
    errors = unreal.MaterialEditingLibrary.recompile_material(material)
    if errors:
        raise RuntimeError("M_RicocheyPaddle: " + " | ".join(errors))
    unreal.EditorAssetLibrary.save_loaded_asset(material, only_if_is_dirty=False)


def create_shell():
    material = reset_asset("M_RicocheyShell")
    material.set_editor_property("used_with_instanced_static_meshes", True)
    material.set_editor_property("used_with_nanite", True)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    color = vector_parameter(
        material,
        "Color",
        unreal.LinearColor(0.008, 0.018, 0.05, 1.0),
        -700,
        -80,
    )
    # Une emission tres basse garde la lisibilite du prototype dans le noir,
    # sans court-circuiter l'eclairage et les reflets ray traces.
    ambient = scalar_parameter(material, "AmbientEmission", 0.035, -700, 100)
    multiply = unreal.MaterialEditingLibrary.create_material_expression(
        material,
        unreal.MaterialExpressionMultiply,
        node_pos_x=-350,
        node_pos_y=0,
    )
    unreal.MaterialEditingLibrary.connect_material_expressions(color, "RGB", multiply, "A")
    unreal.MaterialEditingLibrary.connect_material_expressions(ambient, "", multiply, "B")
    connect_output(color, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    connect_output(multiply, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    connect_output(
        scalar_parameter(material, "Roughness", 0.075, -350, 180),
        "",
        unreal.MaterialProperty.MP_ROUGHNESS,
    )
    connect_output(
        scalar_parameter(material, "Metallic", 0.96, -350, 270),
        "",
        unreal.MaterialProperty.MP_METALLIC,
    )
    errors = unreal.MaterialEditingLibrary.recompile_material(material)
    if errors:
        raise RuntimeError("M_RicocheyShell: " + " | ".join(errors))
    unreal.EditorAssetLibrary.save_loaded_asset(material, only_if_is_dirty=False)


def create_surface():
    material = reset_asset("M_RicocheySurface")
    material.set_editor_property("used_with_instanced_static_meshes", True)
    material.set_editor_property("used_with_nanite", True)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)

    default_color = unreal.load_asset("/Engine/EngineResources/DefaultTexture.DefaultTexture")
    default_normal = unreal.load_asset("/Engine/EngineMaterials/DefaultNormal.DefaultNormal")
    default_white = unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture")
    if not default_color or not default_normal or not default_white:
        raise RuntimeError("Missing Unreal default textures for M_RicocheySurface")

    coordinates = unreal.MaterialEditingLibrary.create_material_expression(
        material,
        unreal.MaterialExpressionTextureCoordinate,
        node_pos_x=-1150,
        node_pos_y=-260,
    )
    uv_scale = vector_parameter(
        material, "UVScale", unreal.LinearColor(1.0, 1.0, 0.0, 0.0), -1150, -410)
    uv_scale_rg = unreal.MaterialEditingLibrary.create_material_expression(
        material,
        unreal.MaterialExpressionComponentMask,
        node_pos_x=-930,
        node_pos_y=-410,
    )
    uv_scale_rg.set_editor_property("r", True)
    uv_scale_rg.set_editor_property("g", True)
    unreal.MaterialEditingLibrary.connect_material_expressions(uv_scale, "", uv_scale_rg, "Input")
    scaled_axes = multiply(material, coordinates, "", uv_scale_rg, "", -920, -280)
    pattern_scale = scalar_parameter(material, "PatternScale", 1.0, -1150, -120)
    scaled_uv = multiply(material, scaled_axes, "", pattern_scale, "", -700, -260)
    base_map = texture_parameter(
        material, "BaseColorMap", default_color,
        unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, -480, -520)
    normal_map = texture_parameter(
        material, "NormalMap", default_normal,
        unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, -480, 80)
    orme_map = texture_parameter(
        material, "OrmeMap", default_white,
        # WhiteSquareTexture is a color-class texture.  A Masks sampler makes
        # Vulkan SM6 reject the whole material before a runtime ORME texture
        # can replace it.  ORME imports are linear (sRGB off), so a color
        # sampler still returns the packed channels unchanged.
        unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, -480, 430)
    for sample in (base_map, normal_map, orme_map):
        unreal.MaterialEditingLibrary.connect_material_expressions(scaled_uv, "", sample, "Coordinates")

    tint = vector_parameter(
        material, "Tint", unreal.LinearColor(1.0, 1.0, 1.0, 1.0), -700, -210)
    tinted_base = multiply(material, base_map, "RGB", tint, "RGB", -390, -360)
    connect_output(tinted_base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    connect_output(normal_map, "RGB", unreal.MaterialProperty.MP_NORMAL)

    roughness_scale = scalar_parameter(material, "RoughnessScale", 1.0, -390, 330)
    roughness = multiply(material, orme_map, "G", roughness_scale, "", -120, 310)
    connect_output(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)
    metallic_scale = scalar_parameter(material, "MetallicScale", 1.0, -390, 470)
    metallic = multiply(material, orme_map, "B", metallic_scale, "", -120, 450)
    connect_output(metallic, "", unreal.MaterialProperty.MP_METALLIC)
    connect_output(orme_map, "R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)

    emissive_masked = multiply(material, tinted_base, "", orme_map, "A", -100, -210)
    emissive_strength = scalar_parameter(material, "EmissiveStrength", 0.0, -390, -70)
    emissive = multiply(material, emissive_masked, "", emissive_strength, "", 130, -180)
    ambient_strength = scalar_parameter(material, "AmbientEmission", 0.012, -390, 70)
    ambient = multiply(material, tinted_base, "", ambient_strength, "", -100, 10)
    combined_emissive = unreal.MaterialEditingLibrary.create_material_expression(
        material,
        unreal.MaterialExpressionAdd,
        node_pos_x=370,
        node_pos_y=-80,
    )
    unreal.MaterialEditingLibrary.connect_material_expressions(emissive, "", combined_emissive, "A")
    unreal.MaterialEditingLibrary.connect_material_expressions(ambient, "", combined_emissive, "B")
    connect_output(combined_emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    errors = unreal.MaterialEditingLibrary.recompile_material(material)
    if errors:
        raise RuntimeError("M_RicocheySurface: " + " | ".join(errors))
    unreal.EditorAssetLibrary.save_loaded_asset(material, only_if_is_dirty=False)


material_scope = os.environ.get("RICOCHEY_MATERIAL_SCOPE", "").lower()
unreal.EditorAssetLibrary.make_directory(ROOT)
if material_scope == "ball":
    create_ball()
else:
    output_files = [
        PROJECT_ROOT / "Content" / "Materials" / f"{name}.uasset"
        for name in MATERIAL_NAMES
    ]
    input_identity = {
        "asset_count": len(MATERIAL_NAMES),
        "engine": unreal.SystemLibrary.get_engine_version(),
        "fingerprint_sha256": fingerprint_files(
            [SCRIPT_PATH, STATE_HELPER],
            PROJECT_ROOT,
        ),
        "importer": "RicocheyMaterials",
        "schema": 1,
    }
    if state_matches(STATE_FILE, input_identity, output_files, PROJECT_ROOT):
        unreal.log(f"RICOCHEY_MATERIALS_UP_TO_DATE count={len(MATERIAL_NAMES)}")
    else:
        create_neon()
        create_ball()
        create_paddle()
        create_glass()
        create_shell()
        create_surface()
        write_state(STATE_FILE, input_identity, output_files, PROJECT_ROOT)
unreal.log("RICOCHEY_MATERIALS_READY")
