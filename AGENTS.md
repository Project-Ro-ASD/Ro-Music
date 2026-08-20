# Ro-Music çalışma kuralları

Bu depoda değişiklik yapmadan önce `docs/PRODUCT.md`, `docs/ARCHITECTURE.md` ve
`docs/ROADMAP.md` dosyalarını okuyun.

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
- Kullanıcıya ait, ilgisiz çalışma ağacı değişikliklerini koruyun.
