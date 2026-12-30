# Firmware

STM32CubeIDE, HAL kütüphanesi. Kod `main.c`'ye dokunmadan ayrı dosyalarda tutulur: `main.c` yalnızca `App_Init()` ve `App_Loop()` çağırır.

| Dosya | İçerik |
|---|---|
| `app.c/.h` | Durum makinesi, karar algoritması, Bluetooth çözümleyici, ekran ve seri çıktılar |
| `ina219.c/.h` | INA219 sürücüsü (config 0x199F, akım = ham/10 mA, gerilim = (ham>>3)·4 mV) |
| `ssd1306.c/.h` | OLED sürücüsü, 5×7 yazı tipi |
| `ds3231.c/.h` | RTC sürücüsü (son donanımda kullanılmıyor, modül bulunamazsa atlanır) |

## CubeMX ayarları
| Birim | Ayar |
|---|---|
| I2C1 | PB6 SCL, PB9 SDA, 100 kHz |
| USART3 | PB10 TX, PB11 RX, 9600 baud, **NVIC global interrupt açık** |
| USART2 | PA2 TX, PA3 RX, 115200 baud |
| TIM2 | Prescaler 8399, Period 4999 (500 ms), **interrupt açık** |
| GPIO | PE7 çıkış (`MOSFET_CTRL`), PE8 çıkış (`BUZZER`, kullanılmıyor), PD12–PD15 LED'ler, PA0 `GPIO_EXTI0` |
| I2S2 | **Kapalı** (PB10'u USART3'e bırakmak için) |

`HAL_TIM_PeriodElapsedCallback`, `HAL_GPIO_EXTI_Callback` ve UART geri çağırmaları `app.c` içindedir; `main.c`'de tekrar tanımlanmamalıdır.

## Ayarlanabilir değerler (`app.c`)
| Sabit | Değer | Anlamı |
|---|---|---|
| `CIHAZ_ESIK_mA` | 50 | Bunun altı "cihaz yok" |
| `MAX_AKIM_mA` | 2500 | Aşırı akım sınırı |
| `MIN_GERILIM_mV` | 4000 | Düşük gerilim (6 ardışık örnek) |
| `MAX_GERILIM_mV` | 5500 | Yüksek gerilim sınırı |
| `BEKLEME_ORNEK` | 60 | Eşik altında bekleme (60 × 500 ms = 30 sn) |
| `BT_GECERLILIK_ms` | 30000 | BT yüzdesinin geçerlilik süresi |
