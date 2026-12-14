#include "i2c.h"

// ============ 引脚配置：按你的硬件改这里 ============
#define I2C_PORT   GPIOB
#define I2C_SCL    GPIO_Pin_6   // SCL
#define I2C_SDA    GPIO_Pin_7   // SDA

#define I2C_SCL_H()  GPIO_SetBits(I2C_PORT, I2C_SCL)
#define I2C_SCL_L()  GPIO_ResetBits(I2C_PORT, I2C_SCL)
#define I2C_SDA_H()  GPIO_SetBits(I2C_PORT, I2C_SDA)
#define I2C_SDA_L()  GPIO_ResetBits(I2C_PORT, I2C_SDA)

static void I2C_Delay(void)
{
    volatile uint32_t i;
    for (i = 0; i < 40; i++);
}

static void I2C_Start(void)
{
    I2C_SDA_H();
    I2C_SCL_H();
    I2C_Delay();
    I2C_SDA_L();
    I2C_Delay();
    I2C_SCL_L();
    I2C_Delay();
}

static void I2C_Stop(void)
{
    I2C_SDA_L();
    I2C_Delay();
    I2C_SCL_H();
    I2C_Delay();
    I2C_SDA_H();
    I2C_Delay();
}

static void I2C_WriteByte(uint8_t byte)
{
    uint8_t i;
    for (i = 0; i < 8; i++)
    {
        if (byte & 0x80)
            I2C_SDA_H();
        else
            I2C_SDA_L();
        I2C_Delay();
        I2C_SCL_H();
        I2C_Delay();
        I2C_SCL_L();
        I2C_Delay();
        byte <<= 1;
    }
    // 第9个时钟：读 ACK（忽略内容）
    I2C_SDA_H();
    I2C_Delay();
    I2C_SCL_H();
    I2C_Delay();
    I2C_SCL_L();
    I2C_Delay();
}

void I2C_Init(void)
{
    GPIO_InitTypeDef g;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);

    g.GPIO_Pin   = I2C_SCL | I2C_SDA;
    g.GPIO_Mode  = GPIO_Mode_Out_OD;   // 开漏输出，I2C 必须
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(I2C_PORT, &g);

    I2C_SCL_H();
    I2C_SDA_H();
}

uint8_t I2C_Write(uint8_t addr, uint8_t *data, uint8_t len)
{
    uint8_t i;
    I2C_Start();
    I2C_WriteByte(addr << 1);       // 7位地址 + 写位(0)
    for (i = 0; i < len; i++)
        I2C_WriteByte(data[i]);
    I2C_Stop();
    return 0;
}
