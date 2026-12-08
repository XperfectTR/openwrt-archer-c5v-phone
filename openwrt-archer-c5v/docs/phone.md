# Analog telefon portu (FXS) / Analog phone port

[Türkçe](#türkçe) · [English](#english)

## Türkçe

Archer C5v'nin PHONE portuna normal bir analog ya da kablosuz (DECT) telefon bağlayıp SIP hesabıyla arama yapabilirsiniz.

### Çalışanlar

- Ahize kaldırılınca çevir sesi (450 Hz) duyulur.
- Tuşlu (DTMF) numara çevirme. Son tuştan 4 sn sonra ya da `#` ile arama başlar.
- Gelen aramada telefon çalar. Ahize kaldırılınca cevaplanır, kapatılınca kapanır.
- Arayan numara ve tarih/saat ekranda görünür (Bell 202 FSK, Gigaset A270H ile denendi).
- Görüşme sırasında tuşlar (IVR menüleri için) RFC 2833 ile iletilir.
- Ayarlar LuCI'de: **Hizmetler → Telefon**. Sayfa Türkçe ve İngilizce.

Şimdilik yalnızca 1. telefon portu kullanılıyor.

### Paketler

| Paket | İçerik |
| --- | --- |
| `kmod-c5v-fxs` | Le9642 SLIC sürücüsü: ZSI veriyolu, ahize algılama, zil, PCM ses (DMA) |
| `c5v-phone` | baresip modülü `c5vfxs`, `/etc/config/c5v-phone`, servis |
| `luci-app-c5v-phone` | LuCI sayfası |

### Cihaza özel başlatma dosyası (önemli)

SLIC'in güç, kalibrasyon ve hat profilleri Microchip'in VP-API kütüphanesinden geliyor. Bu veriler lisans gereği burada dağıtılmıyor. Sürücü bu verileri `/lib/firmware/c5v-fxs.bin` dosyasından okuyor. Herkes bu dosyayı **kendi cihazının stok yazılımından** üretir:

1. Stok firmware'deki `spi.ko`, `pcm1.ko` ve `slic3.ko` dosyalarını alın. Kaynak: stok rootfs, `/lib/modules/`.
2. PC'de [tools/kmod-emu](../tools/kmod-emu/) emülatörüyle stok başlatma kodunu çalıştırın. Emülatör, router'daki `zsi-server` üzerinden gerçek çipe konuşur ve MPI kaydını çıkarır (`record-line-states.py`).
3. Kayıttan blob'u üretin: [tools/fxs-blob/make-fxs-blob.py](../tools/fxs-blob/make-fxs-blob.py).
4. Çıkan dosyayı router'da `/lib/firmware/c5v-fxs.bin` olarak kaydedin.

Bu dosya cihaza özeldir. Paylaşmayın, depoya eklemeyin.

Teknik ayrıntılar: [fxs-analysis.md](fxs-analysis.md).

## English

Plug a regular analog or DECT phone into the PHONE port and use it with a SIP account.

### What works

- Dial tone (450 Hz) when the handset is lifted.
- DTMF dialing. The call starts 4 s after the last digit, or immediately on `#`.
- Incoming calls ring the phone. Lifting the handset answers the call, hanging up ends it.
- Caller ID with date and time (Bell 202 FSK, tested with a Gigaset A270H).
- In-call digits are sent as RFC 2833, for IVR menus.
- Settings are in LuCI under **Services → Phone**, in English and Turkish.

Only the first phone port is used for now.

### Device-specific init blob (important)

The SLIC power, calibration and line profiles come from Microchip's VP-API. That data is not distributed here. The driver loads it from `/lib/firmware/c5v-fxs.bin`, which you generate from **your own device's stock firmware**:

1. Take `spi.ko`, `pcm1.ko` and `slic3.ko` from the stock rootfs (`/lib/modules/`).
2. On a PC, run the stock init code in the [tools/kmod-emu](../tools/kmod-emu/) emulator. It talks to the real chip through `zsi-server` on the router and records the MPI trace (`record-line-states.py`).
3. Build the blob from the trace with [tools/fxs-blob/make-fxs-blob.py](../tools/fxs-blob/make-fxs-blob.py).
4. Save it on the router as `/lib/firmware/c5v-fxs.bin`.

The blob is specific to your device. Do not share it or add it to the repository.
