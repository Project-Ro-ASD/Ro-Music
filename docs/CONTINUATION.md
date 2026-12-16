# Ro-Music kalıcı devir ve devam belgesi

Son güncelleme: 2026-08-22
Belge dili: Türkçe  
Amaç: Yeni ve konuşma bağlamı olmayan bir geliştiricinin projeyi yanlış varsayım
yapmadan kaldığı yerden sürdürebilmesi.

Bu belge yalnız bir yol haritası değildir. Ürün kararlarını, mevcut kodu, yapılmış
doğrulamaları, gerçek kullanıcı testini, bilinen hataları, açık kapıları ve sıradaki
uygulama sırasını birlikte taşır. Bir sonraki oturumda ilk okunacak dosya budur.

## 1. Yeni oturum için zorunlu okuma sırası

1. `AGENTS.md`
2. Bu dosya: `docs/CONTINUATION.md`
3. `docs/PRODUCT.md`
4. `docs/ARCHITECTURE.md`
5. `docs/ROADMAP.md`
6. `docs/P0-VERIFICATION.md`
7. `docs/P1-VERIFICATION.md`
8. `docs/P2-VERIFICATION.md`
9. `docs/P2.2-VERIFICATION.md`
10. `docs/P2.3-VERIFICATION.md`
9. Büyük ürün kararının ham kaynağı gerektiğinde
   `local-references/webchatgpt.txt`

`local-references/webchatgpt.txt` 4.298 satırlık ilk ürün/tasarım konuşmasının ham
kaydıdır. `local-references/` Git tarafından bilerek yok sayılır; üç One UI 9
referans PNG'si de aynı dizindedir. Bu dosyalar tasarım referansıdır, ürün varlığı
değildir; commitlenmez, paketlenmez ve dağıtılmaz.

## 2. Bir cümlede ürün

Ro-Music; KDE Plasma 6 ve Ro-ASD için tasarlanan, yerel müzik dosyalarını esas
alan, hafif/native çalışan, modern kapak odaklı bir görsel kimliğe, güçlü KDE
entegrasyonuna, ileride gelişmiş metadata ve audiophile yeteneklerine sahip müzik
oynatıcı ve kütüphane yöneticisidir.

Bu proje “Linux için başka bir Spotify/Winamp klonu” değildir. Ürünün uzun vadeli
farkları şunlardır:

- Ro tasarım dili ve kapak tarafından yönetilen Now Playing deneyimi.
- Yerel arşivlerdeki gerçek sanatçı/albüm/duplicate problemlerini çözen kütüphane
  modeli.
- AcoustID/MusicBrainz tabanlı, kaynağı ve güven skoru görülebilen metadata zekâsı.
- KDE içinde üçüncü parti bir pencere gibi değil, sistem medya bileşeni gibi
  davranan MPRIS ve Plasma entegrasyonu.
- Basit varsayılanların altında dürüst ve ölçülebilir gelişmiş ses zinciri.

## 3. Sabit ürün kimliği ve depo durumu

Bu kimlikler yayımlanmış sözleşme kabul edilir ve gerekçesiz değiştirilmez:

- Ürün/depo adı: `Ro-Music`
- Çalıştırılabilir ve gelecekteki RPM adı: `ro-music`
- Desktop application ID: `org.roasd.RoMusic`
- MPRIS servisi: `org.mpris.MediaPlayer2.RoMusic`
- Lisans: `GPL-3.0-or-later`
- Ana hedef: Fedora 44, KDE Plasma 6, Wayland, x86_64
- Nihai yerel proje yolu: `/home/smurat/Belgeler/Ro-Music`
- Dal: `main`

2026-08-21 itibarıyla bilinen kod commitleri:

- `2cdceb3 feat: bootstrap Ro-Music P0 prototype`
- `95983ff test: harden Ro-Music P0 diagnostics`
- `9b878e5 feat: checkpoint P0.6 and P1 library / P0.6 ve P1 kütüphane kontrol noktası`

Bu devir belgesi hazırlanırken çalışma ağacı temizdi. Uzak Git deposu, GitHub
release'i, RPM release'i veya Ro-ASD image entegrasyonu henüz yoktur. Repo işleri
kullanıcının ilk önceliği değildir; önce temel Ro-ASD işlerinin ilerlemesi ve
Ro-Music'in yerel olarak olgunlaşması beklenir.

## 4. Yetki ve proje sınırları

### 4.1 Yerel dosya güvenliği

- Kullanıcının müzik dosyaları kullanıcıya aittir.
- P0/P1 sırasında metadata ve audio içeriği salt okunurdur.
- Dosyaya metadata yazma ancak snapshot, write, verify ve undo zinciri kurulduktan
  ve kullanıcı iki kez açıkça onay verdikten sonra açılabilir.
- Çevrimiçi bulunan bilgi varsayılan olarak uygulama veritabanında override olur;
  kaynak dosyaya yazılmaz.
- Test medyası gerçek koleksiyon içinde değil, `/tmp` altında üretilir.

### 4.2 Project-Ro-ASD sınırı

Ro-Music bağımsız inkübasyondadır. Project-Ro-ASD compose, installer, Ro-Repo,
Ro-Main veya release depolarında bu proje adına otomatik değişiklik yapılmaz.
Project-Ro-ASD tarafındaki hazırlık/uygulama dondurması açıkça kaldırılmadan P4
entegrasyonu uygulanmaz.

Uygulama sahibi Ro-Music artifact'ını üretir. Ro-Repo kabulü, image compose,
installer qualification ve immutable BOM güncellemesi farklı sahiplerin ayrı
kanıt kapılarıdır. Uygulama reposunun sahibi uygulamanın bakımını sürdürür; repo
sayısı ekip rolü dağıtımı değildir.

### 4.3 Ürün iddiaları

- Yeşil birim testleri kamuya açık sürüm hazırlığı anlamına gelmez.
- Bir format yalnız uzantı listesinde geçti diye desteklenmiş sayılmaz; decoder,
  gerçek fixture ve çıktı zinciri kanıtı gerekir.
- “Bit-perfect”, “DSD”, “gapless”, “Hi-Res” ve benzeri iddialar gerçek cihaz ve
  pipeline kanıtı olmadan kullanılmaz.
- Tek makineden alınan performans sayıları başlangıç baz çizgisidir; evrensel bütçe
  değildir.

## 5. Kullanıcının öncelikleri ve tasarım niyeti

Kullanıcı KDE entegrasyonunu istiyor fakat Breeze'in görsel sadeliğine bağlı
kalmak istemiyor. Hedef denklem şudur:

```text
KDE Frameworks / D-Bus / MPRIS / Plasma davranışı
                        +
Qt Quick / QML / GPU üzerinde özel Ro tasarım sistemi
```

Ana tasarım referansı Samsung One UI 9 müzik konseptindeki şu niteliklerdir:

- büyük ve merkezî kapak,
- kapaktan türetilen blur/color-wash/vignette arka plan,
- şarkıyla yaşayan dalgalı seek çizgisi,
- koyu, yuvarlak ve katmanlı yüzeyler,
- şarkı değişiminde yumuşak renk geçişleri,
- tam ekranda pahalı ve bütünlüklü görünen Now Playing ekranı.

Electron kesinlikle istenmiyor. RAM/CPU yükünün web uygulaması sınıfına çıkması
kabul edilmez. C++/Qt Quick/Kirigami/GStreamer seçimi bu nedenle yapılmıştır.

İlk fikir “kapak rengine ters fakat uyumlu” accent üretmekti. 2026-08-21 gerçek
kullanıcı testinde kırmızı kapaktan üretilen turkuaz/cyan vurgu kapakla yeterince
uyumlu bulunmadı. Yeni ve daha güçlü gereksinim şudur:

- Birincil vurgu kapakla aynı/komşu renk ailesinden ve görsel olarak uyumlu olsun.
- Tamamlayıcı renk gerekiyorsa ikincil ve sınırlı bir detay olarak kullanılsın.
- Yalnız matematiksel hue dönüşü “uyumlu” kabul edilmesin; temsili kapak corpus'u
  ile görsel onay alınsın.

## 6. Dondurulmuş teknoloji seçimi

- Dil: C++20
- UI: Qt 6, Qt Quick/QML, Kirigami/KF6
- Renderer: Qt Quick Scene Graph ve `ShaderEffect`
- Audio: doğrudan GStreamer; ana motor Qt `QMediaPlayer` değildir
- Linux audio: normal yolda PipeWire, gerektiğinde gelişmiş ALSA seçenekleri
- Metadata: TagLib
- Yerel veritabanı: P1'den itibaren SQLite, tercihen WAL
- KDE medya protokolü: MPRIS2
- Single-instance: KF6 `KDBusService`
- Gelecek KDE parçaları: KDirWatch, KGlobalAccel, KStatusNotifierItem,
  KNotifications, KConfig ve gerekirse KFileMetaData
- Gelecek fingerprint: Chromaprint
- Tanıma: AcoustID
- Müzik metadata: MusicBrainz/Cover Art Archive
- Sözler: embedded/LRC/LRCLIB
- Build: CMake + Ninja
- Ro-ASD paket hedefi: native RPM; Flatpak daha sonra değerlendirilebilir

## 7. Mevcut kaynak ağacı ve gerçek uygulama durumu

### 7.1 Build ve paketleme

`CMakeLists.txt` şu hedefleri üretir:

- `ro-music`
- `ro-music-palette-test`
- `ro-music-queue-test`
- `ro-music-library-database-test`
- `ro-music-playback-test`
- `ro-music-metadata-test`

Debug preset `build/`, Release preset `build-release/` kullanır. Paketleme varlıkları:

- `packaging/org.roasd.RoMusic.desktop`
- `packaging/org.roasd.RoMusic.metainfo.xml`
- `packaging/org.roasd.RoMusic.svg`

Fedora 44 üzerinde gerekli ana geliştirme paketleri README'de listelidir. CMake
configure sırasında Fedora'nın Kirigami statik QML eklenti target'ları hakkında
uyarılar görülebilir; mevcut sistemde build ve runtime'ı engellememiştir. Bu uyarı
RPM/temiz ortam paketleme turunda yeniden değerlendirilmelidir.

### 7.2 Uygulama başlangıcı ve tanı modu

`src/main.cpp`:

- Komut satırındaki yerel dosyaları kuyruğa alır.
- Normal modda `KDBusService::Unique` ile tek örnek sağlar.
- Normal modda MPRIS servisini oluşturur.
- Tanı modunda D-Bus/MPRIS'i atlar ve `fakesink` kullanır.
- `--diagnostics-smoke`, `--diagnostics-screenshot PATH` ve
  `--animation-mode full|reduced|off` seçeneklerini destekler.
- Tanı sonunda tek satır JSON üretir ve çıkar.
- İlk kare, duvar süresi, CPU, RSS/peak RSS, frame P50/P95/P99, DPR, renderer API,
  pencere ölçüsü, shader durumu/logu/geometrisi ve ekran görüntüsü durumunu raporlar.

Tanı bloğundaki yerel değişken ömrü daha önce segfault üretmişti; olay döngüsü
tanı bloğunun içinde döndürülerek düzeltildi. Bu yaşam süresi yapısı bozulmamalıdır.

### 7.3 PlaybackController

`src/audio/PlaybackController.*` şu anda:

- GStreamer `playbin3` oluşturur.
- Test/tanı için enjekte edilebilir audio sink factory destekler.
- Yerel kuyrukta play, pause, play/pause, stop, next, previous ve index ile çalma
  sağlar.
- Seek ve volume sağlar.
- `about-to-finish` ile bir sonraki URI'yi gapless için önceden kuyruğa koyar.
- GStreamer `level` mesajından normalize amplitude çıkarır.
- Hata durumunda playbin'i `READY` durumuna indirir ve hata metni yayınlar.
- Bozuk medyadan sonra geçerli parça seçildiğinde kurtarma yoluna sahiptir.
- Olmayan audio sink oluşturulursa yarım nesne bırakmadan güvenli hata verir.

2026-08-21 P0.6 turunda etkileşimli seek/gapless birleşimi; istek birleştirme,
sonuç doğrulama ve PipeWire yeniden yapılandırma kilitlenmesini engelleyen güvenli
yeniden kurma akışıyla düzeltildi. Genişletilmiş corpus ve gerçek kullanıcı kabulü
Bölüm 11'de kayıtlıdır.

### 7.4 QueueModel ve Track

`src/library/Track.h` prototip track verisini taşır. `QueueModel`:

- parçaları liste modeli olarak QML'e verir,
- current index ve `isCurrent` sağlar,
- UI kuyruk panelini besler.

P1 ile kuyruk SQLite'a kalıcı yazılır; current index, konum ve ses düzeyi yeniden
açılışta duraklatılmış halde geri yüklenir. Remove, yukarı/aşağı reorder ve
save-as-playlist uygulanmıştır. `clearQueue`, çalan ve geçmiş parçaları koruyup
yalnız mevcut parçadan sonraki kayıtları kaldırır. Genel shuffle/repeat P2'ye
ertelenmiştir; kullanıcı isteğiyle yalnız çalma listesi ayrıntısındaki karıştırma
P1 düzeltme turuna çekilmiştir.

### 7.5 P1 LibraryDatabase

`src/library/LibraryDatabase.*` ve repository/scanner/controller katmanı P1 veri
temelidir:

- Varsayılan üretim yolu XDG `AppDataLocation` altında `library.sqlite3` olur.
- Bağlantıda `foreign_keys`, beş saniyelik yoğunluk bekleme süresi, güvenilmeyen
  şema koruması ve WAL günlükleme modu açılır.
- Atomik migration altyapısının güncel şema sürümü `2`'dir; uygulamadan daha yeni
  veritabanı sürümü veri kaybı riskiyle açılmaz.
- `Recording` ile fiziksel `media_files`, album/track artist credit ve join phrase,
  albüm, çoklu library root, tür, favori, istatistik, çalma listesi ve kuyruk ayrı
  modellenir.
- Test; XDG yolunu, WAL/yabancı anahtarı, şemanın tekrar açılışını, iki dosya
  varyantının tek recording'e bağlanmasını, çoklu sanatçı ilişkisini ve daha yeni
  şema reddini geçici veritabanlarında doğrular. Eksik güncel şema reddedilir;
  kasıtlı migration çakışmasının sürümü yükseltmeden tamamen geri alındığı da
  sınanır.

Normal çalışmada XDG üretim veritabanı açılır; tanı modu gerçek kullanıcı
veritabanını açmaz. Repository yalnız parametreli sorgular kullanır. Tarayıcı
birden fazla kökü ve hariç tutmayı worker thread'de artımlı uzlaştırır; kaynak
medya dosyalarına hiçbir zaman yazmaz.

### 7.6 MetadataReader

`src/metadata/MetadataReader.*`:

- Yalnız yerel dosya URL'lerini okur.
- TagLib ile title, artist, album ve süreyi çıkarır.
- Eksik title için dosya adını, eksik artist için `Bilinmeyen sanatçı` kullanır.
- Embedded `PICTURE` ve sidecar `cover.jpg/jpeg/png`, `folder.jpg/png` arar.
- Kapak verisini en fazla 16 MiB ile sınırlar.
- 80 milyon piksel üzeri kaynakları reddeder.
- Cache edilen uzun kenarı en fazla 1600 piksele indirir.
- `QSaveFile` ile XDG cache altına JPEG artwork cache yazar.
- Şu aşamada kaynak müzik dosyasına hiçbir şey yazmaz.

### 7.7 PaletteExtractor

`src/visual/PaletteExtractor.*`:

- Kapağı 72x72 örneğe indirir.
- OKLCH benzeri dönüşümle 18 hue bucket üzerinden baskın renk seçer.
- Arka planı koyulaştırır ve okunabilirlik/kontrast sınırları uygular.
- Primary accent'i kapak hue ailesinde tutar; gerçek complementary rengi ayrı ve
  ikincil üretir.
- Sıcak/soğuk/yeşil/mor ve beyaz çerçeveli sentetik corpus, kontrast ile hue
  ailesini doğrular; sıcak kapak sonucu kullanıcı tarafından kabul edilmiştir.

### 7.8 QML arayüzü

`qml/Main.qml` artık yalnız uygulama kabuğunu ve yönlendirmeyi taşır. Ekranlar,
paneller, diyaloglar ve ortak denetimler `qml/pages`, `qml/components` ve
`qml/dialogs` altında ayrılmıştır:

- 1240x790 varsayılan, 940x640 minimum pencere.
- Cover Theatre yönünde kapak odaklı Now Playing; palette kaynaklı arka plan,
  WaveSeek, transport, süre ve volume.
- Kütüphane veya çalma listesi ayrıntısı açıkken altta kalıcı mini oynatıcı;
  yukarı okla Now Playing'e dönüş ve gezinirken seek/volume/transport/kuyruk.
- Çalma listesi ayrıntısında içerik listesi, normal/karışık oynatma, seçili
  parçadan oynatma, favori ve listeden kaldırma.
- Seçili parçayla yeni liste oluşturma ve duplicate ekleme onayı.
- `Sahne/Dengeli/Hafif` görsel kalite; ayrı `Tam/Azaltılmış/Kapalı` hareket modu.
  Hafif görünüm kapak blur'unu yüklemez, hareket kapalı dekoratif animasyonu
  sıfırlar. `AppSettings` tercihleri QSettings ile kalıcı tutar; tanı modu gerçek
  kullanıcı ayarını okumaz veya yazmaz.
- Sağ kuyruk panelinde temizleme eylemi açıkça “çalan parçadan sonrakileri” hedefler.
- `Hariç tut` yerine açıklamalı `Alt klasörü tarama…` eylemi kullanılır.
- Klavye kısayolları: `Ctrl+O`, `Space`, `Ctrl+Right`, `Ctrl+Left`, `Ctrl+L`,
  `Ctrl+Up` ve kuyruk açıkken `Escape`.

`qml/components/WaveSeek.qml`:

- Full modda GPU shader tabanlı yaşayan dalga, Reduced modda sabit dalga ve Off
  modda düz çizgi kullanır.
- Tıklama ve sürükleme sırasında yalnız önizleme yapar; bırakıldığında tek backend
  seek isteği gönderir.
- Sol/sağ tuşla yüzde bir seek.
- Hover ve drag sırasında görsel tepki.

### 7.9 Shader

- `shaders/wave.vert`
- `shaders/wave.frag`

Vertex ve fragment uniform bloklarının layout'u eşleştirilmiştir. Resource prefix
`/org/roasd/RoMusic` olarak düzeltilmiştir. Qt software backend ShaderEffect'i
derlemez; bu durumda düz bar fallback'i görünür. Gerçek Plasma GPU koşusunda
shader status `Compiled`, log boş ve dalga görünür olarak doğrulandı.

### 7.10 KDE entegrasyonu

`src/integrations/MprisService.*` MPRIS root/player adaptörlerini sağlar:

- Play, Pause, PlayPause, Stop, Next, Previous
- Seek ve SetPosition
- Position, Volume, metadata ve artwork
- Raise/Quit sözleşmeleri
- durum/property değişiklik sinyalleri

Gerçek kullanıcı oturumunda şu iki D-Bus adı birlikte gözlendi:

- `org.roasd.Ro-Music`
- `org.mpris.MediaPlayer2.RoMusic`

Tek örnek testlerinde eski görünmeyen bir süreç D-Bus adını tutarsa yeni süreç
dosyaları eski örneğe yönlendirebilir ve pencere görünmez sanılabilir. Bu bir ürün
yaşam döngüsü/aktivasyon regresyon testi olarak ele alınmalıdır; yalnız süreçleri
öldürerek geçiştirilmemelidir.

## 8. P0/P0.5 otomatik doğrulama kanıtı

Ortam:

- Tarih: 2026-08-20
- Fedora 44 x86_64
- Qt 6.11.1
- GStreamer 1.28.6

Kanıtlar:

- Debug configure/build başarılı.
- Optimize Release configure/build başarılı.
- Debug CTest: 7/7 başarılı.
- Release CTest: 7/7 başarılı.
- Test grupları: palette, queue, playback, metadata ve üç QML scale smoke.
- QML smoke: 100%/full, 150%/reduced, 200%/off; offscreen software renderer.
- `qmllint` uyarısız.
- `desktop-file-validate` başarılı.
- `appstreamcli validate --no-net` başarılı (`pedantic: 2`).
- DESTDIR kurulumu binary, desktop, metainfo ve SVG'yi doğru yerlere koydu.
- `ldd` eksik shared library göstermedi.
- Gerçek `pipewiresink` playback testi 5/5 geçti.
- Playback corpus gerçek FLAC/MP3 üretir; play/pause/position, iki parça gapless,
  final stop, bozuk medya hatası ve geçerli dosyayla kurtarmayı test eder.
- Metadata corpus Unicode/Türkçe/Japonca, eksik metadata, bozuk medya/kapak,
  16 MiB üzeri kapak reddi ve 2000x1000 kapağın 1600 sınırına cache edilmesini
  test eder.
- MPRIS introspection root/player/metadata/transport/seek/volume üyelerini gördü.

Bu testler seek'in tekrar tekrar fareyle kullanılması, drag sırasında request
fırtınası, duraklatılmış seek, son saniyede seek, gapless hazırlığı sırasında seek
ve uzun gerçek şarkı üzerinde davranışını kapsamamaktadır. 7/7 sonucu bu nedenle
manuel seek hatasını geçersiz kılmaz.

## 9. Release/GPU başlangıç baz çizgisi

Tek bir Fedora 44 Plasma/Wayland oturumunda, DPR 1.75 ve Qt renderer API 3 ile:

- Kapaklı, tam animasyonlu, ekran görüntüsüz Release koşusu:
  - ilk kare: 338,63 ms
  - frame P50: 8,97 ms
  - frame P95: 16,53 ms
  - frame P99: 17,42 ms
  - RSS/peak RSS: 300296 KiB
  - yaklaşık 1,84 saniyelik örnekte CPU: %29,19
- GPU shader status: `Compiled`
- Shader log: boş
- Ekran görüntülü koşuda peak RSS: 332864 KiB; `grabWindow()` tamponu nedeniyle
  yalın bütçe olarak kullanılmaz.

CPU örneği başlangıç, medya çözme ve animasyonu birlikte içerir; steady-state
değildir. İkinci GPU sınıfı ve daha uzun ölçüm olmadan sayısal release bütçesi
dondurulmayacaktır.

## 10. 2026-08-21 gerçek kullanıcı testi

### 10.1 Test oturumu

Kullanıcıya gerçek koleksiyona dokunmadan test yaptırmak için `/tmp` altında üç
FLAC ve üç sidecar kapak üretildi:

```text
/tmp/ro-music-manual-test/
├── 01-gece/
│   ├── 01-gece-yolculugu.flac   # 90 s
│   └── cover.png                # mor
├── 02-istanbul/
│   ├── 02-istanbul-yagmur.flac  # 45 s
│   └── cover.png                # kırmızı
├── 03-final/
│   ├── 03-son-durak.flac        # 30 s
│   └── cover.png                # yeşil
└── bozuk-parca.mp3              # bilerek geçersiz
```

Metadata:

- `Gece Yolculuğu` — `Ro Test Ensemble` — `P0.5 Manuel Test`
- `İstanbul'da Yağmur` — `Björk & 東京 Test` — `P0.5 Unicode`
- `Son Durak` — `Ro Test Ensemble` — `P0.5 Manuel Test`

FLAC'lar FFmpeg `lavfi sine` kaynakları, `amix`, `tremolo`, düşük volume ve fade
filtreleriyle üretildi; telifli kaynak kullanılmadı. `/tmp` reboot/temizlik sonrası
yok olabilir. Bu set kalıcı repo fixture'ı değildir.

İlk başlatma denemelerinde eski `ro-music` süreçleri görünmeden yaşamaya devam edip
`org.roasd.Ro-Music` tek örnek adını tuttu. Eski süreçler temizlendikten sonra
uygulama şu yöntemle Plasma kullanıcı oturumunda açıldı:

```bash
systemd-run --user --unit=ro-music-manual-test --collect \
  --setenv=DISPLAY=:0 \
  --setenv=WAYLAND_DISPLAY=wayland-0 \
  --setenv=XDG_RUNTIME_DIR=/run/user/1000 \
  --setenv=DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/1000/bus \
  --setenv=XDG_SESSION_TYPE=wayland \
  --setenv=XDG_CURRENT_DESKTOP=KDE \
  --setenv=QT_QPA_PLATFORM=wayland \
  /home/smurat/Belgeler/Ro-Music/build-release/bin/ro-music \
  /tmp/ro-music-manual-test/01-gece/01-gece-yolculugu.flac \
  /tmp/ro-music-manual-test/02-istanbul/02-istanbul-yagmur.flac \
  /tmp/ro-music-manual-test/03-final/03-son-durak.flac
```

Son başarılı süreç PID'i belge yazılırken `52923` idi ve systemd transient unit
adı `ro-music-manual-test.service` idi. Bu bilgi zamana bağlıdır. Durdurmak için:

```bash
systemctl --user stop ro-music-manual-test.service
```

### 10.2 Kullanıcının başarılı bulduğu özellikler

Kullanıcı, aşağıdaki istenen kontrollerin seek dışında çalıştığını bildirdi:

- yerel dosyanın açılması ve gerçek ses çıkışı,
- metadata/title/artist/album gösterimi,
- embedded/sidecar kapak gösterimi,
- kapak kaynaklı arka plan değişimi,
- oynat/duraklat,
- ses seviyesi,
- previous/next,
- otomatik sıra geçişi,
- sağ kuyruk paneli ve kuyruktan parça seçimi,
- Unicode sanatçı/title,
- tam ekran,
- dosya açma,
- hata mesajı ve genel kurtarma yolu,
- MPRIS/Plasma ile görünürlük dahil önceki test listesindeki diğer özellikler.

Kullanıcının ekran görüntüsünde kuyrukta beş öğe vardı: üç üretilmiş test parçası,
`bozuk-parca` ve kullanıcının kendi seçtiği Dua Lipa parçası. Gerçek kullanıcı
dosyası yalnız oynatıldı; değiştirilmedi.

### 10.3 Kritik hata: seek kararsızlığı

Kullanıcının doğrudan gözlemi:

- Bazen bara tıklayınca istenen süreye geçmedi.
- Bazen müzik durdu.
- Bazen ses kapandı ve geri gelmedi gibi davrandı.
- Aynı davranış her seferinde oluşmadı; bazen doğru çalıştı.

Bu intermittent davranış P0 kabulünü yeniden açar. “Bazen çalışıyor” oynatıcı için
kabul edilebilir değildir.

Koddan görülen güçlü neden adayları:

1. `WaveSeek.qml` içindeki `DragHandler.onCentroidChanged` sürükleme boyunca her
   koordinat değişiminde doğrudan `seekRequested` gönderir. GStreamer'a peş peşe
   `FLUSH` seek yağabilir.
2. Aynı alanda `DragHandler` ve `TapHandler` birlikte bulunur. Drag sonunda ikinci
   bir tap/seek üretme veya gesture arbitration sorunları dikkatle test edilmelidir.
3. `PlaybackController::seekMs` her çağrıda
   `GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_KEY_UNIT` kullanır. Audio dosyalarında
   `KEY_UNIT` yaklaşık/codec bağımlı konum seçebilir; kullanıcı hassas tıklama
   beklemektedir. `ACCURATE` ve fallback stratejisi değerlendirilmelidir.
4. `about-to-finish` bir sonraki URI'yi gapless için playbin'e erken yazar. Bu
   hazırlık sırasında mevcut parçada ileri/geri seek edilmesi ile gapless state
   yarışabilir. Manuel seek gapless adayını iptal/yenilemeden uygulanmaktadır.
5. Seek başarı bool'u false olursa UI kullanıcıya sonuç bildirmez; thumb kısa süre
   sonra query edilen eski pozisyona döner ve “tıklamayı geçersiz saydı” hissi
   oluşur.
6. Test suite repeated click/drag, paused seek, near-EOS seek ve gapless+seek
   etkileşimini kapsamamaktadır.

Bu maddeler kanıtlanmış tek kök neden olarak sunulmaz; kod ve gözlemden çıkan,
P0.6'da ölçülmesi gereken adaylardır.

### 10.4 Animasyon modları ayırt edilemiyor

Kullanıcı “Azaltılmış” ile “Kapalı” arasında fark göremedi. Kod bu gözlemi
doğrular:

- `WaveSeek.reducedMotion` için `currentIndex !== 0` kullanılır.
- Bu nedenle hem Reduced hem Off shader'ı tamamen gizler.
- Aradaki esas fark yalnız bazı renk/panel geçişlerinde 120 ms ile 0 ms'dir.
- Seek thumb `Behavior` süreleri ayrıca mode'a bağlı değildir; Off modunda dahi
  80/120 ms hareket kalabilir.

Üç mod ürün davranışı olarak ayrılmalıdır:

- Full: yaşayan, ses reaktif wave + palette/geometry geçişleri.
- Reduced: sürekli phase hareketi yok; sabit waveform/şekil ve kısa, işlevsel
  geçişler olabilir.
- Off: düz bar, sıfır sürekli hareket, sıfır dekoratif animasyon.

### 10.5 Transport kontrol hizası

Kullanıcı previous/play/next düğmelerini iyi ortalanmamış buldu. Ekran görüntüsü
ve QML aynı nedeni gösterir:

- Üç transport düğmesi ve sağdaki volume slider tek `RowLayout` içinde birlikte
  `Qt.AlignHCenter` ile ortalanmaktadır.
- Tüm satır ortalanır; volume yalnız sağ tarafta fazladan genişlik aldığı için
  transport üçlüsü görsel merkezin soluna kayar.

Çözüm simetrik üç alan veya overlay olmalıdır: sol tarafta volume ile eş geniş
spacer, ortada bağımsız transport grubu, sağda volume. Kuyruk açık/kapalı ve
900x620/1180x760/fullscreen ölçülerinde merkez invarianti test edilmelidir.

### 10.6 Palette görsel uyumsuzluğu

Kullanıcı kapağın kırmızı/sıcak ağırlığına rağmen turkuaz kontrol accent'ini
uygunsuz buldu. Mevcut `+160°` hue dönüşümü bunun doğrudan nedenidir.

Yeni yaklaşım önerisi:

- Background: baskın kapağın koyu varyasyonu.
- Primary accent: baskın/ikincil kapak renginin aynı veya komşu hue ailesinde,
  gerekli kontrasta çıkarılmış sürümü.
- Complementary accent: yalnız seçili küçük detay/hover gibi sınırlı alanlarda.
- Nötr ve düşük kromalı kapaklarda güvenli fallback.
- Yüz/beyaz çerçeve/siyah alan gibi büyük fakat tasarım açısından anlamsız
  bölgeleri dominant seçimde dengeleme.
- Sıcak, soğuk, monokrom, yüksek beyaz alan, düşük kontrast ve çok renkli
  kapaklardan görsel corpus.

## 11. P0.6 etkileşim düzeltme turu

Bu tur P1 kütüphanesine geçmeden önce tamamlanmış zorunlu etkileşim düzeltmelerini
ve kapanış kanıtını kaydeder.

### 11.0 2026-08-21 uygulama adayı durumu

P0.6 uygulaması, otomatik doğrulaması ve gerçek kullanıcı kabulü 2026-08-21
itibarıyla tamamlandı.

- `WaveSeek` drag boyunca yalnız preview üretir; pointer release başına tek backend
  commit gönderir. Tap/drag için ayrı handler çakışması kaldırıldı.
- Backend seek önce `ACCURATE`, reddedilirse `KEY_UNIT` fallback kullanır; gerçek
  konumu 750 ms tolerans ve 2,5 saniye timeout ile query ederek sonucu görünür
  başarı/hata sinyaline dönüştürür.
- Hızlı seek istekleri sınırsız gönderilmez; yürüyen istek ile en son bekleyen
  istek korunur.
- Gapless URI hazırlanmışken seek, mevcut parçayı sessize alarak yeniden kurar;
  PipeWire tamamen `PLAYING` ve kararlı olduktan sonra seek yapar, önceki
  Playing/Paused durumunu ve volume'u geri yükler.
- İlk yaklaşımda gerçek PipeWire, yeniden yapılandırma sırasında gönderilen flush
  seek nedeniyle lock inversion ile takıldı. Thread stack kanıtına göre seek
  reconfiguration dışına taşındı; aynı gerçek PipeWire gapless+seek testi sonra
  temiz geçti.
- Playback corpus artık FLAC/MP3/Opus, 20 sıralı seek, 20 istekli burst,
  paused seek, near-EOS/gapless iptali ve bozuk dosyadan kurtarma sonrası seek'i
  kapsar. Debug ve Release CTest 7/7; gerçek PipeWire playback test metotları 9/9
  başarılıdır.
- Full/Reduced/Off enum davranışı ayrıldı: Full sürekli ses reaktif phase,
  Reduced sabit shader ve kısa işlevsel geçişler, Off düz bar ve sıfır dekoratif
  geçiş kullanır. UI smoke JSON'u bu sözleşmeyi assertion yapar.
- Transport grubu volume'dan bağımsız overlay merkezine alındı; tanı geometrisi
  merkez sapmasını `0 px` raporladı.
- Palette v2 primary accent'i kapak hue ailesinde tutar; complementary ayrı ve
  ikincil kalır. Sıcak/soğuk/yeşil/mor ve beyaz çerçeveli sentetik corpus testleri
  kontrast ve hue ailesini doğrular.
- `qmllint`, desktop, AppStream, DESTDIR install, shared-library ve
  `git diff --check` kontrolleri başarılıdır.

2026-08-21 kullanıcı yeniden test sonucu: kullanıcı seek dahil daha önce bildirdiği
tüm işlevsel sorunların, Full/Reduced/Off ayrımının, transport merkezinin ve
palette uyumunun tam anlamıyla çözüldüğünü bildirdi. Ekran görüntüsünde kalan tek
kusur, 60x60 oynat düğmesinde sabit `radius: 25` kullanıldığı için yüzeyin tam
daire yerine yuvarlatılmış kare görünmesiydi. Radius `width / 2` yapıldı; oynat
üçgenine 2 px optik merkez düzeltmesi eklendi. UI smoke tanısı
`playButtonCircular: true` ve üç ölçekte `playcircle-true` sözleşmesini doğruladı.
Güncel gerçek Plasma penceresinde kullanıcı, oynat düğmesinin de düzeldiğini
onayladı ve çalışmaya devam edilmesini istedi. Böylece P0.6 etkileşim kapısı
kapandı. Tek örnek/görünmez süreç Wayland aktivasyonu ayrıca doğrulanacak bir saha
regresyonudur; bu eksik kanıt P0.6 kullanıcı kabulünü geri açmaz ve P1 temelinin
başlamasını engellemez.

### 11.1 Seek işlem modeli

Önerilen uygulama:

1. QML'de `displayProgress`/preview değeri ile gerçek player progress ayrılır.
2. Pointer press/drag sırasında yalnız preview ve zaman etiketi güncellenir.
3. Seek drag release/tap sonunda bir kez commit edilir.
4. İstenirse klavye seek'i kontrollü ve seri komut kuyruğuyla çalışır.
5. Backend seek isteği success/failure sonucu döndürür veya sinyal yayınlar.
6. Seek öncesindeki Playing/Paused durumu korunur.
7. Başarı sonrası konum query ile doğrulanır; tolerans codec'e göre tanımlanır.
8. Başarısız `ACCURATE` seek için açık ve testli fallback uygulanır.
9. Kullanıcı seek yaptığında gapless pending state güvenli biçimde iptal edilir ve
   doğru sonraki parça için yeniden hazırlanır.
10. Hata sessiz kalmaz; UI eski konuma bilinçli döner ve gerektiğinde mesaj verir.

Karar verilmeden körlemesine flag değiştirilmemelidir. MP3, FLAC ve mümkünse Opus
fixture'larında gerçek sonuç ölçülmelidir.

### 11.2 Seek test matrisi

En az şu otomatik/integration testleri eklenmelidir:

- Çalarken tek tıklamayla %10, %50 ve %90 seek.
- Peş peşe 20 farklı tıklama; deadlock/stop/sessizlik olmamalı.
- 1-2 saniye drag simülasyonu; backend commit sayısı bir olmalı veya açıkça
  sınırlandırılmalı.
- Pause durumunda seek; pause korunmalı, play ile yeni yerden devam etmeli.
- Parçanın son 500-1500 ms alanına seek.
- `about-to-finish` tetiklenmişken geriye seek.
- İlk, orta ve son queue track'inde seek.
- Bozuk dosya sonrası geçerli dosyada seek.
- MP3 ve FLAC; destek varsa Opus/Ogg.
- Gerçek `pipewiresink` ile en az temel seek matrisi.
- Seek sonrası position toleransı ve state assertion.

### 11.3 Animasyon semantiği

Boolean `reducedMotion` yerine enum/int mode taşı:

```text
0 Full
1 Reduced
2 Off
```

- Full: mevcut shader phase timer çalışır.
- Reduced: shader sabit bir şekil gösterebilir; phase timer ve sürekli ses tepkisi
  kapalıdır; kısa renk geçişleri kalabilir.
- Off: ShaderEffect gizli, düz bar görünür, thumb/color/drawer dekoratif
  `Behavior` süreleri sıfırdır.
- UI test JSON'u yalnız `status: ok` değil; mode'a özgü shader visible/timer veya
  hareket özelliklerini assertion yapmalıdır.

### 11.4 Kontrol yerleşimi

- Transport üçlüsünü merkezden bağımsızlaştır.
- Volume'u sağ slotta tut, solda eş ölçülü denge slotu kullan veya merkez grubu
  overlay et.
- 900x620 minimum, 1180x760, fullscreen, queue açık/kapalı ve DPR
  1/1.5/1.75/2'de screenshot/geometri kontrolü yap.
- Uzun başlık ve album metni transport'u aşağı itmemeli.
- Sembollerin font baseline farkları nedeniyle optik merkez ayrıca kontrol
  edilmelidir; gerekirse tema ikonları/SVG kullanılmalıdır.

### 11.5 Palette v2

- Mevcut kontrast testlerini koru.
- Primary accent hue'sunu kapak ailesine yaklaştır.
- Gerçek complementary alanını ayrı hesapla.
- En az sıcak kırmızı, turuncu, mavi, yeşil, mor, gri, siyah-beyaz ve beyaz çerçeveli
  cover fixture'ları ekle.
- Renk kararları için yalnız sayısal test yeterli değildir; screenshot matrisi
  kullanıcıya gösterilmelidir.
- İlk kullanıcı ekranındaki kırmızı Dua Lipa kapağı benzeri sıcak örnek regression
  referansı olmalı; telifli kapak repoya konmamalı, sentetik eşdeğer kullanılmalı.

### 11.6 Tek örnek/pencere aktivasyonu

- Eski görünmez süreç varken ikinci çağrının dosyaları iletip pencereyi gerçekten
  öne getirdiğini test et.
- `Raise` ve `activateRequested/openRequested` akışlarında Wayland davranışını
  doğrula.
- Test süreçlerinin yaşam döngüsünü temizle; tanı/test komutları başıboş GUI
  süreçleri bırakmamalı.

### 11.7 P0.6 kabul kapısı

P0.6 ancak şunlarla tamamlanır:

- Yeni otomatik seek matrisi yeşil.
- Debug ve Release mevcut 7/7 taban testleri gerilemesiz.
- Gerçek PipeWire seek testi başarılı.
- Kullanıcı aynı gerçek parçada en az 20 tıklama/drag yaptıktan sonra stop,
  sessizlik veya reddedilmiş seek görmüyor.
- Full/Reduced/Off farkı kullanıcı tarafından açıkça görülebiliyor.
- Transport grubu queue açık/kapalı fullscreen görüntülerde optik merkezde.
- Sıcak kapak palette'i kullanıcı tarafından uygun bulunuyor.
- `qmllint`, desktop/AppStream, install ve `git diff --check` temiz.
- Sonuç `docs/P0-VERIFICATION.md` içine gerçek kanıtla yazılıyor.

## 12. Faz planı

### Faz 0 — sözleşme ve iskelet

Tamamlandı: kimlik, lisans, hedef teknoloji, kaynak yapısı, CMake/Ninja, desktop,
AppStream, local references sınırı ve Ro-ASD entegrasyon ertelemesi.

### P0/P0.5 — teknik oynatıcı prototipi

P0, P0.5 ve P0.6 etkileşim düzeltme turu tamamlandı. Otomatik corpus, gerçek
PipeWire testi ve aynı kullanıcıyla gerçek ekran kabulü kaydedildi. Genel dağıtım
saha kapıları bundan ayrıdır.

### P1 — yerel kütüphane alfası

Durum: tamamlandı. Kuyruk temizleme, çalma listesi ayrıntısı/duplicate/oluşturma,
koleksiyon, mini oynatıcı ve seek yüzeyi düzeltmeleri uygulandı; Debug ve Release
13/13 test ile `qmllint` temiz geçti. Kullanıcı ikinci gerçek Plasma/Wayland
turunu ve P1 ürün kapısının kapanmasını 2026-08-22 tarihinde kabul etti. Ayrıntı
Bölüm 7.5 ve `docs/P1-VERIFICATION.md` içindedir.

- XDG Music dizini, birden fazla library root ve exclusion listesi uygulandı.
- `QFileSystemWatcher`/inotify ve 60 saniyelik uzlaştırmayla artımlı tarama uygulandı.
- Şarkı, albüm, sanatçı, tür ve favori görünümleri uygulandı; klasör görünümü
  tercih maddesi olduğu için P1 kapısına alınmadı.
- Arama, playlist, favori, recent/most played uygulandı.
- Kalıcı/düzenlenebilir kuyruk ve playback state restore uygulandı.
- Dosya/metadata taraması UI thread dışında çalışır; fingerprint P3'e aittir.
- 100/5.000/25.000/50.000 track otomatik ölçek kapıları geçti.

P1 DB modeli baştan yalnız string artist'e kilitlenmemelidir. `Recording` ile
`File` ayrılmalı; album artist ve track artist ayrı modellenmelidir.

### P2 — KDE ve ses ürünleştirme

- KGlobalAccel ve medya kısayolları.
- KStatusNotifierItem tray.
- Bildirimler.
- Dolphin drag/drop ve MIME association.
- Shuffle/repeat.
- ReplayGain/R128; track/album/off.
- Output device ve audio/codec diagnostics.
- EQ/DSP için modüler zincir.
- Suspend/resume ve gerçek cihaz kaybı/yeniden bağlanma.
- Gerçek waveform cache gerekirse burada.

### P3 — metadata intelligence

- Provider interface'leri.
- Chromaprint → AcoustID → MusicBrainz.
- Cover Art Archive ve LRCLIB.
- Confidence/provenance/review akışı.
- Artist entity, alias, artist credit ve join phrase çözümü.
- Library Health ve duplicate detection.
- Metadata write için snapshot/verify/undo güvenlik kapısı.

P3.1 başlangıç kararı (2026-08-24): ilk dikey dilim seçili tek kayıt için açık
kullanıcı eylemiyle MusicBrainz araması, aday karşılaştırması ve yalnız uygulama
DB'sinde geri alınabilir seçimdir. İstek başlık ve sanatçıyla sınırlıdır; süre
uzak servise gönderilmeden yerelde karşılaştırılır. Toplu arka plan araması,
otomatik kabul, kapak, söz, fingerprint ve dosya etiketi yazımı kapsam dışıdır.
Sağlamlaştırma kararı aynı kullanıcı eyleminden en fazla üç benzersiz ve hız
sınırlı sorgu yorumu üretir. Başlık/sanatçı/süre/sürüm uyumundan yerel güven puanı
hesaplanır; kullanıcı arama kopyasını düzenleyebilir. Bu işlemler dosyadaki veya
orijinal DB katmanındaki metadata'yı değiştirmez.

### P4 — Ro-ASD dağıtım entegrasyonu

- RPM artifact üretimi.
- Ro-Repo artifact ve imza kabulü.
- Compose entegrasyonu.
- Installer qualification.
- Ro-Main immutable BOM.
- Gerçek donanım/reboot/offline install kanıtı.

Bu faz Project-Ro-ASD dondurması kaldırılmadan başlamaz.

## 13. Uzun vadeli kütüphane ve metadata kararları

### 13.1 Metadata katmanları

```text
Original file metadata
        +
Online discovered metadata
        +
User overrides
        =
Resolved metadata
```

Manual override her zaman en yüksek önceliktedir. Her alan için değer, kaynak,
confidence ve zaman saklanabilmelidir.

### 13.2 Kullanıcı modları

Metadata otomasyonu varsayılan açık, uygulama şekli:

1. Yalnız eksik metadata'yı tamamla — varsayılan, yalnız uygulama DB'si.
2. Doğrulanmış online metadata'yı uygulama içinde tercih et — dosya değişmez.
3. Dosya metadata'sını güncelle — uyarı, çift onay, snapshot ve undo zorunlu.

### 13.3 Artist entity

`Metallica`, `Metallica & Lady Gaga` ve `Lady Gaga` üç sahte sanatçı olarak
oluşturulmamalıdır. Artist entity + artist credit + join phrase kullanılmalıdır.
`&` körlemesine bölünmez; `Earth, Wind & Fire` gibi isimler vardır.

Güven sırası:

1. MusicBrainz Artist ID
2. AcoustID recording sonucu
3. Alias/canonical normalization
4. Fuzzy matching

Şüpheli merge kullanıcıya önerilir, otomatik yapılmaz. Album Artist, Track Artist,
featured artist, performer, composer, conductor ve remixer rolleri ayrılabilir.
Various Artists compilation davranışı korunur.

### 13.4 Recording ve file variant

Aynı recording'in FLAC 24/96, FLAC 16/44 ve MP3 320 varyantları ayrı dosyadır,
aynı recording olabilir. Exact duplicate ile same-recording farklı kavramlardır.
Silme kararı otomatik verilmez.

### 13.5 Confidence

Composite skor AcoustID similarity, süre, mevcut title/artist, album context,
track number ve release yapısını birleştirir. Başlangıç fikri:

- `>=97%`: yüksek güven; corpus kanıtından sonra otomatik kabul düşünülebilir.
- `%85-97`: kullanıcıya öner.
- `<85%`: otomatik değiştirme yok.

Eşikler gerçek corpus olmadan dondurulmaz.

### 13.6 Provider ve ağ davranışı

- `MetadataProvider`, `LyricsProvider`, `ArtworkProvider`,
  `FingerprintProvider` gibi arayüzler.
- Cache → rate limiter → provider → retry/backoff.
- Offline iken playback etkilenmez; background job sonra dener.
- Telemetry varsayılan kapalı.
- AcoustID'e ham ses değil fingerprint+süre gider.
- API key, rate limit ve lisans şartları yayın öncesi yeniden doğrulanır.

## 14. Uzun vadeli audio kararları

Temel format hedefi geniştir: MP3, FLAC, WAV, AAC/M4A, ALAC, Ogg Vorbis/Opus,
AIFF, WavPack, APE, MPC, TTA, WMA/ASF, Ogg FLAC, DSF/DFF/DSD, MKA ve playlist/CUE
formatları. Bu hedef P0'da destek iddiası değildir.

Ana playback zinciri:

```text
file/content detection
  -> demux/decoder
  -> conversion yalnız gerekirse
  -> DSP/ReplayGain
  -> PipeWire/ALSA output
```

Gelişmiş ayarların uzun vadeli kapsamı:

- output device,
- sample rate/bit depth,
- resampling kalitesi,
- buffer/latency,
- ReplayGain track/album, preamp, clipping prevention,
- true gapless ve ayrı crossfade,
- graphic/parametric EQ ve modüler DSP,
- DSD PCM/DoP/native seçenekleri,
- direct/bit-perfect modu ve gerçek zincir teşhisi.

Normal kullanıcı bu ayrıntıları görmek zorunda değildir. Gelişmiş kullanıcıya
gerçek kaynak/decoded/DSP/output/device/resampling zinciri dürüstçe gösterilir.

## 15. Uzun vadeli görsel ve KDE kararları

- Dynamic arka plan: cover → blur → color wash → gradient → vignette.
- Parça değişiminde palette morph; ilk hedef 350-500 ms, Reduced/Off kurallarına
  uymalı.
- Seek seçenekleri uzun vadede Dynamic Wave, Real Waveform ve Simple Bar.
- Fullscreen Now Playing; lyrics/queue/details arasında geçiş.
- Mini player.
- Track details: codec, bitrate, bit depth, sample rate, channels, ReplayGain,
  dynamic range, path, MusicBrainz/AcoustID.
- Sistem font/locale/scaling/cursor/input/accessibility davranışı miras alınır;
  görünüm özel kalır.
- High-DPI hedefi: 100/125/150/175/200%.
- Klavye ve focus state tasarım uğruna kaldırılmaz.
- MPRIS üzerinden Plasma Media Controller, kilit ekranı, KDE Connect ve medya
  tuşları.
- Gelecekte ayrı `ro-media-plasmoid`; yalnız Ro-Music özel API'sine değil MPRIS'e
  bağlanır, VLC/Spotify gibi diğer player'larla da çalışabilir.
- Ro-ASD quick settings media card player reposundan ayrı shell işidir.

## 16. Öneri ve akıllı kütüphane geleceği

Streaming şimdilik uygulanmaz; sidebar'da düşük profilli `Coming Soon` kalır.
Mimari gelecekte `MusicSource`/`StreamingProvider` eklenmesine kapanmamalıdır.

Yerel Smart Shuffle ve playlist önerileri yalnız kullanıcının cihazındaki
parçalardan üretilebilir. Girdiler:

- genre/subgenre ve artist similarity,
- year/album/playlist co-occurrence,
- favorites,
- play/completion/skip/last-played,
- ileride BPM, key, loudness, energy, waveform ve spectral özellikler.

Recommendation açıklanabilir ve local olmalıdır. Kullanıcı isterse klasik random
shuffle her zaman bulunmalıdır.

### 16.1 Planlanan kütüphane navigasyonu

Sidebar'ın uzun vadeli bilgi mimarisi:

```text
Ana Sayfa

Kütüphane
  Şarkılar
  Albümler
  Sanatçılar
  Türler
  Yıllar
  Besteciler
  Klasörler (değerlendirilecek)

Çalma Listeleri
  Favoriler
  Son Eklenenler
  Son Çalınanlar
  En Çok Dinlenenler

Kütüphane Sorunları

Online
  Streaming — Coming Soon
```

Albüm kullanıcısına cover grid, koleksiyoncuya teknik kolonlu compact/table
görünümü sunulmalıdır. Arama title ile sınırlı değildir; artist, album, genre,
composer, year ve playlist'i kapsar. Arama fuzzy olabilir fakat UI aramasındaki
fuzzy sonuçlar metadata merge yetkisi vermez.

### 16.2 Genre modeli

`Rock`, `Alt Rock`, `Alternative Rock` yalnız kontrolsüz string olarak bırakılmaz.
Uzun vadede canonical genre ve parent/child ilişkileriyle genre graph kurulabilir.
Örneğin `Thrash Metal`, hem kendi filtresinde hem `Metal` üst filtresinde görünür.
Bir track birden fazla genre taşıyabilir.

### 16.3 Queue ve state

Queue first-class üründür. Planlanan yetenekler:

- Play next ve add to queue.
- Remove, clear ve drag reorder.
- Save as playlist.
- Uygulama kapanınca queue/current track/position/volume/shuffle/repeat saklama.
- İsteğe bağlı “kaldığım yere dön”.
- Favorites ayrı track state'idir; yalnız özel bir playlist numarası değildir.
- Gelişmiş kullanıcı için opsiyonel 1-5 rating değerlendirilebilir.

### 16.4 İlk açılış

Onboarding sade tutulur:

1. Ro-Music karşılama.
2. XDG Music dizini seçili; başka klasör ekleme.
3. Varsayılan açık “eksik metadata'yı otomatik tamamla” ve kısa privacy açıklaması.
4. Audio output: System Default.
5. Artımlı library scan; kullanıcı tüm taramanın bitmesini beklemeden bulunan
   parçaları görmeye başlayabilir.

Audiophile ayarları onboarding'e yığılmaz.

### 16.5 Cover ve lyrics

Cover önceliği:

1. Embedded cover.
2. Album dizinindeki sidecar cover.
3. Uygulama cache'i.
4. Güvenilir online provider.

Original/large/thumbnail varyantları RAM'de gereksiz tutulmaz. Playlist kapağı
yoksa ileride dört album cover'dan mosaic üretilebilir ve palette bu mosaic'ten
çıkarılabilir.

Lyrics önceliği:

1. Embedded synchronized lyrics.
2. Embedded plain lyrics.
3. `.lrc` sidecar.
4. Uygulama cache'i.
5. LRCLIB.

Senkronize söz görünümünde aktif satır vurgulanır ve otomatik scroll yapılır.
Hatalı LRC timing için örneğin `-500 ms / 0 / +500 ms` offset kontrolü bulunur.

### 16.6 Library Health

Planlanan sorun ekranı:

- Muhtemel aynı/yanlış yazılmış sanatçılar.
- Eksik artist/album/cover/genre.
- Muhtemel album split.
- Exact duplicate ve same-recording varyantları.
- Şüpheli metadata eşleşmeleri.

Kullanıcı “İncele” ile karar verir. Şüpheli artist/album merge otomatik ve geri
dönüşsüz yapılmaz.

### 16.7 Ayar bilgi mimarisi

Planlanan kategoriler:

- General
- Library
- Appearance
- Playback
- Audio
- Advanced Audio
- Metadata
- Lyrics
- Integrations
- Privacy & Network
- Shortcuts
- Cache & Storage
- About

Cache ekranı album art, lyrics, waveform ve metadata cache'lerini ayrı yönetir.
`Clear cache`, library DB'yi veya kullanıcı override'larını silmez.

### 16.8 Local analysis ve öneri verisi

Düşük öncelikli background worker ileride BPM, musical key, loudness, energy,
spectral özellikler, dynamic range, waveform, ReplayGain, duration ve peak
çıkarabilir. Dinleme davranışı tamamen yerelde tutulur:

- play count,
- completed count,
- skip count,
- average completion,
- last played,
- favorite,
- manual playlist count.

Bu sinyallerden açıklanabilir affinity score üretilebilir. Sürekli ilk saniyelerde
skip edilen parça daha seyrek; sevilen ve uzun süredir duyulmayan parça daha sık
önerilebilir. Aynı artist/albümün art arda yığılması engellenebilir.

### 16.9 Planlanan test corpus'ları

Artist edge-case corpus'u:

- `Earth, Wind & Fire`, `Simon & Garfunkel`, `AC/DC`.
- `feat.`, `ft.`, `x`, `&`, `with` join ifadeleri.
- Various Artists.
- Orchestra/conductor/composer ve classical recordings.
- Remaster/live/cover/same-title varyantları.

Metadata corpus'u:

- tamamen metadata'sız ve yanlış metadata'lı dosya,
- bozuk ID3 ve farklı encoding,
- Unicode/Türkçe/Japonca/Korece,
- multi-value tags,
- embedded/multiple covers,
- synchronized lyrics ve malformed LRC.

Library ölçek corpus'u: 100, 5.000, 25.000 ve 50.000+ track. Arama, scroll,
startup ve incremental update ölçülür.

UI/performance matrisi uzun vadede Intel/AMD/NVIDIA, Wayland, 60/120/144/165/200
Hz ve 100/125/150/175/200% ölçekleri kapsar.

## 17. Performans ve güvenlik kuralları

- UI thread üzerinde tarama, fingerprint, waveform veya ağ işi yok.
- Album art lazy-load ve bounded cache.
- Büyük listelerde virtualized view.
- Gizli/minimize pencerede sürekli animasyon durmalı veya ciddi yavaşlamalı.
- Palette ve gerçek waveform cache edilir.
- Background iş önceliği playback > UI > metadata > analysis > maintenance.
- Cache temizliği library DB veya kullanıcı seçimini silmemeli.
- Kullanıcı koleksiyonunda toplu yazma öncesi backup/snapshot ve geri dönüş planı.
- Ağ provider'ları rate limit, timeout, iptal ve offline durumuna dayanıklı.

## 18. Build, test ve çalıştırma komutları

Fedora bağımlılıkları için `README.md` esas alınır.

```bash
cd /home/smurat/Belgeler/Ro-Music

cmake --preset debug
cmake --build --preset debug
ctest --preset debug --output-on-failure

cmake --preset release
cmake --build --preset release
ctest --preset release --output-on-failure

cmake --build --preset debug --target ro-music_qmllint

desktop-file-validate packaging/org.roasd.RoMusic.desktop
appstreamcli validate --no-net packaging/org.roasd.RoMusic.metainfo.xml
```

Normal çalıştırma:

```bash
build-release/bin/ro-music /path/to/track.flac
```

Tanı:

```bash
build-release/bin/ro-music \
  --diagnostics-smoke \
  --animation-mode full \
  --diagnostics-screenshot /tmp/ro-music.png \
  /path/to/track.flac
```

Gerçek PipeWire test harness:

```bash
env RO_MUSIC_TEST_AUDIO_SINK=pipewiresink build/ro-music-playback-test
```

Kurulum staging için mevcut olmayan açık bir `/tmp` yolu kullan:

```bash
DESTDIR=/tmp/ro-music-stage cmake --install build-release
```

## 19. Çalışma alanı ve araç notu

Önceki Codex çalışma alanı izin profili yanlışlıkla eski
`/home/smurat/Belgeler/ro-song` yoluna bağlı kalmıştı. Ürün yolu ise
`/home/smurat/Belgeler/Ro-Music` olarak kararlaştırıldı. Bu nedenle önceki
oturumlarda yazma sırasında proje geçici olarak `ro-song` adına taşınıp iş
bitiminde `Ro-Music` adına geri alınmıştır.

Bu bir ürün mimarisi değildir ve kodda eski adı diriltmek için gerekçe değildir.
Yeni oturum mümkünse çalışma alanını doğrudan
`/home/smurat/Belgeler/Ro-Music` kökünde açmalıdır.

Build dizinleri kaynak yolu cache'leyebilir. Dizin adı değişirse CTest yeni yolda
log yazarken izin/cached path sorunu görülebilir; gerekirse güvenli biçimde yeniden
configure edilmelidir. Kullanıcı değişikliklerini temizlemek için `git reset
--hard` veya gelişigüzel `git clean` kullanılmaz.

## 20. Bilinen açık saha kapıları

- Tek örnek ve Wayland pencere aktivasyonu regresyonu.
- İkinci GPU sınıfı.
- Gerçek 100/125/150/175/200% Plasma ölçek matrisi.
- Uzun steady-state CPU/RSS ölçümü.
- Suspend/resume.
- Oynatırken gerçek USB/Bluetooth/PipeWire aygıt kaybı ve geri bağlanma.
- Temiz RPM build ve paket runtime doğrulaması.
- Ro-ASD entegrasyonu ayrıca dondurulmuş durumdadır.

## 21. Bir sonraki oturumun ilk eylemleri

1. Gerçek yolun `/home/smurat/Belgeler/Ro-Music` olduğunu doğrula.
2. Bu belgeyi ve `AGENTS.md`yi tamamen oku.
3. `git status --short` ile kullanıcı değişikliği var mı bak; varsa koru.
4. `git log -5 --oneline` ile devir commitini gör.
5. Başıboş test süreci var mı `pgrep -a ro-music` ve gerekiyorsa
   `systemctl --user status ro-music-manual-test.service` ile denetle.
6. Güncel Debug/Release ve gerçek PipeWire P0.6 test tabanını koru.
7. Kapanmış P1 kanıtını `docs/P1-VERIFICATION.md` üzerinden koru.
8. P2 kapsamını kullanıcıyla kararlaştır; konuşmayı uygulama izni sayma.
9. P2 için seçilen ilk dilim açıkça onaylanmadan kod değişikliğine başlama.
10. Tanı/test çalışmalarının gerçek kullanıcı DB'sini açmaması ve kaynak müzik
    dosyalarına yazılmaması sınırlarını koru.

## 23. 2026-08-21 ikinci tasarım/masaüstü kabuğu dalgası

- Klasör kökleri, tarama, alt klasör hariç tutma, görünüm/hareket ayarları ve
  tek seferlik `Dosya Aç` eylemi yeni Ayarlar sayfasında toplandı.
- Sidebar yalnız Şimdi Çalıyor, Kütüphane, Çalma Listeleri ve Ayarlar ana
  rotalarını taşır. Kuyruk yalnız sağ üst araç düğmesinden açılır.
- Sidebar ve kuyruk fareyle yeniden boyutlandırılabilir; genişlikler QSettings
  içinde kalıcıdır. Sidebar tamamen kapanınca sol alt düğme veya sol ekran
  kenarından sürükleme ile geri gelir. Kuyruk kapanınca üst kuyruk düğmesiyle
  varsayılan genişliğe döner.
- Mini oynatıcıdan Now Playing'e çıkış kaynak ekranı saklar. Yalnız böyle bir
  kaynak varsa aşağı ok görünür ve kullanıcı playlist/ayar/kütüphane bağlamına
  geri döner.
- SQLite şema sürümü 3, çalma listesi için `cover_key` ve `cover_custom`
  alanlarını ekler. On iki koyu vektörel stok kapak kaynak içinde paketlenir;
  otomatik seçim tür metadata kümesine göre yapılır ve elle seçim kalıcıdır.
- Kütüphane bölüm düğmeleri ikonlu, kapsül biçimli ve görünür seçili duruma
  geçirildi. Liste/kuyruk klavye seçimi, Enter ile oynatma ve masaüstü kaydırma
  çubukları eklendi.
- Dynamic seek, kapaktan türetilen çift renkli shader, etkileşim zaman balonu ve
  nefes alan tutamaç kullanır. Faz ilerlemesi Qt `FrameAnimation` ile ekran
  karelerine senkrondur; Azaltılmış/Kapalı hareket seçenekleri korunur.
- Güncel kullanıcı doğrulama çıktısı `build-release/bin/ro-music` dosyasıdır;
  2026-08-22 geri bildirim turu sonrasında yeniden oluşturuldu.

## 24. 2026-08-22 ikinci gerçek kullanıcı geri bildirim adayı

- Çalma listesi kartlarının alt eylem satırı kart yüksekliğinin dışına taşıyordu;
  kart/cell yüksekliği ve iç ritim birlikte düzeltildi, kapak eylemi için gerçek
  görsel simgesi kullanıldı.
- Albüm, sanatçı ve tür kartları yalnız çift tıkla oynatmak yerine tek tık veya
  Enter ile ayrıntı sayfasına açılır; içerik incelenip istenen parçadan oynatılır.
- Çalma listesi ayrıntısına `Şarkı ekle` akışı eklendi. Tüm kütüphane görünür;
  arama, sanatçı ve seçilen sanatçıya ait albüm filtresi birlikte çalışır. Birden
  fazla parça tek atomik veritabanı işlemiyle eklenir, listedeki mevcut parçalar
  açıkça işaretlenir.
- Parça satırındaki çalma listesi menüsü varsayılan platform menüsünden çıkarılıp
  Ro yüzey, vurgu, hover ve klavye odağı kullanan özel popup'a taşındı.
- Mini oynatıcının düz seek slider'ı aynı yaşayan `WaveSeek` bileşeninin kompakt
  biçimine dönüştü. Ses slider'ı yalnız basılı/klavye odaklı olduğunda renkli
  eşitleyici ve tutamaç nabzı gösterir; Reduced/Off ayarları korunur.
- Ana seek shader'ının ilk görsel adayı sürekli sinüs yerine playhead arkasında
  yoğunlaşan, iki renkli, köşeli geniş tepe kümeleri üretiyordu. Sonraki gerçek
  kullanıcı geri bildirimleri bu yönü reddetti; güncel karar Bölüm 26'dadır.
- QML incelemesi sonrası sekme durumunun tek sahibi ana pencere oldu; menü tek
  paylaşılan popup'a ve sabit kayıt kimliğine geçirildi. Toplu ekleme ekranındaki
  playlist üyeliği N ayrı sorgu yerine tek SQL sorgusunda alınır.
- Debug ve Release derlemeleri, ikisinde de 13/13 CTest, `qmllint`, `git diff
  --check` ve iki yazılım-render tanı koşusu başarılıdır. Now Playing tanısında
  shader etkin ve derleme günlüğü boştur. Bölüm 26'daki son görsel tur kullanıcı
  tarafından kabul edilmiş ve P1 ürün kapısı kapanmıştır.

## 25. 2026-08-22 görsel düzeltme geri bildirimi

- Kullanıcı ilk köşeli seek adayını açıkça reddetti: çizgi One UI referansındaki
  bütünleşik renk yüzeyi yerine küçük, soluk ve kırık bir titreşim gibi
  görünüyordu. Ardından yüksekliği ve alanı büyütülen ikinci köşeli aday da
  kullanıcının son geri bildiriminde istenen animasyona yakın bulunmadı.
- Albüm, sanatçı ve türlerin küçük metin kutuları kaldırıldı. Kartın tamamı Qt
  `AbstractButton` oldu; fare tıklaması ve GridView Enter akışı aynı
  `collectionOpened` yoluna gider. Albümler plak, sanatçılar isimden kararlı
  seçilen vektörel avatar, türler ise vektörel spektrum görseli kullanır.
- `İçeriği aç`, başarılı tarama özeti ve kenar çubuğundaki Ayarlar açıklaması
  kaldırıldı. Kütüphane altında yalnız gerçek hata olduğunda hata metni kalır.
- Volume animasyonu `activeFocus` boyunca çalışmaz. Fare basılıyken veya klavye
  ile değer gerçekten değişirken etkinleşir; etkileşim bırakılınca sabit duruma
  döner.
- Kartlar ayrı Qt önizlemesinde görsel olarak kontrol edildi. Debug/Release
  derlemeleri, her ikisinde 13/13 CTest, `qmllint`, `git diff --check`, Library ve
  Now Playing tanıları başarılıdır; shader günlüğü boştur.

## 26. 2026-08-22 Samsung referanslı tamamlanan-alan yüzeyi — kabul edildi

- Kullanıcının İngilizce açıklaması ve yerel Samsung videosu görsel kaynak olarak
  kullanıldı. Önceki oynatma başı gerisindeki kısa yerel tepe yorumu reddedildi.
  Kabul edilen yüzey ilerleme çubuğunun başından oynatma başına kadar, yani
  tamamlanan bölgenin yüzde yüzünde kesintisiz uzanır.
- Alt kontur düz tabana kilitlidir ve hiçbir parça tabanın altına geçmez. Yalnız
  üst kontur 2–4 geniş, sığ, asimetrik kabarıklık oluşturur. Dört temsili siluet
  arasında yavaş geçiş yapılır; şekil sağa/sola taşınmaz, waveform veya equalizer
  gibi davranmaz.
- Ripple rengi evrensel pembe/mor/camgöbeği sabitlerinden çıkarıldı. Ana ve mini
  oynatıcı kapağın `accent` ve `complementaryAccent` palet değerlerini shader'a
  verir; iki renk sakin bir oranda karışır. Sessiz parçalarda yüzey tamamen
  kaybolmasın diye düşük bir görünürlük tabanı vardır.
- Tam hareket modunda yalnız üst kontur sakin biçimde değişir; duraklatıldığında
  faz ilerlemesi durur. Azaltılmış mod statik dolu yüzey, Kapalı mod düz çizgi
  gösterir. Oynatma başından sonraki inaktif bölüm her modda düz kalır.
- Sürükleme davranışı değiştirilmedi: hareket sırasında yalnız görsel önizleme,
  bırakmada tek `seekRequested` ve dolayısıyla tek backend seek korunur.
- Debug ve Release derlemeleri, her ikisinde 13/13 CTest, proje CMake
  `ro-music_qmllint` hedefi ve `git diff --check` başarılıdır. Gerçek kapakla
  salt-okunur tanıda shader etkin ve log boştur. Kullanıcı görsel sonucu kabul
  etmiş ve bununla birlikte P1 ürün kapısını kapatmıştır.

## 27. 2026-08-22 P2.1 karıştırma, tekrar ve kuyruk sıralama adayı

- `PlaybackController` artık kalıcı `shuffleEnabled` ve üç durumlu `repeatMode`
  özelliklerini taşır. Karıştırma mevcut/geçmiş öneki koruyup yalnız gelecek
  parçaları değiştirir; tekrar `Kapalı/Parça/Kuyruk` sözleşmesidir.
- `QueueModel::shuffleAfterCurrent` sabit çekirdekle test edilebilir fiziksel sıra
  değişimi yapar. Elle sıra değişimi ve karıştırma `orderChanged` sinyaliyle
  gapless adayını yeniler.
- Gapless URI önceden kuyruğa alınmışken kip veya sıra değiştirilirse mevcut parça
  seek güvenlik yolu üzerinden sabitlenir; eski URI'nin yeni indeks metadata'sıyla
  çalması engellenir.
- `AppSettings` karıştırma/tekrar tercihini QSettings içinde saklar. Tanı modu
  bellekte davranışı değiştirebilir fakat gerçek kullanıcı ayarına yazmaz.
- MPRIS Player adaptor'ü standardın `Shuffle` ve `LoopStatus` özelliklerini
  okunabilir/yazılabilir olarak yayımlar; gezinme yetenekleri kuyruk tekrarıyla
  birlikte güncellenir.
- Ana ve mini oynatıcı aynı beşli transport grubunu kullanır. Oynat düğmesi iki
  tarafta ikişer düğmeyle optik merkezde kalır. Kuyrukta fare/dokunma tutamağı ve
  klavye yukarı/aşağı sıralaması vardır.
- Debug ve Release derlemeleri ile her ikisinde 15/15 CTest başarılıdır;
  `qmllint` ve `git diff --check` temizdir. İzole D-Bus testinde `Shuffle` ve
  `LoopStatus` dışarıdan okunup yazılmıştır. Now Playing ve mini oynatıcı görsel
  tanıları taşma göstermemiştir.
- Gerçek Plasma turunda MPRIS servisi ve `PlaybackStatus` okunmasına rağmen
  `Metadata` isteğinin takıldığı görüldü. Kütüphane kimliği `library:42` içindeki
  `:` karakteri geçersiz D-Bus nesne yolu üretiyordu. `MprisTrackId` yardımcı
  katmanı ham kimliği kararlı SHA-256 yoluna dönüştürüyor; özel gerileme testi
  yeşildir. Yeni Release ikilisinin izole D-Bus testinde `Metadata` tam döndü ve
  `PlaybackStatus=Playing` okundu. Yeni ikiliyle gerçek Plasma medya denetleyicisi
  yeniden sınanmalıdır.
- Ürün hükmü: P2.1 otomatik kapısı yeşildir, ancak
  `docs/P2-VERIFICATION.md` gerçek kullanıcı listesi de 2026-08-22 tarihinde
  tamamlandı. MPRIS düzeltmesi sonrası KDE medya denetleyicisi parçayı doğru
  gösterdi; P2.1 ürün kapısı kapandı ve sıradaki dilim P2.2'dir.

## 28. 2026-08-22 P2.2 KDE sistem tepsisi ve bildirim adayı

- KDE Frameworks 6 `KStatusNotifierItem` ile yerel Plasma sistem tepsisi eklendi.
  Simge `Active` olarak kaydolur; araç ipucu güncel parçayı, bağlam menüsü
  göster/önceki/oynat-duraklat/sonraki/çık eylemlerini taşır. Sol tıklama pencereyi
  gösterip gizler, orta tıklama oynat/duraklat yapar.
- `KNotification` ve kurulan `org.roasd.RoMusic.notifyrc` ile yeni parça gerçekten
  çalmaya geçtiğinde başlık, sanatçı/albüm, kapak ve eylem içeren düşük öncelikli
  masaüstü bildirimi gönderilir.
- GStreamer yüklemede geçici `Loading → Stopped → Paused → Playing` dizisi
  ürettiği için bildirim bekleme durumu `Stopped` aşamasında silinmez. Oturumdan
  duraklatılmış gelen parça ise kısa zaman kapısından sonra bildirimsiz kalır.
- Tepsi Qt Widgets tabanlı KDE API'si istediği için uygulama `QApplication`
  kullanır; QML pencere düzeni ve normal kapatma davranışı değiştirilmemiştir.
- Yalıtılmış D-Bus testinde tepsi kaydı, `Active` durumu, `/MenuBar`, MPRIS ile
  çalma, araç ipucu ve `Notifications.Notify` çağrısı birlikte doğrulandı. Son
  Debug/Release, CTest ve QML denetim sonuçları `docs/P2.2-VERIFICATION.md`
  içindedir.
- Kullanıcı gerçek Plasma sonucunu güzel bulduğunu ve plandan devam edilmesini
  belirtti. `docs/P2.2-VERIFICATION.md` kabul listesi kapatıldı; P2.2 ürün kapısı
  kapalıdır. Genel kısayollar ayrı/isteğe bağlı karardır; sıradaki dilim P2.3
  çıkış aygıtı, codec ve suspend/aygıt kaybı tanısıdır.

## 29. 2026-08-22 P2.3 ses çıkışı, tanı ve güç olayı adayı

- `AudioOutputManager`, GStreamer `GstDeviceMonitor` ile PipeWire
  `Audio/Sink` düğümlerini izler. Ayarlarda her zaman güvenli sistem varsayılanı
  ve bağlı gerçek çıkışlar gösterilir; seçim kimliği/adı QSettings'te kalıcıdır.
- Seçili aygıt kaybolduğunda kayıtlı tercih silinmez. Etkin çıkış geçici olarak
  sistem varsayılanına iner; aynı `node.name` geri geldiğinde otomatik seçilir.
- Playback hattı normal modda açık `pipewiresink` kullanır ve seçili çıkışı
  `target-object` ile hedefler. Çıkış değişiminde parça/konum/çalma niyeti
  korunur.
- Ayarlar içindeki tanı kartı kaynak codec, bitrate, örnekleme ve kanal bilgisiyle
  gerçekten uzlaştırılmış PipeWire çıkış biçimini ayrı gösterir. Eksik codec veya
  GStreamer eklentisi kullanıcıya tanı hatası olarak iletilir; otomatik paket
  kurma yapılmaz.
- `PowerEventMonitor`, systemd-logind `PrepareForSleep` sinyalini oynatıcıya
  taşır. Yalnız askı öncesinde çalan parça uyanışta devam eder; önceden
  duraklatılmış parça başlamaz. Uyanışta ses çıkışı yeniden kurulur ve aygıt
  listesi gecikmeli yenilenir.
- Gerçek PipeWire turu yeni bir kilitlenme buldu: duraklatılmış pipeline'a
  doğrudan `FLUSH` seek verilmesi ana GStreamer iş parçacığı ile PipeWire ana
  döngüsünde kilit terslenmesi oluşturuyordu. Geri yükleme artık ses kapalıyken
  `PLAYING -> seek -> PAUSED` sırasıyla yapılır. Aynı senaryo düzeltme sonrası
  0,38 saniyede geçti.
- Debug/Release 16/16 CTest, iki yapılandırmada QML denetimi, desktop/AppStream,
  DESTDIR kurulum, paylaşılan kitaplık ve `git diff --check` temizdir. Gerçek
  PipeWire playback paketi 14/14 geçmiştir.
- Yeni Release uygulaması `ro-music-p23-manual.service` altında gerçek KDE
  oturumunda çalışır. `wpctl status`, Ro-Music akışını Ryzen analog stereo
  çıkışına bağlı ve duraklatılmış gösterdi.
- P2.3 teknik adayı hazırdır; ayrıntılı kanıt ve gerçek kullanıcı listesi
  `docs/P2.3-VERIFICATION.md` içindedir. Kullanıcı 2026-08-22 tarihinde her şeyin
  yerinde ve yolunda göründüğünü bildirip plandan devam edilmesini onayladı;
  fiziksel aygıt, suspend/resume, çıkış değiştirme ve codec tanı kabul listesi
  kapandı. P2.3 ürün kapısı kapalıdır; sıradaki dilim P2.4 ReplayGain/R128'dir.

## 30. 2026-08-22 P2.4 ReplayGain/R128 uygulama adayı

- Ayarlara kalıcı `Kapalı / Parça / Albüm` ses düzeyi dengeleme seçimi eklendi.
  Varsayılan kapalıdır ve tanı modu kullanıcı ayarına yazmaz.
- Etkin ses zinciri `F32LE -> rgvolume -> rglimiter -> level/spectrum` olarak
  kurulur. `pre-amp=0`, `headroom=0` ve etiketsiz dosya için
  `fallback-gain=0 dB` kullanılır; tepe sınırlayıcı yalnız güvenlik katmanıdır.
- GStreamer klasik ReplayGain ve EBU R128 etiketlerini okur; R128 aynı kapsamda
  önceliklidir. Albüm modu albüm kazancını, yoksa parça kazancını kullanır.
- Mod değişiminde parça, konum, kullanıcı ses seviyesi ve çalıyor/duraklatılmış
  niyeti korunur. Dosya veya etiket yazımı yoktur.
- Tanı kartı etiket ailesini, hedef/uygulanan dB kazancını ve limiter durumunu
  gösterir. Etiketsiz dosyada 0 dB açıkça görünür.
- Güncel Debug ve Release testleri 16/16, iki yapılandırmada QML denetimi ve
  etiket önceliği testleri geçti. Gerçek ekran kartı Release ayarlar smoke turu
  başarılıdır.
- Bu Codex kabında offscreen Qt turu arayüzden önce zaman aşımına uğradı ve
  kısıtlı süreç kullanıcı PipeWire oturumuna erişemedi. Yetki yükseltmesi platform
  kullanım sınırında reddedildi. Bu açıklar ürün hatası gibi gizlenmemiştir.
- Yeni Release ikilisi şu an doğrudan çalıştırılmıştır. Gerçek kullanıcı dinleme,
  mod geçişi, kalıcılık ve etiketsiz dosya kabul listesi
  `docs/P2.4-VERIFICATION.md` içindedir. Bu tur bitmeden P2.4 kapatılmaz ve P2.5'e
  geçilmez.
- 2026-08-24 gerçek kullanıcı PipeWire oturumunda playback paketi 16/16 geçti;
  önceki ortam kaynaklı teknik PipeWire açığı kapandı. P2.4 için yalnız öznel
  dinleme ve arayüz kullanıcı kabul listesi kalmıştı.
- Kullanıcı kontrollü ReplayGain, albüm, R128 ve etiketsiz FLAC turunda sorun
  görmediğini 2026-08-24 tarihinde bildirdi. Sekiz maddelik kullanıcı listesi
  kapandı; P2.4 ürün kapısı tamamlandı. Sıradaki çalışma P2.5 kapsam kararıdır.

## 31. 2026-08-24 KDE MPRIS seek sınırı düzeltme adayı

- Kullanıcı, Plasma medya denetleyicisindeki zaman çubuğunu çok ileri taşımanın
  aralıklı olarak sonraki parçaya geçirdiğini bildirdi. Bu KDE'ye özgü tek taraflı
  bir hata değildir: Ro-Music mutlak `SetPosition` ve göreli `Seek` komutlarını
  aynı `seekMs` sıkıştırmasına veriyor, süre dışı mutlak değer parça sonuna
  dönüştürülüp GStreamer `EOS` olayı üretebiliyordu.
- Mutlak `SetPosition` artık parça kimliğini ve `0..duration` mikrosaniye
  aralığını doğrular. Eski kimlik, negatif değer ve süreyi aşan değer yok sayılır;
  geçerli tam-son isteği 250 ms içeride tutulur.
- Göreli `Seek` ayrı sözleşmedir. İleri ofset kalan süreye eşit veya büyükse
  doğrudan `next()` çağrılır; geriye taşma sıfıra indirilir. Böylece sonucu
  GStreamer zamanlamasına bırakan belirsiz yol kaldırıldı.
- `MprisTrackIdTest` sınır politikasına eski kimlik, negatif/süre dışı mutlak
  değer, tam/sona yakın değer, göreli son taşması, başlangıcın altına taşma ve
  sıfır ofset kapsamı ekler.
- 2026-08-24 Debug ve Release derlemeleri, her ikisinde 16/16 CTest,
  iki yapılandırmada `ro-music_qmllint` ve `git diff --check` başarılıdır.
- Çalışan eski Release sürecine dokunulmadı. Kullanıcı yeni ikiliyi yeniden
  başlatıp KDE zaman çubuğunda yeniden sınadı ve 2026-08-24 tarihinde sorunun
  çözülmüş göründüğünü bildirerek MPRIS seek gerilemesini kapattı.
  `docs/P2-VERIFICATION.md` kabul maddesi tamamlandı; P2.4 ve P2.5 kapı hükmü
  değişmemiştir.

## 22. Sonraki geliştirici için net hüküm

Ro-Music oyuncak bir mockup değildir; gerçek GStreamer/PipeWire playback, TagLib,
MPRIS, GPU shader, paketleme tanımları ve otomatik testleri vardır. Fakat ürün henüz
genel dağıtıma hazır değildir.

En önemli güncel gerçek şudur: gerçek kullanıcı seek etkileşiminde aralıklı
sessizlik/stop/reddedilmiş tıklama görmüştü; P0.6 bunun istek fırtınası, gapless
durum yarışı ve gerçek PipeWire yeniden yapılandırma kilitlenmesi köklerini
kapattı. Aynı kullanıcı seek, animasyon, transport, palette ve dairesel oynat
düğmesi düzeltmelerini gerçek ekranda kabul etti. P0.6 tamamlandı. P1 yerel
kütüphanesinin iki gerçek kullanıcı turu tamamlandı; bulunan kuyruk, çalma listesi,
koleksiyon, gezinti ve seek yüzeyi eksikleri kod/test ve kullanıcı kabulü düzeyinde
kapatıldı. P1 ürün kapısı 2026-08-22 tarihinde kapandı. Bu sonuç ürünün genel
dağıtıma hazır olduğu anlamına gelmez; P2 ve sonraki saha kapıları ayrıdır.
P2.1 karıştırma, tekrar ve kuyruk sürükleme ile P2.2 sistem tepsisi/bildirimler
otomatik ve gerçek kullanıcı kapılarından geçmiştir. İsteğe bağlı genel
kısayollar ayrı karardır. P2.3 ses çıkışı ve tanı otomatik/teknik ve gerçek
kullanıcı kapılarından geçmiştir. P2.4 ReplayGain/R128
`Kapalı/Parça/Albüm` ve limiter güvenliği gerçek PipeWire 16/16 turu ve kullanıcı
dinleme kabulüyle tamamlanmıştır. P2.1–P2.4 kapıları kapalıdır. Güncel sonraki iş
P2.5 yalnız ölçeklenebilir koleksiyon modelleri, 50.000 parça kapısının korunması
ve Dolphin'dan yerel dosya/klasör sürükle-bırak kapsamındadır. Uygulama
2026-08-24 tarihinde Debug ve Release 16/16 CTest, iki QML denetimi ve gerçek
kullanıcı sürükle-bırak/koleksiyon görünümü kabulünden geçti; P2.5 ürün kapısı
kapandı. EQ/DSP, gerçek waveform, KGlobalAccel ve ağ metadata'sı dahil değildir.
KDE Connect cihazı bağlı olmadığı için gerçek cihaz kabulü kullanıcının kararıyla
P4 entegrasyonundan hemen önceye ertelendi; geçmiş sayılmayacaktır.

## 32. 2026-08-24 P2.6 bağımsız olgunlaştırma onayı

Kullanıcı Ro-ASD tarafı henüz hazır olmadığı için P4 entegrasyonuna geçmemeyi;
Ro-Music içinde sağlamlaştırma, güvenli 10 bant equalizer ve çapraz geçiş planını
yürürlüğe koymayı onayladı. Çapraz geçiş hem doğal parça sonu (`otomatik`) hem
Sonraki/Önceki veya parça seçimiyle gerçek parça değişimi (`manuel`) için ayrı
seçilebilir olacaktır.

Gerçek çapraz geçiş tek `playbin3` URI'sinde ardışık fade taklidi değildir. İki
decode kolu ortak örnekleme biçimine getirilip `audiomixer` içinde eş zamanlı
karışacak; stream-time kontrollü rampadan sonra tek ReplayGain/EQ/limiter,
level/spectrum ve PipeWire zincirine girecektir. Özellik kapalıyken kanıtlı gapless
yol değişmez. Tam davranış, geri dönüş ve kabul matrisi
`docs/P2.6-VERIFICATION.md` içindedir.

## 33. 2026-12-16/17 Fedora 45 ortamı, düzeltmeler ve Ro-ASD hazırlık kararları

Ortam: geliştirme makinesi Fedora 45 (Hyprland oturumu; Plasma kurulu değil),
Qt 6.11.2, GStreamer 1.28.9, PipeWire 1.6.12. Proje yolu artık
`/home/smurat/Documents/Ro/Ro-Music`; `build/` ve `build-release/` yeni yolla
yeniden yapılandırıldı. Eksik devel paketleri (kf6-kirigami/kdbusaddons/
kstatusnotifieritem-devel, gstreamer1(-plugins-base)-devel, taglib-devel,
sqlite-devel) kuruldu.

Düzeltmeler (ayrıntı P2.6 ve P3.1 kayıtlarında):

- Çapraz geçiş çıkış hattı PipeWire'ı kilitliyordu; çıkış sink'i `sync=false`,
  yeni `outputSinkRendersAudio` testi.
- MusicBrainz: bozuk IPv6 rotasında Qt'nin HTTP/2 isteği ~30 sn takılıyordu;
  istekler HTTP/1.1. MusicBrainz genel yük atmasında (503, `x-ratelimit-zone:
  global`) kullanıcı kararıyla en fazla 4 deneme ve Türkçe hata mesajları.

Kullanıcının 2026-12-17 Ro-ASD hazırlık kararları (P4 dondurması kullanıcı
tarafından kaldırıldı):

- İlk dağıtım sürümü `0.1.0`; `Project-Ro-ASD/Ro-Music` public depo.
- Uygulama Ro-Theme'e uymalı: renkler `Kirigami.Theme`, ölçüler `RoTokens`;
  açık/koyu şemayı izler. Şimdi Çalıyor'daki kapaktan türetilen vurgu kalır.
  Başlangıç ölçümü: Ro-Theme `ro-tema-denetim.py` qml'de 86, src'de 2 hata.
- Sistem tepsisi simgesi kalır; Plasma medya denetleyicisinde (MPRIS) görünme,
  medya tuşları ve ses tuşları Ro-ASD sanal makinesinde gerçek Plasma ile
  doğrulanacak.
- İkon sade, abartısız ve elle çizilmiş olacak.
- Sıra: commit → RPM spec/yerel RPM → Ro-Theme geçişi → tepsi gözden geçirme →
  VM'de Plasma testi → ikon → GitHub deposu ve v0.1.0 → Ro-Infrastructure,
  Ro-image-compose ve ro-asd-defaults PR'ları.
- P2.6 çapraz geçiş kullanıcı kabulü hâlâ açık; özellik varsayılan kapalı.

### 33.1 2026-12-17 Ro-ASD VM sonucu ve bildirim kararı

Ro-ASD integration-0004 kurulu diskinin örtü kopyasında (gerçek Plasma, Ro Koyu
ve Ro Açık) Ro-Style görünüm, canlı açık/koyu geçiş, kapak arka planı ve dalga,
tepsi simgesi, MPRIS medya oynatıcı, medya tuşları (oynat/duraklat, sonraki) ve
sistem ses tuşu doğrulandı. Bulunanlar düzeltildi: boşta sürekli çalışan çıkış
yönlendiricisi ve etkin pencereye giden bildirim.

Kullanıcı kararı: parça bildirimleri isteğe bağlıdır ve **varsayılan kapalı**
gelir (Ayarlar → Bildirimler). Açıkken de pencere etkinse bildirim gönderilmez.
P2.2'deki "her parça değişiminde bildirim" davranışı bu kararla değişmiştir.
