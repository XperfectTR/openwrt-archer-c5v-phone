# Derleme sonuçları

OpenWrt SNAPSHOT `r0-c56b188`, Linux 6.18.34-1. Normal derleme ve küçük RAM imajı derlemesi sıfır çıkış koduyla tamamlandı. Kullanıcı hesabı, Ubuntu 24.04.4 LTS ve sekiz paralel iş kullanıldı. Kaynak ağacında sürücü veya yama değişikliği yapılmadı.

- İlk ağ denemesinde DNS erişimi engellendi. Ağ erişimiyle feed klonları alındı.
- Yeni feed başlarında bu ağaçta bulunmayan `include/rust-package.mk` bağımlılıkları görüldü. Feed'ler ilk port commit'i tarihine sabitlendi. Bazı kullanılmayan paket uyarıları kaldı. Özgün zapret, Argon, usbutils ve Simple LuCI çevirileri çözümlenmedi. Manifest, gerçekten kurulan paketleri gösterir.
- Geciken musl arşivi OpenWrt aynasından alındı ve beklenen hash ile doğrulandı.
- Disk alanı için tamamlanmış bazı host, araç zinciri ve paket ara ağaçları, içerikleri doğrulanan arşivlere alındı. Bu arşivler `/tmp/archer-c5v-logs` altında. Linux firmware arşivi SHA256 doğrulamasından sonra hedefte kullanılmayan açılmış üretici dizinleri kaldırıldı. İndirilen arşiv ve kullanılan Realtek dosyaları duruyor.
- İlk küçük kurtarma derlemesi doğru kernel dosyasını üretti, ancak toplama betiği ham imajı yanlış dizinde aradı. Betik `arch/mips/boot/vmlinuz.bin` yoluna düzeltildi ve tekrar başarılı çalıştı.
- GitHub Actions iş akışı yalnızca şablon olarak hazırlandı. Bu çıktılar yerel derlemeden geliyor.

## Dosyalar

| Çıktı | Bayt | SHA256 |
| --- | ---: | --- |
| [archer-c5v-recovery-initramfs.bin](../artifacts/archer-c5v-recovery-initramfs.bin) | 3,916,168 | `24eec86732b1091de7fdd8c5c28a3d63967cc0fcad30a6f8dc6dac347778cd46` |
| [archer-c5v-recovery.dtb](../artifacts/archer-c5v-recovery.dtb) | 8,600 | `fe238acb0fb43691519b986f2cf99b51fe98d912121b04498489f1f1970e5755` |
| [archer-c5v.dtb](../artifacts/archer-c5v.dtb) | 8,592 | `33b320a5d62c8f2facf35066702f8572419816fbb24df7964ca400c5177b24c4` |
| [config.buildinfo](../artifacts/config.buildinfo) | 7,408 | `822da9b3e8ac12f2bbebd269dd477d127f2953110df2113d5b5938e1365eba7b` |
| [feeds.buildinfo](../artifacts/feeds.buildinfo) | 487 | `2e70642d65b6ca8cdd68643fd045f1be1a66d190b886f969220ba7f106efc5d2` |
| [firmware.config](../artifacts/firmware.config) | 326,814 | `0ffdbe7699f742ac12737356412ce24c52dc649b7b4e0671e8b2ba01b49465ba` |
| [initramfs-kernel.config](../artifacts/initramfs-kernel.config) | 106,736 | `e53e2af5a094a7776d2be35941ba0ac3c301b54cf36c37273b667d2380bb7291` |
| [initramfs-zboot.elf](../artifacts/initramfs-zboot.elf) | 15,119,024 | `b3077f590bd528cb279a4d6a6a396d734d98ee951b6cd7c5f459428ba5dfc9b5` |
| [kernel-raw.bin](../artifacts/kernel-raw.bin) | 3,272,944 | `549d84af9cab18a2cca9df64fae19dbd4b0a9259784a37679c6140d5bf7a4759` |
| [kernel-tplink-v2.bin](../artifacts/kernel-tplink-v2.bin) | 3,313,476 | `f241e7340317aa859d849a522c4e34e382ef264d3654299e569d252c395108ce` |
| [kernel.elf](../artifacts/kernel.elf) | 10,992,468 | `fdcaab5ea52704841b8c14c104c553169daa7aa36bee8be98cfddc7f0df72c27` |
| [kernel.lzma](../artifacts/kernel.lzma) | 3,312,964 | `c2abbc4e77901ba9a1286419467d8695d93f4215000c71b815c1ae04bf12bec8` |
| [openwrt-econet-en751221-tplink_archer-c5v-initramfs-kernel.bin](../artifacts/openwrt-econet-en751221-tplink_archer-c5v-initramfs-kernel.bin) | 15,059,120 | `e94a40979457f02a71fa959f9285c8e30f7d3a2cf228efc3b302e8a894f272a1` |
| [openwrt-econet-en751221-tplink_archer-c5v-squashfs-factory.bin](../artifacts/openwrt-econet-en751221-tplink_archer-c5v-squashfs-factory.bin) | 18,612,224 | `ead7b8f8b42eaf170c5e4b5848ba3f9fa117f51a82b967f44f0e6f4b70681ec6` |
| [openwrt-econet-en751221-tplink_archer-c5v-squashfs-sysupgrade.bin](../artifacts/openwrt-econet-en751221-tplink_archer-c5v-squashfs-sysupgrade.bin) | 16,333,067 | `37bfaf7af83893f7365144f695bbe55c24c4afe3c770b2a0e8411ae4a29af739` |
| [openwrt-econet-en751221-tplink_archer-c5v.manifest](../artifacts/openwrt-econet-en751221-tplink_archer-c5v.manifest) | 9,320 | `96f12f2bfad6c919f7b0bf8821f6549a67e50a3f32078ca5d646498686157e8d` |
| [profiles.json](../artifacts/profiles.json) | 8,219 | `7ed81edbb9f2139c199a2e93d56e1ec8e085969fe586513b946b64b49fc12378` |
| [recovery-root.cpio](../artifacts/recovery-root.cpio) | 1,692,160 | `42fb67356cfbd7045c8fae87b60558b12b5d9ba949f9150a6dece35ca6b0a15a` |
| [recovery-zboot.elf](../artifacts/recovery-zboot.elf) | 3,976,064 | `731e3f6dec3b2661206ea5f0ac5ede94e65913f4e1a7155983fe4c1889d8dee2` |
| [recovery.config](../artifacts/recovery.config) | 106,581 | `2ff3d32e42dead318f50906ec8938cfa3d6d3e4855b202001fc0a29517e4979b` |
| [rootfs.ubi](../artifacts/rootfs.ubi) | 14,417,920 | `36598ee4dd5e91ef3ac514e202fd90fc29dd9de0bafa58d7abb932ca07d850af` |
| [version.buildinfo](../artifacts/version.buildinfo) | 11 | `e5539141892c7671edfbb1ebc07df90e08e4fb37271f4eb0f74dd8fd1bdcb9f1` |

[İmaj inceleme günlüğü](../logs/image-analysis.log), [recovery ELF incelemesi](../logs/recovery-analysis.log), [sysupgrade metadata](../logs/sysupgrade-metadata.json) ve [UBI hacimleri](../logs/ubi-layout.log) yerel çıktıdan türetildi.
