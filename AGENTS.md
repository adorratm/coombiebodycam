# AGENTS.md — COOMBIE BODYCAM'de çalışan her yapay zekâ ajanı için kurallar

Bu dosya Cursor, Claude ve projede çalışan diğer ajanlar içindir. Bu projede hangi araçla çalışırsan çalış, aşağıdakilere uy.

## 1. Tek yol haritası: `GERCEKCILIK_PLANI.md`
- Bütün iş bu plana göre yapılır. Plan dışı bir iş yapma; gerekiyorsa önce plana yeni satır olarak ekle.
- Sıra: **TUR 2** bölümündeki "Öncelik sırası". En üstte bitmemiş (⏳ / 🔄) iş hangisiyse oradan devam et.
- Her işi bitirince ilgili satırın **Durum** sütununu güncelle:
  - ⏳ başlanmadı · 🔄 devam ediyor · 🧪 kod yazıldı, oyunda test bekliyor · ✅ derlendi ve oyunda doğrulandı · 👤 kullanıcı gerekiyor · ⏭️ bilerek atlandı (Not sütununa nedenini yaz)
- **Not** sütununa ne yaptığını kısaca yaz: hangi fonksiyon, hangi konsol komutu, hangi değer.
- Dosyanın sonundaki **Değişiklik günlüğü** tablosuna her oturum için tek bir satır ekle: tarih | aşama | ne yapıldı | hangi araç yaptı (ör. "Cursor").
- Mevcut satırları, işaretleri ve başka ajanların notlarını silme ya da yeniden yazma. Sadece güncelle ya da ekle.
- Derlemediğin veya oyunda görmediğin bir şeyi ✅ yapma; en fazla 🧪.

## 2. Proje bilgisi
- Unreal Engine 5.9 (12-27 öncesi 5.8; 5.8 ile çalışan son commit `645b853`, içerik yedeği `_yedek_5.8/`), C++ modülü `coombiebodycam` (`Source/coombiebodycam/`). Arayüz Slate ile yazılı, UMG yok.
- Web sürümü (oyun verisinin kaynağı): `C:\Users\adorr\Downloads\coombie`. Veriler `CBWebData.cpp` dosyasında oradan üretilmiş durumda.
- İçerik hattı: `SourceArt/cb_build_world.py` modelleri içe aktarır ve `Maps/*.json` dosyalarından haritaları kurar.
  - Editör açıkken iş kuyruğu: `Saved/cb_run_build.flag` dosyasına komutu yaz, editör 3 saniye içinde çalıştırır. Sonuç `Saved/cb_run_build.log` dosyasına düşer.
  - Komutlar: `<harita id>`, `nomaps`, `mixamo`, `py:<dosya>`.
- Kaynak dosya lisansları `SourceArt/**/CREDITS.md` dosyalarında. Yeni bir CC BY model ya da ses eklersen oraya da ekle. Oyun içindeki jenerik satırı da güncellenmeli (`CBPlayerController.cpp`).

## 3. Derleme tuzakları
- **Unity build** açık: farklı `.cpp` dosyalarındaki aynı isimli global veya anonim namespace fonksiyonları çakışır (C2668). Dosyaya özgü önek kullan, örn. `TurretShape`, `TGunmetal`.
- Değişken gölgeleme (C4458 / C4459) hata sayılıyor: yerel değişkene sınıf üyesiyle aynı adı verme.
- Editör açıkken Live Coding, VS ile derlemeyi engeller. C++ değişikliğinden sonra editörü kapatıp derle, ya da editörde Ctrl+Alt+F11 kullan.
- Var olan M4 FP kitine (`bKitActive`, `KitPlay`) dokunurken dikkat et. Kullanıcının en beğendiği silah bu; görünümü bozulmamalı.

## 4. Kullanıcı tercihleri
- Kullanıcıyla **Türkçe** konuş.
- Gerçekçilik önemli ama oyun eğlenceli olmalı. Renkli disk, kutu veya "sihirli" görünen efekt yerine gerçek model ve gerçek davranış tercih edilir.
- İş bitince GitHub'a gönder: `adorratm/coombiebodycam`, `main` dalı. Commit mesajı kısa olsun ve aşama numarasını içersin, örn. `A13: pompalı tek tek doldurma`.

## 5. Bırakırken
Oturumun sonunda planı güncelle, günlüğe satır ekle ve push et. Bir sonraki ajan (Claude dahil) kaldığın yeri yalnızca bu plandan okuyacak.

## Oyunu açmak
Unreal'i Epic Launcher'dan değil `OYUNU_AC.bat` ile aç: önce C++ kodunu derler. Launcher derlemez; Live Coding yamaları kapanınca kaybolduğu için eski kod çalışır (haritalar listede görünmez).
