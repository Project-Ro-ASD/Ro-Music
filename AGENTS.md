# Ro-Music çalışma kuralları

Bu depoda değişiklik yapmadan önce sırasıyla `docs/CONTINUATION.md`,
`docs/PRODUCT.md`, `docs/ARCHITECTURE.md`, `docs/ROADMAP.md`,
`docs/P0-VERIFICATION.md`, `docs/P1-VERIFICATION.md` ve
`docs/P2-VERIFICATION.md`, `docs/P2.2-VERIFICATION.md` ve
`docs/P2.3-VERIFICATION.md` ve `docs/P2.4-VERIFICATION.md` dosyalarını tamamen
okuyun. İlk ürün/tasarım kararının
ham kaydı gerektiğinde `local-references/webchatgpt.txt` içindedir; bu dizini
izlemeyin veya paketlemeyin.

- Ürün kimliklerini değiştirmeyin: `Ro-Music`, `ro-music`,
  `org.roasd.RoMusic`, `org.mpris.MediaPlayer2.RoMusic`.
- Yerel müzik dosyaları kullanıcıya aittir. Açık bir güvenlik kapısı ve geri alma
  tasarımı tamamlanmadan dosya etiketlerine veya ses içeriğine yazmayın.
- `local-references/` içindeki görseller yalnız tasarım referansıdır; izlemeyin,
  paketlemeyin ve dağıtmayın.
- Ro-Music bağımsız inkübasyondadır. Project-Ro-ASD compose, kurulum veya sürüm
  depolarında açık onay olmadan değişiklik yapmayın.
- Bir özelliği tamamlandı saymadan önce ilgili otomatik testleri, QML denetimini
  ve gerekiyorsa gerçek Plasma/PipeWire doğrulamasını çalıştırın.
- 2026-08-21 gerçek kullanıcı testindeki seek kararsızlığı P0.6 ile kapandı.
  P1 yerel kütüphane ve görsel/etkileşim düzeltmeleri 2026-08-22 ikinci gerçek
  kullanıcı kabulüyle tamamlandı; P1 ürün kapısı kapalıdır. Güncel P2 kapıları ve
  uygulama yetkisi aşağıdaki maddede tanımlıdır.
- P2.1 karıştırma/tekrar/kuyruk sürükleme, P2.2 KDE sistem tepsisi/bildirimler,
  P2.3 ses çıkışı/tanı ve P2.4 ReplayGain/R128 gerçek kullanıcı kabulüyle
  tamamlandı. P2.5 büyük-kütüphane model temizliği ve Dolphin sürükle/bırak da
  otomatik ve gerçek kullanıcı kabulüyle 2026-08-24 tarihinde tamamlandı;
  P2.1–P2.5 ürün kapıları kapalıdır. P3 planı konuşulabilir ancak ağ/metadata
  uygulamasına açık kullanıcı onayı olmadan başlamayın. KDE Connect gerçek cihaz
  kabulü kullanıcının kararıyla P4 öncesine ertelenmiştir; doğrulanmış gibi
  işaretlemeyin.
- Full/Reduced/Off animasyonları davranış olarak ayrılmalı; transport optik
  merkezi ve palette uyumu gerçek ekran görüntüsü/kullanıcı kontrolüyle
  doğrulanmalıdır.
- Kullanıcıya ait, ilgisiz çalışma ağacı değişikliklerini koruyun.
