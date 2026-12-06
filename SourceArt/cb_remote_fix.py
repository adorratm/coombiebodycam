import sys
import time

sys.path.insert(0, r"C:\Users\adorr\Epic Games\UE_5.8\Engine\Plugins\Experimental\PythonScriptPlugin\Content\Python")
from remote_execution import RemoteExecution, MODE_EXEC_STATEMENT

CMD = r'''
import unreal
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
els = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
lights = [a for a in eas.get_all_level_actors() if isinstance(a, unreal.DirectionalLight)]
lights.sort(key=lambda a: float((a.get_component_by_class(unreal.DirectionalLightComponent).intensity) if a.get_component_by_class(unreal.DirectionalLightComponent) else 0), reverse=True)
for i, light in enumerate(lights):
    c = light.get_component_by_class(unreal.DirectionalLightComponent)
    if not c:
        continue
    if i == 0:
        c.set_visibility(True)
        c.set_cast_shadows(True)
        try:
            c.set_editor_property("atmosphere_sun_light", True)
            c.set_editor_property("forward_shading_priority", 1)
        except Exception:
            pass
        light.set_actor_label("Sun")
    else:
        unreal.log("[cb_fix] destroy " + light.get_name())
        eas.destroy_actor(light)
hide_n = 0
for a in eas.get_all_level_actors():
    if not isinstance(a, unreal.StaticMeshActor):
        continue
    name = (a.get_actor_label() or a.get_name()).lower()
    folder = str(a.get_folder_path() or "").lower()
    if any(t in name or t in folder for t in ("window", "merged_windows", "parapet", "merged_parapets")):
        a.set_is_temporarily_hidden_in_editor(True)
        a.set_actor_hidden_in_game(True)
        hide_n += 1
if not any(isinstance(a, unreal.SkyAtmosphere) for a in eas.get_all_level_actors()):
    atmo = eas.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0))
    if atmo:
        atmo.set_folder_path("Lights")
for a in eas.get_all_level_actors():
    if isinstance(a, unreal.SkyLight):
        sc = a.get_component_by_class(unreal.SkyLightComponent)
        if sc:
            sc.set_visibility(True)
            if sc.intensity < 0.5:
                sc.set_intensity(1.2)
left = len([x for x in eas.get_all_level_actors() if isinstance(x, unreal.DirectionalLight)])
unreal.log("[cb_fix] hid %d actors; lights left=%d" % (hide_n, left))
els.save_current_level()
'''


def main():
    re = RemoteExecution()
    re.start()
    nodes = []
    for _ in range(20):
        time.sleep(0.5)
        nodes = re.remote_nodes
        if nodes:
            break
    if not nodes:
        print("NO_EDITOR_NODE")
        re.stop()
        return 2
    print("node", nodes[0])
    re.open_command_connection(nodes[0]["node_id"])
    res = re.run_command(CMD, exec_mode=MODE_EXEC_STATEMENT)
    print("RESULT", res)
    re.stop()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
