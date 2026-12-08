# Stok NAND ve OpenWrt karşılaştırması

USB yedeğinin SHA256 değeri doğrulandı. Orijinal 138.412.032 baytlık sayfa+OOB dosyası değiştirilmedi. Analiz için 2048 bayt veri ve 64 bayt OOB olarak ayrılan sayfalardan 128 MiB veri görünümü oluşturuldu. Stok dosyalar yerel geçici dizinde incelendi. Yapılandırma içeriği, cihaz kimlikleri, özel anahtarlar ve kişisel bilgiler bu rapora alınmadı.

## Boot ve kalibrasyon

| Alan | Stok slot 1 | Stok slot 2 | Derlenen OpenWrt factory |
| --- | --- | --- | --- |
| Başlık sözcüğü | `03000003` | `03000003` | `03000000` |
| HWID | `0x6e8b1d01` | `0x6e8b1d01` | `0x0b473502` |
| HWREV / ek revizyon | `0x00050004 / 1` | `0x00050004 / 1` | `0x0006007c / 0` |
| Kernel load / entry | `0x80002000 / 0x80006530` | aynı | `0x80020000 / 0x80020000` |
| Kernel başlığına göre rootfs offset | `0x200000` | `0x200000` | `0xffffffff` |
| Rootfs | SquashFS 4.0 LZMA, 2023 | SquashFS 4.0 LZMA, 2022 | UBI içinde SquashFS |

Factory profilindeki HWID/HWREV değerleri kaynak ağacındaki VR1200v v2 profiliyle aynı. Bu fiziksel C5v'nin iki stok slotundaki kimlikler farklı. Bootloader başlık doğrulaması araştırılmadan stok web veya HTTP recovery ile factory yüklenmemeli. Yalnızca kimlik alanlarını değiştirmek imza, kapsayıcı, çift slot ve NAND yerleşimi uyumluluğunu sağlamaz.

Yedekte fiziksel blok 1023'ün ilk dört baytı `42 4d 54 01`, yani BMT v1 imzası. Radyo bölümü başında `92 75` ve +`0x8000` konumunda `62 76` bulunuyor. Bunlar OpenWrt DTS'indeki iki kalibrasyon konumuyla uyuşuyor.

## Özellikler

| Özellik | Kanıt ve açık iş |
| --- | --- |
| NAND ve USB | Salt okunur RAM açılışı, 128 MiB NAND ve FAT32 USB'ye tam ham yedek fiziksel olarak doğrulandı. UBI üzerine kalıcı açılış ve geri yükleme denenmedi. |
| Ethernet ve PPE | MT7530 ve PPE başlatıldı. Dört LAN portu, WAN VLAN/RJ45, PPPoE, IPv6 ve gerçek akış hızlandırması fiziksel trafikle sınanmalı. |
| Wi-Fi | İki PCIe aygıtı ve stok EEPROM konumları doğrulandı. Stok `mt7603eap.ko` ve `mt7662e_ap.ko` kullanıyor. OpenWrt mt76 sürücülerini içeriyor. İki AP'nin başlatılması, istemci bağlantısı ve trafik henüz sınanmadı. |
| USB dosya sistemleri | Normal manifest exFAT ve NTFS3 içeriyor. FAT32 modülü derlenmişti ancak normal imaja seçilmemişti. Tam OpenWrt RAM imajına FAT32 modülü ve autoload dosyası eklendi. |
| USB çevre birimleri | Stokta yazıcı, USB seri modem ve QMI sürücüleri var. Normal OpenWrt imajında RNDIS ve CDC Ethernet/NCM mevcut. QMI, USB seri modem ve yazıcı desteği bu manifestte yok. |
| LuCI ve ağ servisleri | LuCI, Dropbear ve ksmbd paketleri var. Tam RAM imajında LAN DHCP, web girişi, dosya paylaşımı ve firewall işlevleri sınanmalı. |
| Tuşlar ve LED'ler | Reset DTS'de tanımlı. Wi-Fi tuşu portta bilerek devre dışı. Geliştirici WPS GPIO'sunda kararsız okuma bildirmiş. Kart üzerindeki tuş ve LED davranışı fiziksel test bekliyor. |
| Analog telefon FXS | Stok açılışında Le9642, Le9662, ZSI ve iki FXS kanalı görülüyor. Stokta `fxs3`, `fxs3_silicon`, `DSPCore`, `acodec_x` ve `foip` modülleri var. Bunlar Linux 2.6.36 için. Mevcut 6.18.34 portunda PCM/SLIC sürücüsü yok. |

[Archer XR500v'nin EcoNet FXS çalışması](https://github.com/Cris7015/xr500v-openwrt) PCM/ZSI sürücüsü için inceleme adayı. XR500v'deki Le9642 profilleri, pin bağları ve telefon hattı elektrik ayarları bu C5v kartında doğrulanmadan kullanılmamalı.

## Tam OpenWrt RAM testi

Tam kullanıcı alanı, LuCI ve radyo sürücüleriyle ayrı bir XZ zboot imajı üretildi. Tek çağrılı XZ açıcı çıkış belleğini sözlük olarak kullanıyor. Bu imajda açıcı heap'i 256 KiB ve derleme betiği ELF yükleme segmentinin açılan kernel ile çakışmasını denetliyor. BMT başlatma ve otomatik UBI bağlama devre dışı, MTD bölümleri salt okunur. Kernel ve kullanıcı alanı fiziksel cihazda henüz başlatılmadı.

İlk testte izole bir LAN bağlantısında LuCI ve iki radyo denetlenir. Ardından LAN/WAN portları, VLAN'lar, DHCP, IPv6, PPPoE, akış hızlandırması ve fiziksel tuşlar sınanır. Kalıcı kurulum ve FXS geliştirmesi ayrı doğrulama gerektirir.

Tam RAM imajı `artifacts/archer-c5v-full-openwrt-initramfs.bin`, 15.213.432 bayt, SHA256 `e693ce9a7e88db6b967fa3dffec1eefc204fabae25282034af3088ac6047efe4`. Açıcı segmenti `0x80fe25f0` adresinde bitiyor. İç kernel `0x81000000` adresinde başlıyor. XMODEM için `xmdm 80020000 e82378`. Aktarımdan sonra `memrl 80020000` → `00808025`, `memrl 80ea2374` → `697a6500`. Başarılı aktarımın ardından elle `jump 80020000` girilir.
