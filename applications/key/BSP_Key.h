#ifndef __BSP_KEY_H__
#define __BSP_KEY_H__

#include <rtthread.h>
#include <board.h>
#include <rtdevice.h>

typedef struct 
{
    uint8_t now_state;
    uint8_t last_state;

    rt_base_t pin;

    void (*callback)(void);
}KeyHandle_TypeDef;

void BSP_Key_Init(KeyHandle_TypeDef* key_handle);
void BSP_Key_Scan(KeyHandle_TypeDef* key_handle);

#endif
