# UART

Seri port, kartta soğutucunun sol altındaki 4 delikli **J1050** konnektörüdür. Pin sırası soldan sağa: **VCC, GND, RX, TX**. Ayarlar: 3,3 V, 115200 8N1, akış kontrolü kapalı.

Bağlantı: GND–GND, adaptör TX → router RX, adaptör RX → router TX. **VCC'yi bağlamayın.**

The serial port is the 4-hole header **J1050**, to the lower left of the heatsink. Pin order from left to right: **VCC, GND, RX, TX**. Settings: 3.3 V, 115200 8N1, no flow control.

Wiring: GND–GND, adapter TX → router RX, adapter RX → router TX. **Do not connect VCC.**

![UART pinout (J1050)](images/uart-pinout.webp)

Bkz. / See: [bootloader.md](bootloader.md).
