#include "APP_Key_weight.h"
#include "BSP_Key.h"
#include "hx711_Task.h"
#include "app_usart.h"

KeyHandle_TypeDef key1_handle;

void APP_Key1_Callback(void);

void APP_Key1_Init(void)
{
    key1_handle.pin=HX711_KEY;
    key1_handle.callback = APP_Key1_Callback;
    BSP_Key_Init(&key1_handle);
}
void APP_Key1_Scan(void)
{
    BSP_Key_Scan(&key1_handle);
}

void APP_Key1_Callback(void)
{
    hx711_request_zero();
}
