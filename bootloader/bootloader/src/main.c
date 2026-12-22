/*
 * Bootloader - 最小实现
 * 功能：上电后无条件跳转到 App A 区（0x08004000）
 * 这是 OTA 的第一步，先验证"跳转"动作能跑通
 */

#include "stm32f10x.h"

typedef void (*pFunction)(void);

#define APP_A_ADDR 0x08004000   // 必须和 app 工程的 APPA.ld 的 FLASH ORIGIN 一致

static void jump_to_app(uint32_t app_addr)
{
    uint32_t stack_top;
    uint32_t entry;
    pFunction jump;

    // 这是必须的
    __disable_irq();    // 跳转前关全局中断

    stack_top = *(volatile uint32_t *)app_addr;         // App 的栈顶(MSP)
    entry     = *(volatile uint32_t *)(app_addr + 4);   // App 的复位向量

    jump = (pFunction)entry;
    __set_MSP(stack_top);   // 设主栈指针为 App 的栈
    jump();                 // 跳转，不再返回
}

int main(void)
{
    // Bootloader 自己不用改 VTOR，默认就是 0x08000000
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);

    GPIO_InitTypeDef pa7 = {0};
    pa7.GPIO_Mode = GPIO_Mode_Out_PP;
    pa7.GPIO_Pin = GPIO_Pin_7;
    pa7.GPIO_Speed = GPIO_Speed_50MHz;

    GPIO_Init(GPIOA, &pa7);
    GPIO_SetBits(GPIOA, GPIO_Pin_7);
    // for (volatile uint32_t i = 0; i < 1000000; i++);   // 延时约1秒，让你看清绿灯

    jump_to_app(APP_A_ADDR);

    while (1);   // 理论上到不了这里
}
