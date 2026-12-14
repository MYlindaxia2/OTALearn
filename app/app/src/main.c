/*
 * App - 最小实现
 * 功能：重定位中断向量表，然后点灯验证跳转成功
 */

#include "stm32f10x.h"

#define APP_BASE 0x08004000   // 必须和 APPA.ld 的 FLASH ORIGIN 一致

#define LED_PERIPH RCC_APB2Periph_GPIOA
#define LED_PORT   GPIOA
#define LED_PIN    GPIO_Pin_6

void delay(int x)
{
    for (int i = 0; i < x; i++)
    {
        for (int j = 0; j < 1000; j++)
            __NOP();
    }
}

int main(void)
{
    SCB->VTOR = APP_BASE;   // App 重定位中断向量表到自己的 FLASH 起始地址

    GPIO_InitTypeDef gpioDef;
    RCC_APB2PeriphClockCmd(LED_PERIPH, ENABLE);
    gpioDef.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpioDef.GPIO_Pin   = LED_PIN;
    gpioDef.GPIO_Speed = GPIO_Speed_10MHz;
    GPIO_Init(LED_PORT, &gpioDef);

    while (1)
    {
        GPIO_WriteBit(LED_PORT, LED_PIN, (BitAction)!GPIO_ReadInputDataBit(LED_PORT, LED_PIN));
        delay(5000);
    }
}
