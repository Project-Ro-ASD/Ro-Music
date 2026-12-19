# Ro-Music

Ro-Music, Ro-ASD'nin müzik çalarıdır: bilgisayarındaki müzik dosyalarını çalar,
müzik klasörlerinden hızlı bir kütüphane kurar ve KDE Plasma ile bütünleşir.
*Ro-Music is the local music player of Ro-ASD, built for KDE Plasma.*

Sürüm: **0.1.2** · Lisans: GPL-3.0-or-later · Hedef: Fedora 44, KDE Plasma 6, Wayland

## Neler var

- GStreamer `playbin3` ve PipeWire ile yerel dosya çalma; boşluksuz geçiş,
  ReplayGain/R128, güvenli 10 bant ekolayzır, isteğe bağlı manuel/otomatik
  çapraz geçiş (varsayılan kapalı).
- SQLite/WAL kütüphanesi: artımlı klasör taraması, arama, albüm/sanatçı/tür,
  favoriler, çalma listeleri, Dolphin'den sürükle-bırak.
- KDE Plasma: MPRIS (medya denetleyicisi, medya tuşları, KDE Connect), sistem
  tepsisi, tek örnek. Parça bildirimleri isteğe bağlıdır ve varsayılan kapalıdır.
- Ro-Theme: renkler etkin KDE renk şemasından (`Kirigami.Theme`), ölçüler
  `RoTokens`'tan, kontroller Ro-Style'dan gelir. Yalnız pencere arka planı ve
  ilerleme dalgası albüm kapağından renk alır. Uygulama ikonu da renk şemasını izler.
- MusicBrainz önerileri yalnız istenince çalışır ve yalnız uygulama
  veritabanını değiştirir. **Müzik dosyalarına ve etiketlerine hiçbir zaman
  yazılmaz.**

## Derleme

Fedora 44 (ya da 45) üzerinde:

```bash
sudo dnf install cmake ninja-build gcc-c++ qt6-qtbase-devel qt6-qtdeclarative-devel \
  qt6-qtshadertools-devel kf6-kirigami-devel kf6-kdbusaddons-devel \
  kf6-knotifications-devel kf6-kstatusnotifieritem-devel gstreamer1-devel \
  gstreamer1-plugins-base-devel gstreamer1-plugins-good gstreamer1-plugins-bad-free \
  pipewire-gstreamer taglib-devel sqlite-devel desktop-file-utils appstream
```

```bash
cmake --preset release
cmake --build --preset release
ctest --preset release
./build-release/bin/ro-music /yol/parca.flac
```

`--diagnostics-smoke` sessiz bir ses çıkışıyla arayüzü ölçer, tek satır JSON
yazar ve kapanır; ayrıntılar `docs/CONTINUATION.md` içindedir.

## Paketleme ve yayın

- RPM: `packaging/ro-music.spec`; yerelde Fedora 44 üzerinde
  `tools/build-rpm 0.1.2 x86_64 çıktı-klasörü`.
- CI: `tools/project-ci` (sözleşme, RoTokens, Ro tema denetimi, metadata,
  derleme, qmllint, testler) `ro-app-gate` kontrolünde toplanır.
- Yayın: tam `vX.Y.Z` etiketi `.github/workflows/release.yml` ile x86_64 ve
  aarch64 RPM'lerini üretip GitHub Release'e koyar; Ro-ASD dnf kanallarına
  kabul Ro-Infrastructure üzerinden yapılır.

## Geliştirici belgeleri

Devam bağlamı, ürün kararları ve doğrulama kayıtları `docs/` altındadır; önce
`AGENTS.md` ve `docs/CONTINUATION.md` okunmalıdır.
