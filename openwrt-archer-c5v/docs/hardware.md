# Donanım

Portun DTS uyumlu kimliği `tplink,archer-c5v` ve ailesi EN751221. DTS 128 MiB RAM tanımlar, NAND denetleyicisini ve harici MT7530 Ethernet anahtarını etkinleştirir. Port README'si MIPS 34Kc, 900 MHz, big-endian, 128 MiB SPI NAND, MT7592N ve MT7612EN bildirir. Derleme ABI'si `mips_24kc`; VPE/SMP desteği 6.18 yama serisinde ve alt hedef kernel konfigürasyonunda etkin. PPE/FOE desteği `package/kernel/econet-eth` yamalarında bulunuyor.

Kart üzerindeki yonga işaretleri, SPI NAND geometrisi ve bootloader kimliği bu cihazdan henüz ölçülmedi. Archer C5, Archer C5v, operatör ve kart revizyonu bilgilerini ayrı kaydedin.
