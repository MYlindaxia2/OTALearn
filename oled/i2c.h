#ifndef __I2C_H__
#define __I2C_H__

#include "stm32f10x.h"

void I2C_Init(void);
uint8_t I2C_Write(uint8_t addr, uint8_t *data, uint8_t len);

#endif /* __I2C_H__ */
