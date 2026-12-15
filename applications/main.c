/*
 * Copyright (c) 2006-2026, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-11-15     RT-Thread    first version
 */

#include <rtthread.h>
#include "app_usart.h"
#include "bmi088_sample.h"
#include "cl53l5cx_Task.h"
#include "motor.h"
#include "control_Task.h"
#include "hx711_Task.h"
#include "APP_Screen.h"
#include "BSP_Screen.h"
#include "BSP_maxicam.h"
#include "Key_Task.h"

#define DBG_TAG "main"
#define DBG_LVL DBG_LOG
#include <rtdbg.h>

rt_thread_t  bmi088;
rt_thread_t  vl53l5cx_Init;
rt_thread_t  control;
rt_thread_t  hx711;
rt_thread_t  key;
rt_thread_t  screen;

int main(void)
{
    app_usart_Init();
    Key_Init();
    cl53l5cx_Init();
    motor_Init();
    hx711_Init();
    BSP_maxicam_Init();

    //if (app_screen_Init() == RT_EOK)  screen = rt_thread_create("scr_app", app_screen_thread_entry, RT_NULL, 3036, 11, 10);

    //bmi088=rt_thread_create("bmi088",imu_thread_entry,NULL,2048,8,10);
    //vl53l5cx_Init=rt_thread_create("vl53l5cx_Init",cl53l5cx_Init_thread_entry,NULL,2048,31,10);
    //control=rt_thread_create("control",contorl_thread_entry,NULL,2048,5,10);
    hx711=rt_thread_create("hx711",hx711_thread_entry,NULL,2048,12,10);//任务开关放在app_Screen
    //key=rt_thread_create("Key",Key_Task,NULL,2048,11,10);

    //rt_thread_startup(bmi088);
    //rt_thread_startup(vl53l5cx_Init);
    //rt_thread_startup(control);
    //rt_thread_startup(key);
    //rt_thread_startup(screen);
    rt_thread_startup(hx711);

    return RT_EOK;
}
