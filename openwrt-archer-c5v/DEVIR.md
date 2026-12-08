# Archer C5v OpenWrt devir kaydı

Son durum 8 Aralık 2026. Çalışma ağacı `/home/user/openwrt-tplink-archer-c5v`. Bu dosyanın bulunduğu `openwrt-archer-c5v/` dizini bağımsız proje taslağı ve yerel teslim alanı.

## GÜNCEL DURUM (8 Aralık 2026, akşam) — OpenWrt NAND'a kalıcı kuruldu

- USB/RAM v2 testi geçti (OOM yok, LuCI, LAN, iki AP).
- Bootbase soğuk açılış yolu çözüldü: boot flag (`0x6560000`, ASCII) `'1'` değilse slot 1 (`0x20000`) açılır; slot doğrulaması stub (hep 0); HWID/magic kontrolü yok. Başlıktan `0x68` açma, `0x6c` atlama, `0x74` kernel ofseti, `0x78` uzunluk okunur.
- Kurulum: `artifacts/archer-c5v-installer-initramfs.bin` (`0x454bc4`, usb-backup kerneli + yalnızca `kernel`/`ubi` yazılabilir DTB) XMODEM → USB v2 rootfs → [scripts/nand-install.sh](scripts/nand-install.sh) factory imajını `c5v-install-kernel.bin` (ilk 4 MiB) ve `c5v-install-ubi.bin` olarak yazıp nanddump ile SHA256 doğruladı. Günlükler: `logs/installer-uart.log`, `logs/nand-install.log`, `logs/nand-first-boot-uart.log`.
- İlk NAND açılışı başarılı: BMT blok 1023 / BBT 943 bulundu, 0 kötü blok, UBI 768 PEB, `rootfs_data` UBIFS 77 MiB. Sonraki güncellemeler LuCI/sysupgrade ile.
- Stok kernel/rootfs silindi; bootloader, romfile, config, radio, reserve_area dokunulmadı. Geri dönüş: aynı installer yoluyla yedekten `0x20000–0x6420000` geri yazılır (henüz denenmedi).
- PC tarafı: USB Ethernet adaptörü başka bir köprüden çıkarılıp 192.168.1.2/24 verildi (geçici).
- FXS (aynı gün): Le9642 ZSI üzerinden okundu (`08 75`), stok VP-API emülatörde çalıştırılıp SSH stdio köprüsüyle gerçek çipe uygulandı: kalibrasyon tamam, ahize algılama (`0x4F` bayt0 bit0) ve zil (`VpSetLineState` 9) kablosuz telefonla doğrulandı. Ayrıntı [docs/fxs-analysis.md](docs/fxs-analysis.md). Kalıcı değil: router yeniden başlarsa pinmux/PCM/ZSI ayarı ve init yeniden yapılmalı (`tools/zsi-probe.sh setup`, sonra `tools/kmod-emu/` + `/tmp/zsi-server`). Aynı anda tek köprü oturumu çalıştırın; iki oturum ZSI işlemlerini karıştırır.
- Sıradaki: ses yolu (PCM DMA, timeslot 2/3), MPI kaydından bağımsız kernel sürücüsü, Asterisk/baresip; Wi-Fi/LAN/WAN testleri; FXS sürücüsü ([docs/fxs-analysis.md](docs/fxs-analysis.md)), GitHub yayını ve basit kurulum rehberi (kullanıcı hedefi; kişisel yedek ve stok ikili dosyalar yayınlanmaz).

## Amaç ve son durum (kurulum öncesi kayıt)

Kullanıcı kendi Archer C5v kartına çalışan OpenWrt'yi **kalıcı olarak kurmak**, sonra Linux çekirdeğini OpenWrt içinden güncelleyerek iki analog telefon portu için sürücü geliştirmek istiyor. Son konuşmada bu cihaza kalıcı OpenWrt kurulumunu açıkça istedi. Kullanıcıya tekrar genel kurulum onayı sorulması gerekmiyor. Doğrulanmamış ilk kurulum yöntemini veya başarısızlıktan geri dönüşü doğrulanmamış bir NAND yazma işlemini başarılı olarak varsaymayın.

- OpenWrt derlendi. USB yedekleme RAM imajı bu kartta açıldı. Stok NAND'ın fiziksel sayfa+OOB yedeği alındı ve bağımsız ikinci okumayla doğrulandı.
- Tam OpenWrt kullanıcı alanı USB üzerinden RAM'e geçti. Procd ve iki Wi-Fi firmware'i çalışmaya başladı, sonra OOM nedeniyle cihaz stok sisteme yeniden başladı. Düzeltilmiş USB arşivi hazır, cihazda denenmedi.
- **Flash'a hiçbir kalıcı yazma yapılmadı.** Kalıcı ilk kurulum ve stok geri dönüşü denenmedi. Desteklenen karttaki soğuk açılışın doğrulanması ve yedeği geri yazma yolunun belirlenmesi açık.
- En son kullanıcı `bldr>` istemindeki `imginfo` çıktısını verdi. Seri terminali bırakıp bırakmadığı ve kartın şu anki istemi tekrar kontrol edilmeli. Son yerel `lsblk` kontrolünde yedek USB'si PC'ye bağlı görünmüyordu.
- Kullanıcı kısa, doğrudan komutları tercih ediyor. Seri transferi ajanın yapmasını istedi ve daha önce `jump` komutunu kendisi çalıştırıp açılışı izlemeyi seçti. Seri porta erişirken terminali kimin kullandığını net tutun.

## Kaynak ve derleme

- Kaynak depo `https://github.com/EmreYavuzalp/openwrt-tplink-archer-c5v`, yerel HEAD `c56b1886085c76f684a551abcfd14e900cda8099`. İlk yerel commit `30621559887018d81fab210ab1acd9381cb384ae`; sonraki dört commit README değişikliği. Tam upstream taban commit'i saptanmadı.
- Hedef `econet/en751221/tplink_archer-c5v`, OpenWrt SNAPSHOT `r0-c56b188`, Linux `6.18.34-1`, MIPS32r2 big-endian, GCC `14.3.0`, binutils `2.44`, musl `1.2.6`.
- Ubuntu 24.04.4 üzerinde normal kullanıcıyla `make defconfig`, `make download -j8` ve `make -j8 V=s` başarıyla tamamlandı. İlk DNS hatası ağ erişimli tekrar denemeyle çözüldü. Feed başları bu ağaçla uyumsuz olduğundan ilk port commit'i tarihine göre pinlendi. Pinler [configs/feeds.conf](configs/feeds.conf) ve [artifacts/feeds.buildinfo](artifacts/feeds.buildinfo) içinde.
- Özgün config [configs/original.config](configs/original.config) içinde. Aktif `.config` normalize edildi ve Git'te değişik görünüyor. Portun çekirdek kaynakları, DTS'i ve yamaları üzerinde kalıcı kaynak değişikliği yapılmadı. Ek RAM varyantları proje betiklerinden ve DTB değişikliklerinden üretiliyor.
- Disk sıkışınca yalnızca tamamlanmış, yeniden üretilebilir ara derleme ağaçlarının bazılarını arşivleyip açılmış kopyalarını boşalttık. Doğrulanmış arşivler `/tmp/archer-c5v-logs/` altında olabilir. Mevcut çıktılar korunuyor. Sıfırdan tekrar derleme yapılacaksa boş alanı kontrol edin ve eski build stamp'lerine körlemesine güvenmeyin.
- [scripts/build.sh](scripts/build.sh) normal derleme; [scripts/build-recovery.sh](scripts/build-recovery.sh) küçük kurtarma, `--usb-backup` ve `--full-openwrt` varyantları. [scripts/make-readonly-initramfs.sh](scripts/make-readonly-initramfs.sh) ekli DTB'yi düzenler. CI taslağı yerelde hazır, GitHub Actions üzerinde çalıştırılmadı.
- Ana günlükler [logs/build.log](logs/build.log), [logs/image-analysis.log](logs/image-analysis.log), [logs/usb-backup-build.log](logs/usb-backup-build.log), [logs/full-openwrt-build.log](logs/full-openwrt-build.log). [Artifakt SHA256 listesi](artifacts/SHA256SUMS).

## Cihaz ve seri bağlantı

Bu kart 900 MHz MIPS 34Kc, iki VPE, 128 MiB RAM, ESMT F50L1G41LB 128 MiB SPI NAND ve MT7530 kullanıyor. NAND eraseblock 128 KiB, sayfa 2048 ve OOB 64 bayt. UART **115200 8N1**, CH340 adaptör `/dev/ttyUSB0`, çoğu komut için sandbox dışında seri erişim gerekiyor. Bootloader `EN751221 ... Apr 19 2023 version 1.1 free bootbase`. Komut modu penceresi yaklaşık bir saniye.

- `help` çıktısı `xmdm <addr> <len>`, `memrl`, `jump`, `flash`, `imginfo`, `httpd`, `mtd`, `go`, `decomp` içeriyor. USB boot komutu görünmüyor. `httpd` kabul ettiği dosyalar bilinmiyor.
- Doğrulanmış XMODEM akışı `xmdm 80020000 <hex-boyut>`, host'tan `sx -b <dosya>` aynı seri FD üzerinden, aktarım tamamlandıktan sonra `jump 80020000`. Gönderici açılmadan sadece `CCCC...` beklendiğinde `received len=fffffffd` görüldü. Başarılı aktarım `sx` çıkış kodu 0 ve `Transfer complete` ile doğrulandı. 4,54 MB aktarım yaklaşık sekiz dakika sürüyor. `sx` dönüşte bootloader'ın son yazısını tüketebiliyor; `bldr>` görmüyorsanız boş Enter ile istemi isteyin.
- Seri port için eski tek kullanımlık Python denemeleri `/tmp/archer-serial-ram.py`, `/tmp/archer-verify-ram.py`, `/tmp/archer-usb-backup-session.py` altında bulunabilir. PID gibi oturuma özel sabitler içerir. İlk betik otomatik jump içerdiğinden kullanıcının jump'ı elle çalıştırma tercihi varken aynen kullanmayın. Kalıcı araç [tools/flash.py](tools/flash.py) yalnızca tespit ve log toplama için.
- Küçük BusyBox teşhis kabuğu PID 1. Çok satırlı yapıştırma sırasında ilk `(` kayboldu ve `exit 1` PID 1'i kapatıp reboot'a yol açtı. Komutları birer birer veya seri host betiğinden çalıştırın. Bu kabukta `exit` veya genel `set -e` kullanmayın.

## Dosyalar ve fiziksel test durumları

| Dosya, `artifacts/` altında | Boyut | Durum |
| --- | ---: | --- |
| `archer-c5v-recovery-initramfs.bin` | 3.916.168 bayt, `0x3bc188` | Fiziksel XMODEM ve RAM açılışı doğrulandı. NAND ve Ethernet teşhisi. |
| `archer-c5v-usb-backup-initramfs.bin` | 4.541.412 bayt, `0x454be4` | Fiziksel RAM açılışı, tam salt okunur NAND ve FAT32 USB yedeği doğrulandı. Sıradaki USB sistem testinin yükleyicisi. |
| `archer-c5v-full-openwrt-initramfs.bin` | 15.213.432 bayt, `0xe82378` | Tam kullanıcı alanı, LuCI ve FAT32. Açıcı ELF segmenti `0x80fe25f0` adresinde bitiyor, iç kernel `0x81000000`'da. Fiziksel açılış denenmedi. USB yolu daha az seri veri gerektiriyor. |
| `openwrt-econet-en751221-tplink_archer-c5v-initramfs-kernel.bin` | 15.059.120 bayt | Eski tam initramfs. Açıcı bellek alanı iç kernelin yükleme alanıyla çakışıyor ve DTB UBI auto-attach içeriyor. Fiziksel RAM testinde kullanılmamalı. |
| `openwrt-econet-en751221-tplink_archer-c5v-squashfs-factory.bin` | 18.612.224 bayt | 512 bayt TP-Link kernel başlığı, LZMA ve 4 MiB sınırında UBI. İlk kurulum imajı olarak bu kartta doğrulanmadı. |
| `openwrt-econet-en751221-tplink_archer-c5v-squashfs-sysupgrade.bin` | 16.333.067 bayt | Kernel ve SquashFS içeren metadata'lı tar. OpenWrt bölümleri üzerindeki normal güncelleme yolu. Mevcut stok düzene doğrudan uygulanmamalı. |

USB yedekleme imajı için XMODEM komutu `xmdm 80020000 454be4`. İsteğe bağlı RAM kontrolleri `memrl 80020000` → `00808025`, `memrl 80474be0` → `697a6500`. Boot `jump 80020000`. DTB'de tüm NAND bölümleri salt okunur, BMT attach ve otomatik UBI bağlama kapalı.

## Stok yedek ve kişisel veri

- Yerel doğrulanmış yedek `../archer-c5v-stock-nand/archer-c5v-stock-nand-oob.bin` ve aynı dizinde `.sha256`. USB kökünde de kopyası var. Boyut **138.412.032 bayt**, SHA256 `6bc8dd70e6b18169eede40e1282a30cb488e7c9bc53b8537a2b38b533ad55a51`.
- USB dosyasının SHA256 değeri ikinci bağımsız NAND okumasıyla eşleşti. USB güvenli ayrıldı. `.bin.partial` sıfır baytlık ilk deneme artığı. Asıl yedek özel veri, kimlik, Wi-Fi kalibrasyonu ve stok yazılım içerir. Paylaşmayın, commit etmeyin ve projeye paketlemeyin.
- Fiziksel testte `nand-backup` tam bölümünün `/sys/class/mtd/mtd0/flags` değeri `0x0` idi. `nanddump` `mtd0ro` minor'ını sysfs ile eşleştiremedi. Standart `/dev/mtd0` düğümü RAM'de oluşturulduktan sonra `nanddump --noecc --oob --bb=dumpbad /dev/mtd0` salt okunur açılışla çalıştı. Bu, ham yedek yönteminin kanıtı. Geri yazma yöntemi ayrı olarak doğrulanmalı.
- Geçici analiz kopyaları `/tmp/archer-stock-audit/` içinde. `nand-data.bin` 128 MiB veri görünümü; `kernel1`, `kernel2`, `root1`, `root2`, `bootbase.bin`, `bootbase-stage2.bin` ve yerel disassembly dosyası. Bunlar silinirse asıl yedekten tekrar üretilebilir.
- Ayrıntılar [docs/backup.md](docs/backup.md) ve [logs/usb-nand-backup-uart.log](logs/usb-nand-backup-uart.log).

## Stok ve OpenWrt düzeni

Stok boot alanı `0x0–0x20000`; slot 1 kernel `0x20000–0x220000`, rootfs `0x220000–0x3220000`; slot 2 kernel `0x3220000–0x3420000`, rootfs `0x3420000–0x6420000`. Port, kernel alanını `0x20000–0x420000` yapıyor ve `0x420000–0x6420000` aralığını tek UBI bölümü olarak kullanıyor. Mevcut factory yerleşimi stok ikinci slotu kapsar. Stok boot bayrağı `0x6560000`, gözlenen değer 0. BMT v1 imzası son fiziksel blokta (1023). Bootloader havuzu 81 blok. `romfile`, `config`, `radio` ve `reserve_area` alanlarını koruyun.

Stok başlığı iki slotta `03000003`, HWID `0x6e8b1d01`, HWREV `0x00050004`, ek revizyon 1. Stok load `0x80002000`, entry `0x80006530`, rootfs offset `0x200000`. Portun factory başlığı `03000000`, HWID `0x0b473502` ve HWREV `0x0006007c` kullanıyor; bu kimlik alanları VR1200v v2 profiliyle aynı. UBI dosya içinde `0x400000` konumunda. Stock web/HTTP bu imajı kabul edecek diye varsaymayın. **HWID farkı tek başına doğrudan NAND soğuk açılışını engeller diye de varsaymayın.**

Kullanıcının `imginfo` çıktısında `os1:` sonrası bozuk karakterler ve `not find tclinux_slave partition` var. Bu sırada stok firmware normal açılıyordu. Boot alanı `0x10000` konumundaki LZMA stage 2 açıldı. `imginfo` yolu 32 baytı metin olarak basıyor. Gerçek soğuk açılış yolu ayrı, 512 bayt başlık okuyup kernel offset/uzunluğu ile load/entry alanlarını kullanıyor. İnceleme notları [docs/installation.md](docs/installation.md). Header alanlarının karşılaştırması [docs/stock-comparison.md](docs/stock-comparison.md).

## Bir sonraki uygulanabilir adım

1. FAT32 USB'yi PC'ye takın. Son görülen etiket `SUPERL_TEX6`, bağlama noktası `/media/mehmet/SUPERL_TEX6`. Linux aygıt adı yeniden takınca değişebilir; stok yedek checksum dosyası ile doğru belleği doğrulayın. Üzerindeki eski dosyaları silmeden şu üç v2 dosyasını USB köküne kopyalayın ve USB'den tekrar SHA256 doğrulayın:
   - `artifacts/archer-c5v-usb-rootfs-v2.tar.gz`
   - `artifacts/archer-c5v-usb-rootfs-v2.tar.gz.sha256`
   - `artifacts/boot-openwrt-from-usb-v2.sh`
2. Router `bldr>` durumundayken doğrulanmış 4,54 MB USB yedekleme imajını XMODEM ile gönderin. Kullanıcıya tamamlandığını bildirin ve `jump` komutunu ona bırakın. USB'yi router'a takınca RAM kabuğunda `usb-scan`, `mkdir -p /mnt/usb`, `mount -o ro /dev/sda1 /mnt/usb` komutlarını ayrı ayrı yürütün. Betiği RAM'e kopyalayıp **PID 1 kabuğundan source** edin:
   ```sh
   /bin/busybox cp /mnt/usb/boot-openwrt-from-usb-v2.sh /boot-openwrt-from-usb-v2.sh
   . /boot-openwrt-from-usb-v2.sh
   ```
   V1 sürüm bu yolla SHA256 doğruladı, tar'ı tmpfs'e açtı, USB'yi ayırdı ve procd başlattı. [UART günlüğü](logs/usb-full-openwrt-uart.log) OOM sırasında yaklaşık 19 MiB boş RAM, 16 MiB watermark boost ve 32 MiB minimum eşik gösteriyor. V2 sadece USB/RAM denemesinde `vm.min_free_kbytes=4096` ve `vm.watermark_boost_factor=0` uyguluyor. Henüz cihazda çalıştırılmadı. Arşiv SHA256 `81dd78c57a726265cb232fc3640b7bde488fc7b382bd090c9266eb53ae79dd5a`.
3. V2 sonrası yeterli süre bekleyip procd, LuCI, LAN DHCP, iki Wi-Fi AP ve RAM durumunu doğrulayın. İki radyo daha önce PCIe'de ve firmware yüklemesinde görüldü. Bunlar istemci trafiği testi sayılmaz. Tekrar OOM olursa seri aktarımı tekrarlamadan önce türetilmiş USB rootfs boyutunu veya RAM kullanmayan bir USB rootfs yolunu değerlendirin.
4. NAND ilk kurulumunu ayrı doğrulayın. Mevcut normal imaj 4 MiB kernel + UBI tasarımında. Stok 2 MiB kernel alanına kernel yazmak rootfs'i taşır. İlk yazma yöntemi, imaj sınırları, kernel başlığının soğuk açılışı, erasesize/OOB/BMT davranışı ve geri dönüş yolu belgelenmeden mevcut factory ya da stok üstünden sysupgrade başlatmayın. Başarılı ilk kurulumdan sonra değişen kernel LuCI veya normal sysupgrade üzerinden güncellenebilir.

## Telefon sürücüsü / özellikler

Stok `DSPCore.ko`, `acodec_x.ko`, `foip.ko`, `fxs3.ko` ve `fxs3_silicon.ko` Linux 2.6.36 SMP MIPS32r2 MT_SMTC modülleri. Stok UART ZSI, Le9642 ve Le9662 ile iki FXS kanalının init edildiğini gösteriyor. Mevcut 6.18 portunda bunun karşılığı yok. [Cris7015 Archer XR500v çalışması](https://github.com/Cris7015/xr500v-openwrt) EcoNet PCM/ZSI/FXS için inceleme adayı. XR500v kartının SLIC güç profillerini C5v'de doğrudan kullanmayın. Geliştirme için aynı kernel ABI / config ile modül derleyip çalışır OpenWrt'ye SSH üzerinden geçici yükleme, kernel/DTS değişikliği için sysupgrade yolu amaçlanıyor.

Daha fazla ayrıntı [özellik karşılaştırmasında](docs/stock-comparison.md). Bu devir kaydında stok dosyaları veya cihazın özel içerikleri yayımlanmadı.
