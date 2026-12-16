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

Durum: 2026-08-21 gerçek kullanıcı testinde bulunan aralıklı
seek/sessizlik/stop sorunları P0.6 ile giderildi. Genişletilmiş otomatik corpus ve
gerçek PipeWire matrisi yeşildir. Aynı kullanıcı seek, animasyon, transport
merkezi, palette ve dairesel oynat düğmesi düzeltmelerini gerçek ekranda kabul
etti. P0.6 etkileşim kapısı kapandı; P1 uygulamasına geçiş yetkisi böylece
verilmişti.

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

Uygulama durumu: aşağıdaki 1-5 maddeleri kod ve otomatik test düzeyinde
uygulandı; seek ve ana görsel sorunlar ile dairesel oynat düğmesi kullanıcı
tarafından kabul edildi. P0.6 etkileşim kapısı kapandı. Tek örnek Wayland
aktivasyonu, P1 başlangıcını engellemeyen ayrı bir saha regresyonu olarak açıktır.
Ayrıntılı kanıt `docs/P0-VERIFICATION.md` içindedir.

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

Durum: tamamlandı. Çalma listesi/kuyruk/koleksiyon/gezinti düzeltmeleri ile son
seek yüzeyi turu uygulandı; otomatik kapı yeşildir. Kullanıcı ikinci gerçek
Plasma/Wayland turunu ve P1 ürün kapısının kapanmasını 2026-08-22 tarihinde açıkça
kabul etti. Kapanış kanıtı `docs/P1-VERIFICATION.md` dosyasındadır.

Şema sürümü 3 olan SQLite migration/WAL altyapısı, XDG Music ve birden fazla
klasör, hariç tutmalar, Linux'ta inotify kullanan `QFileSystemWatcher`, artımlı
tarama, şarkı/albüm/sanatçı/tür/favori görünümleri, arama, çalma listeleri,
recent/most played ve kalıcı/düzenlenebilir kuyruk uygulandı. Dosya gezme ve
TagLib metadata okuma arayüz iş parçacığının dışında yapılır.

P1 geri bildirim turunda çalma listesi ayrıntısı, seçili parçayla liste oluşturma,
duplicate onayı, yalnız sonraki kuyruk öğelerini temizleme ve kütüphane üzerinde
kalıcı mini oynatıcı eklendi. Yalnız liste kapsamındaki karıştırma kullanıcı isteği
nedeniyle P1'e çekildi; genel shuffle/repeat P2'de kalır.

Otomatik kapı: 100, 5.000, 25.000 ve 50.000 parça veri setleri; bozuk dosya,
Unicode, çoklu sanatçı/tür; v1→v3 veri koruyan yükseltme, hatalı migration geri
alma ve sıfırdan şema kurma testleri geçti. İkinci kullanıcı kabulü de tamamlandı;
P1 ürün kapısı kapalıdır.

## P2 — KDE ve ses ürünleştirme

Durum: P2.1 karıştırma/tekrar/kuyruk sürükleme ve P2.2 yerel KDE sistem
tepsisi/bildirimler gerçek Plasma kabulüyle tamamlandı. P2.3 çıkış aygıtı,
codec/ses zinciri tanısı, suspend/resume ve aygıt kaybından toparlanma adayı
gerçek kullanıcı kabulüyle tamamlandı. P2.4 ReplayGain/R128
`Kapalı/Parça/Albüm` ve limiter güvenliği gerçek PipeWire 16/16 turu ve kontrollü
kullanıcı dinleme kabulüyle 2026-08-24 tarihinde tamamlandı. P2.1–P2.4 kapıları
kapalıdır. P2.5 ölçeklenebilir koleksiyon modeli ve Dolphin sürükle-bırak dilimi
Debug/Release 16/16 test, QML denetimi ve gerçek kullanıcı kabulüyle tamamlandı.
P2.1–P2.5 ürün kapıları kapalıdır. Genel kısayollar ayrı, isteğe bağlı bir karardır.

P2.5 kapsamı 2026-08-24 tarihinde onaylandı: büyük kütüphanelerde controller
tarafında yinelenen `QVariantList` koleksiyonlarını ölçeklenebilir Qt modellerine
taşımak, 50.000 parça kapısını korumak ve Dolphin'dan yerel ses dosyası/klasörü
sürükleyip bırakmayı tamamlamak. EQ/DSP, gerçek waveform, KGlobalAccel ve ağ
metadata'sı bu dilime alınmaz. KDE Connect cihaz kabulü bağlı cihaz bulunmadığı
için kullanıcının kararıyla P4 entegrasyonundan hemen önceye ertelenmiştir.

KGlobalAccel, KStatusNotifierItem, bildirimler, drag/drop, shuffle/repeat,
ReplayGain, çıkış aygıtı ve codec/audio diagnostics. Gerçek waveform cache'i bu
fazda eklenebilir.

Kapı: Plasma medya tuşları, kilit ekranı, KDE Connect, suspend/resume, cihaz
değişimi ve eksik codec senaryoları.

Not: KDE Connect kapısı geçmiş sayılmamıştır; yalnız zamanlaması P4 öncesine
alınmıştır. P2.5 kapanışında bu erteleme açık kanıt olarak korunacaktır.

### P2.6 — bağımsız sağlamlaştırma ve gelişmiş geçişler

Durum: kullanıcı 2026-08-24 tarihinde Ro-ASD entegrasyonundan önce uygulanmasını
onayladı. Üç ayrı alt kapı sırasıyla QML/runtime ve Wayland sağlamlaştırması,
güvenli 10 bant grafik equalizer ve gerçek manuel/otomatik çapraz geçiştir.

Equalizer varsayılan kapalı; hazır profiller, özel bantlar, otomatik ön kazanç,
ReplayGain/limiter uyumu ve kalıcı ayarlar taşır. Çapraz geçiş varsayılan kapalı;
`Yalnız otomatik`, `Yalnız manuel` ve `Manuel + otomatik` seçenekleri ile 1–12
saniyelik süre sunar. Gerçek iki decode kolu ortak `audiomixer` ve tek DSP/çıkış
zincirinde birleşmeden özellik tamamlanmış sayılmaz. Ayrıntılı sınırlar ve kabul
matrisi `docs/P2.6-VERIFICATION.md` içindedir.

## P3 — Metadata intelligence

Provider arabirimleri, MusicBrainz/Cover Art/LRCLIB ve gerekirse
Chromaprint/AcoustID. Ağ erişimi görünür, hız sınırlı ve iptal edilebilir olacak.
Dosyaya metadata yazma ayrı bir güvenlik kapısıdır: snapshot, doğrulama ve undo
olmadan etkinleştirilmeyecek.

P3.1 2026-08-24 tarihinde onaylandı: seçili tek parça için kullanıcı tarafından
başlatılan MusicBrainz kayıt araması, kaynak/puan karşılaştırması ve yalnız
Ro-Music veritabanında geri alınabilir seçim. Arka plan toplu arama, otomatik
uygulama, kapak/söz/fingerprint ve dosya etiketi yazımı bu dilime dahil değildir.
P3.1 sağlamlaştırması; en fazla üç genel sorgu yorumu, yerel güven puanı,
düzenlenebilir arama alanları ve karmaşık dosya adlarından oluşan test korpusunu
aynı tek-parça/kullanıcı-eylemi güvenlik sınırı içinde kapsar.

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
