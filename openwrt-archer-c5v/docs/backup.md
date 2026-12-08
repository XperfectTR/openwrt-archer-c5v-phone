# Stok yedeği

USB üzerinden tam fiziksel NAND yedeği alındı. Cihaza özgü boot, romfile, config, radio, boot bayrağı ve BMT/BBT dahil tüm NAND içeriği korunmalıdır. [Stok bölüm sınırları](flash-layout.md) UART kaydından doğrulandı.

Fiziksel sayfa+OOB dump'ı için cihazın NAND kimliğini, ECC/OOB düzenini, bad-block davranışını ve okuyucu modunu kaydedin. Mantıksal MTD okumaları ile fiziksel dump'ları açıkça etiketleyin. İki bağımsız okumayı karşılaştırıp SHA256 ve boyutlarını saklayın. Her cihazın kalibrasyon ve yapılandırma verisini özel tutun.

İlk RAM oturumunda yedi salt okunur MTD aygıtı bulundu ve boot bölümünden 16 bayt başarıyla okundu. Normal kurtarma görünümü `0x07340000` adresinde bitiyor. Yedekleme için türetilen `archer-c5v-backup-initramfs.bin`, aynı kernel ve kullanıcı alanıyla birlikte `nand-backup` adlı, `0x00000000–0x08000000` aralığını kapsayan salt okunur bir MTD bölümü ekler. Bu imajın fiziksel açılışı ve tam bölümün kayda geçmesi henüz doğrulanmadı. NAND denetleyicisinin ham OOB okuması ve yedek aktarımı ayrıca doğrulanmalıdır.

## USB yedekleme imajı

`archer-c5v-usb-backup-initramfs.bin` tam NAND görünümüne xHCI, USB Mass Storage, UAS, SCSI disk ve FAT32/exFAT/ext4 desteği ekler. Derleme komutu `scripts/build-recovery.sh artifacts --usb-backup`. Tüm NAND bölümleri salt okunurdur. İmaj USB disk bağlamaz ve otomatik yedek almaz.

- İmaj uzunluğu 4.541.412 bayt (`0x454be4`). Bootloader komutu `xmdm 80020000 454be4`.
- Aktarım tamamlanınca `memrl 80020000` için `00808025`, `memrl 80474be0` için `697a6500` beklenir. İki değer eşleşirse `jump 80020000`.
- RAM konsolunda `usb-scan`, `cat /proc/partitions` ve `cat /proc/mtd` çalıştırılır. USB disk veya bölümünün adı ve `nand-backup` etiketli bölümün 0x08000000 boyutu doğrulanır. USB aygıtının üzerinde veri olup olmadığı, dosya sistemi ve boş alan, bağlama ve yedek işlemi öncesinde kontrol edilir.
- Tam fiziksel sayfa+OOB dump boyutu 138.412.032 bayttır. Bu boyut, ham OOB okuması ve kötü blokları atlamayan okuma başarılı olursa beklenir. Yedekleme sırasında ECC/OOB ve okuma hataları kaydedilir.

USB yedekleme imajı cihaz üzerinde açıldı. USB bölümünün FAT32 olduğu doğrulandı. Tam NAND bölümü `/dev/mtd0` olarak, çekirdek yazma bayrağı kapalı (`flags=0x0`) bulundu. `nanddump` sysfs ile eşleşen standart aygıt düğümünü kullandı ve aygıtı salt okunur açtı.

USB kökündeki `archer-c5v-stock-nand-oob.bin` 138.412.032 bayt. Dosyanın SHA256 değeri ve NAND'dan bağımsız ikinci okumanın SHA256 değeri `6bc8dd70e6b18169eede40e1282a30cb488e7c9bc53b8537a2b38b533ad55a51` olarak eşleşti. USB'ye aynı adla `.sha256` dosyası yazıldı ve USB güvenli şekilde ayrıldı. İlk denemeden kalan `.bin.partial` dosyası taslak olup doğrulanmış yedeğin parçası değildir. Geri yükleme henüz denenmedi.
