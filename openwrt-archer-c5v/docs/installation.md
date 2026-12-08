# Kurulum / Installation

[Türkçe](#türkçe) · [English](#english)

## Türkçe

Bu yöntem bir Archer C5v'de baştan sona denendi ve çalıştı. Stok kernel ve rootfs silinir. Bootloader, `romfile`, `config`, `radio` (Wi-Fi kalibrasyonu) ve `reserve_area` bölümlerine dokunulmaz.

> ⚠️ Önce NAND yedeği alın: [backup.md](backup.md). Stoka geri dönüş yolu henüz denenmedi.

### Gerekenler

- 3,3 V USB-TTL seri adaptör (CH340 vb.) ve kasayı açmak için tornavida. UART: 115200 8N1, akış kontrolü kapalı. Pinler: [uart-pinout.md](uart-pinout.md).
- FAT32 biçimli bir USB bellek.
- Linux bilgisayar: `lrzsz` (`sx` komutu) ve bir seri terminal (`picocom`).
- Ethernet kablosu (bilgisayar ↔ router LAN portu).

### Dosyalar

Bu dosyalar derleme sonunda üretilir ya da Releases sayfasından indirilir.

| Dosya | Nereye | Ne işe yarar |
| --- | --- | --- |
| `archer-c5v-installer-initramfs.bin` | Bilgisayar | XMODEM ile RAM'e gönderilen kurulum sistemi. NAND'da yalnızca `kernel` ve `ubi` bölümleri yazılabilir. |
| `archer-c5v-usb-rootfs-v2.tar.gz` + `.sha256` | USB | RAM'de açılan tam OpenWrt |
| `boot-openwrt-from-usb-v2.sh` | USB | Yukarıdaki sistemi başlatır |
| `c5v-install-kernel.bin`, `c5v-install-ubi.bin`, `c5v-install.sha256` | USB | NAND'a yazılacak imaj |
| `nand-install.sh` | USB | Doğrulayarak NAND'a yazar |

`c5v-install-*.bin` dosyaları factory imajından şöyle üretilir:

```sh
F=openwrt-econet-en751221-tplink_archer-c5v-squashfs-factory.bin
dd if=$F of=c5v-install-kernel.bin bs=1M count=4
dd if=$F of=c5v-install-ubi.bin bs=1M skip=4
sha256sum c5v-install-kernel.bin c5v-install-ubi.bin > c5v-install.sha256
```

### Adımlar

1. **Seri konsol.** Router kapalıyken adaptörü bağlayın ve terminali açın:
   ```sh
   picocom -b 115200 --send-cmd "sx -vv -b" /dev/ttyUSB0
   ```
2. **Bootloader.** Router'ı açın ve hemen, 1 saniye içinde, herhangi bir tuşa basın. `bldr>` istemi gelmeli.
3. **Kurulum imajını RAM'e gönderin.** Boyut onaltılık olarak verilir:
   ```
   bldr> xmdm 80020000 454bc4
   ```
   Ardından picocom'da `Ctrl-A` `Ctrl-S` tuşlarına basın ve `archer-c5v-installer-initramfs.bin` dosyasını seçin. Aktarım yaklaşık 8 dakika sürer. Kendi derlediğiniz imajın boyutu farklıysa: `printf '%x\n' $(stat -c%s archer-c5v-installer-initramfs.bin)`.
4. **İsteğe bağlı kontrol, ardından başlatma:**
   ```
   bldr> memrl 80020000
   00808025
   bldr> jump 80020000
   ```
5. **USB'deki OpenWrt'yi açın.** USB belleği router'a takın. Kurulum kabuğunda (`~ #`) komutları **tek tek** yazın:
   ```
   usb-scan
   mkdir -p /mnt/usb
   mount -o ro /dev/sda1 /mnt/usb
   /bin/busybox cp /mnt/usb/boot-openwrt-from-usb-v2.sh /boot-openwrt-from-usb-v2.sh
   . /boot-openwrt-from-usb-v2.sh
   ```
   Bu kabukta `exit` yazmayın. Kabuk PID 1'dir, kapanırsa cihaz yeniden başlar.
6. **NAND'a yazın.** Birkaç saniye sonra OpenWrt RAM'de açılır. Bilgisayarı LAN portuna bağlayın, `ssh root@192.168.1.1` ile girin ve şunları çalıştırın:
   ```sh
   mkdir -p /mnt/usb && mount /dev/sda1 /mnt/usb
   sh /mnt/usb/nand-install.sh /mnt/usb
   ```
   Betiğin yaptıkları:
   - Bölüm boyutlarını, yazma iznini ve kötü blokları kontrol eder.
   - USB'deki dosyaların SHA256 değerlerini doğrular.
   - `kernel` ve `ubi` bölümlerini yazar, geri okuyup tekrar doğrular.

   Sonunda `INSTALL-OK` görmelisiniz. Başka bir şey görürseniz yeniden başlatmayın, çıktıyı saklayın.
7. **Yeniden başlatın:** `reboot`. Cihaz NAND'dan OpenWrt ile açılır. İlk açılışta UBI hazırlanırken biraz bekleyin.
8. **İlk ayarlar:**
   - `http://192.168.1.1` adresine girin, **Sistem → Yönetim**'den root şifresi koyun.
   - Telefon portu için [phone.md](phone.md) dosyasına bakın.

Sonraki güncellemeler **LuCI → Sistem → Yedekle/Yükle** üzerinden `...-squashfs-sysupgrade.bin` dosyasıyla yapılır. Seri porta bir daha gerek yoktur.

## English

This method was tested end to end on an Archer C5v. It erases the stock kernel and rootfs. The bootloader, `romfile`, `config`, `radio` (Wi-Fi calibration) and `reserve_area` partitions are not touched.

> ⚠️ Back up the NAND first: [backup.md](backup.md). Restoring the stock firmware has not been tested yet.

### Requirements

- A 3.3 V USB-TTL serial adapter. UART settings: 115200 8N1, no flow control. Pinout: [uart-pinout.md](uart-pinout.md).
- A FAT32 USB stick.
- A Linux PC with `lrzsz` (`sx`) and `picocom`.
- An Ethernet cable from the PC to a router LAN port.

### Files

Copy everything except `archer-c5v-installer-initramfs.bin` to the USB stick:

- `archer-c5v-usb-rootfs-v2.tar.gz` and its `.sha256`
- `boot-openwrt-from-usb-v2.sh`
- `c5v-install-kernel.bin`, `c5v-install-ubi.bin`, `c5v-install.sha256`
- `nand-install.sh`

Create the `c5v-install-*.bin` files from the factory image with the `dd` commands shown in the Turkish section.

### Steps

1. Open the console:
   ```sh
   picocom -b 115200 --send-cmd "sx -vv -b" /dev/ttyUSB0
   ```
2. Power on the router and press a key within 1 s to get the `bldr>` prompt.
3. Run `xmdm 80020000 454bc4`. Then press `Ctrl-A` `Ctrl-S` and send `archer-c5v-installer-initramfs.bin`. This takes about 8 minutes. The size argument is the file size in hex.
4. Optionally check with `memrl 80020000`, which should print `00808025`. Then run `jump 80020000`.
5. Plug in the USB stick. In the installer shell, enter these commands one at a time:
   ```
   usb-scan
   mkdir -p /mnt/usb
   mount -o ro /dev/sda1 /mnt/usb
   /bin/busybox cp /mnt/usb/boot-openwrt-from-usb-v2.sh /boot-openwrt-from-usb-v2.sh
   . /boot-openwrt-from-usb-v2.sh
   ```
   Never type `exit` in this shell. It is PID 1, and the device reboots if it ends.
6. When OpenWrt is running from RAM, connect to it with `ssh root@192.168.1.1` and run:
   ```sh
   mkdir -p /mnt/usb && mount /dev/sda1 /mnt/usb
   sh /mnt/usb/nand-install.sh /mnt/usb
   ```
   Wait for `INSTALL-OK`.
7. Run `reboot`. The device now boots OpenWrt from NAND.
8. Set a root password in LuCI. For the phone port, see [phone.md](phone.md).

Later upgrades use the `...-squashfs-sysupgrade.bin` file in LuCI → System → Backup/Flash.
