# İlk açılışın incelenmesi

Kullanıcının stok UART kaydı 19 Nisan 2023 tarihli EN751221 free bootbase 1.1 banner'ını ve bir saniyelik komut modu penceresini doğruluyor. Stok LZMA kernel hedefi `0x80002000`, stok entry `0x80006530`. Bu adresler stok başlığından gelir. Komut listesi aynı cihazın UART çıktısından alındı. XMODEM RAM alımı, RAM okuma ve adrese atlama komutları mevcut. `httpd` listeleniyor, kurtarma davranışı doğrulanmadı. Kart etiketi ve revizyonunu kaydedin. Önce GND ve TX'i ve lojik seviyeyi ölçün. İlk kayıt için adaptör RX'ini kart TX'ine, GND'yi GND'ye bağlayın. VCC ve adaptör TX'i açık kalsın.

```bash
python3 openwrt-archer-c5v/tools/flash.py detect
python3 openwrt-archer-c5v/tools/flash.py info /dev/ttyUSB0 boot.log
```

Kayıt çalışırken cihazı açın. Boot banner'ı ve NAND/MTD satırları için stok Linux açılışını bekleyin. Paylaşmadan önce MAC ve seri numarası gibi değerleri gözden geçirin.

[Maxis C5v kaydı](https://gist.github.com/Anime4000/4dd729dc405a9e3897eec36121184992) 128 MiB RAM ve bir EN751221 free bootbase gösteriyor. Aynı logdaki flash 16 MiB SPI NOR. Eldeki kartın 128 MiB SPI NAND kullandığı kendi açılış kaydından doğrulandı.

[EcoNet UART belgesi](https://github.com/cjdelisle/econet-linux-wiki/blob/main/bootloader.md) benzer cihazda XMODEM ve RAM'e atlamayı gösteriyor. C5v için komut, adres aralığı, transfer uzunluğu, başlangıç kodu ve NAND davranışı doğrulama bekliyor. HTTP recovery, TFTP, stok web, stok shell ve harici programlayıcıyla ilk yükleme için eldeki kartta doğrulanmış yöntem yok. [VC220-G3u tartışması](https://github.com/cjdelisle/OpenWrt-EN751221-Builds/issues/2) başka donanım ve operatör varyantlarını kapsıyor.

Stok yedeği için fiziksel ve BMT üzerinden mantıksal okumaların kapsamını kaydedin. Harici okumada sayfa, OOB/ECC ve kötü blok işaretlerini belgeleyin. Yedeklerin SHA256 değerlerini kaydedin ve bağımsız tekrar okumasıyla karşılaştırın. Geri yükleme yöntemi çip ve stok düzen doğrulaması bekliyor.

İlk RAM denemesinin komutları ve aktarım kontrolleri [RAM teşhis belgesinde](ramboot.md) yer alıyor.

| Yöntem | Bu karttaki kanıt |
| --- | --- |
| UART XMODEM ve RAM jump | Seri port, komut modu, `xmdm` ve `jump` doğrulandı. 3.916.168 baytlık kurtarma imajının aktarımı ve Linux kabuğuna açılışı doğrulandı. Üst RAM aktarım sınırı ölçülmedi. |
| Bootloader HTTP recovery | `httpd` komutu mevcut. Sunucunun adresi ve kabul ettiği kapsayıcı bilinmiyor. |
| Ethernet TFTP | Bu bootloader için doğrulama yok. |
| Stok web arayüzü | Derlenen factory dosyasındaki başlık ayrı bir kernel başlığı. Stok web yükleyicisinin bunu kabul ettiği gösterilmedi. |
| Stok Linux shell | Stok getty giriş istemi görüldü. Yetkili bir shell oturumu ve yükleme komutu doğrulanmadı. |
| Harici programlayıcı | NAND ailesi biliniyor. Programlayıcı, bağlantı, ECC/OOB ve geri yükleme doğrulaması bekliyor. |
| Stok yedek ve geri yükleme | MTD sınırları ve BMT/BBT v1 kayıtta görüldü. Dump ve geri yükleme testi yok. |

[EcoNet referans kaynakları](https://github.com/cjdelisle/EN751221-Linux26) eski kernel ve bootloader kodunu içeriyor. [EN751221 imaj deposu](https://github.com/cjdelisle/OpenWrt-EN751221-Builds) ve [upstream platform PR'ı](https://github.com/openwrt/openwrt/pull/19021) diğer cihazların portlarını belgeliyor. [TP-Link firmware araçları](https://github.com/jqssun/tplink-firmware-tools) farklı TP-Link kapsayıcılarının incelenmesine yardımcı olur. Portun [issue #1](https://github.com/EmreYavuzalp/openwrt-tplink-archer-c5v/issues/1) içeriği araştırma sırasında erişilebilir değildi.
