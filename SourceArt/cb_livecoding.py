"""Trigger a Live Coding compile from the editor job runner (py:cb_livecoding.py); result shows in the editor log."""
import unreal
unreal.SystemLibrary.execute_console_command(None, "LiveCoding.Compile")
unreal.log("[COOMBIE] LiveCoding.Compile requested")
