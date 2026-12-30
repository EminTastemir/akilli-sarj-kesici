#ifndef SSD1306_H
#define SSD1306_H

#include "main.h"

#define SSD1306_ADDR  (0x3C << 1)   /* Ekran bulunmazsa 0x3D deneyin */

/* Ekrani baslatir. Basariliysa 1, ekran yoksa 0 dondurur. */
uint8_t SSD1306_Init(I2C_HandleTypeDef *hi2c);

void SSD1306_Clear(void);

/* satir: 0..7 (her satir 8 piksel), sutun: 0..127 piksel.
   Kucuk harfler otomatik olarak buyuk harfe cevrilir. */
void SSD1306_Print(uint8_t satir, uint8_t sutun, const char *yazi);

/* Iki kat buyuk yazi, 2 satir kaplar (satir ve satir+1). */
void SSD1306_PrintBig(uint8_t satir, uint8_t sutun, const char *yazi);

/* Ara bellegi ekrana gonderir. */
void SSD1306_Update(void);

#endif
