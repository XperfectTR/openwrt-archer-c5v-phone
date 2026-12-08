# TP-Link Archer C5v OpenWrt

Mevcut portun derleme ve ilk açılış çalışma alanı. Hedef `econet/en751221/tplink_archer-c5v`. Archer C5 ailesinin diğer kartları farklı profiller kullanır.

- [Donanım](docs/hardware.md)
- [NAND düzeni ve imaj biçimleri](docs/flash-layout.md)
- [İlk UART kaydı ve kurulum araştırması](docs/bootloader.md)
- [Katkılar](CREDITS.md)

## Derleme

Portun yerel revizyonu `c56b188`, ilk ve ebeveynsiz commit `3062155`. Yerel geçmiş beş commit içeriyor. İlk commit sonrasındaki dört değişiklik README ile sınırlı. Tam upstream taban commit'i doğrulanmadı. Sürüm varsayılanı OpenWrt SNAPSHOT. EcoNet hedefi Linux 6.18.34, GCC 14.3.0, binutils 2.44 ve musl 1.2.6 seçiyor. 6.12.92 dosyaları kaynak ağacında bulunuyor ve mevcut hedef 6.18 serisini seçiyor.

`configs/original.config` geliştiricinin konfigürasyonunun kopyası, `configs/firmware.config` feed kurulumu sonrası normalize edilen sürüm. `configs/feeds.conf` yerel ilk commit tarihindeki feed revizyonlarını kaydediyor. Derleme betiği mevcut .config ve feeds.conf kopyalarını günlük dizininde saklar. Kaynak ağacının kökünde normal kullanıcıyla çalıştırılır.

```bash
openwrt-archer-c5v/scripts/build.sh
```

- [Archer C5v RAM teşhis imajı](docs/ramboot.md)
- [İlk kurulum durumu](docs/installation.md)
- [Yedekleme](docs/backup.md)
- [UART pinleri](docs/uart-pinout.md)
- [Kurtarma](docs/recovery.md) ve [stoka dönüş](docs/restore-stock.md)
- [Çıktılar, boyutlar ve SHA256](docs/build-results.md)

- [Stok NAND ve OpenWrt özellik karşılaştırması](docs/stock-comparison.md)
