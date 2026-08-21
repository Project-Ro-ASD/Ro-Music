# P1 yerel kütüphane doğrulama kaydı

Tarih: 2026-08-21
Ortam: Fedora 44 x86_64, Qt 6.11.1, SQLite WAL, TagLib, GStreamer

## Durum

P1 uygulaması ve otomatik kabul kapısı tamamlandı. Gerçek Plasma/Wayland kullanıcı
kabul turu bekleniyor. Bu tur tamamlanmadan P1 ürün kapısı kapatılmış sayılmaz ve
P2'ye geçilmez.

## Uygulanan kapsam

- Şema sürümü 2, atomik migration, WAL ve yabancı anahtar denetimli SQLite.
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
- Kalıcı kuyruk; kaldırma, temizleme, sıralama, çalma listesi olarak kaydetme;
  current index/position/volume değerlerini duraklatılmış halde geri yükleme.
- Müzik dosyaları salt okunurdur; uygulama etiket veya ses içeriği yazmaz.

## Otomatik kanıt

- Debug tam test paketi: 13/13 başarılı.
- P1 odaklı veri tabanı/repository/scanner/controller/scale/playback/metadata/UI
  paketi: 9/9 başarılı.
- `qmllint-qt6`: uyarısız.
- Gerçek FLAC üzerinde kuyruk restore testi; 5 saniyeye seek, duraklatılmış durum
  ve ses düzeyi korunuyor.
- Unicode Türkçe/Japonca metadata, çoklu sanatçı, ayrı album artist ve çoklu tür
  testi başarılı.
- Bozuk medya güvenle sıfır süre/fallback metadata ile işleniyor; tarama devam
  ediyor.
- v1→v2 yükseltmesi kayıt kaybetmiyor; kasıtlı başarısız migration tamamen geri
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

## Gerçek kullanıcı kabul listesi

Sonuçlar kullanıcıyla birlikte işaretlenecek:

- [ ] İlk açılış ve varsayılan Music klasörü.
- [ ] İkinci klasör ekleme, kökü kapatma/açma ve alt klasörü hariç tutma.
- [ ] İlk tarama sırasında arayüzün akıcı kalması ve parçaların görünmesi.
- [ ] Yeni/değişmiş/silinmiş dosyanın artımlı taramada doğru uzlaştırılması.
- [ ] Şarkı/albüm/sanatçı/tür/favori/listeler görünümleri ve Unicode arama.
- [ ] Başlık, son çalınan ve en çok çalınan sıralamaları.
- [ ] Favori ve çalma listesi oluşturma/ekleme/silme/çalma.
- [ ] Kuyruktan kaldırma, temizleme, yukarı/aşağı sıralama ve listeye kaydetme.
- [ ] Uygulamayı kapatıp açınca kuyruk/current track/konum/volume restore;
      otomatik çalmadan duraklatılmış halde bekleme.
- [ ] Bozuk veya desteklenmeyen dosyada görünür hata ve uygulamanın çalışmaya
      devam etmesi.
- [ ] Kaynak müzik dosyasının mtime/etiket/içeriğinin değişmemesi.

## Açık ama P1 dışı sınırlar

- Shuffle/repeat, drag-and-drop queue reorder ve global medya kısayolları P2.
- Fingerprint, MusicBrainz ve çevrimiçi metadata P3.
- Klasör görünümü P1'de tercih maddesiydi; zorunlu kabul kapısına alınmadı.
- Genel dağıtım, çoklu donanım ve gerçek aygıt kaybı kapıları ayrıca açıktır.
