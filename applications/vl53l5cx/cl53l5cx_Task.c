/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-11-22     g2006       the first version
 */
#include "cl53l5cx_Task.h"
#include "platform.h"
#include "vl53l5cx_api.h"
#include "board.h"

#define L5CX_WR_BUF_SIZE    (32768U + 2U)  //缓冲区最大大小
#define L5CX_I2C_BUS_NAME   "i2c1"         //与 board.h 中 BSP_USING_I2C1 对应

static rt_thread_t l5cx_read_thread;//读数据线程句柄

static struct rt_i2c_bus_device *l5cx_bus;//设备
static rt_uint8_t *l5cx_wr_buf;//发送缓冲区
static VL53L5CX_Configuration  l5cx_dev;//ST 库设备句柄，保存 platform 回调表
static VL53L5CX_ResultsData l5cx_results;//接收缓冲区
static uint8_t l5cx_zone_num = 0;//当前分辨率的 zone 数量（4x4=16，8x8=64）
static rt_mutex_t l5cx_data_mutex = RT_NULL;//保护 l5cx_results 的互斥量

//库函数写回调函数
//异常返回-1，成功返回0
static int32_t l5cx_write(uint16_t addr,uint16_t reg,uint8_t *buf,uint16_t len)
{
    rt_ssize_t ret;

        if (l5cx_wr_buf == RT_NULL || len > L5CX_WR_BUF_SIZE - 2U)//是否初始化或越界
            return -1;

        //适配库函数的寄存器地址参数
        l5cx_wr_buf[0] = (rt_uint8_t)(reg >> 8);
        l5cx_wr_buf[1] = (rt_uint8_t)(reg & 0xFF);
        memcpy(&l5cx_wr_buf[2], buf, len);

        //传入地址参数为8位，发送为7位
        ret = rt_i2c_master_send(l5cx_bus, (rt_uint16_t)(addr >> 1),
                                 RT_I2C_WR, l5cx_wr_buf, (rt_uint32_t)len + 2U);

        return (ret == (rt_ssize_t)(len + 2U)) ? 0 : -1;  //是否完整发出
}

//库函数读回调函数
//异常返回-1，成功返回0
static int32_t l5cx_read(uint16_t addr, uint16_t reg, uint8_t *buf, uint16_t len)
{
    struct rt_i2c_msg msgs[2];
    rt_uint8_t reg_buf[2];
    //传入地址参数为8位，发送为7位
    rt_uint16_t arr7 = (rt_uint16_t)(addr >> 1);

    //适配库函数的寄存器地址参数
    reg_buf[0] = (rt_uint8_t)(reg >> 8);
    reg_buf[1] = (rt_uint8_t)(reg & 0xFF);

    //读数据时，先发送寄存器地址再读
    //发送部分
    msgs[0].addr  = arr7;
    msgs[0].flags = RT_I2C_WR;
    msgs[0].len   = 2;
    msgs[0].buf   = reg_buf;
    //接收部分
    msgs[1].addr  = arr7;
    msgs[1].flags = RT_I2C_RD;
    msgs[1].len   = len;
    msgs[1].buf   = buf;

    return (rt_i2c_transfer(l5cx_bus, msgs, 2) == 2) ? 0 : -1;//是否完整发送
}

//库函数时基回调函数
//传入时基必须是ms
static int32_t l5cx_get_tick(void)
{
    return (int32_t)rt_tick_get();
}



int cl53l5cx_Init(void)
{
    l5cx_bus = rt_i2c_bus_device_find(L5CX_I2C_BUS_NAME);
    if (l5cx_bus == RT_NULL)
        return -RT_ERROR;

    if (l5cx_wr_buf == RT_NULL)
    {
        l5cx_wr_buf = rt_malloc(L5CX_WR_BUF_SIZE);   //初始化缓冲区
        if (l5cx_wr_buf == RT_NULL)
           return -RT_ENOMEM;
    }

    l5cx_data_mutex = rt_mutex_create("l5cx_data", RT_IPC_FLAG_PRIO);
    if (l5cx_data_mutex == RT_NULL) return -RT_ENOMEM;

    rt_memset(&l5cx_dev, 0, sizeof(l5cx_dev));
    //写入回调
    l5cx_dev.platform.address = VL53L5CX_DEFAULT_I2C_ADDRESS; //8位，发送接收转换
    l5cx_dev.platform.Write   = l5cx_write;
    l5cx_dev.platform.Read    = l5cx_read;
    l5cx_dev.platform.GetTick = l5cx_get_tick;

    return 0;
}

//初始化函数
//初始化固件与读取分开，让初始化固件阻塞时间以最低优先级运行，通过内部创建读数据任务
void cl53l5cx_Init_thread_entry(void* parameter)
{
    uint8_t status;//局部状态，避免与读线程共享同一个全局变量

    //0成功，1固件配置超时，2帧数据损坏，3CRC校验失败，4Xtalk校准数据下发失败，66传感器内部mcu出错，127参数无效，255通用错误
    status = vl53l5cx_init(&l5cx_dev);
    if (status != 0)
    {
        rt_kprintf("l5cx init failed: %d\n", status);
        return;
    }

    //设置分辨率和帧率
    status  = vl53l5cx_set_resolution(&l5cx_dev, VL53L5CX_RESOLUTION_4X4);
    status |= vl53l5cx_set_ranging_frequency_hz(&l5cx_dev, 10);
    if (status != 0)
    {
        rt_kprintf("l5cx config failed: %d\n", status);
        return;
    }
    l5cx_zone_num = 16;

    //启动连续测距
    status = vl53l5cx_start_ranging(&l5cx_dev);
    if (status != 0)
    {
        rt_kprintf("l5cx start failed: %d\n", status);
        return;
    }
    l5cx_read_thread = rt_thread_create("l5cx_read", cl53l5cx_read_thread_entry, RT_NULL, 2048, 10, 10);
    rt_thread_startup(l5cx_read_thread);

    rt_thread_delete(rt_thread_self());
}

//外部访问互斥量句柄
rt_mutex_t cl53l5cx_Get_mutex(void)
{
    return l5cx_data_mutex;
}
//读取数据任务函数
void cl53l5cx_read_thread_entry(void* parameter)
{
    uint8_t status;
    uint8_t is_ready = 0;
    int i;

    while (1)
    {
        status = vl53l5cx_check_data_ready(&l5cx_dev, &is_ready);
        if (status != 0)
        {
            rt_kprintf("l5cx poll failed: %d\n", status);
            vl53l5cx_stop_ranging(&l5cx_dev);//退出前停掉测距，避免传感器继续空转
            return;
        }

        if (is_ready == 0)
        {
            rt_thread_mdelay(1);
            continue;
        }

        //避免数据撕裂
        if (rt_mutex_take(l5cx_data_mutex, RT_WAITING_FOREVER) != RT_EOK)
        {
            continue;
        }
        status = vl53l5cx_get_ranging_data(&l5cx_dev, &l5cx_results);//读取数据
        rt_mutex_release(l5cx_data_mutex);

        if (status != 0)
        {
            rt_kprintf("l5cx read failed: %d\n", status);
            vl53l5cx_stop_ranging(&l5cx_dev);
            return;
        }

        for (i = 0; i < l5cx_zone_num; i++)
        {
            //当其为5或9时数据才有效
            if (l5cx_results.target_status[i] == 5 || l5cx_results.target_status[i] == 9)
            {
                rt_kprintf(" z%d,%dmm\n", i, l5cx_results.distance_mm[i]);
            }
        }
        rt_kprintf("_________________\n");
        rt_thread_mdelay(1000);
    }
}

