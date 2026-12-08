# RAM üzerinden teşhis

`artifacts/archer-c5v-recovery-initramfs.bin` derlenmiş bir MIPS32r2 big-endian zboot imajıdır. Yükleme ve giriş adresi `0x80020000`. İç kernel `0x81000000` adresine açılır ve `0x81804368` adresinden başlar. Küçük imajda zboot bellek aralığı iç kernelin yükleme adresinden önce sona eriyor.

İmaj yalnızca konsol, BusyBox, ip, Ethernet modülü ve NAND okuma araçlarını içerir. Ekli DTB, BMT arka ucunu etkinleştirmez, UBI otomatik attach ayarını kaldırır ve NAND bölümlerini salt okunur işaretler. Bu, OpenWrt bölüm sınırları üzerinden fiziksel NAND okumaları sağlar. Stok BMT eşlemesinin uygulanması ve tüm çipi kapsayan yedek ayrıca ele alınmalıdır.

Normal profilin tam initramfs'inde zboot çalışma alanı `0x8137cb30` adresine ulaşıyor ve iç kernel `0x81000000` adresinde başlıyor. İlk RAM denemesinde küçük kurtarma imajı kullanılmalı. Tam imaj ayrıca stok NAND'a uygun olmayan UBI attach parametresini içerir.

Cihazdaki 19 Nisan 2023 tarihli free bootbase 1.1, `xmdm <addr> <len>`, `memrl <addr>` ve `jump <addr>` komutlarını listeliyor. `xmdm` RAM'e XMODEM alımı yapıyor. Hex sayı biçimi [benzer EcoNet bootloader belgesindeki örnekle](https://github.com/cjdelisle/econet-linux-wiki/blob/main/bootloader.md) uyumlu. Bu kartta XMODEM aktarımı tamamlandı. Gönderici, son blok dolgusu dahil 3.916.288 bayt bildirdi. İlk ve son imaj sözcükleri RAM'de doğrulandı.

1. `archer-c5v-recovery-initramfs.bin` dosyasının SHA256 değerini doğrulayın. Boyutu 3.916.168 bayt.
2. `xmdm 80020000 3bc188` komutundan sonra alıcı XMODEM bekleme işareti verirse, terminalden dosyayı XMODEM ile gönderin. Picocom'da gönderme komutu `sx -b`, kısayol Ctrl+A, Ctrl+S.
3. Aktarım başarıyla bitip `bldr>` dönünce, `memrl 80020000` ve `memrl 803dc184` ile baş ve son sözcükleri karşılaştırın. Beklenen big-endian değerler `00808025` ve `697a6500`.
4. Aktarım başarılı ve iki değer eşleşiyorsa, UART kaydı açıkken `jump 80020000` ile RAM açılışını deneyin. Konsol gelirse `cat /proc/mtd`, `dmesg` ve `ip link` çıktısını kaydedin. Aktarım hatasında veya değer farkında atlama yapmayın.

## Fiziksel test sonucu

8 Aralık 2026 tarihli UART kaydı `jump 80020000` sonrası Linux 6.18.34'ün TP-Link Archer C5v olarak başladığını ve BusyBox kabuğuna ulaştığını doğruladı. İki CPU çevrimiçi oldu. SPI NAND 128 MiB, eraseblock 128 KiB, sayfa 2048 ve OOB 64 bayt olarak algılandı. Yedi kurtarma MTD bölümü oluştu. İki Wi-Fi PCIe aygıtı listelendi. Ethernet sürücüsü yüklendi, PPE etkinleşti ve MT7530 VLAN düzeni uygulandı. Kablo üzerinden trafik ve NAND içeriğinin okunması ayrı testlerdir.

## USB'den tam OpenWrt kullanıcı alanını açma

Çalışan USB yedekleme imajı, NAND'a yazmadan tam OpenWrt kök dosya sistemini FAT32 bellekten RAM'e alabilir. `archer-c5v-usb-rootfs.tar.gz`, SHA256 yan dosyası ve `boot-openwrt-from-usb.sh` USB köküne konur. USB kök dosya sistemi çalışan Linux üzerinden yüklenir. Linux önceden RAM'de çalışıyor olmalı.

USB belleği router'a bağladıktan sonra root kabuğunda komutları ayrı ayrı çalıştırın. `usb-scan` ile aygıt adını doğrulayın.

```sh
usb-scan
mkdir -p /mnt/usb
mount -o ro /dev/sda1 /mnt/usb
/bin/busybox cp /mnt/usb/boot-openwrt-from-usb.sh /boot-openwrt-from-usb.sh
. /boot-openwrt-from-usb.sh
```

Betik arşiv checksum'ını doğrular, tmpfs'e açar, USB'yi ayırır ve OpenWrt procd'ye geçer. Değişiklikler RAM'de kalır. Bu geçişin cihaz testi bekliyor.

İlk fiziksel USB kök testinde arşiv doğrulandı, `switch_root` tamamlandı, procd ve her iki MT76 radyo firmware'i başladı. Sistem daha sonra OOM nedeniyle yeniden başladı. OOM kaydında yaklaşık 19 MiB boş belleğe karşı 32 MiB minimum eşik ve 16 MiB watermark boost raporlandı. `archer-c5v-usb-rootfs-v2.tar.gz` geçici RAM testi için minimum eşiği 4 MiB yapar ve watermark boost'u kapatır. Düzeltmenin fiziksel cihazda tekrar sınanması gerekiyor.
