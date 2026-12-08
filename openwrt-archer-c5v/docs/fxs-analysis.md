# Analog telefon (FXS) stok sürücü analizi

## ✅ 8 Aralık 2026: Le9642 OpenWrt 6.18'den ZSI üzerinden okundu (RCN/PCN = `08 75`)

Stok modüller Unicorn emülatöründe (`chip id 0x00070000`) çalıştırılıp MMIO yazmaları kaydedildi. Doğrulanmış sıra:

1. Pinmux (stok `pcm1`/`slic3` init): `0x1FA20104 = 0x2000`, `0x1FA200D8 = 1`, `0x1FA20148 |= 0xC`.
2. PCM saati (stok `pcm1` init, DMA hariç): `0x1FB00834` bit 11 darbesi (PCM soft reset), `0x1FBD0040 = 0x0F000000`, timeslot `+0x04..+0x20` = `bc301020 bc301020 bc501040 bc501040 bc701060 bc701060 bc901080 bc901080`, `0x1FBD0000 = 0xF5071306`. DMA register'ları (`+0x34/+0x38`, `+0x40` bit0) yazılmadı.
3. SLIC reset (stok `SPI_Reset`, interface tipi 1 = ZSI): `0x1FB00094 = (v & ~0xF) | 5`; `0x1FB00834` bit 0 darbesi, sonra bit 17 darbesi (5 ms). **Bu çipte reset GPIO/"LED 46" ile değil SCU reset register'ıyla yapılıyor.**
4. ZSI: `0x1FBD1010 = 0x19`; her işlemde cfg `(v & 0xE0FFFFEF) | 0x0F000010`; önce **EC `0x4A 0x01`**, sonra komut + `0x06` NOOP + okuma.

Araçlar: [tools/zsi-probe.sh](../tools/zsi-probe.sh) (`setup` + okuma), [tools/slic-mpi.sh](../tools/slic-mpi.sh) (`0x1FBD4000` SPI motoru; interface tipi 3/SPI yolu, bu kartta kullanılmıyor). Emülatör: [tools/kmod-emu](../tools/kmod-emu/).

Stok sonraki adım (log): `VP886_R_OPCOND` yaz/oku testi (`0x47`), sonra `le9662_deviceInit` + kalibrasyon. Bunların MPI dizisi de emülatörle çıkarılabilir.

### ✅ Tam init + kalibrasyon + ahize algılama (8 Aralık 2026)

- Stok `slic3.ko` VP-API'si PC'de emülatörde çalıştırıldı; `ZSI_bytes_write/read` SSH stdio köprüsüyle ([tools/zsi-server](../tools/zsi-server/zsi-server.c), ağ portu açmaz) gerçek çipe yönlendirildi.
- `le9662_deviceVerify` (yaz/oku `0x47` testi geçti) ve `le9662_deviceInit` gerçek çipte: `CountryCode=Default` (devInfo+4 = `-2`), "Calibration completed on both lines", 1088 MPI işlemi, ~5,4 s. Timeslot FXS-0=2, FXS-1=3.
- `VpSetLineState(line, 0 /*STANDBY*/)` iki hatta başarılı (line ctx = slic3 `.bss + 18964 + ch*8`).
- Ahize: sinyal register'ı `0x4F` (4 bayt, okununca latch'li bitler temizlenir); **bayt0 bit0 = hat 0 off-hook**. Kablosuz telefon ana ünitesiyle 5 aç/kapa doğru algılandı. Bayt3 `0x08` ≈30 s'de bir periyodik bayrak.
- MPI kayıtları (stok profil baytları içerir, yayınlanmaz): `archer-c5v-stock-nand/voice/mpi-init-trace.txt`.
- Not: emülatörde `le9662_eventProcess` kesme bayrağı olmadan çipi okumaz; stokta bunu ISR/zamanlayıcı ayarlıyor.

### ✅ Kernel sürücüsü `kmod-c5v-fxs` (8 Aralık 2026)

- Kaynak: `package/kernel/c5v-fxs/` (GPL-2.0). Stok kod ya da profil baytı içermiyor. Çipi `/lib/firmware/c5v-fxs.bin` içindeki MPI dizisini uygulayarak başlatıyor.
- Blob kullanıcının kendi stok firmware'inden üretiliyor: `tools/fxs-blob/make-fxs-blob.py TRACE OUT init=0:6.291 ring0=6.292:6.305 standby0=11.310:11.322`. Kaynak kayıt `mpi-ring-trace.txt`.
- Sürücü sırasıyla: pinmux, PCM saati, SLIC reset, ZSI kimlik kontrolü (`08 75`), blob `init` (~6 s, iş kuyruğunda). Ardından 20 ms'de bir `0x4F` okuyor.
- sysfs `/sys/devices/platform/c5v-fxs/`:
  - `status`, `signal`
  - `line0_hook`: poll edilebilir, değişimde uevent gönderir
  - `line0_state`: `ring` / `standby` yazılır
- Doğrulandı: zil 2×, ahize 5 aç-kapa algılandı. Router'da `/etc/modules.d/95-c5v-fxs` ile açılışta yükleniyor.
- Blob v2 (`mpi-states-combined.txt`) iki hat için şu bölümleri içeriyor: `init`, `talk`, `active`, `standby`, `ring`, `disconnect`. Hat durumu komutları: `56 23` + `70 00` = talk (ses açık), `56 23` + `70 c0` = active, `de 00 56 04 70 c0` = standby, `56 07` = ring, `56 00` = disconnect.

### ✅ PCM ses yolu (8 Aralık 2026)

- Register haritası stok `pcm1` `regMap` tablosundan alındı:
  - `+0x00` ctrl
  - `+0x04..0x10` tx timeslot, `+0x14..0x20` rx timeslot
  - `+0x24` ISR (okununca temizlenir; bit 0x7c0 hata)
  - `+0x28` IMR
  - `+0x2c` / `+0x30` tx/rx polling
  - `+0x34` / `+0x38` halka tabanları
  - `+0x3c` halka yapılandırması: `0x9f` = 15 descriptor, 9 word adım
  - `+0x40` DMA (bit0/bit1 etkin)
- Descriptor (36 B):
  - w0 = bit31 OWN (DMA'ya ait), [23:16] kanal maskesi, [9:0] örnek sayısı (80)
  - w1..w8 = her kanalın tampon fiziksel adresi (kanal başına 160 B)
- Örnekler 16 bit lineer, 8 kHz, big-endian (CPU'nun yerel sırası).
- Timeslot register'ları: kanal k → `0xbc..1000 + 0x20*k` (tx ve rx aynı değer). **FXS-0 = PCM kanal 2** (doğrulandı). FXS-1 büyük olasılıkla kanal 3.
- Stok IRQ 12 (tc3162 numaralandırması). Sürücü şimdilik IRQ kullanmıyor; kthread 2–3 ms'de bir halkaları yokluyor.
- Sürücü `/dev/fxs-pcm0..3` aygıtlarını sunuyor (read/write/poll, ham s16be). sysfs'e eklenenler:
  - `tone` (`"425 0x4"` biçiminde)
  - `rxlevel`
  - `pcmstat`
- Doğrulandı: 425 Hz ton ahizede duyuldu. Konuşma kanal 2'de alındı. Yankı testinde 3 s kayıt geri çalındı ve ses net duyuldu.
- Eksik: ring-trip, hat 1 testi, yankı giderme/kazanç, IRQ tabanlı zamanlama.

### ✅ SIP telefonu (8 Aralık 2026)

- **Paketler:**
  - `c5v-phone` (`package/telephony/baresip-mod-c5vfxs/`): baresip modülü `c5vfxs`, UCI `/etc/config/c5v-phone`, init betiği. Init betiği `/var/etc/c5v-phone/{config,accounts}` dosyalarını üretip `baresip -f` ile çalıştırıyor.
  - `luci-app-c5v-phone`: Hizmetler → Phone sayfası (durum, SIP hesabı, Caller ID seçimi).
- **Modülün yaptıkları:**
  - Ahize kalkınca 450 Hz çevir sesi verir. DTMF'i Goertzel ile algılar (20 ms blok, 2 blok kararlı). Son tuştan 4 s sonra ya da `#` ile arar.
  - Ringback 1/4 s, meşgul 0,5/0,5 s.
  - Gelen aramada zil cadence'ı 2 s çal / 4 s sus.
  - Ahize kalkınca cevaplar, kapanınca kapatır. Görüşme sırasında DTMF'i RFC 2833 ile iletir.
  - Kendisi meşgulken gelen aramaya 486 döner.
- **Caller ID:**
  - Bell 202 FSK, MDMF (0x80, tarih/saat + numara), ilk zilden 600 ms sonra OHT (`talk` bölümü = `56 23 70 00`) üzerinden gönderiliyor.
  - Gigaset A270H ile doğrulandı. Sinyal seviyesi genliği 10000 (5000 okunmadı). ETSI V.23 okunmadı.
  - **Dikkat:** PCM hattında yaklaşık 200 ms gecikme var (15 descriptor halkası + fifo). Hat, FSK bittikten 700 ms sonra standby'a alınmalı, yoksa mesajın sonu kesiliyor.
- **Doğrulananlar:**
  - Ticari bir SIP sağlayıcısına kayıt (200 OK).
  - Gelen arama + Caller ID + cevaplama.
  - DTMF `12345` algılama.
  - Router internete 5 GHz Wi-Fi istemci modu (wwan) üzerinden çıkıyor (mt76 STA+AP aynı radyoda).

Aşağıdaki ilk analiz notlarında "LED 46 reset" ve `0x1FB00094 → 5` yorumları bu sonuçlarla düzeltildi.

Kaynak: stok rootfs slot 1 (`/lib/modules`, `/etc/init.d/rcS`, `voip_loader`) ve stok UART açılış log'u. Modüller semboller silinmeden derlenmiş (Linux 2.6.36, MIPS32r2, MT_SMTC). Stok ikili dosyalar ve profil baytları yerelde `/tmp/archer-stock-audit/voice/` içinde tutuluyor. Bunlar bu depoya eklenmez.

## Stok yükleme sırası (rcS)

```
insmod sys_mod.ko
insmod DSPCore.ko
insmod pcm1.ko              # PCM denetleyici + DMA
insmod lec.ko               # yankı giderici
insmod spi.ko               # SLIC kontrol veriyolu (SPI/ZSI/ISI), /dev/spi
insmod slic3.ko type=ZSI    # VP-API-II + çip sürücüleri, slicFuncTab
voip_loader                 # /dev/spi ile çipi tanır -> insmod fxs3.ko slic1=le9642 slic2=le9642
insmod ksocket.ko ortp.ko acodec_x.ko foip.ko
voip_server &
```

## Donanım

| Öğe | Değer | Kanıt |
| --- | --- | --- |
| SLIC | Microsemi/Microchip Le9642 (2 kanal, miSLIC, Vp886 ailesi) | `le9642_deviceVerify RCNPCN success!` |
| Kullanılan sürücü yolu | `le9662` fonksiyonları (`slicFuncTab` indeks 7) | `init slicFunc slic1:7 slic2:7`, `le9662 Init .Calibration completed on both lines` |
| Kontrol arayüzü | ZSI, cihaz sayısı 1, kanal sayısı 2 | `init mod-slic3,interface:ZSI,devNum:1,gpio:2000` |
| PCM timeslot | FXS-0 → 2, FXS-1 → 3 | UART log |
| Kütüphane | VP-API-II, Vp886 (`Vp886*` 431 fonksiyon) | `slic3.ko` sembolleri |

## ZSI denetleyici register haritası

Taban `0x1FBD1000` (KSEG1 `0xBFBD1000`), ZSI arayüz `n` için `+ n*0x2000`, `n < 2`.

| Ofset | İşlev | Kullanım |
| --- | --- | --- |
| `+0x00` | Yapılandırma | `v = (v & 0xE0FFFFEF) | 0x0F000010` her işlemden önce |
| `+0x04` | TX veri | 1 bayt yaz |
| `+0x08` | Kontrol/durum | bit0 = RX başlat; bit1 = TX bitti (yaz-1-temizle); bit2 = RX hazır (yaz-1-temizle) |
| `+0x0C` | RX veri | 1 bayt oku |

Yazma: cfg → komut baytı yaz, bit1'i bekle (2 µs yoklama), temizle → 10 µs → her veri baytı için aynı.
Okuma: cfg → komut baytı → 10 µs → `0x06` (VP-API NOOP) → her bayt için bit0 kur, bit2'yi bekle, `+0x0C` oku, bit2 temizle.

Diğer register'lar:

- `0x1FB00064` üst 16 bit: çip kimliği. `0x0007`/`0x0008` değerlerinde SPI-SLIC yolu farklı davranıyor.
- `0x1FB00094` bit[3:0]: SLIC arayüz/pinmux seçimi. Tip 1 veya 3 → `0x5`, tip 2 → `0xF`, diğerleri → `0`.
- `0x1FA20104`, `0x1FA20148`: `slic3` init sırasında ZSI moduna göre yazılıyor (`0x6000`/`0x2000`, `|0x400`, `|0xC`). Tam anlamı açık iş, büyük olasılıkla saat/pin ayarı.
- `0x1FBC0000`: eski SPI flash denetleyicisi. Yalnızca SPI tipindeki SLIC için kullanılıyor, ZSI'de kullanılmıyor.

6.18 portu NAND için `0x1FA10000` (`airoha,en7523-spi`) kullanıyor. ZSI bloğu bundan ayrı olduğu için NAND ile çakışma beklenmiyor.

## PCM denetleyici

Taban `0x1FBD0000` (`dmaEnable`: `+0x00`, `+0x40`, `+0x4B4`, `+0x4B8`). Descriptor tabanlı DMA, `request_threaded_irq`. `pcm1.ko` init `0x1FBF0000` (sistem/saat) ve `0x1FB00000` SCU register'larına da dokunuyor. IRQ numarası ve tam register düzeni sonraki adımda çıkarılacak.

## SLIC reset

`SLIC_Reset`, `tcledctrl` LED soyutlamasında **LED indeks 46** kullanıyor: kapalı 10 ms → açık 50 ms → kapalı 10 ms. Gerçek GPIO numarası kernel LED tablosunda. Stok sistem çalışırken `/proc/tc3162/` altından veya `ledGetGpio(46)` çıktısından okunmalı (açık iş).

## Kartın profil seti (le9662 yolu)

| VP-API profili | Stok sembol | Boyut |
| --- | --- | --- |
| Device | `LE9662_DEV_PROFILE_47UH` | 48 B |
| AC (600 Ω) | `AC_FXS_VE960_RF14_600R_DEF` | 80 B |
| DC feed | `DC_FXS_VE960_ABS100V_DEF` | 15 B |
| Ringing | `RING_VE960_ABS100V_DEF` | 22 B |
| Metering | `METER_LE9662_12KHZ` | 12 B |

Hepsi `0x0C` (Vp886) başlığıyla başlıyor. Ülke tablosu `le9662_country_mapping` içinde. Güç kaynağı ABS/47 µH tasarımı. XR500v veya başka kartların güç profilleri bu karta uygulanmamalı.

## 6.18 için sürücü planı

1. **ZSI erişim testi:** Kullanıcı alanından `/dev/mem` ya da küçük bir modülle `0x1FBD1000` register'ları üzerinden çipe `0x73` (RCN/PCN okuma) gönderip yanıtı almak. Önce reset GPIO'su ve `0x1FB00094`/`0x1FA20104` ayarları yapılmalı.
2. **ZSI SPI denetleyici sürücüsü:** Linux `spi_controller` olarak yazmak. Böylece Le9642, SPI aygıtı olarak DTS'de tanımlanır.
3. **SLIC sürücüsü:** VP-API-II'nin lisansı stok kodun dağıtımını kısıtlıyor. Seçenekler: (a) Microchip'ten VP-API-II'yi resmi olarak almak, (b) Vp886 MPI komutlarını belgelerden ve gözlenen trafikten minimal bir sürücüye dönüştürmek (hat durumu, zil, ahize algılama, PCM timeslot).
4. **PCM DMA sürücüsü:** ALSA ASoC veya basit bir karakter aygıtı. Timeslot 2/3, 8 kHz, büyük olasılıkla 16 bit lineer veya G.711.
5. **Kullanıcı alanı:** Asterisk `chan_*` ya da baresip ses modülü.

İlk somut test: stok firmware çalışırken telnet/seri kabuktan reset GPIO'sunu ve `0x1FB00094`, `0x1FA20104`, `0x1FA20148`, `0x1FBD1000` register değerlerini okuyup kaydetmek. OpenWrt'de aynı değerleri ayarlayıp çip kimliğini okumak.
