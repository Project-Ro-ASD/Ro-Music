# P0 doğrulama kaydı

Tarih: 2026-08-20
Ortam: Fedora 44 x86_64, Qt 6.11.1, GStreamer 1.28.6

## P0.5 otomatik kanıt

- Debug ve optimize Release configure/build: başarılı.
- Debug ve Release CTest: palette, queue, playback, metadata ve üç QML ölçek
  smokeları olmak üzere 7/7 başarılı.
- Playback testi çalışma anında FLAC ve MP3 üretir; TagLib ile okur; GStreamer ile
  oynatır; position, pause/play, iki parçalı gapless geçiş ve final stop durumunu
  doğrular.
- Playback hata corpus'u bozuk dosyanın `Error` durumuna geçtiğini, ardından
  geçerli FLAC ile kurtulabildiğini ve bulunmayan ses sink'inin güvenle
  reddedildiğini doğrular.
- Metadata corpus'u Unicode etiketleri, eksik etiket fallback'ini, bozuk medya ve
  hatalı kapakları, 16 MiB üzeri kapağın reddini ve 2000x1000 kapağın 1600 piksel
  sınırına küçültülüp XDG cache'e alınmasını doğrular.
- QML smokeları yazılım renderer üzerinde 100%/tam, 150%/azaltılmış ve
  200%/kapalı animasyon bileşimlerini doğrular.
- `qmllint`: uyarısız.
- `desktop-file-validate`: başarılı.
- `appstreamcli validate --no-net`: başarılı (`pedantic: 2`).
- DESTDIR kurulumu: binary, desktop, metainfo ve SVG doğru konumlara kuruldu.
- Bağlantı denetimi: eksik shared library yok.
- MPRIS servis introspection: root/player arayüzleri, metadata, transport, seek ve
  volume üyeleri görüldü.
- Gerçek `pipewiresink` ile FLAC/MP3, hata kurtarma ve eksik-sink entegrasyon
  testi: 5/5 başarılı, 3,02 saniye.
- Güncel QML penceresi gerçek Plasma oturumunda açıldı; başlangıçta Qt/QML veya
  GStreamer kritik hatası üretmedi.

## Yerel Release/GPU baz çizgisi

Bu ölçüm tek bir Fedora 44 Plasma/Wayland oturumunda, 1,75 DPR ve Qt renderer API
3 ile alındı. Donanım matrisi veya sürüm bütçesi değildir.

- Kapaklı, tam animasyonlu ve ekran görüntüsüz tanı koşusu: ilk kare 338,63 ms;
  P50 8,97 ms; P95 16,53 ms; P99 17,42 ms; RSS/peak RSS 300296 KiB.
- 1,84 saniyelik örnek pencerede süreç CPU oranı %29,19. Bu kısa ölçüm başlangıç,
  medya çözme ve animasyonu birlikte içerir; kararlı durum CPU değeri değildir.
- GPU seek-wave shader durumu `Compiled`, shader günlüğü boş ve wave geometrisi
  görünür. Kapaktan türetilen mor/turuncu palet, arka plan, kapak, dalga ve
  kontroller Release ekran görüntüsünde elle doğrulandı.
- Ekran görüntülü koşunun peak RSS değeri 332864 KiB oldu; `grabWindow()` tamponu
  nedeniyle bu değer yalın RSS bütçesi olarak kullanılmamalı.

## Açık saha kapıları

- En az bir ikinci GPU sınıfında gerçek 100/150/200% Plasma ölçek kontrolü.
- Daha uzun kararlı durum CPU/RSS ölçümü ve temsilî donanım matrisi üzerinde
  sürüm bütçesinin dondurulması.
- Gerçek suspend/resume.
- Oynatma sürerken fiziksel USB/Bluetooth/PipeWire ses aygıtı kaybı ve yeniden
  bağlanması. Eksik sink ile başlangıç testi yalnız yazılım hata yolunu kapsar.

2026-08-20 otomatik turu itibarıyla bu açık saha maddeleri P0.5 kodunu değil,
genel dağıtım veya Ro-ASD image kabulünü engelliyordu. Aşağıdaki 2026-08-21 manuel
kanıtı bu hükmü seek etkileşimi için değiştirmiştir. Project-Ro-ASD hazırlık
dondurması kaldırılmadan entegrasyon hiçbir durumda yapılmaz.

## 2026-08-21 gerçek kullanıcı testi — kabul yeniden açıldı

Plasma/Wayland üzerinde üç sentetik FLAC, üç farklı sidecar kapak, Unicode
metadata, bilerek bozuk MP3 ve kullanıcının seçtiği gerçek bir şarkıyla manuel tur
yapıldı.

Başarılı gözlemler:

- Oynatma, duraklatma, volume, previous/next ve otomatik kuyruk geçişi.
- Metadata, Unicode, kapak, kapak kaynaklı arka plan ve sağ kuyruk paneli.
- Kuyruktan seçim, fullscreen, dosya açma, hata gösterimi ve diğer temel P0
  kontrolleri.

Başarısız veya yetersiz gözlemler:

- Seek bar bazen tıklanan konuma gitmedi; bazen oynatma durdu veya ses geri
  gelmedi. Hata intermittent idi.
- `Azaltılmış` ve `Kapalı` animasyon modları kullanıcı tarafından ayırt edilemedi;
  mevcut kod ikisinde de wave shader'ı aynı şekilde gizliyor.
- Previous/play/next grubu, aynı merkezlenen satırdaki sağ volume slider nedeniyle
  optik olarak sola kayıyor.
- Kırmızı/sıcak kapakta `+160°` hue ile üretilen turkuaz primary accent kullanıcıya
  kapakla uyumlu görünmedi.
- İlk GUI başlatma denemelerinde eski görünmeyen süreç single-instance D-Bus adını
  tuttu; temiz süreçten sonra pencere ve MPRIS doğru açıldı.

Hüküm: Önceki “P0.5 kodunu engellemez” ifadesi yalnız 2026-08-20 otomatik kanıtı
için geçerlidir. Bu daha yeni manuel kanıt P0 etkileşim kabulünü yeniden açmıştır.
`docs/CONTINUATION.md` içindeki P0.6 tamamlanmadan genel dağıtım, P1 veya Ro-ASD
entegrasyonu yapılmaz. Bu tarihsel hüküm, aşağıdaki P0.6 yeniden kabul ve kapanış
kanıtıyla P1 başlangıcı açısından aşılmıştır; Ro-ASD entegrasyon dondurması ise
ayrıca sürmektedir.

## 2026-08-21 P0.6 uygulama adayı — otomatik kanıt

Seek, animasyon, transport ve palette düzeltmeleri uygulandı. Bu bölüm kullanıcı
kabulünün yerine geçmez; yeniden test edilecek adayın teknik kanıtıdır.

- QML seek yüzeyi drag sırasında yalnız preview güncelliyor ve release başına tek
  commit gönderiyor; eski DragHandler/TapHandler çakışması kaldırıldı.
- Backend `ACCURATE` seek ve testli `KEY_UNIT` fallback kullanıyor; konumu query
  ederek 750 ms tolerans/2,5 s timeout ile başarı veya görünür hata üretiyor.
- Yürüyen seek sırasında gelen burst istekleri sınırsız GStreamer çağrısına
  çevrilmiyor; ilk yürüyen ve son bekleyen istek uygulanıyor.
- Gapless pending durumda mevcut URI güvenle yeniden kuruluyor. Gerçek PipeWire
  ilk denemede reconfiguration sırasında flush seek kaynaklı lock inversion
  gösterdi; GDB thread stack'i ana thread'in `gst_element_seek_simple` içinde
  PipeWire loop lock beklediğini doğruladı. Seek, sessize alınmış pipeline tamamen
  `PLAYING` durumuna geldikten sonraya taşındı; volume ve önceki Playing/Paused
  durumu işlem sonunda geri yükleniyor.
- Playback testi 9 metotla FLAC, MP3, Opus, 20 sıralı seek, 20 hızlı istek burst'ü,
  paused seek, near-EOS/gapless iptali ve bozuk medyadan kurtarma sonrası seek'i
  kapsıyor.
- Debug CTest: 7/7 başarılı; Release CTest: 7/7 başarılı.
- Gerçek `pipewiresink` ile genişletilmiş playback test sınıfı: 9/9 başarılı,
  9,162 saniye. Test harici sink'i sessize alıyor fakat gerçek PipeWire zincirini
  kullanıyor.
- Full/Reduced/Off UI sözleşmeleri üç scale smoke testinde ayrı assertion oldu:
  sırasıyla `full-shader-true-continuous-true`,
  `reduced-shader-true-continuous-false` ve
  `off-shader-false-continuous-false`.
- Aynı tanı kayıtlarında transport merkez sapması üç modda da `0 px`.
- Palette corpus'u sıcak kırmızı, turuncu, mavi, yeşil, mor ve beyaz çerçeveli
  sentetik kapaklarda primary accent hue ailesi, complementary ayrımı ve en az
  3,2 kontrastı doğruluyor.
- `qmllint` uyarısız; desktop-file başarılı; AppStream başarılı (`pedantic: 2`);
  Release DESTDIR install doğru dört varlığı kurdu; eksik shared library yok;
  `git diff --check` temiz.

Bu otomatik kanıttan sonra kullanıcı gerçek parçada arama çubuğu tıklama/sürükleme
turunu; Full/Reduced/Off farkını; transport optik merkezini ve sıcak kapak
palette'ini gerçek Plasma/GPU ekranında onayladı. Görünmeyen eski süreçle ikinci
çağrının pencereyi öne getirmesi ayrıca test edilecek bir saha regresyonudur.

## 2026-08-21 P0.6 gerçek kullanıcı yeniden kabul turu

Kullanıcı, ilk manuel turda bildirdiği seek kararsızlığı/sessizlik/stop dahil tüm
işlevsel sorunların; Full/Reduced/Off ayrımının; transport optik merkezinin ve
palette uyumunun tam anlamıyla çözüldüğünü bildirdi.

Kalan tek görsel kusur ekran görüntüsüyle bildirildi: ana oynat düğmesi 60x60 iken
arka plan `radius: 25` kullandığı için tam daire değil, yuvarlatılmış kare
görünüyordu. Düzeltme:

- Arka plan radius'u `width / 2` yapıldı; böylece DPI/ölçekten bağımsız tam daire.
- Oynat üçgeni, fontun görsel ağırlığını dengelemek için 2 px sağa optik
  merkezlendi; duraklat simgesi geometrik merkezde kaldı.
- Tanı JSON'una `playButtonCircular` kapısı eklendi.
- Debug UI scale smoke: 3/3 başarılı.
- Release UI scale smoke: 3/3 başarılı.
- Üç animasyon/ölçek sözleşmesi `playcircle-true` raporladı.
- `qmllint` uyarısız ve `git diff --check` temiz.
- 1180x760 yazılım-render ekran görüntüsü elle incelendi; düğme daire ve oynat
  üçgeni optik merkezde göründü.

Güncel Release derlemesi gerçek Plasma/Wayland penceresinde yeniden açıldı.
Kullanıcı son düğme düzeltmesini de kabul edip çalışmaya devam edilmesini istedi.
Son hüküm: P0.6 etkileşim kapısı 2026-08-21 tarihinde kapandı ve P1 başlayabilir.
Tek örnek/görünmez süreç aktivasyon testi ayrı açık saha kapısıdır; genel dağıtım
öncesinde tamamlanmalıdır.
