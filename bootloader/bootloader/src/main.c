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
    SCB->VTOR = app_addr;    /* 新增：跳转前向量表先指到目标区 */
    stack_top = *(volatile uint32_t *)app_addr;         // App 的栈顶(MSP)
    entry     = *(volatile uint32_t *)(app_addr + 4);   // App 的复位向量

    jump = (pFunction)entry;
    __set_MSP(stack_top);   // 设主栈指针为 App 的栈
    jump();                 // 跳转，不再返回
}

static void uart_init(uint32_t baud)
{
    // 串口代码
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1 | RCC_APB2Periph_GPIOA, ENABLE);
    GPIO_InitTypeDef uart1 = {0};
    uart1.GPIO_Mode = GPIO_Mode_AF_PP;
    uart1.GPIO_Pin = GPIO_Pin_9;
    uart1.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &uart1);
    uart1.GPIO_Mode = GPIO_Mode_IPU;
    uart1.GPIO_Pin = GPIO_Pin_10;
    GPIO_Init(GPIOA, &uart1);

    USART_InitTypeDef u;
    u.USART_BaudRate            = baud;
    u.USART_WordLength          = USART_WordLength_8b;
    u.USART_StopBits            = USART_StopBits_1;
    u.USART_Parity              = USART_Parity_No;
    u.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    u.USART_Mode                = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(USART1, &u);
    USART_Cmd(USART1, ENABLE);
}

static uint8_t uart_getc(void)
{
    while (USART_GetFlagStatus(USART1, USART_FLAG_RXNE) == RESET);
    return (uint8_t)USART_ReceiveData(USART1);
}

static void uart_putc(uint8_t c)
{
    while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET);
    USART_SendData(USART1, c);
}

static uint32_t read_u32(void)
{
    uint32_t v = 0;
    for (int i = 0; i < 4; i++) v |= (uint32_t)uart_getc() << (8 * i);
    return v;
}

static uint32_t crc32_byte(uint32_t crc, uint8_t b)
{
    crc ^= b;
    for (int i = 0; i < 8; i++)
        crc = (crc >> 1) ^ (0xEDB88320UL & (uint32_t)(-(int32_t)(crc & 1)));
    return crc;
}

/* 进入后不会返回：成功则写 Flag 并软复位，失败则回 'E' 继续等下一帧 */
static void bootloader_uart_upgrade(void)
{
    uart_init(115200);

    for (;;) {
        /* 等帧头 A5 5A，同时过滤噪声 */
        uint8_t st = 0;
        while (1) {
            uint8_t c = uart_getc();
            if (st == 0 && c == 0xA5) st = 1;
            else if (st == 1 && c == 0x5A) break;
            else st = (c == 0xA5) ? 1 : 0;
        }

        uint32_t len        = read_u32();
        uint32_t crc_expect = read_u32();
        uint32_t version    = read_u32();
        if (len == 0 || len > OTA_SLOT_SIZE) { uart_putc('E'); continue; }

        /* 擦除 B 区需要的页 */
        uint32_t pages = (len + 1023) / 1024;
        __disable_irq();
        FLASH_Unlock();
        FLASH_ClearFlag(FLASH_FLAG_EOP | FLASH_FLAG_PGERR | FLASH_FLAG_WRPRTERR);
        for (uint32_t i = 0; i < pages; i++)
            FLASH_ErasePage(OTA_SLOT_B + i * 1024);
        __enable_irq();
        uart_putc('R');                         /* 告诉 PC 开始发 bin */

        /* 逐半字写入 B 区 */
        uint32_t crc = 0xFFFFFFFF;
        uint8_t fail = 0;
        for (uint32_t off = 0; off < len; off += 2) {
            uint8_t b0 = uart_getc();
            crc = crc32_byte(crc, b0);
            uint8_t b1 = 0xFF;
            if (off + 1 < len) { b1 = uart_getc(); crc = crc32_byte(crc, b1); }

            if (FLASH_ProgramHalfWord(OTA_SLOT_B + off,
                    (uint16_t)(b0 | ((uint16_t)b1 << 8))) != FLASH_COMPLETE) {
                fail = 1;
                break;
            }
        }
        FLASH_Lock();
        crc = ~crc;

        if (fail || crc != crc_expect) { uart_putc('E'); continue; }

        ota_flag_write(OTA_STATE_B, version);   /* 下次启动走 B 区 */
        uart_putc('K');
        while (USART_GetFlagStatus(USART1, USART_FLAG_TC) == RESET);
        NVIC_SystemReset();                     /* 重新进 Bootloader，按 Flag 跳 B */
    }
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
    int flag_ok = ota_flag_read(&f);
    uint32_t target = OTA_SLOT_A;

    /* 1) App 明确请求升级 → 留在 Bootloader 等串口 */
    if (flag_ok && f.state == OTA_STATE_REQ_UPDATE) {
        bootloader_uart_upgrade();     /* 不返回 */
    }

    if (flag_ok && (f.state == OTA_STATE_B || f.state == OTA_STATE_NEW_B))
        target = OTA_SLOT_B;

    /* 2) 目标区不合法则回退另一区；两个都不合法 → 停在 Bootloader 等升级 */
    if (!slot_valid(target)) {
        target = (target == OTA_SLOT_A) ? OTA_SLOT_B : OTA_SLOT_A;
        if (!slot_valid(target)) {
            bootloader_uart_upgrade(); /* 不返回，PA7 会一直亮着 */
        }
    }

    jump_to_app(target);
    while (1);

}
