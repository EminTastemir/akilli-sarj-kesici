#ifndef DS3231_H
#define DS3231_H

#include "main.h"

#define DS3231_ADDR  (0x68 << 1)

uint8_t DS3231_Init(I2C_HandleTypeDef *hi2c);

/* Saati okur. Basariliysa 1 dondurur. */
uint8_t DS3231_GetTime(I2C_HandleTypeDef *hi2c, uint8_t *saat, uint8_t *dakika, uint8_t *saniye);

/* Saati ayarlar (bir kez calistirmak yeterli, pil saati korur). */
uint8_t DS3231_SetTime(I2C_HandleTypeDef *hi2c, uint8_t saat, uint8_t dakika, uint8_t saniye);

#endif
