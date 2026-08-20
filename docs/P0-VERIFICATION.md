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
entegrasyonu yapılmaz.
