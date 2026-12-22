#include "ota_flag.h"
#include "stm32f10x.h"

static uint32_t flag_inv(const ota_flag_t *f)
{
    return ~(f->magic ^ f->state ^ f->version);
}

int ota_flag_read(ota_flag_t *f)
{
    const volatile uint32_t *p = (const volatile uint32_t *)OTA_FLAG_ADDR;
    f->magic   = p[0];
    f->state   = p[1];
    f->version = p[2];
    f->inv     = p[3];
    return (f->magic == OTA_FLAG_MAGIC) && (f->inv == flag_inv(f));
}

void ota_flag_write(ota_state_t state, uint32_t version)
{
    ota_flag_t f;
    uint32_t *w = (uint32_t *)&f;

    f.magic   = OTA_FLAG_MAGIC;
    f.state   = (uint32_t)state;
    f.version = version;
    f.inv     = flag_inv(&f);

    __disable_irq();                    /* Flash 擦写期间别让中断进来 */
    FLASH_Unlock();
    FLASH_ErasePage(OTA_FLAG_ADDR);     /* 整页擦成全 0xFF */
    for (int i = 0; i < 4; i++) {       /* 4 个字 = 8 次半字写入 */
        FLASH_ProgramHalfWord(OTA_FLAG_ADDR + i * 4,     (uint16_t)(w[i] & 0xFFFF));
        FLASH_ProgramHalfWord(OTA_FLAG_ADDR + i * 4 + 2, (uint16_t)(w[i] >> 16));
    }
    FLASH_Lock();
    __enable_irq();
}

void ota_flag_clear(void)
{
    FLASH_Unlock();
    FLASH_ErasePage(OTA_FLAG_ADDR);
    FLASH_Lock();
}
