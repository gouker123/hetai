/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-11-26     g2006       the first version
 */
#include "hx711_Task.h"
#include "dwt.h"
#include "app_usart.h"

#define CALIBRATION 184.8 //参考质量

static float sum, out;   // sum:空载零点 out:输出重量(g)
static int32_t raw;
static volatile int tare_request;   // 按键线程置位，测量线程消费
static volatile rt_bool_t weigh_enable = RT_FALSE;   // 称重开关，屏幕线程置位，测量线程消费/初始化状态

// DOUT 拉低表示数据就绪；超时返回 -1，避免芯片不在位时死等
static int hx711_wait_ready(void)
{
    rt_uint32_t timeout = 200;
    while (rt_pin_read(HX711_DOUT_PIN) == 1)
    {
        if (--timeout == 0)
        {
            return -1;
        }
        rt_thread_mdelay(1);
    }
    return 0;
}
// PD_SCK 高电平须 0.2~50µs，超 60µs 芯片断电，故关中断保证脉宽
static inline void hx711_sck_pulse(void)
{
    rt_base_t level = rt_hw_interrupt_disable();
    rt_pin_write(HX711_SCK_PIN,1);
    DWT_DelayUs(1);
    rt_pin_write(HX711_SCK_PIN,0);
    rt_hw_interrupt_enable(level);
}

static rt_int32_t hx711_filter(rt_int32_t raw)
{
    static rt_int32_t  buf[8];
    static rt_int32_t  sum = 0;
    static rt_uint32_t idx = 0;
    static rt_uint32_t cnt = 0;

    sum -= buf[idx];
    buf[idx] = raw;
    sum += raw;
    idx = (idx + 1) % 8;

    if (cnt < 8)
    {
        cnt++;
    }

    return sum / (rt_int32_t)cnt;
}

//next 选择增益：1-128 2-32 3-64（第 24 个脉冲之后额外补充的脉冲数）
//读取一帧 24 位原始值：返回 0=成功，-1=等待超时；结果通过 raw 输出
static int hx711_read_raw(uint8_t next, int32_t *raw)
{
    uint32_t receive = 0;

    rt_pin_write(HX711_SCK_PIN, 0);
    if (hx711_wait_ready() != 0)
    {
        return -1;
    }

    for (int i = 0; i < 24; i++)
    {
        // 上升沿移出数据，下降沿后读取
        hx711_sck_pulse();
        receive <<= 1;
        if (rt_pin_read(HX711_DOUT_PIN) == 1)
        {
            receive |= 1;
        }
    }

    //额外 1~3 个脉冲选择下一次转换的通道与增益
    for (int i = 0; i < next; i++)
    {
        hx711_sck_pulse();
    }

    //传来的值为补码/判断符号位
    if (receive & 0x800000)
    {
        receive |= 0xFF000000u;
    }

    *raw = (int32_t)receive;
    return 0;
}

// 采空载均值作零点，只在测量线程里调用以独占 HX711
static void hx711_zero(void)
{
    int n = 0;
    sum = 0;   // 重复去皮先清掉旧零点
    for (int i = 0; i < 8; i++)
    {
        if (hx711_read_raw(1, &raw) == 0)
        {
            sum += (float)raw;
            n++;
        }
    }
    if (n > 0)
        sum /= n;
}

// 供按键回调调用，只置标志，实际去皮交给测量线程
void hx711_request_zero(void)
{
    tare_request = 1;
}

/* 供屏幕线程调用，只置标志。
 * 不能用 rt_thread_suspend/resume 控制测量线程：RT-Thread 只允许线程挂起自己，
 * 挂起其他线程会触发断言；且本线程大部分时间在 mdelay 里，本来就处于挂起态 */
void hx711_enable(rt_bool_t on)
{
    weigh_enable = on;
}

void hx711_Init(void)
{
    rt_pin_mode(HX711_SCK_PIN, PIN_MODE_OUTPUT);
    rt_pin_write(HX711_SCK_PIN, PIN_LOW);

    rt_pin_mode(HX711_DOUT_PIN, PIN_MODE_INPUT);

    rt_pin_mode(HX711_KEY, PIN_MODE_INPUT_PULLUP);
}

void hx711_thread_entry(void *parameter)
{
    float reference;
    int32_t Rx1;

    reference = 134820/CALIBRATION;   // 标定斜率，counts/g

    rt_thread_mdelay(500);   // 等芯片上电稳定后再采零点
    hx711_zero();

    while(1)
    {
        if (tare_request)
        {
            tare_request = 0;
            hx711_zero();
        }

        if (!weigh_enable)   // 称重关闭：不采样、不打印，重量保持 0
        {
            out = 0;
            rt_thread_mdelay(100);
            continue;
        }

        if (hx711_read_raw(1, &raw) == 0)
        {
            Rx1 = hx711_filter(raw);
            out = ((float)Rx1 - sum)/reference;
            //app_printf("%f\n",out);
            rt_thread_mdelay(100);
        }
    }
}

float hx711_get_weight(void)
{
    return out;
}
