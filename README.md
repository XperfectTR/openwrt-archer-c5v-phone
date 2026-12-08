# TP-Link Archer C5v — OpenWrt + Analog Telefon (SIP)

[Türkçe](#türkçe) · [English](#english)

## Türkçe

TP-Link Archer C5v (EcoNet EN751221) için OpenWrt. Cihaz NAND'a kalıcı olarak kurulur. Arka paneldeki **PHONE** portuna takılan normal bir analog ya da kablosuz (DECT) telefon, SIP hesabıyla gerçek bir telefon olarak çalışır.

Bu depodaki kurulum yöntemi, telefon sürücüsü ve araçların hepsi açık. Kurulum adım adım [docs/installation.md](openwrt-archer-c5v/docs/installation.md) dosyasında anlatılıyor.

### Neler çalışıyor

| Özellik | Durum |
| --- | --- |
| OpenWrt (Linux 6.18) NAND'a kalıcı kurulum | ✅ Seri port + USB bellek ile ([kurulum](openwrt-archer-c5v/docs/installation.md)) |
| Sonraki güncellemeler | ✅ LuCI → Sistem → Yedekle/Yükle (sysupgrade) |
| LAN / WAN (MT7530 switch) | ✅ |
| 5 GHz Wi-Fi (MT7612EN) | ✅ Erişim noktası ve istemci (başka bir modeme Wi-Fi ile bağlanma) aynı anda |
| 2,4 GHz Wi-Fi (MT7592N) | ⚠️ USB/RAM açılışında çalışıyor, NAND açılışında şu an algılanmıyor (inceleniyor) |
| USB | ✅ |
| **Analog telefon portu (FXS)** | ✅ Çevir sesi, tuşla arama, zil, konuşma, arayan numara + saat gösterimi |
| SIP ayarları arayüzden | ✅ LuCI → Hizmetler → Telefon (Türkçe/İngilizce) |
| 2. telefon portu | ⏳ Donanım hazır, yazılım şimdilik 1. portu kullanıyor |

### WAN ayarı

WAN portu altyapıya göre VLAN ile çalışır. Türk Telekom altyapısında `eth0.35`, Superonline altyapısında `eth0.2` kullanın (LuCI → Ağ → Arayüzler → wan → Cihaz).

### Telefon portu

- Ahizeyi kaldırınca çevir sesi gelir. Numarayı tuşlayıp 4 saniye bekleyin ya da `#`'e basın.
- Gelen aramada telefon çalar ve ekranda arayanın numarasıyla saat görünür (Bell 202 FSK, Gigaset A270H ile denendi).
- SIP sunucusu, kullanıcı adı ve şifre **LuCI → Hizmetler → Telefon** sayfasından girilir. Herhangi bir SIP sağlayıcısıyla çalışması beklenir.
- Telefon çipinin (Le9642) başlatma verisi cihaza özeldir ve lisans gereği bu depoda yoktur. Her kullanıcı bu dosyayı **kendi cihazının stok yazılımından** bir kez üretir. Nasıl yapılacağı [docs/phone.md](openwrt-archer-c5v/docs/phone.md) dosyasında.

Teknik ayrıntılar: [docs/fxs-analysis.md](openwrt-archer-c5v/docs/fxs-analysis.md).

### Kurulum (özet)

> ⚠️ Kurulum stok yazılımı siler. Başlamadan önce mutlaka NAND yedeği alın ([docs/backup.md](openwrt-archer-c5v/docs/backup.md)). Tüm sorumluluk kullanıcıya aittir.

1. Kasayı açıp 3,3 V USB-TTL seri adaptörü bağlayın (115200 8N1).
2. Açılışta 1 saniye içinde bir tuşa basarak `bldr>` istemine girin.
3. Kurulum imajını XMODEM ile RAM'e gönderip `jump 80020000` ile başlatın.
4. USB bellekteki OpenWrt'yi RAM'de açın, `nand-install.sh` ile NAND'a yazın.
5. Yeniden başlatın. Cihaz OpenWrt ile açılır: `192.168.1.1`, kullanıcı `root`. İlk iş şifre koyun.

Ayrıntılı ve komut komut anlatım: [docs/installation.md](openwrt-archer-c5v/docs/installation.md).

### Derleme

```sh
./scripts/feeds update -a && ./scripts/feeds install -a
make menuconfig   # Target: EcoNet / EN751221 / TP-Link Archer C5v
                  # Network → Telephony → c5v-phone, LuCI → luci-app-c5v-phone
make -j$(nproc)
```

Feed sürümleri [openwrt-archer-c5v/configs/feeds.conf](openwrt-archer-c5v/configs/feeds.conf) dosyasında sabitlenmiştir.

| Paket | İçerik |
| --- | --- |
| `kmod-c5v-fxs` | Le9642 SLIC sürücüsü: ZSI veriyolu, ahize, zil, PCM ses (DMA) |
| `c5v-phone` | baresip telefon modülü, ayar dosyası ve servis |
| `luci-app-c5v-phone` | LuCI "Telefon" sayfası |

### Teşekkür

- Temel Archer C5v OpenWrt portu: Emre Yavuzalp
- OpenWrt projesi, EcoNet platform geliştiricileri (Caleb James DeLisle ve diğerleri)
- [baresip](https://github.com/baresip/baresip)

Lisans: kaynak dosyalar kendi lisanslarını korur (OpenWrt: GPL-2.0). Yazılım "olduğu gibi" sunulur, hiçbir garanti verilmez.

---

## English

OpenWrt for the TP-Link Archer C5v (EcoNet EN751221), installed permanently to NAND. A regular analog or DECT phone plugged into the **PHONE** port works as a real phone over a SIP account.

The install method, the phone driver and all tools are open. Step-by-step instructions are in [docs/installation.md](openwrt-archer-c5v/docs/installation.md).

### What works

| Feature | Status |
| --- | --- |
| OpenWrt (Linux 6.18) installed to NAND | ✅ Via serial console and a USB stick ([install guide](openwrt-archer-c5v/docs/installation.md)) |
| Later upgrades | ✅ LuCI → System → Backup/Flash (sysupgrade) |
| LAN / WAN (MT7530 switch) | ✅ |
| 5 GHz Wi-Fi (MT7612EN) | ✅ Access point and client mode at the same time |
| 2.4 GHz Wi-Fi (MT7592N) | ⚠️ Works when booted from USB/RAM, not detected when booted from NAND yet (under investigation) |
| USB | ✅ |
| **Analog phone port (FXS)** | ✅ Dial tone, DTMF dialing, ringing, two-way audio, caller ID with date and time |
| SIP settings in the web UI | ✅ LuCI → Services → Phone (English/Turkish) |
| Second phone port | ⏳ Hardware is ready, software uses port 1 for now |

### WAN

The WAN port uses a VLAN that depends on the provider: `eth0.35` for Türk Telekom based lines, `eth0.2` for Superonline (LuCI → Network → Interfaces → wan → Device).

### Phone port

- Lift the handset for dial tone. Dial the number, then wait 4 seconds or press `#`.
- Incoming calls ring the phone and show the caller's number and the time (Bell 202 FSK, tested with a Gigaset A270H).
- Enter the SIP server, username and password under **LuCI → Services → Phone**. It is expected to work with any SIP provider.
- The phone chip (Le9642) needs device-specific init data that cannot be distributed here. Each user generates it once from **their own device's stock firmware**. See [docs/phone.md](openwrt-archer-c5v/docs/phone.md).

Technical details: [docs/fxs-analysis.md](openwrt-archer-c5v/docs/fxs-analysis.md).

### Installation (summary)

> ⚠️ Installing erases the stock firmware. Back up the NAND first ([docs/backup.md](openwrt-archer-c5v/docs/backup.md)). You do this at your own risk.

1. Open the case and connect a 3.3 V USB-TTL serial adapter (115200 8N1).
2. Press a key within 1 second at power-on to get the `bldr>` prompt.
3. Send the installer image to RAM over XMODEM and start it with `jump 80020000`.
4. Start OpenWrt from the USB stick in RAM, then write it to NAND with `nand-install.sh`.
5. Reboot. The device boots OpenWrt at `192.168.1.1`, user `root`. Set a password first.

Full step-by-step guide: [docs/installation.md](openwrt-archer-c5v/docs/installation.md).

### Building

```sh
./scripts/feeds update -a && ./scripts/feeds install -a
make menuconfig   # Target: EcoNet / EN751221 / TP-Link Archer C5v
                  # Network → Telephony → c5v-phone, LuCI → luci-app-c5v-phone
make -j$(nproc)
```

Feed revisions are pinned in [openwrt-archer-c5v/configs/feeds.conf](openwrt-archer-c5v/configs/feeds.conf).

| Package | Contents |
| --- | --- |
| `kmod-c5v-fxs` | Le9642 SLIC driver: ZSI bus, hook, ringing, PCM audio (DMA) |
| `c5v-phone` | baresip phone module, config and service |
| `luci-app-c5v-phone` | LuCI "Phone" page |

### Credits

- Original Archer C5v OpenWrt port: Emre Yavuzalp
- The OpenWrt project and the EcoNet platform developers (Caleb James DeLisle and others)
- [baresip](https://github.com/baresip/baresip)

License: source files keep their own licenses (OpenWrt: GPL-2.0). Provided as is, without any warranty.
