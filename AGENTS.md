# Ro-Music çalışma kuralları

Bu depoda değişiklik yapmadan önce sırasıyla `docs/CONTINUATION.md`,
`docs/PRODUCT.md`, `docs/ARCHITECTURE.md`, `docs/ROADMAP.md` ve
`docs/P0-VERIFICATION.md` dosyalarını tamamen okuyun. İlk ürün/tasarım kararının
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
- 2026-08-21 gerçek kullanıcı testindeki seek kararsızlığı P0.6 ile kapandı ve
  kullanıcı görsel/etkileşim düzeltmelerini kabul etti. P1 uygulaması otomatik
  test düzeyinde tamamlandı; `docs/P1-VERIFICATION.md` içindeki gerçek kullanıcı
  kabul turu bitmeden P1 ürün kapısını kapatmayın veya P2'ye geçmeyin.
- Full/Reduced/Off animasyonları davranış olarak ayrılmalı; transport optik
  merkezi ve palette uyumu gerçek ekran görüntüsü/kullanıcı kontrolüyle
  doğrulanmalıdır.
- Kullanıcıya ait, ilgisiz çalışma ağacı değişikliklerini koruyun.
