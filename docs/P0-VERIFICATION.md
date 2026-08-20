# P0 doğrulama kaydı

Tarih: 2026-08-20
Ortam: Fedora 44 x86_64, Qt 6.11.1, GStreamer 1.28.6

## Otomatik kanıt

- Debug ve optimize Release configure/build: başarılı.
- Debug ve Release CTest: palette, queue ve playback olmak üzere 3/3 başarılı.
- Playback testi çalışma anında FLAC ve MP3 üretir; TagLib ile okur; GStreamer ile
  oynatır; position, pause/play, iki parçalı gapless geçiş ve final stop durumunu
  doğrular.
- `qmllint-qt6`: uyarısız.
- `desktop-file-validate`: başarılı.
- `appstreamcli validate --no-net`: başarılı.
- DESTDIR kurulumu: binary, desktop, metainfo ve SVG doğru konumlara kuruldu.
- Bağlantı denetimi: eksik shared library yok.
- Playback test harness ölçümü: 2,32 saniye, en yüksek RSS yaklaşık 172 MiB.
  Bu sayı encoder/decoder test sürecini de içerir; üretim UI bütçesi değildir.
- MPRIS servis introspection: root/player arayüzleri, metadata, transport, seek ve
  volume üyeleri görüldü.
- Gerçek `pipewiresink` ile sessize alınmış FLAC/MP3 entegrasyon testi: 3/3
  başarılı, 2,05 saniye.
- Güncel QML penceresi gerçek Plasma oturumunda açıldı; başlangıçta Qt/QML veya
  GStreamer kritik hatası üretmedi.

## Açık saha kapıları

- Görsel kontrol: Plasma Wayland, 100/150/200% ölçek, reduced-motion.
- Entegre GPU frame-time ve üretim süreci startup/RSS ölçümü.
- Suspend/resume, ses aygıtı kaybı ve bozuk medya corpus'u.

Bu açık maddeler P0 kodunu engellemez; paketleme veya Ro-ASD image kabulünü
engeller.
