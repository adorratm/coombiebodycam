# Re-import SourceArt/Sketchfab/*.glb (pre-baked static props) without rebuilding maps. Run via the editor job runner:
#   echo py:cb_sf_reimport.py > Saved/cb_run_build.flag
import os, unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
src = open(os.path.join(P, "SourceArt", "cb_build_world.py"), encoding="utf-8").read()
src = src.replace("REIMPORT_SKETCHFAB = False", "REIMPORT_SKETCHFAB = True", 1)
src = src.replace("\nmain()", "\n# main() skipped by cb_sf_reimport.py")
g = {"__name__": "cb_build_world_sf"}
exec(compile(src, "cb_build_world.py", "exec"), g)
g["import_sketchfab"]()
