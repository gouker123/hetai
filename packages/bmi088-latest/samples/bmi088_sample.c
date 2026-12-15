/*
 * Copyright (c) 2006-2020, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author      Notes
 * 2020-03-10     MyGuo       the first version
 */
 
#include <rtthread.h>
#include <rtdbg.h> 
#include "bmi088.h"
#include "drv_spi.h"
#include "bmi088_sample.h"
#include "app_usart.h"
#include "qmath.h"

#define BMI088_BUS_NAME "spi1"
#define BMI088A_SPI_NAME "spi10"
#define BMI088G_SPI_NAME "spi11"
#define INTERVAL_TIMER   5 //测量间隔(ms)
#define DT_SEC           (INTERVAL_TIMER / 1000.0f) //单周期时长(s)，陀螺仪积分用
/* 合加速度平方的有效区间(0.5g~1.5g)。用平方比较可避免引入 sqrtf 的数学库依赖 */
#define ACC_VALID_LO_SQ  (0.25f * 9.80665f * 9.80665f)
#define ACC_VALID_HI_SQ  (2.25f * 9.80665f * 9.80665f)

static struct bmi08x_dev *bmi_dev;
struct bmi088_data acc_test;
struct bmi088_data gyr_test;

void imu_thread_entry(void* parameter)
{
    //配置片选引脚
    rt_hw_spi_device_attach(BMI088_BUS_NAME, BMI088A_SPI_NAME, GPIOB, GPIO_PIN_14);
    rt_hw_spi_device_attach(BMI088_BUS_NAME, BMI088G_SPI_NAME, GPIOB, GPIO_PIN_15);

    //初始化
    bmi_dev = bmi088_init(BMI088A_SPI_NAME, BMI088G_SPI_NAME);
    if (bmi_dev == RT_NULL)
    {
        LOG_E("bmi088 init failed\r\n");
        app_printf("bmi088: init FAILED\r\n");
        return;
    }
    app_printf("bmi088: init OK\r\n");

    //计算零偏
    float ax=0.0f,ay=0.0f,az=0.0f,gx=0.0f,gy=0.0f,gz=0.0f;
    for(int i=0;i<300;i++)
    {
        bmi088_get_accel(bmi_dev,&acc_test);
        bmi088_get_gyro(bmi_dev,&gyr_test);
        ax+=acc_test.x;
        ay+=acc_test.y;
        az+=acc_test.z;

        gx+=gyr_test.x;
        gy+=gyr_test.y;
        gz+=gyr_test.z;

        rt_thread_mdelay(2);
    }
    ax=ax/300;
    ay=ay/300;
    az=az/300;
    gx=gx/300;
    gy=gy/300;
    gz=gz/300;

    while (1)
    {
        bmi088_get_accel(bmi_dev,&acc_test);
        bmi088_get_gyro(bmi_dev,&gyr_test);

        //零偏补偿前先判定加速度计是否有效。
        float a_sq = acc_test.x*acc_test.x + acc_test.y*acc_test.y + acc_test.z*acc_test.z;
        rt_uint8_t acc_valid = (a_sq > ACC_VALID_LO_SQ) && (a_sq < ACC_VALID_HI_SQ);

        acc_test.x-=ax;
        acc_test.y-=ay;
        acc_test.z-=(az-9.80665f);
        gyr_test.x-=gx;
        gyr_test.y-=gy;
        gyr_test.z-=gz;


        static float angle_p = 0.0f,  angle_r = 0.0f;

        if (acc_valid)
        {
            angle_p=qatan2(acc_test.y, acc_test.z)*57.29578f;//180/3.1415927/单位为度
            angle_r=qatan2(acc_test.x, acc_test.z)*57.29578f;
        }


        static float yaw,pitch,roll;
        /* 占位值：仅保证递推数值有效（Q 与 R 同时为 0 会使 K=0/0 变 NaN）。
         * 传感器恢复后需按实测噪声重新整定，Q/R 的量纲要与角度单位(度)一致 */
        static float Q_pitch = 0.001f, Q_roll = 0.001f;
        static float R_pitch = 1.0f,   R_roll = 1.0f;
        static float P_p    = 1.0f,  P_r    = 1.0f;

        float K;

        //pitch
        //先验估计：gyro 单位为 deg/s，dt 单位为 s
        pitch+=gyr_test.x*DT_SEC;
        //先验协方差
        P_p     = P_p + Q_pitch;
        // 观测不可信时只做预测、不更新，避免把损坏传感器的数据灌进状态
        if (acc_valid)
        {
            //卡尔曼增益
            K       = P_p / (P_p + R_pitch);
            //后验估计
            pitch = pitch + K * (angle_p - pitch);
            //后验协方差
            P_p     = (1.0f - K) * P_p;
        }

        //roll
        roll +=gyr_test.y * DT_SEC;
        P_r     = P_r + Q_roll;
        if (acc_valid)
        {
            K       = P_r / (P_r + R_roll);
            roll = roll + K * (angle_r - roll);
            P_r     = (1.0f - K) * P_r;
        }


        //加速度计无法准确提供yaw,故只能直接积分
        yaw+=gyr_test.z*DT_SEC;

        static rt_uint32_t print_cnt = 0;
        if (++print_cnt >= 20)
        {
            print_cnt = 0;
            app_printf("%f,%f,%f,%f,%f,%f\n",acc_test.x,acc_test.y,acc_test.z,gyr_test.x,gyr_test.y,gyr_test.z);
        }

        rt_thread_mdelay(INTERVAL_TIMER);
    }
    
}
