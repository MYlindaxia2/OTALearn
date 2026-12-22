#ifndef __OTA_FLAG_H
#define __OTA_FLAG_H
#include <stdint.h>

#define OTA_FLAG_ADDR   0x08003C00UL    /* Bootloader 与 App A 之间的空闲页 */
#define OTA_FLAG_MAGIC  0x4F544146UL    /* "OTAF" */

#define OTA_SLOT_A      0x08004000UL
#define OTA_SLOT_B      0x0800A000UL
#define OTA_SLOT_SIZE   0x6000UL        /* 24K */

typedef enum {
    OTA_STATE_A = 0,        /* 从 A 区启动 */
    OTA_STATE_B = 1,        /* 从 B 区启动（新固件已就绪） */
    OTA_STATE_NEW_B = 2,    /* 可选：B 区首次启动待确认（回滚用） */
    OTA_STATE_NEW_A = 3,
    OTA_STATE_REQ_UPDATE = 4   /* App 请求进入 Bootloader 串口升级 */

} ota_state_t;

typedef struct {
    uint32_t magic;
    uint32_t state;
    uint32_t version;       /* 固件版本，调试和以后做防回退用 */
    uint32_t inv;           /* ~(magic ^ state ^ version)，防半写/掉电误判 */
} ota_flag_t;

int  ota_flag_read(ota_flag_t *f);          /* 返回 1=有效，0=无效/空片 */
void ota_flag_write(ota_state_t state, uint32_t version);
void ota_flag_clear(void);
#endif
