/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-11-19     g2006       the first version
 */
#include "app_usart.h"
#include <stdarg.h>
#include <stdio.h>
#include <rtdevice.h>

#define APP_PRINTF_BUF_SIZE    256

static rt_device_t s_uart_dev = RT_NULL;

//为app_printf获取串口号
static rt_device_t app_uart_device(void)
{
    rt_device_t dev;

    if (s_uart_dev != RT_NULL)
        return s_uart_dev;

    dev = rt_device_find(APP_USART_DEVICE_NAME);
    if (dev == RT_NULL)
        return RT_NULL;

    if (dev != rt_console_get_device() && dev->ref_count == 0)
    {

        if (rt_device_open(dev, RT_DEVICE_OFLAG_RDWR | RT_DEVICE_FLAG_STREAM) != RT_EOK)
            return RT_NULL;
    }

    s_uart_dev = dev;
    return s_uart_dev;
}

//自定义打印函数
int app_printf(const char *fmt, ...)
{
    char buf[APP_PRINTF_BUF_SIZE];
    va_list args;
    int len;
    rt_device_t dev;

    if (fmt == RT_NULL)
        return -1;

    dev = app_uart_device();
    if (dev == RT_NULL)
        return -1;

    va_start(args, fmt);
    /* 用 newlib 的 vsnprintf 替代内核 rt_vsnprintf：
     * 内核版本不支持 %f（仅消费参数后原样输出格式符），
     * 当前工程链接完整 newlib，原生支持浮点格式化，无需 -u _printf_float。
     * 注意：若今后改用 newlib-nano，必须在链接参数中加 -u _printf_float。 */
    len = vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    if (len > (int)sizeof(buf) - 1)
        len = (int)sizeof(buf) - 1;

    if (len <= 0)
        return len;

    return (int)rt_device_write(dev, 0, buf, len);
}

//串口初始化配置
void app_usart_Init(void)
{
    rt_device_t usart;
    struct serial_configure cfg = RT_SERIAL_CONFIG_DEFAULT;

    usart = rt_device_find(APP_USART_DEVICE_NAME);
    if (usart == RT_NULL) return;

    cfg.baud_rate = BAUD_RATE_115200;
    cfg.data_bits = DATA_BITS_8;
    cfg.stop_bits = STOP_BITS_1;
    cfg.parity    = PARITY_NONE;

    rt_device_control(usart, RT_DEVICE_CTRL_CONFIG, &cfg);
    rt_device_open(usart, RT_DEVICE_OFLAG_RDWR | RT_DEVICE_FLAG_STREAM);
}

