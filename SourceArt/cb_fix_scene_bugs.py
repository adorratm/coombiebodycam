# One-shot: fix dual sun warning, black windows, floating parapets on open maps.
# Run in Unreal: File > Execute Python Script, or:
#   UnrealEditor-Cmd.exe project.uproject -ExecutePythonScript=SourceArt/cb_fix_scene_bugs.py
import unreal

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
eal = unreal.EditorAssetLibrary
els = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)


def _intensity(actor):
    c = actor.get_component_by_class(unreal.DirectionalLightComponent)
    return float(c.intensity) if c else 0.0


def fix_world(label=""):
    lights = [a for a in eas.get_all_level_actors() if isinstance(a, unreal.DirectionalLight)]
    lights.sort(key=_intensity, reverse=True)
    for i, light in enumerate(lights):
        c = light.get_component_by_class(unreal.DirectionalLightComponent)
        if not c:
            continue
        if i == 0:
            c.set_visibility(True)
            c.set_cast_shadows(True)
            for k, v in (
                ("atmosphere_sun_light", True),
                ("forward_shading_priority", 1),
                ("volumetric_scattering_intensity", 1.0),
            ):
                try:
                    c.set_editor_property(k, v)
                except Exception:
                    pass
            light.set_actor_label("Sun")
            unreal.log("[cb_fix] kept sun: %s (%.2f)" % (light.get_actor_label(), _intensity(light)))
        else:
            c.set_visibility(False)
            c.set_cast_shadows(False)
            for k, v in (
                ("atmosphere_sun_light", False),
                ("forward_shading_priority", 0),
                ("volumetric_scattering_intensity", 0.0),
            ):
                try:
                    c.set_editor_property(k, v)
                except Exception:
                    pass
            # Destroy extras so the viewport warning never returns.
            unreal.log("[cb_fix] destroy rim light: %s" % light.get_name())
            eas.destroy_actor(light)

    hide_n = 0
    for a in eas.get_all_level_actors():
        if not isinstance(a, unreal.StaticMeshActor):
            continue
        name = (a.get_actor_label() or a.get_name()).lower()
        folder = str(a.get_folder_path() or "").lower()
        if any(
            t in name or t in folder
            for t in ("window", "merged_windows", "parapet", "merged_parapets", "roof_frame", "awning_frame")
        ):
            a.set_is_temporarily_hidden_in_editor(True)
            a.set_actor_hidden_in_game(True)
            try:
                a.set_editor_property("b_hidden_ed", True)
            except Exception:
                pass
            hide_n += 1
    unreal.log("[cb_fix] %s: hid %d window/parapet actors" % (label or "level", hide_n))

    # Ensure a sky atmosphere exists so the sky isn't pure black.
    has_atmo = any(isinstance(a, unreal.SkyAtmosphere) for a in eas.get_all_level_actors())
    if not has_atmo:
        atmo = eas.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0))
        if atmo:
            atmo.set_folder_path("Lights")
            unreal.log("[cb_fix] spawned SkyAtmosphere")
    has_sky = any(isinstance(a, unreal.SkyLight) for a in eas.get_all_level_actors())
    if not has_sky:
        sky = eas.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 500))
        if sky:
            sc = sky.get_component_by_class(unreal.SkyLightComponent)
            if sc:
                sc.set_intensity(1.0)
                sc.set_mobility(unreal.ComponentMobility.MOVABLE)
                try:
                    sc.set_editor_property("real_time_capture", True)
                except Exception:
                    pass
            sky.set_folder_path("Lights")
            unreal.log("[cb_fix] spawned SkyLight")


# Fix currently loaded editor world, then walk known Generated maps.
fix_world("current")
els.save_current_level()

maps = [
    "/Game/Maps/Generated/L_City",
    "/Game/Maps/Generated/L_Town",
    "/Game/Maps/Generated/L_Industrial",
    "/Game/Maps/Generated/L_Suburbs",
    "/Game/Maps/Generated/L_Harbor",
]
for path in maps:
    if not eal.does_asset_exist(path):
        continue
    if not els.load_level(path):
        unreal.log_warning("[cb_fix] failed to load %s" % path)
        continue
    fix_world(path)
    els.save_current_level()
    unreal.log("[cb_fix] saved %s" % path)

unreal.log("[cb_fix] done")
