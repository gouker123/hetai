#include "Key_Task.h"
#include "APP_Key_weight.h"

void Key_Init(void)
{
    APP_Key1_Init();
}
void Key_Scan(void)
{
    APP_Key1_Scan();
}

void Key_Task(void *parameter)
{
    Key_Init();
    while(1)
    {
        Key_Scan();
        rt_thread_mdelay(10);//消抖，防止低优先级任务饿死
    }
}
