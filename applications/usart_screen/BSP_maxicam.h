/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-12-02     g2006       the first version
 */
#ifndef APPLICATIONS_USART_SCREEN_BSP_MAXICAM_H_
#define APPLICATIONS_USART_SCREEN_BSP_MAXICAM_H_

#include <rtthread.h>
#include <board.h>
#include <rtdevice.h>

void BSP_maxicam_Init(void);
/* 读走清零：0=没有新码，0xFF=非法码，1~N=合法商品编号。
 * 解析函数解析出完整一帧后写入 rx；非法编号写 0xFF 而不是 0，以便上层区分 */
uint8_t BSP_maxcam_get(void);

#endif /* APPLICATIONS_USART_SCREEN_BSP_MAXICAM_H_ */
