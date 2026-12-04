/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-11-19     g2006       the first version
 */
#ifndef APPLICATIONS_APP_USART_H_
#define APPLICATIONS_APP_USART_H_

#include <rtthread.h>
#include <rtdbg.h>

#ifndef APP_USART_DEVICE_NAME
#define APP_USART_DEVICE_NAME   "uart2"
#endif

void app_usart_Init(void);
int app_printf(const char *fmt, ...);

#endif /* APPLICATIONS_APP_USART_H_ */
