/*
 * Bootloader - 最小实现
 * 功能：上电后无条件跳转到 App A 区（0x08004000）
 * 这是 OTA 的第一步，先验证"跳转"动作能跑通
 */

#include "stm32f10x.h"
#include "./ota_flag.h"

typedef void (*pFunction)(void);

#define APP_A_ADDR 0x08004000   // 必须和 app 工程的 APPA.ld 的 FLASH ORIGIN 一致
#define STACK_TOP_MAX 0x20005000UL

/* 只检查向量表：栈顶在 RAM 内、入口在区内且带 Thumb 位 */
static int slot_valid(uint32_t base)
{
    uint32_t sp = *(volatile uint32_t *)base;
    uint32_t pc = *(volatile uint32_t *)(base + 4);
    if (sp < 0x20000000 || sp > STACK_TOP_MAX || (sp & 3)) return 0;
    if (pc < base || pc >= base + OTA_SLOT_SIZE || (pc & 1) == 0) return 0;
    return 1;
}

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
    // 电灯代码
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
    GPIO_InitTypeDef pa7 = {0};
    pa7.GPIO_Mode = GPIO_Mode_Out_PP;
    pa7.GPIO_Pin = GPIO_Pin_7;
    pa7.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &pa7);
    GPIO_SetBits(GPIOA, GPIO_Pin_7);

    ota_flag_t f;
    uint32_t target = OTA_SLOT_A;
    if (ota_flag_read(&f)) {
        if (f.state == OTA_STATE_B || f.state == OTA_STATE_NEW_B)
            target = OTA_SLOT_B;
        else
            target = OTA_SLOT_A;
    }

    if (!slot_valid(target)) {                       /* 目标区坏了 → 回退另一区 */
        target = (target == OTA_SLOT_A) ? OTA_SLOT_B : OTA_SLOT_A;
        if (!slot_valid(target)) {
            while (1);                               /* 两区都空：停在这里等升级 */
        }
    }

    jump_to_app(target);                             /* 内部记得加 SCB->VTOR = app_addr; */
    while (1);   // 理论上到不了这里
}
