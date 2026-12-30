![Charge80](akilli-sarj-kesici/images/banner.png)

# Charge80 – Smart Charge Limiter

**STM32-based smart charge limiter that stops phone charging at 80% to extend Li-ion battery life.**

*Telefonun Li-ion pilini %80'de koruyan, STM32 tabanlı akıllı şarj kesici.*

Cihaz USB adaptör ile telefon arasına takılır. Şarj akımını ve gerilimini ölçer, pil hedef doluluğa (%80 / %90 / %100) ulaşınca bir MOSFET ile şarjı keser. Telefonun gerçek pil yüzdesi Bluetooth ile alınır. Bağlantı yoksa CC/CV şarj eğrisindeki akım düşüşünden doluluk tahmin edilir.

## Gerçek cihaz
<p align="center">
  <img src="akilli-sarj-kesici/images/cihaz.jpg" width="45%">
  <img src="akilli-sarj-kesici/images/kutu_ici.jpg" width="45%">
</p>

## Neden?
Li-ion piller uzun süre %100'de ve yüksek gerilimde beklediğinde daha hızlı yıpranır. Telefonu gece boyunca şarjda bırakmak pilin hep %100'de kalması demek. Bu cihaz, telefon modelinden ve işletim sisteminden bağımsız olarak şarjı istenen seviyede durdurur.

## Özellikler
- INA219 ile akım ve gerilim ölçümü (0,1 mA çözünürlük)
- IRLZ34N MOSFET ile telefonun GND hattından şarjı kesme (10k pull-down ile arıza anında kapalı kalır)
- İki tespit yöntemi:
  - **Bluetooth:** Android uygulaması pil yüzdesini HC-05 üzerinden gönderir
  - **Akım tabanlı (yedek):** `I < k · I_max` koşulu 30 sn sürerse şarj biter
- 128×64 OLED ekranda anlık akım, gerilim, hedef ve durum
- Aşırı akım, yüksek ve düşük gerilim korumaları
- Ölçümlerin CSV olarak bilgisayara aktarılması (USART2)

## Blok diyagram
![Blok diyagram](akilli-sarj-kesici/docs/sekiller/blok.png)

## Donanım
| Parça | Görev |
|---|---|
| STM32F407G-DISC1 | Ana denetleyici |
| INA219 modülü | Akım/gerilim ölçümü (I²C, 0x40) |
| SSD1306 0,96" OLED | Ekran (I²C, 0x3C) |
| HC-05 | Telefonla Bluetooth haberleşme (9600 baud) |
| IRLZ34N + 10 kΩ | Şarjı açıp kapatan anahtar |
| 2 × USB breakout | Adaptör girişi ve telefon çıkışı |
| 5 V / 2,1 A adaptör | Güç kaynağı (QC/hızlı şarj değil) |

### Pin bağlantıları
| STM32 | Bağlantı |
|---|---|
| PB6 / PB9 | I2C1 SCL / SDA → INA219, OLED |
| PB10 / PB11 | USART3 TX / RX → HC-05 RXD / TXD |
| PA2 / PA3 | USART2 → CP2102 (PC, isteğe bağlı) |
| PE7 | MOSFET gate |
| PA0 | Kullanıcı butonu (hedef değiştir / yeniden başlat) |
| PD12–PD15 | LED'ler: yeşil bitti, turuncu şarj, kırmızı hata, mavi BT |

> Çıkış USB kartında **D+ ve D− birbirine bağlanmalıdır**. Bazı telefonlar bu olmadan şarjı kabul etmiyor.

## Klasörler
| Klasör | İçerik |
|---|---|
| `firmware/` | STM32 kaynak kodları (`Core/Src`, `Core/Inc`) |
| `pcb/` | Gerber dosyaları ve etiketli PCB görselleri |
| `enclosure/` | 3B baskı kutu (gövde ve kapak, 3MF) |
| `android-app/` | MIT App Inventor projesi (`.aia`) ve pil okuma sayfası |
| `docs/` | Proje raporu (PDF) ve şekiller |
| `images/` | Cihazın fotoğrafları |

## Yazılımı derleme
1. STM32CubeIDE'de **STM32F407G-DISC1** için yeni proje aç (Board Selector).
2. Çevre birimlerini [firmware/README.md](akilli-sarj-kesici/firmware/README.md) dosyasındaki gibi ayarla ve kodu üret.
3. `firmware/Core/Inc` ve `firmware/Core/Src` içindeki dosyaları projenin aynı klasörlerine kopyala.
4. Derle ve ST-LINK ile yükle.

## Bluetooth protokolü
| Yön | Mesaj | Anlamı |
|---|---|---|
| Telefon → cihaz | `56\n` | Pil yüzdesi %56 |
| Telefon → cihaz | `H80\n`, `H90\n`, `H100\n` | Hedefi değiştir |
| Telefon → cihaz | `R\n` | Şarjı yeniden başlat |
| Cihaz → telefon | `SARJ EDIYOR \| 1.20 A \| 5.01 V \| Hedef %80 \| Pil %56` | Her saniye durum satırı |

## Akış diyagramı
<p align="center"><img src="akilli-sarj-kesici/docs/sekiller/akis.png" width="60%"></p>

## PCB ve kutu
<p align="center">
  <img src="akilli-sarj-kesici/pcb/eleman_tarafi.png" width="45%">
  <img src="akilli-sarj-kesici/enclosure/kutu_gorunum.png" width="45%">
</p>

- Tek yüzlü PCB, 76,2 × 71,1 mm. Ütü (toner transfer) yöntemiyle üretildi.
- Kutu: 209 × 125 × 50 mm, PLA, desteksiz basılır. Kapak 4 adet M3 × 10 mm havşa başlı vidayla kapanır.

## Uyarı
Bu proje bir öğrenci projesidir. Telefonunuza ya da adaptörünüze bağlamadan önce devreyi kontrol edin. Sorumluluk kullanıcıya aittir.

## Lisans
[MIT](akilli-sarj-kesici/LICENSE)
