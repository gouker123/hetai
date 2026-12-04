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

#define DBG_TAG "maxicam"
#define DBG_LVL DBG_LOG
#include <rtdbg.h>

static rt_device_t m_dev = RT_NULL;
static rt_bool_t s_inited = RT_FALSE;//防止多次初始化
static rt_sem_t max_rx;
static rt_thread_t tid;
static uint8_t rx;//商品编号


static void BSP_maxcam_parse_byte(rt_uint8_t b)
{

}

static void maxicam_rx_thread_entry(void *param)
{
    rt_uint8_t ch;

    while (1)
    {
        if (rt_sem_take(max_rx, RT_WAITING_FOREVER) != RT_EOK)
            continue;
        while (rt_device_read(m_dev, 0, &ch, 1) == 1)
            BSP_maxcam_parse_byte(ch);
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

    tid = rt_thread_create("max_rx", maxicam_rx_thread_entry, RT_NULL,2048, 10, 10);
    if (tid != RT_NULL) rt_thread_startup(tid);
    else LOG_E("scr_rx thread create failed");

    rt_device_set_rx_indicate(m_dev, screen_rx_indicate);

    s_inited = RT_TRUE;
}

//返回商品编号
uint8_t BSP_maxcam_get(void)
{
    return rx;
}
