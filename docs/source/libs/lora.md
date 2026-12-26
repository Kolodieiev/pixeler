### Радіомодулі LoRa (`lora/`)

Бібліотека `src/lib/lora/` надає уніфікований пакетний інтерфейс `pixeler::ILoRa` для радіомодулів Ebyte через UART та SPI:

| Компонент | Призначення | Інтерфейс |
| :--- | :--- | :--- |
| **[`ILoRa`](lora/ilora.md)** | Спільний абстрактний інтерфейс пакетного обміну та радіопараметрів. | — |
| **[`ILoRaUart`](lora/ilora_uart.md)** | Спільна реалізація UART-драйверів (`UartPinConfig`, M0/M1, AUX, фреймінг CRC-8). | UART |
| **[`LRE32`](lora/lre32.md)** | Драйвер Ebyte E32-433T (SX1278), 32 канали, FEC, payload до 54/58 Б. | UART |
| **[`LRE220T`](lora/lre220t.md)** | Драйвер Ebyte E220-400T (LLCC68), 84 канали, 16-біт ключ, LBT, payload до 196/200 Б. | UART |
| **[`LRE22M`](lora/lre22m.md)** | Драйвер Ebyte E22-400M30S (SX1268 + PA/LNA + TCXO), ручні SF/BW/CR, RSSI/SNR, payload до 255 Б. | SPI |

::: {warning}
* Завжди підключайте відповідну антену до початку передачі та дотримуйтесь дозволених частот, смуги й потужності у вашій країні.
* Однакові номінальні пресети чи номери каналів різних сімейств модулів не гарантують сумісності в ефірі.
:::

```{toctree}
:maxdepth: 1
:hidden:

lora/ilora.md
lora/ilora_uart.md
lora/lre32.md
lora/lre220t.md
lora/lre22m.md
```
