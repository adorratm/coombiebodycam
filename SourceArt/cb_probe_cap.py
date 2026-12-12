import unreal
w = unreal.EditorLoadingAndSavingUtils.load_map("/Game/CB/Maps/L_City")
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
rt = unreal.RenderingLibrary.create_render_target2d(w, 1280, 720, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
cap = eas.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(0, 930, 170), unreal.Rotator(0, 0, 0))
c = cap.capture_component2d
c.texture_target = rt
c.capture_source = unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR
c.set_editor_property("fov_angle", 90.0)
pp = c.get_editor_property("post_process_settings")
pp.set_editor_property("override_auto_exposure_method", True)
pp.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
pp.set_editor_property("override_auto_exposure_bias", True)
pp.set_editor_property("auto_exposure_bias", 12.0)
c.set_editor_property("post_process_settings", pp)
d = unreal.Paths.project_saved_dir() + "cap"
shots = [((0, 930, 170), (0, 8, 0)), ((0, 930, 170), (0, 8, 90)), ((0, 930, 170), (0, 8, 180)), ((0, 930, 170), (0, 8, 270)),
         ((0, 930, 3500), (0, -35, 45)), ((-6000, 3000, 2500), (0, -25, 0))]
_i = int(open(unreal.Paths.project_saved_dir() + "cap_shot.txt").read().strip())
for i, (p, r) in [(_i, shots[_i])]:
    rt = unreal.RenderingLibrary.create_render_target2d(w, 1280, 720, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
    c.texture_target = rt
    cap.set_actor_location(unreal.Vector(*p), False, False)
    cap.set_actor_rotation(unreal.Rotator(*r), False)
    c.capture_scene()
    unreal.RenderingLibrary.export_render_target(w, rt, d, "cap_%d.png" % i)
eas.destroy_actor(cap)
