# ZombieGen: kendi zombilerimiz
Her zombi `specs.py` içinde birkaç satırlık tarif: vücut (yaş, kilo, kas, boy), deri, kıyafet, yaraların yeri, özel etki (yanık, donmuş, asit...). Çıktı: oyunun ortak zombi iskeletinde FBX + 4K doku.

Kurulum: `git clone https://github.com/makehumancommunity/mpfb2` (MH_DATA = src/mpfb/data) ve CC0 paketleri https://files.makehumancommunity.org/asset_packs/ (system_assets, shirts01, pants01, suits01, suits02, dress01, shoes01, hats01; MH_ASSETS altına açılır), `pip install bpy opencv-python numpy`, `zn.c` içindeki satırla derle (ZN_SO).
Üret: `python3 export.py Burner out/Burner` (önizleme için sona `p`). Oyuna al: `py:cb_import_zed.py` (`Saved/cb_zed_ids.txt` = yalnız bu türler).
Tür -> gövde eşlemesi: `Config/DefaultGame.ini` (`+ZombieMeshes` = kalabalık, `+KindMeshes` = özel türler).

## Operatörler
`operators.py` = tarifler, `python3 opbuild.py op_reis ops/op_reis p` = model (erkekler ve yelekler için `SourceArt/Quantum/FBX/SKM_Character.fbx` gerekir, ZQUANTUM), oyuna al: `py:cb_import_ops.py`.
