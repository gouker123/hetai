/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-11-25     g2006       the first version
 */
#include "control_Task.h"
#include "motor.h"
#include "pid.h"

#define TIM 0.005 //控制周期

pos_pid_t m1,m2,m3,m4;

void contorl_Init(void)
{
    pos_pid_init(&m1,0.0,0.0,0.0,TIM);
    pos_pid_init(&m2,0.0,0.0,0.0,TIM);
    pos_pid_init(&m3,0.0,0.0,0.0,TIM);
    pos_pid_init(&m4,0.0,0.0,0.0,TIM);

    pos_pid_set_integral_sep(&m1,8.0);
    pos_pid_set_integral_sep(&m1,8.0);
    pos_pid_set_integral_sep(&m1,8.0);
    pos_pid_set_integral_sep(&m1,8.0);

}

void contorl_thread_entry(void* parameter)
{

}
