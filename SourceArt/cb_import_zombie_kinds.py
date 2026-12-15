"""A23.4 phase 2: import the per-kind zombie bodies (editor job: py:cb_import_zombie_kinds.py).

SourceArt/Mixamo/Kinds/<Kind>.fbx (Mixamo character, T-pose, with skin; <Kind> = ECBZombieKind name)
 -> /Game/CB/Zombies/Kinds/<Kind>/<Kind>
Imported onto the common zombie skeleton so every clip plays on them; a body whose bones don't fit gets its
own skeleton, made compatible both ways. Idempotent: existing kinds are skipped. Log: Saved/zkinds.txt."""
import os
import unreal

_les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if _les and _les.is_in_play_in_editor():
    unreal.log_error("[COOMBIE] PIE is running - stop the game, then run this import again")
    raise SystemExit

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SRC = os.path.join(PROJECT, "SourceArt", "Mixamo", "Kinds")
DEST = "/Game/CB/Zombies/Kinds"
eal = unreal.EditorAssetLibrary
log = []
# bodies with extra bones (cape, gear) the common skeleton lacks: own skeleton, made compatible both ways.
# Re-imported from scratch when the existing asset still sits on the common skeleton.
OWN = {"Shaman", "Soldier", "Splitter"}

base_mesh = unreal.load_asset("/Game/CB/Zombies/Copzombie_L_Actisdato/Copzombie_L_Actisdato")
base_skel = base_mesh.get_editor_property("skeleton")


def opts(skel):
    o = unreal.FbxImportUI()
    o.set_editor_property("import_mesh", True)
    o.set_editor_property("import_as_skeletal", True)
    o.set_editor_property("import_animations", False)
    o.set_editor_property("import_materials", True)
    o.set_editor_property("import_textures", True)
    o.set_editor_property("create_physics_asset", True)
    o.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    if skel is not None:
        o.set_editor_property("skeleton", skel)
    return o


def run(path, dest, name, skel):
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", path)
    t.set_editor_property("destination_path", dest)
    t.set_editor_property("destination_name", name)
    t.set_editor_property("automated", True)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("save", True)
    t.set_editor_property("options", opts(skel))
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    for p in t.get_editor_property("imported_object_paths"):
        a = unreal.load_asset(p)
        if isinstance(a, unreal.SkeletalMesh):
            return a
    return None


unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX False")
try:
    for f in sorted(os.listdir(SRC)) if os.path.isdir(SRC) else []:
        if not f.lower().endswith(".fbx"):
            continue
        kind = os.path.splitext(f)[0]
        dest = DEST + "/" + kind
        if eal.does_asset_exist(dest + "/" + kind):
            old = unreal.load_asset(dest + "/" + kind)
            if kind in OWN and old is not None and old.get_editor_property("skeleton") == base_skel:
                old = None
                eal.delete_directory(dest)
            else:
                log.append("%s exists" % kind)
                continue
        mesh = None if kind in OWN else run(os.path.join(SRC, f), dest, kind, base_skel)
        shared = mesh is not None
        if mesh is None:
            mesh = run(os.path.join(SRC, f), dest, kind, None)
        if mesh is None:
            log.append("%s FAILED" % kind)
            continue
        skel = mesh.get_editor_property("skeleton")
        if skel != base_skel:
            for a, b in ((base_skel, skel), (skel, base_skel)):
                comp = list(a.get_editor_property("compatible_skeletons"))
                if b not in comp:
                    comp.append(b)
                    a.set_editor_property("compatible_skeletons", comp)
                    eal.save_loaded_asset(a)
        b = mesh.get_bounds()
        log.append("%s ok %s skeleton h=%.0f" % (kind, "shared" if shared else "own", b.box_extent.z * 2))
finally:
    unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX True")
# bone retarget modes (Hips scaled, rest skeleton) on every zombie skeleton incl. the new ones
unreal.SystemLibrary.execute_console_command(None, "cb.zombie.FixRetarget")
# load every mesh first (the engine merges bones a mesh needs into its skeleton, e.g. Parasite's jaw),
# then save every skeleton - saving before a mesh loads leaves the merge unsaved
_skels = {}
for p in eal.list_assets("/Game/CB/Zombies", recursive=True):
    a = unreal.load_asset(p)
    if isinstance(a, unreal.SkeletalMesh) and a.get_editor_property("skeleton") is not None:
        _skels[a.get_editor_property("skeleton").get_path_name()] = a.get_editor_property("skeleton")
for _s in _skels.values():
    eal.save_loaded_asset(_s, only_if_is_dirty=False)
open(os.path.join(PROJECT, "Saved", "zkinds.txt"), "w").write("\n".join(log))
unreal.log("[COOMBIE] zombie kinds: " + "; ".join(log))
