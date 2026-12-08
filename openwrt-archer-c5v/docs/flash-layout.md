# Archer C5v NAND düzeni

Kaynak: `target/linux/econet/dts/en751221_tplink_archer-c5v.dts`. Bu tablo portun mantıksal MTD düzenidir. Stok düzeni ve fiziksel NAND adresleri cihazdan ayrıca doğrulanmalıdır.

| Bölüm | Başlangıç | Boyut |
| --- | --- | --- |
| boot | 0x0000000 | 128 KiB |
| kernel | 0x0020000 | 4 MiB |
| ubi | 0x0420000 | 96 MiB |
| romfile | 0x6420000 | 128 KiB |
| config | 0x6440000 | 128 KiB |
| radio | 0x6460000 | 128 KiB |
| reserve_area | 0x6480000 | 0xEC0000 |

`romfile` içinde göreli `0xf100` MAC tabanıdır. DTS boot, romfile, radio ve reserve_area bölümlerini salt okunur işaretler. İmaj tarifi 2048 bayt sayfa ve 128 KiB eraseblock kullanır. OOB/ECC ve takılı çip cihazdan doğrulanmalıdır.

TP-Link çekirdek başlığındaki profil `16Mmtk`, HWID `0x0b473502`, HWREV `0x0006007c`, HWREVADD `0x0`, HVERSION `3`. Başlık load ve entry alanları `0x80020000`. Factory tarifi LZMA sıkıştırılmış kernel+DTB'yi başlıkla sarar, dosyayı 4 MiB sınırına doldurur ve UBI ekler. Stok web arayüzü için bir doğrulama elde edilmedi. Sysupgrade metadata ekli tar arşividir. Portun yükseltme betiği `nand_do_upgrade` ile kernel bölümünü ve UBI hacimlerini günceller.

6.18 NAND yamaları EN75 BBT arka ucunu ve SPI-NAND BMT bağlantısını ekler. DTS'de UBI için dinamik remap etkin değildir. `en75_bmt.c` içindeki `pub_init` başarılı başlatmadan sonra `w_sync_tables` çağırır. Fabrika BBT yazma bayrağının eksikliği bütün BMT yazılarını engellemez. Yazmasız RAM testi için bu yol ve otomatik UBI bağlama ayrıca ele alınmalıdır.

`mktplinkfw2` başlığı 512 bayttır. Kimlik alanları `0x34–0x3f`, ilk MD5 alanı `0x40`, load ve entry alanları `0x68` ile `0x6c`, kernel offset ve uzunluk alanları `0x74` ile `0x78` konumundadır. Kernel-only `-c` yolu rootfs alanlarına gerçek UBI konumunu yazmaz. Factory reçetesi UBI'yi başlık üretildikten sonra ekler.

## Cihazdan doğrulanan stok düzen

Kullanıcının 8 Aralık 2026 tarihli UART kaydından. Bitiş adresleri hariçtir. Boot, romfile, config, radio ve reserve_area sınırları portla örtüşüyor.

| Bölüm | Başlangıç | Bitiş |
| --- | --- | --- |
| boot | 0x0000000 | 0x0020000 |
| kernel | 0x0020000 | 0x0220000 |
| rootfs | 0x0220000 | 0x3220000 |
| ker_rofs | 0x0020000 | 0x3220000 |
| kernel_2 | 0x3220000 | 0x3420000 |
| rootfs_2 | 0x3420000 | 0x6420000 |
| ker_rofs_2 | 0x3220000 | 0x6420000 |
| romfile | 0x6420000 | 0x6440000 |
| config | 0x6440000 | 0x6460000 |
| radio | 0x6460000 | 0x6480000 |
| reserve_area | 0x6480000 | 0x7340000 |

Stok boot bayrağı `0x6560000` ve kayıtta değeri 0. NAND F50L1G41LB, stok probe ID öneki `c8 01`, 128 MiB, erase_shift `0x11` yani 128 KiB. Bootloader BMT havuzu 81 blok raporluyor. Stok sürücü BMT v1'i fiziksel blok 1023'te, BBT v1'i geçerli ve sıfır fabrika kötü bloğuyla buluyor. OOB ve ECC düzeni dump incelemesi bekliyor.

Derlenen ESMT NAND tablosunda F50L1G41LB, 2048 bayt sayfa ve 64 bayt OOB, blok başına 64 sayfa, 1024 blok ve 512 bayt başına 1 bit ECC gereksinimiyle kayıtlı. Bu sürücü tanımı ile stok dump'ın ECC/OOB yerleşimi bağımsız doğrulamalardır. DTS'deki `ubi.mtd=ubi` seçeneği UBI otomatik attach talep eder. Yazmasız teşhis için cihazdaki depolama davranışı güvenceye alınmadan bu initramfs başlatılmamalıdır.
