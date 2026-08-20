# Ro-Music uygulama yol haritası

Bu belge ürün planını uygulanabilir teslimatlara böler. Bir fazın kodunun yazılmış
olması, dağıtıma hazır olduğu anlamına gelmez; her faz kendi kabul kapısını geçer.

## Faz 0 — Sözleşme ve iskelet

Durum: tamamlandı.

- Ürün kimliği, lisans, hedef platform ve mimari sınırlar sabitlendi.
- CMake/Ninja, yerel Git, kaynak dizinleri, masaüstü ve AppStream tanımları kuruldu.
- Tasarım referansları izlenmeyen `local-references/` alanına ayrıldı.
- Project-Ro-ASD sürüm zinciriyle entegrasyon ertelendi.

Geri dönüş: Uygulama kimliği yayımlanmadan önce değiştirilebilir; yayımdan sonra
D-Bus, masaüstü ve ayar yollarını kıracağı için migration gerektirir.

## P0 — Teknik oynatıcı prototipi

Durum: otomatik P0.5 corpus'u yeşil; 2026-08-21 gerçek kullanıcı testinde
intermittent seek/sessizlik/stop bulunduğu için etkileşim kabulü yeniden açıldı.
P0.6 kapanmadan bu faz tamamlandı sayılmaz ve P1'e geçilmez.

- GStreamer `playbin3` ile yerel MP3/FLAC ve kuyruk geçişi.
- Play/pause/seek/previous/next/volume ve single-instance dosya yönlendirmesi.
- TagLib ile salt okunur metadata; gömülü veya sidecar kapak.
- Kapaktan OKLCH tabanlı, kontrast denetimli renk paleti.
- GStreamer seviye verisinden GPU shader tabanlı dinamik seek dalgası.
- Tam/azaltılmış/kapalı animasyon seçenekleri ve klavye erişimi.
- MPRIS2 taşıma, metadata, artwork, seek ve volume sözleşmesi.
- Birim testleri ile gerçek FLAC/MP3 üretme, decode etme ve gapless kuyruk testi.
- Unicode/eksik metadata, bozuk medya, hatalı/büyük kapak ve oynatma hatasından
  kurtulma corpus'u.
- 100/150/200% yazılım-render ölçek smokeları ve gerçek Plasma/GPU tanı ölçümü.

Kabul kapısı:

1. `cmake --preset debug`, build ve `ctest --preset debug` yeşil olmalı.
2. `qmllint`, desktop-file ve AppStream doğrulamaları hatasız olmalı.
3. Fedora 44 Plasma/Wayland oturumunda pencere, PipeWire ve MPRIS elle sınanmalı.
4. En az Intel/AMD entegre GPU ve bir HiDPI ölçekte görsel/performance kanıtı
   alınmalı. İlk yerel baz çizgi alındı; birden fazla donanım örneği görülmeden
   sayısal RAM/startup bütçesi sürüm kapısı olarak dondurulmamalı.
5. Gerçek suspend/resume ve oynatma sırasında fiziksel ses aygıtı kaybı elle
   doğrulanmalı; otomatik eksik-sink testi bu saha kapısının yerine geçmez.

### P0.6 — Etkileşim düzeltme turu

Öncelik sırası:

1. Drag sırasında GStreamer'a seek yağdırmayan preview/commit modeli; playback
   state ve gapless hazırlığıyla güvenli backend seek.
2. MP3/FLAC üzerinde repeated click, drag, paused seek, near-EOS ve
   about-to-finish seek regresyon testleri; gerçek PipeWire turu.
3. Full/Reduced/Off modlarını görsel ve davranış olarak gerçekten ayırma.
4. Previous/play/next grubunu volume'dan bağımsız optik merkeze alma.
5. Primary accent'i kapakla uyumlu renk ailesine taşıyan Palette v2 ve sentetik
   sıcak/soğuk/nötr cover screenshot matrisi.
6. Tek örnek Wayland aktivasyonunun görünmeyen eski süreç senaryosunda sınanması.

Ayrıntılı kök neden adayları, kabul matrisi ve komutlar
`docs/CONTINUATION.md` içindedir.

## P1 — Yerel kütüphane alfası

SQLite migration altyapısı, XDG Music ve birden fazla klasör, KDirWatch,
şarkı/albüm/sanatçı görünümleri, arama, playlist, favori ve kalıcı kuyruk. Tarama
artımlı olacak; UI thread üzerinde dosya veya fingerprint işi yapılmayacak.

Kapı: 100, 5.000, 25.000 ve 50.000 parça veri setlerinde ölçüm; bozuk dosya,
Unicode ve çoklu sanatçı corpus'u; veritabanı geri alma ve yeniden kurma kanıtı.

## P2 — KDE ve ses ürünleştirme

KGlobalAccel, KStatusNotifierItem, bildirimler, drag/drop, shuffle/repeat,
ReplayGain, çıkış aygıtı ve codec/audio diagnostics. Gerçek waveform cache'i bu
fazda eklenebilir.

Kapı: Plasma medya tuşları, kilit ekranı, KDE Connect, suspend/resume, cihaz
değişimi ve eksik codec senaryoları.

## P3 — Metadata intelligence

Provider arabirimleri, MusicBrainz/Cover Art/LRCLIB ve gerekirse
Chromaprint/AcoustID. Ağ erişimi görünür, hız sınırlı ve iptal edilebilir olacak.
Dosyaya metadata yazma ayrı bir güvenlik kapısıdır: snapshot, doğrulama ve undo
olmadan etkinleştirilmeyecek.

## P4 — Ro-ASD dağıtım entegrasyonu

Uygulama sahibi Ro-Music artifact'ını üretir. Ro-Repo kabulü, image compose,
installer qualification ve Ro-Main immutable BOM güncellemesi ayrı sahiplerin
kanıtlı kapılarıdır. Project-Ro-ASD üzerindeki hazırlık dondurması açıkça
kaldırılmadan bu faz uygulanmaz.

## Ertelenmiş kararlar

- Streaming sağlayıcıları ve hesap sistemi için tarih verilmedi; UI yalnız düşük
  profilli `Coming Soon` durumu gösterir.
- RPM spec, CI ve uzak Git deposu P0 kodundan ayrıdır; Ro-ASD entegrasyon kararıyla
  birlikte ele alınacaktır.
- Sayısal RAM, startup ve frame-time hedefleri tek makine ölçümüne göre değil,
  temsilî donanım matrisinden sonra sabitlenecektir.
- DSD/DoP, bit-perfect iddiası ve gelişmiş EQ kanıt olmadan desteklenmiş sayılmaz.
