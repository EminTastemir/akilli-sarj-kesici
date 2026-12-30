#ifndef INA219_H
#define INA219_H

#include "main.h"

#define INA219_ADDR   (0x40 << 1)   /* A0 ve A1 lehimsiz -> 0x40 */

/* Sensörü ayarlar: 16 V aralik, PGA /8 (±320 mV = ±3,2 A), 12 bit, surekli olcum.
   Basariliysa 1, sensor yoksa 0 dondurur. */
uint8_t INA219_Init(I2C_HandleTypeDef *hi2c);

/* Hat gerilimi (mV) ve akim (mA) okur. Basariliysa 1 dondurur. */
uint8_t INA219_Read(I2C_HandleTypeDef *hi2c, int32_t *mV, int32_t *mA);

#endif
