/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-12-02     g2006       the first version
 */
#include "BSP_maxicam.h"
#include "APP_Screen.h"
#include "string.h"
#include "app_usart.h"

#define DBG_TAG "maxicam"
#define DBG_LVL DBG_LOG
#include <rtdbg.h>

static rt_device_t m_dev = RT_NULL;
static rt_bool_t s_inited = RT_FALSE;//防止多次初始化
static rt_sem_t max_rx;
static volatile uint8_t rx;//待消费的商品编号：0=没有新码，0xFF=非法码，1~N=合法编号

#define FRAME_LEN 24        // 滑动窗口大小，须 ≥ product_t.id[24]，保证完整商品名能落进窗口
#define MAXICAM_RX_STACK_SIZE  2048

// 以下三个状态只在 max_rx 线程里读写，不需要加锁
static char frame[FRAME_LEN];
static uint8_t frame_len = 0;
static rt_bool_t frame_matched = RT_FALSE;   // 本帧是否已命中过合法商品

extern product_t product_list[PRODUCT_NUM];

/* 一帧结束（收到 '\n'）时调用：
 * 本帧收到过内容却一个商品名都没匹配上 → 非法码 0xFF；
 * 空帧（frame_len==0，例如单独一个 '\n'）不产生任何事件 */
static void BSP_maxcam_frame_end(void)
{
    if (frame_len > 0 && !frame_matched)
        rx = 0xFF;

    frame_len = 0;
    frame_matched = RT_FALSE;
}

//解析接收数据：'\n' 为帧结束符，一帧内只认一个码
static void BSP_maxcam_parse_byte(rt_uint8_t b)
{
    uint8_t i;

    if (b == '\n')
    {
        BSP_maxcam_frame_end();
        return;
    }

    // 窗口写满后丢最老的一字节，frame_len 恒 ≤ FRAME_LEN-1，留一字节给 '\0'
    if (frame_len >= FRAME_LEN - 1)
    {
        memmove(frame, frame + 1, FRAME_LEN - 2);
        frame_len = FRAME_LEN - 2;
    }
    frame[frame_len++] = (char)b;
    frame[frame_len] = '\0';

    for (i = 0; i < PRODUCT_NUM; i++)
    {
        if (strstr(frame, product_list[i].id) != NULL)
        {
            rx = i + 1;
            frame_matched = RT_TRUE;   // 标记本帧已出货，帧尾字节不再判非法
            frame_len = 0;
            return;
        }
    }
}

static void maxicam_rx_thread_entry(void *param)
{
    rt_uint8_t ch;

    while (1)
    {
        //app_printf("chese\n");
        if (rt_sem_take(max_rx, RT_WAITING_FOREVER) != RT_EOK)
            continue;
        while (rt_device_read(m_dev, 0, &ch, 1) == 1)
        {
            BSP_maxcam_parse_byte(ch);
            //app_printf("%d\n",rx);//测试
        }


    }
}

//中断回调/只给信号
static rt_err_t screen_rx_indicate(rt_device_t dev, rt_size_t size)
{
    rt_sem_release(max_rx);
    return RT_EOK;
}


void BSP_maxicam_Init(void)
{
    struct serial_configure cfg = RT_SERIAL_CONFIG_DEFAULT;
    rt_thread_t tid;
    if (s_inited) return;
    m_dev=rt_device_find("uart3");
    if (m_dev == RT_NULL)
       {
           LOG_E("uart3 not found");
           return;
       }
    cfg.baud_rate = BAUD_RATE_115200;
    cfg.data_bits = DATA_BITS_8;
    cfg.stop_bits = STOP_BITS_1;
    cfg.parity    = PARITY_NONE;
    rt_device_control(m_dev, RT_DEVICE_CTRL_CONFIG, &cfg);

    if (rt_device_open(m_dev, RT_DEVICE_OFLAG_RDWR | RT_DEVICE_FLAG_INT_RX) != RT_EOK)
    {
        LOG_E("uart3 open failed");
        m_dev = RT_NULL;
        return;
    }

    max_rx=rt_sem_create("max_rx",0,RT_IPC_FLAG_FIFO);
    if(max_rx==RT_NULL)
    {
        LOG_E("max_rx_sem create failed");
        return;
    }

    tid = rt_thread_create("max_rx", maxicam_rx_thread_entry, RT_NULL, MAXICAM_RX_STACK_SIZE, 10, 10);
    if (tid != RT_NULL) rt_thread_startup(tid);
    else LOG_E("max_rx thread create failed");

    rt_device_set_rx_indicate(m_dev, screen_rx_indicate);

    s_inited = RT_TRUE;
}

/* 返回待消费的商品编号：0=没有新码，0xFF=非法码，1~N=合法编号
 * 读走清零，同一个码只会被消费一次；读和清零之间关中断，
 * 否则解析线程在两步之间写入的码会被这次清零丢掉 */
uint8_t BSP_maxcam_get(void)
{
    rt_base_t level;
    uint8_t code;

    level = rt_hw_interrupt_disable();
    code = rx;
    rx = 0;
    rt_hw_interrupt_enable(level);

    return code;
}
