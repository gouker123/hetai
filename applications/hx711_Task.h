/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-11-26     g2006       the first version
 */
#ifndef APPLICATIONS_HX711_TASK_H_
#define APPLICATIONS_HX711_TASK_H_

#include <rtthread.h>
#include <board.h>
#include <rtdevice.h>

#define HX711_KEY          GET_PIN(E, 7)
#define HX711_SCK_PIN           GET_PIN(E, 8)
#define HX711_DOUT_PIN          GET_PIN(E, 9)

void hx711_Init(void);
void hx711_thread_entry(void *parameter);
float hx711_get_weight(void);
void hx711_request_zero(void);
void hx711_enable(rt_bool_t on);       // 称重开关：RT_FALSE 时测量线程只睡眠不采样

#endif /* APPLICATIONS_HX711_TASK_H_ */
