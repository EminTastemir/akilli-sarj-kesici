/* Akilli Sarj Kesici - ana uygulama
 *
 * Calisma prensibi:
 *  - TIM2 her 500 ms'de bir bayrak kaldirir, olcum ana dongude yapilir.
 *  - INA219'dan gerilim (mV) ve akim (mA) okunur, 8 ornekli ortalama alinir.
 *  - Sarj boyunca gorulen en yuksek akim I_max saklanir.
 *  - Akim, I_max * k degerinin altinda 30 sn (60 ornek) kalirsa MOSFET kapatilir.
 *      hedef %80 -> k = 0,85   hedef %90 -> k = 0,50   hedef %100 -> k = 0,10
 *  - HC-05'ten yuzde geliyorsa (son 30 sn icinde) karar gercek yuzdeye gore verilir.
 *  - Buton: hedefi degistirir (%80 -> %90 -> %100). Sarj durmus ya da hata varsa
 *    butona basmak sarji yeniden baslatir.
 *  - USART2 (CP2102) uzerinden her olcum bilgisayara CSV olarak gonderilir.
 */
#include "app.h"
#include "main.h"
#include "ina219.h"
#include "ssd1306.h"
#include "ds3231.h"
#include <stdio.h>
#include <string.h>

extern I2C_HandleTypeDef  hi2c1;
extern TIM_HandleTypeDef  htim2;
extern UART_HandleTypeDef huart2;   /* CP2102 -> bilgisayar */
extern UART_HandleTypeDef huart3;   /* HC-05 Bluetooth      */

/* ---- Pin tanimlari (CubeIDE etiketi yoksa bu degerler kullanilir) ---- */
#ifndef MOSFET_CTRL_Pin
#define MOSFET_CTRL_Pin       GPIO_PIN_7
#define MOSFET_CTRL_GPIO_Port GPIOE
#endif
#ifndef LD3_Pin                       /* turuncu: sarj ediyor */
#define LD3_Pin       GPIO_PIN_13
#define LD3_GPIO_Port GPIOD
#endif
#ifndef LD4_Pin                       /* yesil: hedefte durdu */
#define LD4_Pin       GPIO_PIN_12
#define LD4_GPIO_Port GPIOD
#endif
#ifndef LD5_Pin                       /* kirmizi: hata */
#define LD5_Pin       GPIO_PIN_14
#define LD5_GPIO_Port GPIOD
#endif
#ifndef LD6_Pin                       /* mavi: Bluetooth verisi geliyor */
#define LD6_Pin       GPIO_PIN_15
#define LD6_GPIO_Port GPIOD
#endif
#define BUTON_PIN     GPIO_PIN_0      /* PA0, mavi kullanici butonu */
#ifndef BUZZER_Pin                    /* PE8: aktif buzzer (1 = ses) */
#define BUZZER_Pin       GPIO_PIN_8
#define BUZZER_GPIO_Port GPIOE
#endif

/* ---- Ayarlar ---- */
#define CIHAZ_ESIK_mA      50      /* bunun ustu: cihaz takili */
#define MAX_AKIM_mA        2500    /* bunun ustu: hata */
#define MIN_GERILIM_mV     4000    /* adaptor varken bunun alti (surekli): hata */
#define MAX_GERILIM_mV     5500    /* bunun ustu: hemen hata, telefonu korur */
#define DUSUK_V_ORNEK      6       /* 6 x 500 ms = 3 sn surekli dusukse hata */
#define ADAPTOR_YOK_mV     1000    /* bunun alti: adaptor takili degil */
#define MIN_IMAX_mA        300     /* karar icin gereken en dusuk I_max */
#define BEKLEME_ORNEK      60      /* 60 x 500 ms = 30 sn */
#define BT_GECERLILIK_ms   30000   /* BT verisi 30 sn icinde gelmeliydi */
#define ORT_N              8       /* hareketli ortalama ornek sayisi */

/* NPN transistorlu surme: GPIO=1 -> NPN iletim -> gate GND -> MOSFET acik */
#define SARJ_AC()   HAL_GPIO_WritePin(MOSFET_CTRL_GPIO_Port, MOSFET_CTRL_Pin, GPIO_PIN_SET)
#define SARJ_KES()  HAL_GPIO_WritePin(MOSFET_CTRL_GPIO_Port, MOSFET_CTRL_Pin, GPIO_PIN_RESET)

typedef enum { DURUM_SARJ, DURUM_BITTI, DURUM_HATA } Durum;

static volatile uint8_t  olcum_zamani = 0;
static volatile uint8_t  buton_basildi = 0;
static volatile uint32_t son_basma_ms = 0;

static volatile uint8_t  bt_bayt;
static volatile uint8_t  bt_yuzde = 0;
static volatile uint8_t  bt_alindi = 0;
static volatile uint32_t bt_son_ms = 0;
static volatile uint16_t bt_sayi = 0;
static volatile uint8_t  bt_hane = 0;
static volatile uint8_t  bt_mod = 0;          /* 0: yuzde, 1: hedef komutu (H) */
static volatile uint8_t  bt_hedef_istek = 0;  /* telefondan gelen yeni hedef */
static volatile uint8_t  bt_yeniden = 0;      /* telefondan "R": sarji yeniden baslat */

static uint8_t ina_var = 0, oled_var = 0, rtc_var = 0;

static Durum   durum = DURUM_SARJ;
static uint8_t hedef = 80;
static int32_t ort_tampon[ORT_N];
static uint8_t ort_indis = 0, ort_dolu = 0;
static int32_t I_max = 0;
static uint16_t esik_sayac = 0;
static uint8_t  dusuk_v_sayac = 0;
static uint32_t ornek_no = 0;
static const char *mesaj = "";

/* ---- Buzzer (beklemesiz) ---- */
static uint8_t  bz_kalan = 0, bz_acik = 0;
static uint16_t bz_sure = 0;
static uint32_t bz_zaman = 0;

static void buzzer_baslat(uint8_t adet, uint16_t ms)
{
  bz_kalan = adet; bz_sure = ms; bz_acik = 0;
  bz_zaman = HAL_GetTick() - ms;               /* hemen basla */
}

static void buzzer_servis(void)
{
  if (!bz_kalan && !bz_acik) return;
  uint32_t simdi = HAL_GetTick();
  if (simdi - bz_zaman < bz_sure) return;
  bz_zaman = simdi;
  if (bz_acik) {
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_RESET);
    bz_acik = 0; bz_kalan--;
  } else if (bz_kalan) {
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_SET);
    bz_acik = 1;
  }
}

/* ---------------------------------------------------------------- */

static uint8_t k_yuzde(uint8_t h)
{
  if (h == 80) return 85;
  if (h == 90) return 50;
  return 10;
}

static int32_t ortalama(int32_t yeni)
{
  if (!ort_dolu) {                       /* ilk ornekte tamponu doldur */
    for (uint8_t i = 0; i < ORT_N; i++) ort_tampon[i] = yeni;
    ort_dolu = 1;
  }
  ort_tampon[ort_indis] = yeni;
  ort_indis = (uint8_t)((ort_indis + 1) % ORT_N);
  int32_t t = 0;
  for (uint8_t i = 0; i < ORT_N; i++) t += ort_tampon[i];
  return t / ORT_N;
}

static void ledler(void)
{
  HAL_GPIO_WritePin(LD3_GPIO_Port, LD3_Pin, durum == DURUM_SARJ  ? GPIO_PIN_SET : GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LD4_GPIO_Port, LD4_Pin, durum == DURUM_BITTI ? GPIO_PIN_SET : GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LD5_GPIO_Port, LD5_Pin, durum == DURUM_HATA  ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static uint8_t bt_gecerli(void)
{
  return bt_alindi && (HAL_GetTick() - bt_son_ms) < BT_GECERLILIK_ms;
}

static void sarji_baslat(void)
{
  I_max = 0;
  esik_sayac = 0;
  dusuk_v_sayac = 0;
  ort_dolu = 0;
  durum = DURUM_SARJ;
  SARJ_AC();
  ledler();
}

static void sarji_bitir(Durum yeni, const char *m)
{
  SARJ_KES();
  if (durum == DURUM_SARJ) {                   /* sadece durum degisince ses ver */
    if (yeni == DURUM_BITTI) buzzer_baslat(3, 200);    /* hedefe ulasildi: 3 kisa bip */
    else                     buzzer_baslat(1, 1000);   /* hata: 1 uzun bip */
  }
  durum = yeni;
  mesaj = m;
  ledler();
}

/* mA -> "1.02" bicimi (negatifler 0 gosterilir) */
static void amper_yaz(char *s, size_t n, int32_t mA)
{
  if (mA < 0) mA = 0;
  snprintf(s, n, "%ld.%02ld", (long)(mA / 1000), (long)((mA % 1000) / 10));
}

static void ekrani_guncelle(int32_t mV, int32_t mA)
{
  if (!oled_var) return;
  char s[32], a[12], b[12];

  SSD1306_Clear();
  SSD1306_Print(0, 0, "AKILLI SARJ KESICI");

  amper_yaz(a, sizeof(a), mA);
  snprintf(s, sizeof(s), "%s A", a);
  SSD1306_PrintBig(2, 0, s);

  amper_yaz(b, sizeof(b), I_max);
  snprintf(s, sizeof(s), "V:%ld.%02ldV MAX:%sA",
           (long)(mV / 1000), (long)((mV % 1000) / 10), b);
  SSD1306_Print(4, 0, s);

  amper_yaz(b, sizeof(b), I_max * k_yuzde(hedef) / 100);
  snprintf(s, sizeof(s), "HEDEF:%%%u ESIK:%sA", hedef, b);
  SSD1306_Print(5, 0, s);

  SSD1306_Print(6, 0, mesaj);

  char bt[8] = "--";
  if (bt_gecerli()) snprintf(bt, sizeof(bt), "%%%u", bt_yuzde);
  snprintf(s, sizeof(s), "BT:%s", bt);
  SSD1306_Print(7, 0, s);

  uint8_t sa, dk, sn;
  if (rtc_var && DS3231_GetTime(&hi2c1, &sa, &dk, &sn)) {
    snprintf(s, sizeof(s), "%02u:%02u", sa, dk);
    SSD1306_Print(7, 98, s);
  }
  SSD1306_Update();
}

/* Telefona (HC-05) okunakli durum satiri, saniyede bir:
   "SARJ EDIYOR | 1.20 A | 5.01 V | Hedef %80 | Pil %56"  */
static void telefona_gonder(int32_t mV, int32_t mA)
{
  if (ornek_no % 2) return;
  char s[80], a[12], v[12], pil[16] = "";
  amper_yaz(a, sizeof(a), mA);
  snprintf(v, sizeof(v), "%ld.%02ld", (long)(mV / 1000), (long)((mV % 1000) / 10));
  if (bt_gecerli()) snprintf(pil, sizeof(pil), " | Pil %%%u", bt_yuzde);
  int n = snprintf(s, sizeof(s), "%s | %s A | %s V | Hedef %%%u%s\r\n", mesaj, a, v, hedef, pil);
  if (n > 0) HAL_UART_Transmit(&huart3, (uint8_t *)s, (uint16_t)(n < (int)sizeof(s) ? n : (int)sizeof(s) - 1), 100);
}

static void bilgisayara_gonder(int32_t mV, int32_t mA)
{
  char s[64];
  int n = snprintf(s, sizeof(s), "%lu,%ld,%ld,%ld,%u,%d,%d\r\n",
                   (unsigned long)(ornek_no / 2), (long)mV, (long)mA, (long)I_max,
                   hedef, (int)durum, bt_gecerli() ? (int)bt_yuzde : -1);
  if (n > 0) HAL_UART_Transmit(&huart2, (uint8_t *)s, (uint16_t)n, 50);
}

/* ---------------------------------------------------------------- */

void App_Init(void)
{
  SARJ_KES();                                  /* guvenli baslangic */

  ina_var  = INA219_Init(&hi2c1);
  oled_var = SSD1306_Init(&hi2c1);
  rtc_var  = DS3231_Init(&hi2c1);

  /* Saati bir kez ayarlamak icin asagidaki satiri acip yukle,
     sonra tekrar yorum satiri yapip yeniden yukle:            */
  /* if (rtc_var) DS3231_SetTime(&hi2c1, 14, 30, 0); */

  if (oled_var) {
    SSD1306_Clear();
    SSD1306_Print(0, 0, "AKILLI SARJ KESICI");
    SSD1306_Print(2, 0, ina_var ? "INA219 : TAMAM" : "INA219 : YOK!");
    SSD1306_Print(3, 0, "OLED   : TAMAM");
    SSD1306_Print(4, 0, rtc_var ? "DS3231 : TAMAM" : "DS3231 : YOK");
    SSD1306_Update();
  }

  const char *baslik = "\r\nzaman_s,V_mV,I_mA,Imax_mA,hedef,durum,bt\r\n";
  HAL_UART_Transmit(&huart2, (uint8_t *)baslik, (uint16_t)strlen(baslik), 50);

  HAL_UART_Receive_IT(&huart3, (uint8_t *)&bt_bayt, 1);   /* HC-05 dinlemeye basla */

  HAL_Delay(2000);                             /* sonuclari okumak icin */

  if (!ina_var) {
    sarji_bitir(DURUM_HATA, "INA219 BULUNAMADI");
  } else {
    sarji_baslat();
  }
  HAL_TIM_Base_Start_IT(&htim2);
}

void App_Loop(void)
{
  buzzer_servis();

  /* HC-05 dinleme durduysa yeniden baslat (gonderim sirasinda kilitlenebiliyor) */
  if (huart3.RxState == HAL_UART_STATE_READY) {
    HAL_UART_Receive_IT(&huart3, (uint8_t *)&bt_bayt, 1);
  }

  /* Telefondan gelen komutlar */
  if (bt_hedef_istek) {
    uint8_t yeni = bt_hedef_istek;
    bt_hedef_istek = 0;
    uint8_t artti = yeni > hedef;
    hedef = yeni;
    if (artti && durum == DURUM_BITTI && ina_var) sarji_baslat();   /* hedef yukseldi: devam et */
  }
  if (bt_yeniden) {
    bt_yeniden = 0;
    if (ina_var) sarji_baslat();
  }

  /* Buton */
  if (buton_basildi) {
    buton_basildi = 0;
    if (durum != DURUM_SARJ) {
      if (ina_var) sarji_baslat();             /* yeniden baslat */
    } else {
      hedef = (hedef == 80) ? 90 : (hedef == 90) ? 100 : 80;
    }
  }

  HAL_GPIO_WritePin(LD6_GPIO_Port, LD6_Pin, bt_gecerli() ? GPIO_PIN_SET : GPIO_PIN_RESET);

  if (!olcum_zamani) return;
  olcum_zamani = 0;
  ornek_no++;

  int32_t mV = 0, mA = 0;
  if (ina_var && !INA219_Read(&hi2c1, &mV, &mA)) {
    sarji_bitir(DURUM_HATA, "SENSOR OKUNAMADI");
  }
  int32_t I = ortalama(mA);

  if (mV >= MIN_GERILIM_mV) dusuk_v_sayac = 0;

  if (durum == DURUM_SARJ) {
    if (mV < ADAPTOR_YOK_mV) {
      mesaj = "ADAPTOR YOK";
      I_max = 0; esik_sayac = 0;
    } else if (mV > MAX_GERILIM_mV) {
      sarji_bitir(DURUM_HATA, "HATA: YUKSEK GERILIM");
    } else if (I > MAX_AKIM_mA) {
      sarji_bitir(DURUM_HATA, "HATA: ASIRI AKIM");
    } else if (mV < MIN_GERILIM_mV && ++dusuk_v_sayac >= DUSUK_V_ORNEK) {
      sarji_bitir(DURUM_HATA, "HATA: DUSUK GERILIM");
    } else if (I < CIHAZ_ESIK_mA) {
      mesaj = "CIHAZ BEKLENIYOR";
      I_max = 0; esik_sayac = 0;
    } else {
      if (I > I_max) I_max = I;
      int32_t esik = I_max * k_yuzde(hedef) / 100;
      mesaj = "SARJ EDIYOR";

      if (bt_gecerli()) {                      /* gercek yuzde varsa onu kullan */
        if (bt_yuzde >= hedef) sarji_bitir(DURUM_BITTI, "HEDEFTE DURDU (BT)");
      } else if (I_max >= MIN_IMAX_mA && I < esik) {
        esik_sayac++;
        mesaj = "ESIK ALTI, BEKLE...";
        if (esik_sayac >= BEKLEME_ORNEK) sarji_bitir(DURUM_BITTI, "HEDEFTE DURDU");
      } else {
        esik_sayac = 0;
      }
    }
  }

  ekrani_guncelle(mV, I);
  bilgisayara_gonder(mV, I);
  telefona_gonder(mV, I);
}

/* ---------------- Kesme geri cagirmalari ---------------- */

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM2) olcum_zamani = 1;
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  if (GPIO_Pin == BUTON_PIN) {
    uint32_t simdi = HAL_GetTick();
    if (simdi - son_basma_ms > 250) {          /* buton sicrama onleme */
      son_basma_ms = simdi;
      buton_basildi = 1;
    }
  }
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART3) {
    /* Gelen satirlar:  "56"  -> telefonun pil yuzdesi
                        "H80" -> hedefi %80 yap (80, 90 veya 100)
                        "R"   -> sarji yeniden baslat              */
    uint8_t c = bt_bayt;
    if (c >= '0' && c <= '9') {
      if (bt_hane < 3) { bt_sayi = (uint16_t)(bt_sayi * 10 + (c - '0')); bt_hane++; }
    } else if (c == 'H' || c == 'h') {
      bt_mod = 1; bt_sayi = 0; bt_hane = 0;
    } else if (c == 'R' || c == 'r') {
      bt_yeniden = 1;
    } else if (c == '\n' || c == '\r') {
      if (bt_hane > 0) {
        if (bt_mod == 1) {
          if (bt_sayi == 80 || bt_sayi == 90 || bt_sayi == 100) bt_hedef_istek = (uint8_t)bt_sayi;
        } else if (bt_sayi <= 100) {
          bt_yuzde = (uint8_t)bt_sayi;
          bt_alindi = 1;
          bt_son_ms = HAL_GetTick();
        }
      }
      bt_sayi = 0; bt_hane = 0; bt_mod = 0;
    }
    HAL_UART_Receive_IT(&huart3, (uint8_t *)&bt_bayt, 1);
  }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART3) HAL_UART_Receive_IT(&huart3, (uint8_t *)&bt_bayt, 1);
}
