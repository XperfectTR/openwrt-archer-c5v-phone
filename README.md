# TP-Link Archer C5v için OpenWrt

**OpenWrt for the TP-Link Archer C5v** · [Türkçe](#türkçe) · [English](#english)

## Türkçe

Bu depo, TP-Link Archer C5v'ye OpenWrt'yi kalıcı olarak kurmanız ve router'ı her gün gönül rahatlığıyla kullanmanız için hazırlandı. Emre Yavuzalp'in Archer C5v için hazırladığı ilk OpenWrt portundan yola çıktık. Eksik kalan parçaları tamamladık ve kurulumu herkesin adım adım takip edebileceği hale getirdik.

**Bu projede neler yaptık?**

- **Anlaşılır ve güvenli bir kurulum.** Bir seri kablo ve bir USB bellekle OpenWrt'yi router'ın kendi hafızasına (NAND) kalıcı olarak kuruyorsunuz. Kurulum betiği yazdığı her şeyi geri okuyup doğruluyor; bootloader'a ve Wi-Fi kalibrasyonuna dokunmuyor. İlk kurulumdan sonra güncellemeler web arayüzünden yapılıyor.
- **2,4 GHz Wi-Fi düzeltmeleri.** Router yeniden başlatıldığında 2,4 GHz Wi-Fi kayboluyor, ancak fişi çekip takınca geri geliyordu; artık her açılışta geliyor. Ayrıca sürücü, çipin fabrika kalibrasyonunu tanımadığı için yok sayıyordu ve 2,4 GHz çok yavaştı. Bunu da düzelttik; yükleme hızı birkaç Mbit'ten 50 Mbit'in üzerine çıktı. iPhone gibi sık uykuya geçen telefonlarda indirmenin ara ara durması da artık yok.
- **Daha hızlı 5 GHz.** 5 GHz'de indirme yaklaşık 110 Mbit'te kalıyordu. Router'ın donanımsal NAT motorunu Wi-Fi trafiği için de çalıştırdık, kablolu sürücünün her paketi gereksiz yere kopyalamasını kaldırdık ve Wi-Fi işini işlemcinin ikinci çekirdeğine verdik. Şimdi 5 GHz'de 350 Mbit civarında indiriyoruz.
- **Telefon girişi.** Router'ın arkasındaki **PHONE** girişi OpenWrt'de hiç çalışmıyordu. Sürücüsünü yazdık. Artık evdeki sıradan telefonunuzu bu girişe takıp SIP hesabınızla kullanabiliyorsunuz: çevir sesi, zil, konuşma ve ekranda arayanın numarası.

Kısacası Archer C5v, OpenWrt ile evin ana router'ı olarak kullanılmaya hazır.

### Neler çalışıyor?

| | Durum |
| --- | --- |
| Kalıcı kurulum | ✅ Bir kez kurulur, router her açılışta OpenWrt ile gelir |
| Güncelleme | ✅ Web arayüzünden, seri kablo gerekmeden |
| Kablolu ağ (LAN / WAN) | ✅ Donanımsal NAT ile hat hızında (900 Mbit'lik hatta denendi) |
| 5 GHz Wi-Fi | ✅ Yaklaşık 350 Mbit indirme; aynı anda hem yayın yapar hem başka bir ağa bağlanabilir |
| 2,4 GHz Wi-Fi | ✅ Kalibrasyonla tam hızda, yeniden başlatmadan sonra da geliyor (bu projede düzeltildi) |
| Telefon: çevir sesi, tuşla arama, zil, konuşma | ✅ |
| Arayanın numarası ve saat telefon ekranında | ✅ Gigaset A270H ile denendi |
| Telefon ayar sayfası | ✅ LuCI → Hizmetler → Telefon (Türkçe ve İngilizce) |
| İkinci telefon girişi | ⏳ Henüz yok, şimdilik yalnızca 1. giriş çalışıyor |

### Cihazın içinde neler var?

| Parça | Ayrıntı |
| --- | --- |
| İşlemci | EcoNet EN751221, MIPS 34Kc 900 MHz |
| RAM | 128 MB |
| Depolama | 128 MB SPI-NAND (ESMT F50L1G41LB) |
| Ethernet | MT7530 Gigabit switch, WAN + LAN |
| Wi-Fi 5 GHz | MediaTek MT7612E (802.11ac) |
| Wi-Fi 2,4 GHz | MediaTek MT7592N (802.11n, mt7603 sürücüsü) |
| USB | 1 adet |
| Telefon | Microchip Le9642 SLIC, 2 analog telefon girişi (FXS) |
| Seri port | 3,3 V UART, 115200 8N1 |

### Kurulum

İlk kurulumu router'ın kartındaki seri port üzerinden yapıyoruz. Gözünüzü korkutmasın: adımlar belli, toplamda yarım saat kadar sürüyor ve bunun çoğu beklemekle geçiyor. Bir kez kurduktan sonra seri kabloya bir daha ihtiyacınız kalmıyor; sonraki güncellemeler web arayüzünden yapılıyor.

**Kısaca ne yapacağız?**
1. Kasayı açıp seri kabloyu bağlayacağız.
2. Kurulum dosyalarını USB belleğe kopyalayıp belleği router'a takacağız.
3. Seri kablodan router'a küçük bir kurulum sistemi göndereceğiz (yaklaşık 8 dakika).
4. Bu sistem USB bellekteki OpenWrt'yi açacak.
5. Tek komutla OpenWrt router'a yazılacak ve doğrulanacak.
6. Router'ı yeniden başlatacağız. Hepsi bu.

Aşağıda her adımı ayrıntılı anlattık.

> ⚠️ **Başlamadan önce:** Kurulum router'daki stok yazılımı siler. Bootloader'a, Wi-Fi kalibrasyonuna ve cihaz ayar bölümlerine dokunmuyoruz, yani Wi-Fi ayarları yerinde kalıyor. Yine de kasayı açıp karta bağlanıyorsunuz; sorumluluk sizde. Stok yazılıma geri dönme ihtimaliniz varsa önce yedek alın: [docs/backup.md](openwrt-archer-c5v/docs/backup.md) (ileri seviye).

**Neler lazım?**
- 3,3 V bir USB-TTL seri adaptör. CH340 ya da CP2102 gibi ucuz bir adaptör iş görür.
- FAT32 biçimli bir USB bellek
- Linux yüklü bir bilgisayar ve bir Ethernet kablosu
- [Releases](../../releases) sayfasındaki dosyalar

#### 1. Seri kabloyu bağlayın

Kasayı açın. Soğutucunun sol altında 4 delikli küçük bir konnektör göreceksiniz: **J1050**. Pinler soldan sağa **VCC, GND, RX, TX**.

![Archer C5v seri port pinleri (J1050)](openwrt-archer-c5v/docs/images/uart-pinout.webp)

Bağlantı çapraz yapılır: adaptörün **TX**'i router'ın **RX**'ine, adaptörün **RX**'i router'ın **TX**'ine gider. İki **GND** birbirine bağlanır.

**VCC'yi (3,3 V) bağlamayın.** Router kendi adaptöründen beslenir; seri adaptörden ayrıca güç vermek gereksizdir ve karta zarar verebilir.

Releases sayfasından indirdiğiniz dosyaların hepsini aynı klasörde tutun, örneğin **İndirilenler** klasöründe. Sonra bilgisayarda bir **Terminal** penceresi açın ve şu satırları tek tek yazın:
```sh
sudo apt install picocom lrzsz
cd ~/İndirilenler
sudo picocom -b 115200 --send-cmd "sx -vv -b" /dev/ttyUSB0
```
- İlk satır gereken iki programı kurar; bir kez yapmanız yeterli.
- İkinci satır, dosyaların durduğu klasöre geçer. Sisteminiz İngilizceyse klasörün adı `~/Downloads` olur. Bu önemli: 3. adımda dosyayı gönderirken picocom onu bu klasörde arayacak.
- Üçüncü satır seri terminali açar. Adaptör genelde `/dev/ttyUSB0` olarak görünür. `Terminal ready` yazısını görünce hazırsınız. Bu pencereyi kurulum bitene kadar kapatmayın.

picocom'dan çıkmak isterseniz `Ctrl-A`, ardından `Ctrl-X` tuşlarına basın.

> 💡 Ekranda `ÿÿÿ` gibi anlamsız karakterler görüyorsanız GND kablosu tam oturmamıştır. Bizim de başımıza geldi; kabloyu sıkıca takınca düzelir.

#### 2. USB belleği hazırlayın

Releases sayfasından şu dosyaları USB belleğe kopyalayın:
- `archer-c5v-usb-rootfs-v2.tar.gz` ve `archer-c5v-usb-rootfs-v2.tar.gz.sha256`
- `boot-openwrt-from-usb-v2.sh`
- `c5v-install-kernel.bin`, `c5v-install-ubi.bin` ve `c5v-install.sha256`
- `nand-install.sh`

`archer-c5v-installer-initramfs.bin` bilgisayarda kalsın; onu birazdan seri kablo üzerinden göndereceğiz. Belleği router'ın USB girişine takın.

#### 3. Küçük kurulum sistemini gönderin

Bu adımda `archer-c5v-installer-initramfs.bin` dosyasını seri kablo üzerinden router'a göndereceğiz. Her şeyi picocom penceresinde yapıyoruz.

**a) Açılışı durdurun.** Router'ın gücünü açın. Ekranda yazılar akmaya başlar başlamaz klavyede bir tuşa, örneğin Enter'a basın. Açılış durur ve ekranda `bldr>` yazısını görürsünüz. Bu, router'ın kendi açılış yazılımı (bootloader). Yetişemezseniz router'ı kapatıp açın ve yeniden deneyin.

**b) Router'a dosya geleceğini söyleyin.** Şunu yazıp Enter'a basın:
```
bldr> xmdm 80020000 454bc4
```
Baştaki `bldr>` kısmını siz yazmayın; o, router'ın ekrana koyduğu işaret. Siz yalnızca `xmdm 80020000 454bc4` yazıyorsunuz. Router artık dosyayı bekliyor. Hemen c adımına geçin.

**c) Dosyayı gönderin.**
1. **Ctrl** tuşunu basılı tutun, **A** tuşuna basın, sonra ikisini de bırakın. Ekranda hiçbir şey değişmez; bu normal.
2. Yine **Ctrl**'yi basılı tutun ve bu kez **S** tuşuna basın. Pencerenin en altında şu soru çıkar:
   ```
   *** file:
   ```
   picocom size hangi dosyayı göndereceğinizi soruyor.
3. Dosyanın adını yazın ve Enter'a basın:
   ```
   *** file: archer-c5v-installer-initramfs.bin
   ```
   picocom'u 1. adımda dosyaların olduğu klasörde açtığımız için yalnızca adını yazmak yeterli. Adın ilk birkaç harfini yazıp Tab'a basarsanız gerisi genelde kendiliğinden tamamlanır.

**d) Bekleyin.** Gönderim başlar ve ekranda gönderilen miktar yavaş yavaş artar. Yaklaşık 8 dakika sürer. Bu sırada kablolara dokunmayın ve bilgisayarın uykuya geçmesine izin vermeyin. Bitince `Transfer complete` ve `*** exit status: 0 ***` yazılarını görürsünüz. Enter'a basınca `bldr>` geri gelir.

**e) Gönderdiğimiz sistemi başlatın:**
```
bldr> jump 80020000
```

> 💡 Bir şey ters giderse:
> - **`*** file:` sorusu çıkmıyor:** Önce `Ctrl-A`'ya, sonra `Ctrl-S`'ye bastığınızdan emin olun.
> - **Dosya bulunamadı diyor:** picocom'u dosyaların olduğu klasörde açmamışsınız. Dosyanın tam yolunu yazın, örneğin `/home/kullaniciadi/İndirilenler/archer-c5v-installer-initramfs.bin`.
> - **Gönderim yarıda kaldı ya da `exit status` 0 değil:** Router'ı kapatıp açın ve a adımından yeniden başlayın. Router'a bir zararı olmaz.

<sub>`454bc4`, gönderilen dosyanın boyutudur (onaltılık). Kendi derlediğiniz bir dosyayı gönderecekseniz bu sayıyı `printf '%x\n' $(stat -c%s dosya.bin)` ile hesaplayın.</sub>

#### 4. USB bellekteki OpenWrt'yi açın

Birkaç saniye sonra ekranda `~ #` işaretini göreceksiniz. Aşağıdaki satırları **tek tek** yazıp her birinden sonra Enter'a basın:
```
usb-scan
mkdir -p /mnt/usb
mount -o ro /dev/sda1 /mnt/usb
/bin/busybox cp /mnt/usb/boot-openwrt-from-usb-v2.sh /boot-openwrt-from-usb-v2.sh
. /boot-openwrt-from-usb-v2.sh
```
Son satır USB bellekteki OpenWrt'yi başlatır. Bu ekranda `exit` yazmayın; yazarsanız router yeniden başlar ve 3. adıma dönmeniz gerekir.

#### 5. OpenWrt'yi router'a kalıcı olarak yazın

Asıl iş bu adımda. OpenWrt açılınca seri ekranda Enter'a basın ve şunları yazın:
```
mkdir -p /mnt/usb && mount /dev/sda1 /mnt/usb
sh /mnt/usb/nand-install.sh /mnt/usb
```
Betik önce dosyaların sağlam olduğunu kontrol eder, sonra yazar, en sonda da yazdıklarını geri okuyup karşılaştırır. Her şey yolundaysa en sonda **`INSTALL-OK`** yazısını görürsünüz.

Başka bir şey çıkarsa router'ı yeniden başlatmayın. Ekrandaki çıktıyı kopyalayıp bir [issue](../../issues) açın, birlikte bakalım.

#### 6. Yeniden başlatın, hepsi bu!

```
reboot
```
Router artık OpenWrt ile açılıyor. Bilgisayarınızı bir LAN girişine bağlayıp tarayıcıdan `http://192.168.1.1` adresine girin. Kullanıcı adı `root`, şifre henüz yok. İlk iş olarak **Sistem → Yönetim** sayfasından bir şifre koyun.

Seri kabloyu çıkarıp kasayı kapatabilirsiniz.

### Güncelleme

Yeni bir sürüm çıktığında seri kabloya gerek yok. Releases'tan `...-squashfs-sysupgrade.bin` dosyasını indirip **Sistem → Yedekle/Yükle** sayfasından yükleyin. Ayarlarınız ve telefon dosyanız korunur.

### İnternet bağlanmıyorsa: WAN ayarı

Türkiye'de altyapılar WAN tarafında VLAN kullanıyor. İnternet gelmiyorsa büyük ihtimalle sebep budur. **Ağ → Arayüzler → wan → Cihaz** alanını altyapınıza göre seçin:
- Türk Telekom altyapısı: `eth0.35`
- Superonline altyapısı: `eth0.2`

### Telefonu bağlama

1. Telefonu router'ın **PHONE** girişine takın.
2. **Hizmetler → Telefon** sayfasına SIP sağlayıcınızın verdiği sunucu, kullanıcı adı ve şifreyi girin. **Etkin**'i işaretleyip kaydedin.
3. Ahizeyi kaldırın, çevir sesini duyacaksınız. Numarayı çevirin ve 4 saniye bekleyin ya da `#` tuşuna basın.

**Bir not:** Telefon çipini başlatan küçük bir dosya var (`c5v-fxs.bin`). Bu dosya her cihaza özel ve Microchip lisansı nedeniyle burada paylaşamıyoruz. Kendi cihazınızın stok yazılımından bir kez üretmeniz yeterli. Nasıl yapılacağı burada anlatılıyor: [docs/phone.md](openwrt-archer-c5v/docs/phone.md).

### Kendiniz derlemek isterseniz

```sh
./scripts/feeds update -a && ./scripts/feeds install -a
make menuconfig   # EcoNet / EN751221 / TP-Link Archer C5v
make -j$(nproc)
```
Telefonla ilgili paketler şunlar:
- `kmod-c5v-fxs`: sürücü
- `c5v-phone`: baresip modülü ve servis
- `luci-app-c5v-phone`: ayar sayfası

İşin teknik tarafını merak ediyorsanız: [docs/fxs-analysis.md](openwrt-archer-c5v/docs/fxs-analysis.md).

### Teşekkürler

- Archer C5v için ilk OpenWrt portunu hazırlayan **Emre Yavuzalp**
- OpenWrt projesi ve EcoNet platformu üzerinde çalışan geliştiriciler
- [baresip](https://github.com/baresip/baresip)

Bir sorun yaşarsanız ya da bir şey önermek isterseniz [issue](../../issues) açmaktan çekinmeyin.

Kaynak dosyalar kendi lisanslarını korur (OpenWrt: GPL-2.0). Yazılım olduğu gibi sunulur, herhangi bir garanti verilmez.

---

## English

This repository helps you install OpenWrt permanently on the TP-Link Archer C5v and use it every day without worries. We started from Emre Yavuzalp's first OpenWrt port for the Archer C5v, filled in the missing pieces, and turned the install into a guide anyone can follow step by step.

**What we did**

- **A clear and safe install.** With a serial cable and a USB stick you install OpenWrt permanently to the router's own flash (NAND). The install script reads back and verifies everything it writes, and leaves the bootloader and the Wi-Fi calibration alone. After the first install, upgrades go through the web interface.
- **2.4 GHz Wi-Fi fixes.** After a reboot the 2.4 GHz Wi-Fi used to disappear and only came back after unplugging the router; now it comes up on every boot. The driver also didn't recognize the chip's factory calibration and ignored it, which made 2.4 GHz very slow. That's fixed too: upload went from a few Mbit/s to over 50 Mbit/s. Downloads no longer stall now and then on phones that doze off often, like the iPhone.
- **Faster 5 GHz.** Downloads on 5 GHz used to top out around 110 Mbit/s. We put the router's hardware NAT engine to work for Wi-Fi traffic too, stopped the wired driver from needlessly copying every packet, and gave the Wi-Fi work to the CPU's second core. 5 GHz now downloads at about 350 Mbit/s.
- **The phone jack.** The **PHONE** jack on the back did nothing under OpenWrt. We wrote a driver for it. You can now plug in your ordinary home phone and use it with a SIP account: dial tone, ringing, talking, and the caller's number on the display.

In short, with OpenWrt the Archer C5v is ready to be your main home router.

### What works

| | Status |
| --- | --- |
| Permanent install | ✅ Install once; the router boots OpenWrt every time |
| Upgrades | ✅ From the web interface, no serial cable needed |
| Wired network (LAN / WAN) | ✅ Line speed with hardware NAT (tested on a 900 Mbit/s line) |
| 5 GHz Wi-Fi | ✅ About 350 Mbit/s download; can run an access point and join another network at the same time |
| 2.4 GHz Wi-Fi | ✅ Full speed with calibration, and comes back after a reboot (fixed in this project) |
| Phone: dial tone, keypad dialing, ringing, talking | ✅ |
| Caller's number and time on the phone's display | ✅ Tested with a Gigaset A270H |
| Phone settings page | ✅ LuCI → Services → Phone (English and Turkish) |
| Second phone jack | ⏳ Not yet; only jack 1 works for now |

### What's inside

| Part | Details |
| --- | --- |
| CPU | EcoNet EN751221, MIPS 34Kc 900 MHz |
| RAM | 128 MB |
| Storage | 128 MB SPI-NAND (ESMT F50L1G41LB) |
| Ethernet | MT7530 Gigabit switch, WAN + LAN |
| Wi-Fi 5 GHz | MediaTek MT7612E (802.11ac) |
| Wi-Fi 2.4 GHz | MediaTek MT7592N (802.11n, mt7603 driver) |
| USB | 1 port |
| Phone | Microchip Le9642 SLIC, 2 analog phone jacks (FXS) |
| Serial | 3.3 V UART, 115200 8N1 |

### Installation

The first install goes through the serial port on the router's board. Don't let that put you off: the steps are clear, the whole thing takes about half an hour, and most of that is waiting. Once it's done you won't need the serial cable again, because later upgrades go through the web interface.

**The short version**
1. Open the case and connect the serial cable.
2. Copy the install files to a USB stick and plug it into the router.
3. Send a small installer to the router over the serial cable (about 8 minutes).
4. The installer starts OpenWrt from the USB stick.
5. One command writes OpenWrt to the router and verifies it.
6. Reboot. That's it.

Each step is explained in detail below.

> ⚠️ **Before you start:** This erases the router's stock firmware. The bootloader, the Wi-Fi calibration and the device config areas are left alone, so your Wi-Fi calibration stays in place. You are still opening the case and connecting to the board, so you do this at your own risk. If you might want to go back to the stock firmware, make a backup first: [docs/backup.md](openwrt-archer-c5v/docs/backup.md) (advanced).

**What you need**
- A 3.3 V USB-TTL serial adapter. A cheap CH340 or CP2102 adapter does the job.
- A USB stick formatted as FAT32
- A Linux computer and an Ethernet cable
- The files from the [Releases](../../releases) page

#### 1. Connect the serial cable

Open the case. To the lower left of the heatsink you'll find a small 4-hole header: **J1050**. From left to right the pins are **VCC, GND, RX, TX**.

![Archer C5v serial header pinout (J1050)](openwrt-archer-c5v/docs/images/uart-pinout.webp)

The wiring is crossed: the adapter's **TX** goes to the router's **RX**, and the adapter's **RX** goes to the router's **TX**. Connect **GND** to **GND**.

**Do not connect VCC (3.3 V).** The router runs from its own power supply; feeding power from the serial adapter is unnecessary and can damage the board.

Keep all the files you downloaded from the Releases page in one folder, for example **Downloads**. Then open a **Terminal** window on the computer and type these lines one at a time:
```sh
sudo apt install picocom lrzsz
cd ~/Downloads
sudo picocom -b 115200 --send-cmd "sx -vv -b" /dev/ttyUSB0
```
- The first line installs the two programs you need; you only do it once.
- The second line moves into the folder with the files. This matters: in step 3 picocom will look for the file to send in this folder.
- The third line opens the serial terminal. The adapter usually shows up as `/dev/ttyUSB0`. When you see `Terminal ready`, you're set. Keep this window open until the install is done.

To quit picocom, press `Ctrl-A`, then `Ctrl-X`.

> 💡 If you see garbage like `ÿÿÿ` on the screen, the GND wire isn't making good contact. It happened to us too; pushing the wire in firmly fixes it.

#### 2. Prepare the USB stick

Copy these files from the Releases page to the USB stick:
- `archer-c5v-usb-rootfs-v2.tar.gz` and `archer-c5v-usb-rootfs-v2.tar.gz.sha256`
- `boot-openwrt-from-usb-v2.sh`
- `c5v-install-kernel.bin`, `c5v-install-ubi.bin` and `c5v-install.sha256`
- `nand-install.sh`

Leave `archer-c5v-installer-initramfs.bin` on the computer; you'll send it over the serial cable in a moment. Plug the stick into the router's USB port.

#### 3. Send the small installer

In this step you send `archer-c5v-installer-initramfs.bin` to the router over the serial cable. Everything happens in the picocom window.

**a) Stop the boot.** Power on the router. As soon as text starts scrolling, press a key, for example Enter. Booting stops and you'll see the `bldr>` prompt. This is the router's own boot loader. If you miss it, power the router off and on and try again.

**b) Tell the router a file is coming.** Type this and press Enter:
```
bldr> xmdm 80020000 454bc4
```
Don't type the `bldr>` part yourself; that's the prompt the router prints. You only type `xmdm 80020000 454bc4`. The router is now waiting for the file. Go straight on to step c.

**c) Send the file.**
1. Hold **Ctrl**, press **A**, then let go of both. Nothing changes on the screen; that's normal.
2. Hold **Ctrl** again and this time press **S**. This question appears at the bottom of the window:
   ```
   *** file:
   ```
   picocom is asking which file to send.
3. Type the file name and press Enter:
   ```
   *** file: archer-c5v-installer-initramfs.bin
   ```
   Because you started picocom in the folder with the files in step 1, the name alone is enough. Type the first few letters and press Tab, and the rest usually fills in by itself.

**d) Wait.** The transfer starts and the amount sent slowly goes up on the screen. It takes about 8 minutes. Don't touch the cables and don't let the computer go to sleep. When it's done you'll see `Transfer complete` and `*** exit status: 0 ***`. Press Enter and `bldr>` comes back.

**e) Start what you just sent:**
```
bldr> jump 80020000
```

> 💡 If something goes wrong:
> - **The `*** file:` question doesn't appear:** make sure you pressed `Ctrl-A` first, then `Ctrl-S`.
> - **It says the file isn't found:** picocom wasn't started in the folder with the files. Type the full path, for example `/home/yourname/Downloads/archer-c5v-installer-initramfs.bin`.
> - **The transfer stopped halfway or `exit status` isn't 0:** power the router off and on and start again from step a. This does no harm to the router.

<sub>`454bc4` is the size of the file being sent, in hex. If you send a file you built yourself, compute it with `printf '%x\n' $(stat -c%s file.bin)`.</sub>

#### 4. Start OpenWrt from the USB stick

After a few seconds you'll see a `~ #` prompt. Type the lines below **one at a time**, pressing Enter after each:
```
usb-scan
mkdir -p /mnt/usb
mount -o ro /dev/sda1 /mnt/usb
/bin/busybox cp /mnt/usb/boot-openwrt-from-usb-v2.sh /boot-openwrt-from-usb-v2.sh
. /boot-openwrt-from-usb-v2.sh
```
The last line starts OpenWrt from the USB stick. Don't type `exit` here; if you do, the router reboots and you have to go back to step 3.

#### 5. Write OpenWrt to the router

This is where the real work happens. Once OpenWrt is up, press Enter on the serial console and run:
```
mkdir -p /mnt/usb && mount /dev/sda1 /mnt/usb
sh /mnt/usb/nand-install.sh /mnt/usb
```
The script first checks that the files are intact, then writes them, and finally reads everything back and compares it. If all went well, it ends with **`INSTALL-OK`**.

If you see anything else, don't reboot. Copy the output and open an [issue](../../issues), and we'll look at it together.

#### 6. Reboot, and you're done!

```
reboot
```
The router now boots OpenWrt. Plug your computer into a LAN port and open `http://192.168.1.1` in a browser. The user name is `root` and there is no password yet. First thing, set one under **System → Administration**.

You can unplug the serial cable and close the case.

### Upgrades

New releases don't need the serial cable. Download `...-squashfs-sysupgrade.bin` from Releases and upload it under **System → Backup / Flash Firmware**. Your settings and your phone file are kept.

### No internet? Check the WAN setting

Turkish providers use a VLAN on the WAN side, so if the internet doesn't come up, that's the most likely cause. Under **Network → Interfaces → wan → Device**, pick the one for your line:
- Türk Telekom lines: `eth0.35`
- Superonline lines: `eth0.2`

### Connecting the phone

1. Plug the phone into the router's **PHONE** jack.
2. On **Services → Phone**, enter the server, user name and password from your SIP provider. Tick **Enabled** and save.
3. Lift the handset and you'll hear a dial tone. Dial the number, then wait 4 seconds or press `#`.

**One thing to know:** a small file starts up the phone chip (`c5v-fxs.bin`). It is specific to each device, and Microchip's license doesn't let us share it here. You only need to create it once, from your own device's stock firmware. Here's how: [docs/phone.md](openwrt-archer-c5v/docs/phone.md).

### Building it yourself

```sh
./scripts/feeds update -a && ./scripts/feeds install -a
make menuconfig   # EcoNet / EN751221 / TP-Link Archer C5v
make -j$(nproc)
```
These are the phone packages:
- `kmod-c5v-fxs`: the driver
- `c5v-phone`: the baresip module and service
- `luci-app-c5v-phone`: the settings page

If you're curious about the technical side: [docs/fxs-analysis.md](openwrt-archer-c5v/docs/fxs-analysis.md).

### Thanks

- **Emre Yavuzalp**, who made the first OpenWrt port for the Archer C5v
- The OpenWrt project and everyone working on the EcoNet platform
- [baresip](https://github.com/baresip/baresip)

If you run into a problem or have an idea, feel free to open an [issue](../../issues).

Source files keep their own licenses (OpenWrt: GPL-2.0). This software is provided as is, without any warranty.
