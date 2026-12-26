"""Unreal Editor automation for METROPOLIS: BEYOND LIMITS.

STATUS: written against the UE 5.7 Python API, NOT run (no Unreal Engine in the development
environment). Every step logs what it did and continues with the next step on failure; the summary
at the end lists each step as OK / FAILED, so a failing step is visible instead of silently skipped.

Run it (SETUP-WINDOWS.ps1 / SETUP-MAC.sh do this for you):
  UnrealEditor <project>/Metropolis.uproject -ExecutePythonScript="<project>/Tools/Editor/genesis_setup.py"
or in the editor: Tools > Execute Python Script.

Steps (each idempotent: an existing asset is kept unless GENESIS_REBUILD=1):
  1. Material Parameter Collection MPC_GenesisWorld with the weather scalars the C++ writes
  2. Master materials whose parameter names match the C++ (facade, glass, vehicle body/lights,
     instanced traffic, plain surface), each with a weather-wetness input
  3. Import of the CC0 textures that Tools/assets/fetch_assets.py downloaded into AssetSource/,
     and surface material instances that use them (if present)
  4. Open World level Munkbay_Centraal: tags the template's sun, places the district builder,
     builds the procedural city, player start, and saves
Set GENESIS_QUIT=1 to close the editor when done (used by the setup scripts).
"""
import os
import traceback

import unreal

PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
ROOT = "/Game/Genesis"
MAT_DIR = ROOT + "/Materials"
TEX_DIR = ROOT + "/Textures"
MAP_PATH = ROOT + "/Maps/Munkbay_Centraal"
REBUILD = os.environ.get("GENESIS_REBUILD") == "1"

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
results = []


def log(msg):
    unreal.log("[Genesis] " + msg)


def step(name):
    def wrap(fn):
        def run(*a, **k):
            log("== " + name)
            try:
                detail = fn(*a, **k) or ""
                results.append(("OK", name, detail))
            except Exception as e:  # report and continue: the summary shows what failed
                unreal.log_error("[Genesis] {} FAILED: {}\n{}".format(name, e, traceback.format_exc()))
                results.append(("FAILED", name, str(e)))
        return run
    return wrap


def existing(path):
    if eal.does_asset_exist(path) and not REBUILD:
        return eal.load_asset(path)
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    return None


def create(name, folder, cls, factory):
    eal.make_directory(folder)
    asset = asset_tools.create_asset(name, folder, cls, factory)
    if asset is None:
        raise RuntimeError("create_asset returned None for {}/{}".format(folder, name))
    return asset


# --------------------------------------------------------------------------- 1. MPC
WEATHER_SCALARS = [
    ("Wetness", 0.0), ("Puddles", 0.0), ("SnowCover", 0.0), ("Rain", 0.0), ("CloudCover", 0.3),
    ("FogDensity", 0.0), ("WindSpeed", 3.0), ("WindGust", 0.0), ("WindDirection", 225.0),
    ("Temperature", 14.0), ("NightFactor", 0.0), ("LightningFlash", 0.0),
]


@step("Material Parameter Collection")
def make_mpc():
    path = MAT_DIR + "/MPC_GenesisWorld"
    mpc = existing(path)
    if mpc:
        return "bestond al"
    mpc = create("MPC_GenesisWorld", MAT_DIR, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    params = []
    for name, default in WEATHER_SCALARS:
        p = unreal.CollectionScalarParameter()
        p.set_editor_property("parameter_name", name)
        p.set_editor_property("default_value", default)
        params.append(p)
    mpc.set_editor_property("scalar_parameters", params)
    eal.save_asset(path)
    return "{} scalars".format(len(params))


# --------------------------------------------------------------------------- 2. materials
def expr(mat, cls, x, y, **props):
    e = mel.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def wetness_roughness(mat, rough_in, x, y):
    """Roughness * lerp(1, 0.35, Wetness) so wet surfaces get glossy (reads MPC_GenesisWorld)."""
    mpc = eal.load_asset(MAT_DIR + "/MPC_GenesisWorld")
    if not mpc:
        return rough_in
    wet = expr(mat, unreal.MaterialExpressionCollectionParameter, x, y, collection=mpc, parameter_name="Wetness")
    lerp = expr(mat, unreal.MaterialExpressionLinearInterpolate, x + 200, y, const_a=1.0, const_b=0.35)
    mel.connect_material_expressions(wet, "", lerp, "Alpha")
    mul = expr(mat, unreal.MaterialExpressionMultiply, x + 400, y)
    mel.connect_material_expressions(rough_in, "", mul, "A")
    mel.connect_material_expressions(lerp, "", mul, "B")
    return mul


def finish(mat, path):
    mel.layout_material_expressions(mat)
    mel.recompile_material(mat)
    eal.save_asset(path)


def make_surface_material(name, tinted=True, glass=False):
    path = MAT_DIR + "/" + name
    if existing(path):
        return False
    mat = create(name, MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    tint = expr(mat, unreal.MaterialExpressionVectorParameter, -800, 0, parameter_name="Tint", default_value=unreal.LinearColor(0.7, 0.7, 0.7, 1))
    rough = expr(mat, unreal.MaterialExpressionScalarParameter, -800, 300, parameter_name="Roughness", default_value=0.6)
    mel.connect_material_property(tint, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(wetness_roughness(mat, rough, -600, 450), "", unreal.MaterialProperty.MP_ROUGHNESS)
    if glass:
        refl = expr(mat, unreal.MaterialExpressionScalarParameter, -800, 600, parameter_name="Reflectivity", default_value=0.5)
        mel.connect_material_property(refl, "", unreal.MaterialProperty.MP_METALLIC)
        # Opaque glass with a slight emissive night glow keeps 10k windows cheap (no translucency sorting).
        mpc = eal.load_asset(MAT_DIR + "/MPC_GenesisWorld")
        if mpc:
            night = expr(mat, unreal.MaterialExpressionCollectionParameter, -800, 800, collection=mpc, parameter_name="NightFactor")
            glow = expr(mat, unreal.MaterialExpressionMultiply, -500, 800, const_b=2.0)
            mel.connect_material_expressions(night, "", glow, "A")
            col = expr(mat, unreal.MaterialExpressionConstant3Vector, -800, 950, constant=unreal.LinearColor(1.0, 0.78, 0.5, 1))
            em = expr(mat, unreal.MaterialExpressionMultiply, -300, 850)
            mel.connect_material_expressions(glow, "", em, "A")
            mel.connect_material_expressions(col, "", em, "B")
            mel.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(mat, path)
    return True


def make_vehicle_material():
    """Body/lights material for player cars: the C++ drives these scalar names."""
    path = MAT_DIR + "/M_GenesisVehicle"
    if existing(path):
        return False
    mat = create("M_GenesisVehicle", MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    paint = expr(mat, unreal.MaterialExpressionVectorParameter, -900, 0, parameter_name="Tint", default_value=unreal.LinearColor(0.05, 0.25, 0.18, 1))
    damage = expr(mat, unreal.MaterialExpressionScalarParameter, -900, 200, parameter_name="Damage", default_value=0.0)
    scorched = expr(mat, unreal.MaterialExpressionConstant3Vector, -900, 350, constant=unreal.LinearColor(0.05, 0.05, 0.05, 1))
    lerp = expr(mat, unreal.MaterialExpressionLinearInterpolate, -600, 100)
    mel.connect_material_expressions(paint, "", lerp, "A")
    mel.connect_material_expressions(scorched, "", lerp, "B")
    mel.connect_material_expressions(damage, "", lerp, "Alpha")
    mel.connect_material_property(lerp, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(expr(mat, unreal.MaterialExpressionConstant, -600, 300, r=0.6), "", unreal.MaterialProperty.MP_METALLIC)
    rough = expr(mat, unreal.MaterialExpressionConstant, -900, 500, r=0.25)
    mel.connect_material_property(wetness_roughness(mat, rough, -700, 500), "", unreal.MaterialProperty.MP_ROUGHNESS)
    # Light zones: vertex colour channels of the car mesh mark where each lamp sits
    # (R headlights, G brake/rear, B indicators). Without painted vertex colours nothing lights up.
    vc = expr(mat, unreal.MaterialExpressionVertexColor, -900, 700)
    sums = []
    for i, (param, channel, color) in enumerate([
            ("Headlights", "R", (6, 6, 5.5)), ("BrakeLights", "G", (8, 0.2, 0.1)), ("ReverseLights", "R", (2, 2, 2)),
            ("FogLights", "R", (3, 3, 2.5)), ("IndicatorLeft", "B", (6, 2.5, 0)), ("IndicatorRight", "B", (6, 2.5, 0))]):
        s = expr(mat, unreal.MaterialExpressionScalarParameter, -900, 900 + 150 * i, parameter_name=param, default_value=0.0)
        m1 = expr(mat, unreal.MaterialExpressionMultiply, -650, 900 + 150 * i)
        mel.connect_material_expressions(s, "", m1, "A")
        mel.connect_material_expressions(vc, channel, m1, "B")
        c = expr(mat, unreal.MaterialExpressionConstant3Vector, -650, 960 + 150 * i, constant=unreal.LinearColor(color[0], color[1], color[2], 1))
        m2 = expr(mat, unreal.MaterialExpressionMultiply, -450, 900 + 150 * i)
        mel.connect_material_expressions(m1, "", m2, "A")
        mel.connect_material_expressions(c, "", m2, "B")
        sums.append(m2)
    acc = sums[0]
    for k, nxt in enumerate(sums[1:]):
        add = expr(mat, unreal.MaterialExpressionAdd, -250, 900 + 150 * k)
        mel.connect_material_expressions(acc, "", add, "A")
        mel.connect_material_expressions(nxt, "", add, "B")
        acc = add
    mel.connect_material_property(acc, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    # "Smoke" is consumed by the Niagara exhaust/damage system, declared here so instances expose it.
    expr(mat, unreal.MaterialExpressionScalarParameter, -900, 1900, parameter_name="Smoke", default_value=0.0)
    finish(mat, path)
    return True


def make_traffic_material():
    """Instanced traffic: PerInstanceCustomData 0 = brake, 1 = indicator, 2 = colour seed (AGenesisTrafficActor)."""
    path = MAT_DIR + "/M_GenesisTraffic"
    if existing(path):
        return False
    mat = create("M_GenesisTraffic", MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    seed = expr(mat, unreal.MaterialExpressionPerInstanceCustomData, -900, 0, data_index=2)
    hue = expr(mat, unreal.MaterialExpressionFrac, -700, 0)
    mel.connect_material_expressions(seed, "", hue, "")
    grad = expr(mat, unreal.MaterialExpressionLinearInterpolate, -500, 0, const_a=0.05, const_b=0.85)
    mel.connect_material_expressions(hue, "", grad, "Alpha")
    tint = expr(mat, unreal.MaterialExpressionVectorParameter, -700, 200, parameter_name="Tint", default_value=unreal.LinearColor(0.6, 0.62, 0.66, 1))
    mul = expr(mat, unreal.MaterialExpressionMultiply, -300, 100)
    mel.connect_material_expressions(grad, "", mul, "A")
    mel.connect_material_expressions(tint, "", mul, "B")
    mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    brake = expr(mat, unreal.MaterialExpressionPerInstanceCustomData, -900, 400, data_index=0)
    red = expr(mat, unreal.MaterialExpressionConstant3Vector, -900, 500, constant=unreal.LinearColor(4, 0.1, 0.05, 1))
    em = expr(mat, unreal.MaterialExpressionMultiply, -600, 450)
    mel.connect_material_expressions(brake, "", em, "A")
    mel.connect_material_expressions(red, "", em, "B")
    mel.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(expr(mat, unreal.MaterialExpressionConstant, -600, 700, r=0.35), "", unreal.MaterialProperty.MP_ROUGHNESS)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    finish(mat, path)
    return True


@step("Mastermaterialen")
def make_materials():
    made = []
    for name, glass in [("M_GenesisFacade", False), ("M_GenesisGlass", True), ("M_GenesisSurface", False)]:
        if make_surface_material(name, glass=glass):
            made.append(name)
    if make_vehicle_material():
        made.append("M_GenesisVehicle")
    if make_traffic_material():
        made.append("M_GenesisTraffic")
    return "nieuw: " + (", ".join(made) or "niets (bestonden al)")


# --------------------------------------------------------------------------- 3. CC0 textures
@step("CC0-texturen importeren")
def import_textures():
    src = os.path.join(PROJECT_DIR, "AssetSource")
    if not os.path.isdir(src):
        return "AssetSource/ ontbreekt: draai eerst Tools/assets/fetch_assets.py (overgeslagen)"
    tasks = []
    for base, _, names in os.walk(src):
        for n in names:
            if not n.lower().endswith((".jpg", ".png", ".exr", ".tga", ".hdr")):
                continue
            rel = os.path.relpath(base, src).replace(os.sep, "/")
            t = unreal.AssetImportTask()
            t.set_editor_property("filename", os.path.join(base, n))
            t.set_editor_property("destination_path", "/Game/Genesis/" + rel)
            t.set_editor_property("automated", True)
            t.set_editor_property("replace_existing", REBUILD)
            t.set_editor_property("save", True)
            tasks.append(t)
    asset_tools.import_asset_tasks(tasks)
    imported = sum(len(t.get_editor_property("imported_object_paths") or []) for t in tasks)
    # Normal maps: Poly Haven "nor_gl" / ambientCG "NormalGL" are OpenGL-style (green up), which UE expects flipped.
    for t in tasks:
        for p in t.get_editor_property("imported_object_paths") or []:
            if "nor_gl" in p.lower() or "normalgl" in p.lower():
                tex = eal.load_asset(p)
                tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
                tex.set_editor_property("flip_green_channel", True)
                tex.set_editor_property("srgb", False)
                eal.save_asset(p)
            elif "rough" in p.lower():
                tex = eal.load_asset(p)
                tex.set_editor_property("srgb", False)
                eal.save_asset(p)
    return "{} bestanden aangeboden, {} geïmporteerd".format(len(tasks), imported)


# --------------------------------------------------------------------------- 4. level
@step("Level Munkbay_Centraal")
def make_level():
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if eal.does_asset_exist(MAP_PATH) and not REBUILD:
        les.load_level(MAP_PATH)
        note = "bestaand level geladen"
    else:
        # The Open World template brings World Partition, sky atmosphere, clouds, fog, sky light and a sun.
        if not les.new_level_from_template(MAP_PATH, "/Engine/Maps/Templates/OpenWorld"):
            raise RuntimeError("new_level_from_template mislukt")
        note = "nieuw Open World-level"
    actors = eas.get_all_level_actors()
    suns = [a for a in actors if isinstance(a, unreal.DirectionalLight)]
    if suns:
        suns[0].set_editor_property("tags", [unreal.Name("Sun")])
        comp = suns[0].get_component_by_class(unreal.DirectionalLightComponent)
        comp.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        comp.set_editor_property("atmosphere_sun_light", True)
    builder_cls = getattr(unreal, "GenesisDistrictBuilder", None)
    if builder_cls is None:
        raise RuntimeError("klasse GenesisDistrictBuilder niet gevonden: is de C++-module MetropolisGame gecompileerd en geladen?")
    builders = [a for a in actors if isinstance(a, builder_cls)]
    builder = builders[0] if builders else eas.spawn_actor_from_class(builder_cls, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
    facade = [eal.load_asset(MAT_DIR + "/" + n) for n in ("M_GenesisFacade", "M_GenesisGlass", "M_GenesisFacade", "M_GenesisFacade", "M_GenesisFacade", "M_GenesisGlass")]
    if all(facade):
        builder.set_editor_property("facade_materials", facade)
    builder.call_method("BuildProceduralCity")
    report = builder.get_editor_property("last_report") if hasattr(builder, "get_editor_property") else ""
    if not [a for a in actors if isinstance(a, unreal.PlayerStart)]:
        eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(0, 0, 200), unreal.Rotator(0, 0, 0))
    les.save_current_level()
    return "{}; {}".format(note, report)


def main():
    make_mpc()
    make_materials()
    import_textures()
    make_level()
    log("==== Samenvatting")
    for status, name, detail in results:
        log("{:<7} {:<32} {}".format(status, name, detail))
    summary = os.path.join(PROJECT_DIR, "Saved", "genesis_setup_report.txt")
    os.makedirs(os.path.dirname(summary), exist_ok=True)
    with open(summary, "w", encoding="utf-8") as f:
        for status, name, detail in results:
            f.write("{}\t{}\t{}\n".format(status, name, detail))
    if os.environ.get("GENESIS_QUIT") == "1":
        unreal.SystemLibrary.quit_editor()


main()
