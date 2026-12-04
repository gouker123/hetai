/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-11-25     g2006       the first version
 */
#ifndef APPLICATIONS_MOTOR_MOTOR_H_
#define APPLICATIONS_MOTOR_MOTOR_H_

#include <rtthread.h>
#include <board.h>
#include <rtdevice.h>

void motor_Init(void);
void setL_speed(float speed);
void setR_speed(float speed);
float get_speed(uint8_t flag);

#endif /* APPLICATIONS_MOTOR_MOTOR_H_ */
