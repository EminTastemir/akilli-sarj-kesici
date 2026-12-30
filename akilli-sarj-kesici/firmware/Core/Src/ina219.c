#include "ina219.h"

#define REG_CONFIG  0x00
#define REG_SHUNT   0x01
#define REG_BUS     0x02

/* 0x199F: BRNG=16V, PG=/8 (±320 mV), BADC=12 bit, SADC=12 bit, mod=surekli */
#define INA219_CONFIG  0x199F

static HAL_StatusTypeDef yaz16(I2C_HandleTypeDef *hi2c, uint8_t reg, uint16_t v)
{
  uint8_t b[2] = { (uint8_t)(v >> 8), (uint8_t)(v & 0xFF) };
  return HAL_I2C_Mem_Write(hi2c, INA219_ADDR, reg, I2C_MEMADD_SIZE_8BIT, b, 2, 20);
}

static HAL_StatusTypeDef oku16(I2C_HandleTypeDef *hi2c, uint8_t reg, uint16_t *v)
{
  uint8_t b[2];
  HAL_StatusTypeDef s = HAL_I2C_Mem_Read(hi2c, INA219_ADDR, reg, I2C_MEMADD_SIZE_8BIT, b, 2, 20);
  if (s == HAL_OK) *v = ((uint16_t)b[0] << 8) | b[1];
  return s;
}

uint8_t INA219_Init(I2C_HandleTypeDef *hi2c)
{
  if (HAL_I2C_IsDeviceReady(hi2c, INA219_ADDR, 3, 20) != HAL_OK) return 0;
  return yaz16(hi2c, REG_CONFIG, INA219_CONFIG) == HAL_OK;
}

uint8_t INA219_Read(I2C_HandleTypeDef *hi2c, int32_t *mV, int32_t *mA)
{
  uint16_t ham_sont, ham_hat;
  if (oku16(hi2c, REG_SHUNT, &ham_sont) != HAL_OK) return 0;
  if (oku16(hi2c, REG_BUS,   &ham_hat)  != HAL_OK) return 0;

  /* Sont: 1 birim = 10 uV. Sont direnci 0,1 ohm -> 1 birim = 0,1 mA */
  *mA = (int32_t)(int16_t)ham_sont / 10;

  /* Hat: ust 13 bit, 1 birim = 4 mV */
  *mV = (int32_t)(ham_hat >> 3) * 4;
  return 1;
}
