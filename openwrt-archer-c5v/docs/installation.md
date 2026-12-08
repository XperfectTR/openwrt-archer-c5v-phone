# İlk kurulum durumu

Bu kart için denenmiş kalıcı ilk kurulum prosedürü henüz yok. Factory dosyası 4 MiB kernel alanını ve UBI içeriğini birleştirir. Cihazın stok web yükleyicisinin doğruladığı kapsayıcı ve politika henüz incelenmedi. Sysupgrade için OpenWrt bölüm düzeni gerekir.

Önce [UART komutlarını](bootloader.md) kaydedin, [yazmasız RAM teşhisini](ramboot.md) doğrulayın ve [stok yedeğini](backup.md) alın. İlk kalıcı kurulum, geri dönüş yolu doğrulandıktan sonra açık onay gerektirir.

## Bu kartta Bootbase incelemesi

2023-04-19 EN751221 free bootbase, çalışan stok firmware varken `imginfo` komutunda okunabilir olmayan `os1` metni ve `tclinux_slave` bulunamadı mesajı verdi. Stok Linux açılışı ve NAND yedeği iki ayrı slotu doğruluyor. Bu komutun çıktısı slotların yokluğu veya bozukluğu olarak yorumlanmamalı.

Yedekteki boot bölümünün `0x10000` ofsetinde 155.312 bayta açılan LZMA stage 2 bulundu. Çıkarılan stage 2 içinde `imginfo` yolunun `os1:%s` için 32 baytlık alan kopyaladığı görülüyor. Stok başlığındaki karşılık gelen baytların çoğu yazdırılabilir değil. Ayrı soğuk açılış yolu 512 bayt başlık okuyor, load/entry ile kernel offset ve uzunluğunu kullanıyor. HWID farkının tek başına doğrudan NAND soğuk açılışını engellediği gösterilmedi. Stok web ve HTTP doğrulama yolları bundan ayrı.

İlk yükleme için mevcut açık işler, tam OpenWrt'nin cihazda kararlı açılışı, kernel+UBI NAND yazma düzeni ile bootloader LZMA yolunun doğrulanması ve yedekten güvenli geri dönüş yoludur.
