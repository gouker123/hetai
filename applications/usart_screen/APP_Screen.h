/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-11-30     g2006       the first version
 */
#ifndef APPLICATIONS_USART_SCREEN_APP_SCREEN_H_
#define APPLICATIONS_USART_SCREEN_APP_SCREEN_H_

#include <rtthread.h>
#include <board.h>
#include <rtdevice.h>

typedef struct
{
    uint8_t page_id;//页面
    uint8_t obj_id;//设备
    uint8_t state;//状态

}Rx;

typedef struct
{
    uint8_t w_zero_flag;//称重模块开关标志位
    uint8_t page_num;//屏幕显示页面
    uint8_t sum_flag;//记录数量
    uint8_t RL_flag;//记录综合页面当前页数
    uint8_t confirm_flag;//确认标志位
}but_flag;

#define TYPE_PACK    0      // 计件商品
#define TYPE_WEIGHT  1      // 称重商品

#define PRODUCT_NUM  10     // 商品总数：编号 1~7 计件，8~10 称重

typedef struct {
    char id[24];            //商品名字
    uint8_t  pic_id;            // 图片编号
    uint8_t  type;          // 商品类型：TYPE_PACK/TYPE_WEIGHT，判断是计件还是称重商品
    uint16_t  unit;          // 数量：计件=包数
    uint16_t weight;        // 当前重量，单位 0.1g
    uint32_t price;     // 单价，单位分：650=6.50元/包，1500=15.00元/kg
    uint32_t total;     // 总价，单位分，由 total_price() 算好写入
} product_t;

typedef struct
{
    char id[24];    //商品名字
    char price[36];         //单价
    char weight_uint[24];       //数量
    char total[24];         //小计
}text;

rt_err_t app_screen_Init(void);
void app_screen_thread_entry(void *parameter);

#endif /* APPLICATIONS_USART_SCREEN_APP_SCREEN_H_ */
