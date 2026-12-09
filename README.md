# TP-Link Archer C5v — OpenWrt + Analog Telefon (SIP)

[Türkçe](#türkçe) · [English](#english)

## Türkçe

TP-Link Archer C5v için OpenWrt. Cihaza kalıcı olarak (NAND) kurulur. **PHONE** portuna takılan normal bir ev telefonu, SIP hesabıyla gerçek telefon gibi çalışır.

### Donanım

| Parça | Ayrıntı |
| --- | --- |
| İşlemci | EcoNet EN751221, MIPS 34Kc 900 MHz, 2 donanım iş parçacığı |
| RAM | 128 MB DDR |
| Flash | 128 MB SPI-NAND (ESMT F50L1G41LB) |
| Ethernet | MT7530 Gigabit switch, WAN + LAN portları |
| Wi-Fi 5 GHz | MT7612EN (AC) |
| Wi-Fi 2,4 GHz | MT7592N |
| USB | 1 adet |
| Telefon | Microchip Le9642 SLIC, 2 analog telefon portu (FXS) |
| Seri port | 3,3 V UART, 115200 8N1 |

### Bu projede eklenenler

| Özellik | Durum |
| --- | --- |
| NAND'a kalıcı kurulum (seri port + USB bellek) | ✅ |
| Sonraki güncellemeler arayüzden (sysupgrade) | ✅ |
| LAN / WAN | ✅ |
| 5 GHz Wi-Fi, aynı anda erişim noktası + istemci | ✅ |
| **Telefon portu:** çevir sesi, tuşla arama, zil, konuşma | ✅ |
| **Arayan numara ve saat** telefon ekranında | ✅ Gigaset A270H ile denendi |
| SIP ayar sayfası (LuCI → Hizmetler → Telefon), Türkçe/İngilizce | ✅ |
| 2,4 GHz Wi-Fi | ✅ Yeniden başlatmadan sonra da geliyor (MT7603 sürücü düzeltmesi) |
| 2. telefon portu | ⏳ Yazılım şimdilik 1. portu kullanıyor |

### Kurulum

> ⚠️ Kurulum stok yazılımı siler. Bootloader, Wi-Fi kalibrasyonu ve cihaz ayar alanlarına dokunulmaz. Tüm sorumluluk size aittir.

**Gerekenler**
- 3,3 V USB-TTL seri adaptör (CH340, CP2102 vb.)
- FAT32 biçimli USB bellek
- Linux bilgisayar ve Ethernet kablosu
- [Releases](../../releases) sayfasındaki dosyalar

**1. Seri bağlantı**

Kasayı açın. Seri port, kartta soğutucunun sol altındaki 4 delikli **J1050** konnektörüdür. Pin sırası soldan sağa: **VCC, GND, RX, TX**.

Adaptörü şöyle bağlayın: **GND–GND, adaptör TX → router RX, adaptör RX → router TX**. **VCC (3,3 V) bağlamayın.**

![UART pinleri (J1050)](openwrt-archer-c5v/docs/images/uart-pinout.webp)

Bilgisayarda:
```sh
sudo apt install picocom lrzsz
picocom -b 115200 --send-cmd "sx -vv -b" /dev/ttyUSB0
```

**2. USB belleği hazırlayın**

Releases'taki şu dosyaları USB belleğin içine kopyalayın:
- `archer-c5v-usb-rootfs-v2.tar.gz`
- `archer-c5v-usb-rootfs-v2.tar.gz.sha256`
- `boot-openwrt-from-usb-v2.sh`
- `c5v-install-kernel.bin`
- `c5v-install-ubi.bin`
- `c5v-install.sha256`
- `nand-install.sh`

USB belleği router'a takın.

**3. Kurulum sistemini başlatın**

Router'ı açın ve hemen bir tuşa basın. Ekranda `bldr>` yazmalı.
```
bldr> xmdm 80020000 454bc4
```
Sonra picocom'da `Ctrl-A`, ardından `Ctrl-S` tuşlarına basın ve `archer-c5v-installer-initramfs.bin` dosyasını gönderin. Gönderim yaklaşık 8 dakika sürer. Bitince:
```
bldr> jump 80020000
```

**4. USB'deki OpenWrt'yi açın**

`~ #` istemi gelince şu satırları **tek tek** yazın:
```
usb-scan
mkdir -p /mnt/usb
mount -o ro /dev/sda1 /mnt/usb
/bin/busybox cp /mnt/usb/boot-openwrt-from-usb-v2.sh /boot-openwrt-from-usb-v2.sh
. /boot-openwrt-from-usb-v2.sh
```
Bu ekranda `exit` yazmayın, cihaz yeniden başlar.

**5. NAND'a yazın**

Birkaç saniye sonra OpenWrt açılır. Seri ekranda Enter'a basın ve yazın:
```
mkdir -p /mnt/usb && mount /dev/sda1 /mnt/usb
sh /mnt/usb/nand-install.sh /mnt/usb
```
Betik dosyaları kontrol eder, yazar ve yazdığını geri okuyup doğrular. Sonunda **`INSTALL-OK`** yazmalı. Başka bir şey yazarsa yeniden başlatmayın, çıktıyı saklayın.

**6. Yeniden başlatın**
```
reboot
```
Cihaz artık OpenWrt ile açılır. Bilgisayarı LAN portuna bağlayıp `http://192.168.1.1` adresine girin. Kullanıcı `root`; ilk iş **Sistem → Yönetim**'den şifre koyun. Seri kabloya artık gerek yok.

### Sonraki güncellemeler

**Sistem → Yedekle/Yükle** sayfasından `...-squashfs-sysupgrade.bin` dosyasını yükleyin.

### WAN ayarı

WAN portu altyapıya göre VLAN kullanır: Türk Telekom altyapısında `eth0.35`, Superonline altyapısında `eth0.2` (**Ağ → Arayüzler → wan → Cihaz**).

### Telefon ayarı

1. Telefonu **PHONE** portuna takın.
2. **Hizmetler → Telefon** sayfasında SIP sunucusu, kullanıcı adı ve şifreyi girin, **Etkin**'i işaretleyip kaydedin.
3. Ahizeyi kaldırın, çevir sesi gelir. Numarayı çevirip 4 saniye bekleyin ya da `#`'e basın.

Telefon çipinin başlatma dosyası (`c5v-fxs.bin`) cihaza özeldir ve lisans gereği burada dağıtılmaz. Her kullanıcı bu dosyayı kendi cihazının stok yazılımından bir kez üretir: [docs/phone.md](openwrt-archer-c5v/docs/phone.md).

### Derleme

```sh
./scripts/feeds update -a && ./scripts/feeds install -a
make menuconfig   # EcoNet / EN751221 / TP-Link Archer C5v
make -j$(nproc)
```
Telefon paketleri: `kmod-c5v-fxs` (sürücü), `c5v-phone` (baresip modülü ve servis), `luci-app-c5v-phone` (arayüz sayfası). Teknik ayrıntılar: [docs/fxs-analysis.md](openwrt-archer-c5v/docs/fxs-analysis.md).

### Teşekkür

- Temel Archer C5v OpenWrt portu: Emre Yavuzalp
- OpenWrt projesi ve EcoNet platform geliştiricileri
- [baresip](https://github.com/baresip/baresip)

Kaynak dosyalar kendi lisanslarını korur (OpenWrt: GPL-2.0). Yazılım "olduğu gibi" sunulur, garanti verilmez.

---

## English

OpenWrt for the TP-Link Archer C5v, installed permanently to NAND. A regular home phone plugged into the **PHONE** port works as a real phone over a SIP account.

### Hardware

| Part | Details |
| --- | --- |
| CPU | EcoNet EN751221, MIPS 34Kc 900 MHz, 2 hardware threads |
| RAM | 128 MB DDR |
| Flash | 128 MB SPI-NAND (ESMT F50L1G41LB) |
| Ethernet | MT7530 Gigabit switch, WAN + LAN ports |
| Wi-Fi 5 GHz | MT7612EN (AC) |
| Wi-Fi 2.4 GHz | MT7592N |
| USB | 1 port |
| Phone | Microchip Le9642 SLIC, 2 analog phone ports (FXS) |
| Serial | 3.3 V UART, 115200 8N1 |

### What this project adds

| Feature | Status |
| --- | --- |
| Permanent NAND install (serial + USB stick) | ✅ |
| Later upgrades from the web UI (sysupgrade) | ✅ |
| LAN / WAN | ✅ |
| 5 GHz Wi-Fi, access point and client at the same time | ✅ |
| **Phone port:** dial tone, DTMF dialing, ringing, two-way audio | ✅ |
| **Caller ID with time** on the phone's display | ✅ Tested with a Gigaset A270H |
| SIP settings page (LuCI → Services → Phone), English/Turkish | ✅ |
| 2.4 GHz Wi-Fi | ✅ Also comes back after a reboot (MT7603 driver fix) |
| Second phone port | ⏳ Software uses port 1 for now |

### Installation

> ⚠️ This erases the stock firmware. The bootloader, Wi-Fi calibration and device config areas are kept. You do this at your own risk.

**You need**
- A 3.3 V USB-TTL serial adapter (CH340, CP2102, …)
- A FAT32 USB stick
- A Linux PC and an Ethernet cable
- The files from the [Releases](../../releases) page

**1. Serial connection**

Open the case. The serial port is the 4-hole header **J1050**, to the lower left of the heatsink. Pin order from left to right: **VCC, GND, RX, TX**.

Connect the adapter: **GND–GND, adapter TX → router RX, adapter RX → router TX**. **Do not connect VCC (3.3 V).**

![UART pinout (J1050)](openwrt-archer-c5v/docs/images/uart-pinout.webp)

On the PC:
```sh
sudo apt install picocom lrzsz
picocom -b 115200 --send-cmd "sx -vv -b" /dev/ttyUSB0
```

**2. Prepare the USB stick**

Copy these files from Releases to the USB stick:
- `archer-c5v-usb-rootfs-v2.tar.gz`
- `archer-c5v-usb-rootfs-v2.tar.gz.sha256`
- `boot-openwrt-from-usb-v2.sh`
- `c5v-install-kernel.bin`
- `c5v-install-ubi.bin`
- `c5v-install.sha256`
- `nand-install.sh`

Plug the stick into the router.

**3. Start the installer**

Power on the router and press a key right away. You should see `bldr>`.
```
bldr> xmdm 80020000 454bc4
```
In picocom press `Ctrl-A`, then `Ctrl-S`, and send `archer-c5v-installer-initramfs.bin`. This takes about 8 minutes. Then:
```
bldr> jump 80020000
```

**4. Start OpenWrt from USB**

At the `~ #` prompt, type these lines **one at a time**:
```
usb-scan
mkdir -p /mnt/usb
mount -o ro /dev/sda1 /mnt/usb
/bin/busybox cp /mnt/usb/boot-openwrt-from-usb-v2.sh /boot-openwrt-from-usb-v2.sh
. /boot-openwrt-from-usb-v2.sh
```
Do not type `exit` here, or the device reboots.

**5. Write to NAND**

OpenWrt starts after a few seconds. Press Enter on the serial console and run:
```
mkdir -p /mnt/usb && mount /dev/sda1 /mnt/usb
sh /mnt/usb/nand-install.sh /mnt/usb
```
The script checks the files, writes them, then reads them back and verifies them. It must end with **`INSTALL-OK`**. If it prints anything else, do not reboot, and save the output.

**6. Reboot**
```
reboot
```
The device now boots OpenWrt. Connect the PC to a LAN port and open `http://192.168.1.1`. The user is `root`; set a password first under **System → Administration**. You no longer need the serial cable.

### Later upgrades

Upload the `...-squashfs-sysupgrade.bin` file under **System → Backup / Flash Firmware**.

### WAN

The WAN port uses a provider-specific VLAN: `eth0.35` for Türk Telekom based lines, `eth0.2` for Superonline (**Network → Interfaces → wan → Device**).

### Phone setup

1. Plug the phone into the **PHONE** port.
2. Under **Services → Phone**, enter the SIP server, username and password, tick **Enabled** and save.
3. Lift the handset for dial tone. Dial the number, then wait 4 seconds or press `#`.

The phone chip's init file (`c5v-fxs.bin`) is device-specific and cannot be distributed here. Each user generates it once from their own device's stock firmware: [docs/phone.md](openwrt-archer-c5v/docs/phone.md).

### Building

```sh
./scripts/feeds update -a && ./scripts/feeds install -a
make menuconfig   # EcoNet / EN751221 / TP-Link Archer C5v
make -j$(nproc)
```
Phone packages: `kmod-c5v-fxs` (driver), `c5v-phone` (baresip module and service), `luci-app-c5v-phone` (web page). Technical details: [docs/fxs-analysis.md](openwrt-archer-c5v/docs/fxs-analysis.md).

### Credits

- Original Archer C5v OpenWrt port: Emre Yavuzalp
- The OpenWrt project and the EcoNet platform developers
- [baresip](https://github.com/baresip/baresip)

Source files keep their own licenses (OpenWrt: GPL-2.0). Provided as is, without any warranty.
