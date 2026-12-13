"""Editor job: py:cb_hand_reload.py - reload weapon_grips.json in the running editor / PIE (switch weapon to apply)."""
import unreal
unreal.SystemLibrary.execute_console_command(None, "cb.hand.Reload")
print("hand table reloaded")
