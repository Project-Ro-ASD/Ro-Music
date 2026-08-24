# P2 KDE ve ses ürünleştirme doğrulama kaydı

Tarih: 2026-08-22
Ortam: Fedora 44 x86_64, Qt 6.11.1, KDE Frameworks 6, GStreamer

## Durum

P2.1 karıştırma, tekrar ve kuyruk sıralama dilimi tamamlandı. Otomatik kapı ve
gerçek Fedora 44 Plasma/Wayland kullanıcı kabulü 2026-08-22 tarihinde geçti.
P2.1 ve P2.2 ürün kapıları kapalıdır. Sistem tepsisi ile bildirimlerin gerçek
Plasma kullanıcı kabulü `docs/P2.2-VERIFICATION.md` içinde kayıtlıdır. P2.3 ses
çıkışı ve tanı dilimi de gerçek kullanıcı kabulüyle kapanmıştır. P2.4
ReplayGain/R128 gerçek PipeWire teknik turu 16/16 ve kontrollü kullanıcı dinleme
listesiyle 2026-08-24 tarihinde tamamlandı. P2.1–P2.4 ürün kapıları kapalıdır;
sıradaki iş P2.5 kapsamını netleştirmektir.

2026-08-22 gerçek kullanıcı turunda Plasma medya denetleyicisinin Ro-Music'i
"bir şey çalmıyor" olarak gösterdiği saptandı. Servis ve `PlaybackStatus`
okunabilirken `Metadata` isteği zaman aşımına uğruyordu. Kök neden,
`library:42` biçimindeki kayıt kimliğinin iki nokta üst üste karakteriyle doğrudan
D-Bus nesne yoluna eklenmesiydi. MPRIS parça kimliği artık sabit SHA-256 özetiyle
geçerli nesne yoluna çevriliyor. Otomatik gerileme testi ve yeni Release ikilisiyle
gerçek Plasma yeniden başlatma kontrolü geçti; KDE medya denetleyicisi parçayı ve
çalma durumunu doğru gösterdi.

## 2026-08-24 KDE medya denetleyicisi seek sınırı düzeltme adayı

Gerçek kullanıcı turunda Plasma medya denetleyicisindeki zaman çubuğu çok ileri
sürüklendiğinde bazı denemelerde beklenmedik biçimde sonraki parçaya geçildiği
bildirildi. Kök neden MPRIS'in iki farklı komutunun aynı genel `seekMs` yoluna
bağlanmasıydı: mutlak `SetPosition` süreyi aşsa bile oynatıcı hedefi parça sonuna
sıkıştırıyor, GStreamer da bunu `EOS` (parça sonu olayı) olarak yorumlayabiliyordu.

- Mutlak `SetPosition`, eski parça kimliği, negatif konum veya parça süresini
  aşan konum taşıyorsa artık MPRIS sözleşmesine uygun biçimde yok sayılır.
- Geçerli mutlak istek parça sonuna denk gelirse ani `EOS` yarışını önlemek için
  hedef son 250 ms'nin başında tutulur.
- Göreli `Seek` ayrı değerlendirilir. İleri ofset kalan süreye eşit veya büyükse
  rastlantısal `EOS` beklenmez; doğrudan standardın `Next` davranışı uygulanır.
- Kararlar `MprisService.h` içinde saf/test edilebilir bir sınır politikasıdır;
  `MprisTrackIdTest` eski parça kimliği, negatif/süre dışı konum, güvenli son
  nokta, göreli son taşması ve başlangıcın altına taşmayı kapsar.
- 2026-08-24 Debug ve Release derlemeleri, her ikisinde 16/16 CTest,
  iki yapılandırmada `ro-music_qmllint` ve `git diff --check` başarılıdır.
- Çalışan eski Release süreci MPRIS adını tuttuğu için yeni ikiliyi aynı gerçek
  oturumda otomatik sınamak mevcut uygulamayı zorla kapatmadan mümkün olmadı.
  Nihai Plasma kabulü yeni ikili yeniden başlatıldıktan sonra kullanıcıyla
  yapılacaktır.

### MPRIS seek gerilemesi gerçek kullanıcı kabulü

- [x] Yeni ikili yeniden başlatıldıktan sonra Plasma zaman çubuğunu normal,
      parça sonuna çok yakın ve sınırı aşacak biçimde art arda sürüklemek yanlış
      parçaya geçirmiyor; geçerli konum ve çalma durumu korunuyor. Kullanıcı
      2026-08-24 tarihinde sorunun çözülmüş göründüğünü bildirerek bu gerilemeyi
      kapattı.

## P2.1 davranış sözleşmesi

- Karıştırma açıldığında çalan parça ve geçmiş yerinde kalır; yalnız mevcut
  parçadan sonraki bölüm karıştırılır.
- Karıştırmayı kapatmak önceki sırayı yapay biçimde geri kurmaz; mevcut kuyruk
  sırası korunur.
- Tekrar kipleri `Kapalı`, `Parça` ve `Kuyruk` olarak üç durumdur.
- `Parça` otomatik parça sonunda aynı kaydı yeniden başlatır; kullanıcının
  `Sonraki` komutunu kilitlemez.
- `Kuyruk` son parçadan sonra ilk parçaya, ilk parçanın başında `Önceki` ile son
  parçaya sarar.
- Karıştırma ve tekrar tercihleri QSettings içinde kalıcıdır. Tanı modu gerçek
  kullanıcı ayarına yazmaz.
- Ana ve mini oynatıcı aynı beşli kontrol sırasını kullanır:
  `Karıştır / Önceki / Oynat-Duraklat / Sonraki / Tekrar`.
- Kuyruk satırı tutamakla sürüklenebilir. Tutamak klavye odağındayken yukarı/aşağı
  oklar da aynı sıralama işlemini yapar; eski yukarı taşı düğmesi korunur.
- GStreamer bir sonraki URI'yi gapless geçiş için önceden hazırlamışsa sıra veya
  kip değişmeden önce mevcut parça güvenle yeniden sabitlenir; ses URI'si ile
  kuyruk indeksi ayrışmaz.
- MPRIS `Shuffle` ve `LoopStatus` özellikleri okunabilir/yazılabilir; dış KDE
  denetleyicileri uygulamayla aynı durumu görür.
- MPRIS `mpris:trackid`, kütüphane kimliğindeki noktalama işaretlerini ham olarak
  nesne yoluna taşımaz; geçerli ve aynı parça için kararlı bir D-Bus yolu üretir.

## Otomatik kanıt

- Debug derlemesi: başarılı.
- Release derlemesi: başarılı.
- Debug CTest: 16/16 başarılı.
- Release CTest: 16/16 başarılı.
- `ro-music_qmllint`: uyarısız.
- `git diff --check`: temiz.
- Kuyruk testi sabit çekirdekle geçmiş/çalan öneki koruyup yalnız gelecek kümesini
  karıştırdığını doğrular.
- Playback testi üç tekrar kipini, kuyruk sarımını ve gerçek kısa FLAC üzerinde
  parça tekrarını doğrular.
- Ayar testi kalıcı modların geri yüklendiğini ve tanı modunun ayara yazmadığını
  doğrular.
- İzole D-Bus testinde MPRIS başlangıcı `Shuffle=false`, `LoopStatus=None`;
  dışarıdan yazma sonrası `Shuffle=true`, `LoopStatus=Track` olarak okundu.
- MPRIS parça kimliği gerileme testi `library:42` girdisinin geçerli, kararlı ve
  farklı parçalarda ayrışan D-Bus nesne yoluna dönüştüğünü doğruladı.
- Yeni Release ikilisi izole D-Bus oturumunda geçici FLAC ile çalıştırıldı;
  `Metadata` başlık, sanatçı, süre, URL ve geçerli `mpris:trackid` döndürürken
  `PlaybackStatus=Playing` olarak okundu.
- Now Playing ve kütüphane/mini oynatıcı tanıları `status: ok`; beşli transport
  grubunun merkez sapması `0 px`, oynat düğmesi dairesel ve shader günlüğü boştur.

## Gerçek kullanıcı kabul listesi

- [x] Ana ve mini oynatıcıdaki karıştırma/tekrar simgeleri doğru, anlaşılır ve
      oynat düğmesinin iki yanında dengeli görünüyor.
- [x] Karıştırma açıldığında çalan parça ile geçmiş değişmiyor; yalnız sonraki
      parçaların sırası değişiyor.
- [x] Karıştırmayı kapatınca kuyruk ani biçimde eski sıraya dönmüyor.
- [x] `Parça` tekrarı parça sonunda aynı parçayı yeniden başlatıyor; elle
      `Sonraki` komutu yine sonraki parçaya geçiyor.
- [x] `Kuyruk` tekrarı son parçadan ilk parçaya ve uygun durumda ilk parçadan
      `Önceki` ile son parçaya sarıyor.
- [x] Uygulama kapatılıp açıldığında karıştırma/tekrar seçimi ve güncel kuyruk
      sırası korunuyor.
- [x] Kuyruk tutamağıyla yukarı/aşağı sürükleme doğru hedefe bırakıyor; çalan
      parçanın kimliği ve oynatma konumu bozulmuyor.
- [x] Tutamak klavye odağındayken yukarı/aşağı oklarla sıralama yapılabiliyor.
- [x] Parça sonuna çok yakınken karıştırma/tekrar/sıralama yapmak yanlış ses,
      yanlış kapak veya sessizlik üretmiyor.
- [x] Plasma medya denetleyicisi karıştırma ve tekrar durumlarını doğru okuyup
      değiştirebiliyor.
- [x] Minimum pencere ve %200 ölçekte ana/mini kontroller taşmıyor.

## P2.1 sonrası P2 durumu

- P2.2: sistem tepsisi ve bildirimler gerçek Plasma kabulüyle tamamlandı. Genel
  kısayollar isteğe bağlı ayrı karardır.
- P2.3: çıkış aygıtı, codec tanısı, suspend/resume ve aygıt kaybı/geri bağlanma
  gerçek kullanıcı kabulüyle tamamlandı.
- P2.4: ReplayGain/R128 `Kapalı/Parça/Albüm` ve limiter güvenliği gerçek PipeWire
  ve kullanıcı kabulüyle tamamlandı.
- P2.5: ölçeklenebilir koleksiyon modeli ve Dolphin sürükle-bırak Debug/Release
  16/16 test, QML denetimi ve gerçek kullanıcı kabulüyle tamamlandı. EQ/DSP ve
  gerçek waveform ancak ayrıca gerekçelendirilirse.

## P2.5 onaylanan kapsam ve ertelenen fiziksel kapı

Kullanıcı 2026-08-24 tarihinde P3'e hızla ilerlemek istediğini belirterek P2.5'i
şu dar kapsamla onayladı:

- albüm/sanatçı/tür koleksiyonlarını yinelenen `QVariantList` verisinden özel,
  ölçeklenebilir Qt modellerine taşımak;
- 50.000 parça yükleme/arama ve artımlı güncelleme kapılarını korumak;
- Dolphin'dan yerel ses dosyası ve klasör sürükleyip bırakmayı tamamlamak;
- EQ/DSP, gerçek waveform, KGlobalAccel ve çevrimiçi metadata'yı kapsam dışında
  tutmak.

KDE Connect kurulu ve eşleştirme imkânı vardır fakat cihaz şu anda bağlı değildir.
Kullanıcı gerçek KDE Connect medya kontrolünü P4/Ro-ASD entegrasyonundan hemen
önceye ertelemiştir. Bu test geçmiş sayılmaz; `docs/P2.5-VERIFICATION.md` ve
devam belgesinde açık erteleme olarak korunur.
