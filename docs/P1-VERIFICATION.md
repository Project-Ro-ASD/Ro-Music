# P1 yerel kütüphane doğrulama kaydı

Tarih: 2026-08-22
Ortam: Fedora 44 x86_64, Qt 6.11.1, SQLite WAL, TagLib, GStreamer

## Durum

P1 tamamlandı ve ürün kapısı 2026-08-22 tarihinde kapatıldı. İlk gerçek
Plasma/Wayland kullanıcı turunda bulunan kuyruk, çalma listesi, koleksiyon,
gezinti ve oynatıcı yüzeyi açıkları düzeltildi. Kullanıcı diğer P1 maddelerinin
tamam olduğunu, son açık maddenin seek animasyonu olduğunu bildirdi; Samsung
referansına göre tamamlanan alanın tamamına yayılan yeni dolu yüzeyi kabul ederek
ikinci gerçek kullanıcı turunu ve P1 kapanışını açıkça onayladı.

Bu kapanış P2 kapsamını konuşma yetkisidir; P2 uygulamasına başlama onayı değildir.

## Uygulanan kapsam

- Şema sürümü 3, atomik migration, WAL ve yabancı anahtar denetimli SQLite.
- Normal çalışmada XDG uygulama verisi; tanı modunda gerçek kullanıcı DB'sine
  dokunmama.
- XDG Music varsayılanı, birden çok kök, kök etkinleştirme ve hariç tutma.
- Worker thread üzerinde recursive ve artımlı tarama; Linux'ta Qt'nin inotify
  backend'i, 750 ms debounce ve 60 saniyelik uzlaştırma.
- Kaybolan dosyayı silmek yerine unavailable işaretleyerek favori/istatistik/
  çalma listesi geçmişini koruma.
- Recording/file, album artist/track artists, çoklu sanatçı ve çoklu tür ayrımı.
- Şarkı, albüm, sanatçı, tür, favori ve çalma listesi görünümleri; arama ve
  başlık/recent/most-played sıralama.
- Favori, play count, last played, çalma listesi oluşturma/silme/çalma.
- Çalma listesi ayrıntı ekranı; seçili parçadan oynatma, baştan oynatma, listeyi
  karıştırma, favoriye alma ve listeden kaldırma.
- Seçili parçayla liste oluştururken parçayı yeni listeye doğrudan ekleme; aynı
  parçayı tekrar eklemeden önce kullanıcı onayı isteme.
- Kalıcı kuyruk; kaldırma, temizleme, sıralama, çalma listesi olarak kaydetme;
  current index/position/volume değerlerini duraklatılmış halde geri yükleme.
- Kuyruk temizlemenin mevcut ve geçmiş parçaları koruyup yalnız mevcut parçadan
  sonraki kayıtları kaldırması.
- Cover Theatre yönü: Now Playing ile kütüphane arasında sürekli oynatma,
  kütüphane/listeler üzerinde alt mini oynatıcı ve yukarı okla Now Playing'e dönüş.
- Ayrı görsel kalite (`Sahne/Dengeli/Hafif`) ve hareket
  (`Tam/Azaltılmış/Kapalı`) denetimleri. Hafif mod pahalı kapak blur katmanını
  oluşturmaz; hareket kapalı mod dekoratif geçişleri sıfırlar. Seçimler QSettings
  (platformdan bağımsız uygulama ayarı) ile kalıcıdır; tanı modu kullanıcı
  ayarlarına dokunmaz.
- Müzik dosyaları salt okunurdur; uygulama etiket veya ses içeriği yazmaz.

## Otomatik kanıt

- Debug tam test paketi: 13/13 başarılı.
- P1 odaklı veri tabanı/repository/scanner/controller/scale/playback/metadata/UI
  paketi: 9/9 başarılı.
- `qmllint`: uyarısız.
- Gerçek FLAC üzerinde kuyruk restore testi; 5 saniyeye seek, duraklatılmış durum
  ve ses düzeyi korunuyor.
- Unicode Türkçe/Japonca metadata, çoklu sanatçı, ayrı album artist ve çoklu tür
  testi başarılı.
- Bozuk medya güvenle sıfır süre/fallback metadata ile işleniyor; tarama devam
  ediyor.
- v1→v3 yükseltmesi kayıt kaybetmiyor; kasıtlı başarısız migration tamamen geri
  alınıyor; eksik ve daha yeni şema güvenle reddediliyor; temiz DB sıfırdan
  kuruluyor.

Yerel Debug ölçek ölçümü:

| Kayıt | Tam repository sorgusu |
|---:|---:|
| 100 | 0 ms |
| 5.000 | 20 ms |
| 25.000 | 95 ms |
| 50.000 | 183 ms |

- 50.000 kayıtta arama: 39 ms.
- 50.000 kaydı `LibraryModel` içine yükleme: 186 ms.
- Tek kayıt artımlı güncelleme: ölçüm çözünürlüğünde 0 ms.

Bu sayılar yalnız bu makinedeki yerel baz çizgidir; başka donanım için performans
garantisi değildir.

## İlk gerçek kullanıcı turunda alınan geri bildirim

- Kuyruğu temizleme çalan parçayı değil, yalnız sonrasını kaldırmalı.
- `Hariç tut` ifadesinin anlamı açık değildi. Arayüzde eylem
  `Alt klasörü tarama…` olarak değiştirildi ve açıklayıcı yardım metni eklendi.
- Yeni çalma listesi balonundaki metin alanı dışarı taşıyordu.
- Seçili parçadan oluşturulan yeni liste parçayı içermiyordu.
- Aynı parçayı yeniden ekleme öncesinde uyarı yoktu.
- Çalma listesi kartı ayrıntıya açılmıyor; içerik, oynatma, karıştırma, favori ve
  kaldırma işlemleri bulunmuyordu.
- Kütüphane ve liste incelerken oynatma kontrolleri görünür kalmalı; alt mini
  oynatıcıdaki yukarı ok Now Playing ekranına dönmeli.

Bu maddelerin tamamı kod ve otomatik test düzeyinde ele alındı. Kullanıcı,
bunların dışındaki önceki geri bildirim maddelerinde hata yaşamadığını bildirdi.

## İkinci gerçek kullanıcı kabul listesi — tamamlandı

Kullanıcı 2026-08-22 tarihinde, son seek yüzeyi düzeltmesiyle birlikte aşağıdaki
listenin bütününü kabul etti:

- [x] İlk açılış ve varsayılan Music klasörü.
- [x] İkinci klasör ekleme, kökü kapatma/açma ve `Alt klasörü tarama…` eyleminin
      açıklığı/doğru çalışması.
- [x] İlk tarama sırasında arayüzün akıcı kalması ve parçaların görünmesi.
- [x] Yeni/değişmiş/silinmiş dosyanın artımlı taramada doğru uzlaştırılması.
- [x] Şarkı/albüm/sanatçı/tür/favori/listeler görünümleri ve Unicode arama.
- [x] Başlık, son çalınan ve en çok çalınan sıralamaları.
- [x] Bir parçadan yeni liste oluşturunca parçanın doğrudan o listede görünmesi.
- [x] Aynı parçayı aynı listeye yeniden ekleyince uyarı; Hayır ile değişmeme,
      Evet ile ikinci kopyanın eklenmesi.
- [x] Çalma listesi kartını açma; içerik listesi, parçadan oynatma, baştan oynatma,
      karıştırma, favori ve listeden kaldırma.
- [x] Yeni listenin tür bilgisine göre otomatik vektörel kapak alması; kapak
      seçicisinden değiştirilen kapağın yeniden açılışta korunması.
- [x] Kuyruktan kaldırma ve sıralama; temizlemede çalan parçanın korunup yalnız
      sonrakilerin silinmesi; listeye kaydetme.
- [x] Kütüphane ve çalma listesi ayrıntısında mini oynatıcıyla play/pause,
      previous/next, seek, volume ve kuyruk; yukarı okla Now Playing'e dönüş.
- [x] `Sahne`, `Dengeli`, `Hafif` görsel modları ile `Tam`, `Azaltılmış`,
      `Hareket kapalı` seçeneklerinin görünür ve davranışsal ayrımı; uygulama
      yeniden açılınca seçimin korunması.
- [x] Ayarlar sayfasında klasör ekleme/etkinleştirme/hariç tutma, yeniden tarama
      ve tek seferlik dosya açma işlemlerinin çalışması; Kütüphane sayfasında
      klasör satırlarının artık alan kaplamaması.
- [x] Sol kenar çubuğunu sağ kenarından boyutlandırma, tamamen kapatma, sol alt
      düğme ve ekranın en solundan sağa sürükleme ile geri getirme.
- [x] Kuyruğu sol kenarından boyutlandırma, tamamen kapatma ve sağ üst kuyruk
      düğmesiyle varsayılan genişlikte geri açma.
- [x] Ayarlar veya playlist ekranındaki mini oynatıcıdan yukarı çıkınca Now
      Playing'de aşağı okun görünmesi ve doğru ekrana dönmesi; uygulama doğrudan
      Now Playing ile açıldığında aşağı okun görünmemesi.
- [x] Tam/Azaltılmış/Kapalı hareket modlarında yeni renkli seek dalgası, büyüyen
      tutamaç ve zaman balonunun beklenen ayrımı; düşük güçlü modda takılma olmaması.
- [x] Çalma listesi oluşturma penceresinin minimum pencere ve %200 ölçekte
      taşmaması.
- [x] Uygulamayı kapatıp açınca kuyruk/current track/konum/volume restore;
      otomatik çalmadan duraklatılmış halde bekleme.
- [x] Bozuk veya desteklenmeyen dosyada görünür hata ve uygulamanın çalışmaya
      devam etmesi.
- [x] Kaynak müzik dosyasının mtime/etiket/içeriğinin değişmemesi.

## 2026-08-22 yeni geri bildirim turu — tamamlandı

Kullanıcı, önceki maddelerin genel olarak yerine oturduğunu; fakat playlist kart
eylemlerinde taşma/simge, koleksiyonların ayrıntıya açılamaması, playlist içinden
toplu şarkı eklenememesi, temadan kopuk ekleme menüsü ve iki oynatıcıdaki cansız
seek/volume yüzeylerini bildirdi. Kod adayı şu davranışları ekler:

- Playlist kartı eylemleri kart sınırları içinde ve tutarlı vektörel simgelerle.
- Albüm/sanatçı/tür için içerik ayrıntısı ve seçili parçadan oynatma.
- Playlist içinden tüm parçaları gösteren; arama, sanatçı ve sanatçı-albüm
  filtreli, çoklu seçimli `Şarkı ekle` sayfası.
- Toplu ekleme için tek transaction (atomik veritabanı işlemi); hata olursa yarım
  ekleme bırakmama.
- Ro temalı özel playlist popup'ı.
- Mini oynatıcıda kompakt yaşayan seek; etkileşimde canlanan ayrı volume slider.
- Ana ekranda tamamlanan alanın başından oynatma başına kadar uzanan, altı düz
  tabana kilitli ve yalnız üst konturu sakin biçimde değişen renkli dolu yüzey.

Otomatik aday kanıtı: Debug ve Release derlemeleri başarılı; ikisinde de CTest
13/13, `qmllint` uyarısız ve `git diff --check` temiz. Kütüphane ile Now Playing
yazılım-render tanıları `status: ok`; Now Playing'de shader etkin, shader günlüğü
boş ve 19 örnek karenin p95 süresi yaklaşık 16,45 ms.

Yeni manuel kabul maddeleri:

- [x] 940 px minimum pencere ve %200 ölçekte playlist kartlarının hiçbir eylemi
      komşu karta/satıra taşmıyor; aç/kapak/sil simgeleri anlamlı.
- [x] Albüm ve sanatçı kartı tek tık/Enter ile açılıyor; tüm parçalar ve albüm
      bilgisi görünüyor; çift tık veya oynat düğmesi doğru parçadan başlıyor.
- [x] Playlist ayrıntısındaki `Şarkı ekle` önce tüm parçaları gösteriyor; arama,
      sanatçı ve o sanatçıya ait albüm filtreleri doğru sonuç üretiyor.
- [x] Birden fazla parça seçilip tek seferde ekleniyor; mevcut parçalar
      `Zaten listede` olarak pasif ve ekleme sonrası liste hemen yenileniyor.
- [x] Şarkı satırındaki playlist menüsü koyu Ro yüzeyi, hover/odak ve kaydırma
      davranışıyla doğru yerde açılıyor; ekran dışına taşmıyor.
- [x] Mini oynatıcı seek çizgisi sesle yaşayan renkli izi gösteriyor; sürükleme
      yine bırakmada tek seek gönderiyor.
- [x] Mini/ana ses slider'ı yalnız seçili/basılı/klavye odaklıyken canlanıyor;
      Tam/Azaltılmış/Kapalı hareket ayrımı korunuyor.
- [x] Ana WaveSeek yüzeyi tamamlanan alanın tamamında tabana bağlı; üst konturda
      2–4 geniş ve sığ kabarıklık var; gerçek GPU'da takılma veya shader hatası yok.

### Görsel düzeltme turu

- [x] Seek yüzeyi zikzak, waveform veya equalizer gibi görünmüyor; dolu yüzey
      çizginin ayrı bir grafik üst katmanı değil, doğal devamı gibi görünüyor.
- [x] Dolu yüzey ve oynatma başı renkleri kapak değişince kapak paletine uyuyor;
      bütün parçalarda sabit pembe/mor/camgöbeği görünüm oluşmuyor.
- [x] Oynatma sırasında üst kontur sakin biçimde değişiyor; duraklatınca
      donuyor, Azaltılmış modda statik kalıyor, Kapalı modda düz çizgiye dönüyor.
- [x] Albüm kartının tamamına tıklamak ayrıntıyı açıyor; ayrıca Enter ile aynı
      sayfa açılıyor ve plak görseli doğru görünüyor.
- [x] Sanatçı kartları birbirinden farklı vektörel avatarlarla, tür kartları
      spektrum görselleriyle açılıyor; hiçbirinde `İçeriği aç` yazısı yok.
- [x] Kütüphane tarama özeti ve kenar çubuğu açıklama metni normal kullanımda
      görünmüyor; gerçek hata oluşursa hata bilgisi hâlâ gösteriliyor.
- [x] Ses çubuğu yalnız basılı sürükleme veya klavye ayarı sırasında canlanıyor;
      fare/tuş bırakıldığında animasyon tamamen durup sabit kalıyor.

## P1 kapanış hükmü

- Debug ve Release derlemeleri başarılıdır.
- Her iki yapılandırmada CTest 13/13 başarılıdır; `qmllint` ve `git diff --check`
  temizdir.
- Full mod hareketli dolu yüzeyi, Reduced mod statik yüzeyi, Off mod düz çizgiyi
  gösterir; shader günlüğü boştur.
- Kullanıcı ikinci gerçek turu ve P1 kapanışını 2026-08-22 tarihinde kabul etti.
- Genel dağıtım, çoklu donanım, suspend/resume ve gerçek aygıt kaybı P1 kapanışını
  geri açmaz; bunlar P2 ve sonraki ayrı saha kapılarıdır.

## Açık ama P1 dışı sınırlar

- Genel kuyruk shuffle/repeat, drag-and-drop queue reorder ve global medya
  kısayolları P2. Kullanıcının açık isteği nedeniyle yalnız çalma listesi
  ayrıntısındaki `Karıştır` P1 düzeltme turuna çekildi.
- Fingerprint, MusicBrainz ve çevrimiçi metadata P3.
- Çok büyük kütüphanelerde gizli Library bölümlerini `Loader` ile geç oluşturmak
  ve filtreli toplu-ekleme listesini `QSortFilterProxyModel` (C++ tarafında
  süzülen liste modeli) üzerine taşımak P2 performans borcudur. Mevcut turdaki
  şarkı başına SQL sorgusu kaldırılmıştır.
- Klasör görünümü P1'de tercih maddesiydi; zorunlu kabul kapısına alınmadı.
- Genel dağıtım, çoklu donanım ve gerçek aygıt kaybı kapıları ayrıca açıktır.
