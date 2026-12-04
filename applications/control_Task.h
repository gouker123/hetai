/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-11-25     g2006       the first version
 */
#ifndef APPLICATIONS_CONTROL_TASK_H_
#define APPLICATIONS_CONTROL_TASK_H_

#include <rtthread.h>

void contorl_Init(void);
void contorl_thread_entry(void* parameter);

#endif /* APPLICATIONS_CONTROL_TASK_H_ */
