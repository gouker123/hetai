#include "BSP_Key.h"

void BSP_Key_Init(KeyHandle_TypeDef* key_handle)
{
    key_handle->now_state=1;
    key_handle->last_state=1;
}
void BSP_Key_Scan(KeyHandle_TypeDef* key_handle)
{
    key_handle->last_state=key_handle->now_state;

    key_handle->now_state=rt_pin_read(key_handle->pin);

    if(key_handle->now_state ==1 && key_handle->last_state ==0)
    {
        key_handle->callback();
    }
}
