/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-11-22     g2006       the first version
 */
#ifndef APPLICATIONS_VL53L5CX_CL53L5CX_TASK_H_
#define APPLICATIONS_VL53L5CX_CL53L5CX_TASK_H_

#include <rtthread.h>

int cl53l5cx_Init(void);
void cl53l5cx_Init_thread_entry(void* parameter);
void cl53l5cx_read_thread_entry(void* parameter);
rt_mutex_t cl53l5cx_Get_mutex(void);

#endif /* APPLICATIONS_VL53L5CX_CL53L5CX_TASK_H_ */
