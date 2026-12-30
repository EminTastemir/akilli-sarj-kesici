#include "ds3231.h"

static uint8_t bcd2dec(uint8_t b) { return (uint8_t)((b >> 4) * 10 + (b & 0x0F)); }
static uint8_t dec2bcd(uint8_t d) { return (uint8_t)(((d / 10) << 4) | (d % 10)); }

uint8_t DS3231_Init(I2C_HandleTypeDef *hi2c)
{
  return HAL_I2C_IsDeviceReady(hi2c, DS3231_ADDR, 3, 20) == HAL_OK;
}

uint8_t DS3231_GetTime(I2C_HandleTypeDef *hi2c, uint8_t *saat, uint8_t *dakika, uint8_t *saniye)
{
  uint8_t b[3];
  if (HAL_I2C_Mem_Read(hi2c, DS3231_ADDR, 0x00, I2C_MEMADD_SIZE_8BIT, b, 3, 20) != HAL_OK) return 0;
  *saniye = bcd2dec(b[0] & 0x7F);
  *dakika = bcd2dec(b[1] & 0x7F);
  *saat   = bcd2dec(b[2] & 0x3F);   /* 24 saat modu */
  return 1;
}

uint8_t DS3231_SetTime(I2C_HandleTypeDef *hi2c, uint8_t saat, uint8_t dakika, uint8_t saniye)
{
  uint8_t b[3] = { dec2bcd(saniye), dec2bcd(dakika), dec2bcd(saat) };
  return HAL_I2C_Mem_Write(hi2c, DS3231_ADDR, 0x00, I2C_MEMADD_SIZE_8BIT, b, 3, 20) == HAL_OK;
}
