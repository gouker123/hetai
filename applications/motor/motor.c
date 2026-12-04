/*
#include <motor/motor.h>
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-11-25     g2006       the first version
 */
#include "dwt.h"
#include "encoder.h"
#include "motor.h"


//A1前轮左 A2前轮右 B1后轮左 B2后轮右
#define MOTOR_A1_RE GET_PIN(C,7)//EXTI/A相
#define MOTOR_A1_R GET_PIN(C,6)//B相位
#define MOTOR_A1_W1 GET_PIN(C,8)//AIN
#define MOTOR_A1_W2 GET_PIN(C,9)

#define MOTOR_A2_RE GET_PIN(D,9)
#define MOTOR_A2_R GET_PIN(D,8)
#define MOTOR_A2_W1 GET_PIN(D,10)
#define MOTOR_A2_W2 GET_PIN(D,11)


#define MOTOR_B1_RE GET_PIN(B,10)
#define MOTOR_B1_R GET_PIN(B,11)
#define MOTOR_B1_W1 GET_PIN(E,14)
#define MOTOR_B1_W2 GET_PIN(E,15)

#define MOTOR_B2_RE GET_PIN(E,12)
#define MOTOR_B2_R GET_PIN(E,13)
#define MOTOR_B2_W1 GET_PIN(E,10)
#define MOTOR_B2_W2 GET_PIN(E,11)

struct rt_device_pwm *pwm;

#define MOTOR_POLE_PAIRS    13U  // 磁极对数
#define MOTOR_GEAR_RATIO    20U  // 减速比

encoder_cfg_t A1,A2,B1,B2;

static encoder_t enc_A1, enc_A2, enc_B1, enc_B2;

/*
 * 四个编码器共用的 EXTI 回调
 * 驱动层按引脚号分派中断，args 在 attach_irq 时传入对应的 encoder_t 实例，
 */
static void motor_encoder_irq(void *args)
{
    encoder_ISR_Handler((encoder_t *)args);
}

/*
 * 单个电机的引脚初始化
 * a_pin : 编码器 A 相，上下边沿中断
 * b_pin : 编码器 B 相，普通输入（ISR 内读电平判断方向）
 * w1/w2 : 驱动器方向控制，推挽输出
 * enc   : 该电机对应的编码器实例，作为中断回调参数
 */
static void motor_gpio_init(rt_base_t a_pin, rt_base_t b_pin,
                            rt_base_t w1, rt_base_t w2, encoder_t *enc)
{
    // 方向引脚先置低，保证初始化期间驱动器保持停止状态
    rt_pin_mode(w1, PIN_MODE_OUTPUT);
    rt_pin_mode(w2, PIN_MODE_OUTPUT);
    rt_pin_write(w1, PIN_LOW);
    rt_pin_write(w2, PIN_LOW);

    //B相
    rt_pin_mode(b_pin, PIN_MODE_INPUT);

    //A 相：浮空输入 + 双边沿中断
    rt_pin_mode(a_pin, PIN_MODE_INPUT);
    rt_pin_attach_irq(a_pin, PIN_IRQ_MODE_RISING_FALLING, motor_encoder_irq, enc);
    rt_pin_irq_enable(a_pin, PIN_IRQ_ENABLE);
}

void motor_Init(void)
{
    DWT_Init();

    A1.a_pin           = MOTOR_A1_RE;
    A1.b_pin           = MOTOR_A1_R;
    A1.pole_pairs      = MOTOR_POLE_PAIRS;
    A1.gear_ratio      = MOTOR_GEAR_RATIO;
    A1.tick_per_second = 1000000U;
    A1.get_tick        = DWT_GetTick_Us64;
    encoder_Init(&enc_A1, &A1);

    A2.a_pin           = MOTOR_A2_RE;
    A2.b_pin           = MOTOR_A2_R;
    A2.pole_pairs      = MOTOR_POLE_PAIRS;
    A2.gear_ratio      = MOTOR_GEAR_RATIO;
    A2.tick_per_second = 1000000U;
    A2.get_tick        = DWT_GetTick_Us64;
    encoder_Init(&enc_A2, &A2);

    B1.a_pin           = MOTOR_B1_RE;
    B1.b_pin           = MOTOR_B1_R;
    B1.pole_pairs      = MOTOR_POLE_PAIRS;
    B1.gear_ratio      = MOTOR_GEAR_RATIO;
    B1.tick_per_second = 1000000U;
    B1.get_tick        = DWT_GetTick_Us64;
    encoder_Init(&enc_B1, &B1);

    B2.a_pin           = MOTOR_B2_RE;
    B2.b_pin           = MOTOR_B2_R;
    B2.pole_pairs      = MOTOR_POLE_PAIRS;
    B2.gear_ratio      = MOTOR_GEAR_RATIO;
    B2.tick_per_second = 1000000U;
    B2.get_tick        = DWT_GetTick_Us64;
    encoder_Init(&enc_B2, &B2);

    //16 个引脚的硬件配置
    motor_gpio_init(MOTOR_A1_RE, MOTOR_A1_R, MOTOR_A1_W1, MOTOR_A1_W2, &enc_A1);
    motor_gpio_init(MOTOR_A2_RE, MOTOR_A2_R, MOTOR_A2_W1, MOTOR_A2_W2, &enc_A2);
    motor_gpio_init(MOTOR_B1_RE, MOTOR_B1_R, MOTOR_B1_W1, MOTOR_B1_W2, &enc_B1);
    motor_gpio_init(MOTOR_B2_RE, MOTOR_B2_R, MOTOR_B2_W1, MOTOR_B2_W2, &enc_B2);

    pwm = (struct rt_device_pwm *)rt_device_find("pwm4");
    if (pwm == RT_NULL)
    {
        rt_kprintf("pwm4 not found, check RT_USING_PWM / BSP_USING_PWM4\n");
        return;
    }

    rt_err_t err = RT_EOK;
    err |= rt_pwm_enable(pwm, 1);
    err |= rt_pwm_enable(pwm, 2);
    err |= rt_pwm_enable(pwm, 3);
    err |= rt_pwm_enable(pwm, 4);
    if (err != RT_EOK)
        rt_kprintf("pwm start failed: %d\n", err);
}

//设置左侧轮胎旋转方向
//0-反转,1-正转
static void motor_setL_dir(int8_t dir)
{
    if(dir == 0)
    {
        rt_pin_write(MOTOR_A2_W1,1);
        rt_pin_write(MOTOR_A2_W2,0);
        rt_pin_write(MOTOR_B2_W1,1);
        rt_pin_write(MOTOR_B2_W2,0);
    }
    else if(dir == 1)
    {
        rt_pin_write(MOTOR_A2_W1,0);
        rt_pin_write(MOTOR_A2_W2,1);
        rt_pin_write(MOTOR_B2_W1,0);
        rt_pin_write(MOTOR_B2_W2,1);
    }
    else rt_kprintf("dir set errer");

}
//设置右侧轮胎旋转方向
//0-反转,1-正转
static void motor_setR_dir(int8_t dir)
{
    if(dir == 0)
    {
        rt_pin_write(MOTOR_A1_W1,1);
        rt_pin_write(MOTOR_A1_W2,0);
        rt_pin_write(MOTOR_B1_W1,1);
        rt_pin_write(MOTOR_B1_W2,0);
    }
    else if(dir == 1)
    {
        rt_pin_write(MOTOR_A1_W1,0);
        rt_pin_write(MOTOR_A1_W2,1);
        rt_pin_write(MOTOR_B1_W1,0);
        rt_pin_write(MOTOR_B1_W2,1);
    }
    else rt_kprintf("dir set errer");
}

//speed-100.0__100.0
static void motor_set_speed(struct rt_device_pwm *device, int channel,float speed)
{
    //占空比 = |speed|/100；period 固定 50000ns（20kHz）
    float duty = (speed < 0.0f) ? -speed : speed;

    if (duty > 100.0f)
        duty = 100.0f;

    rt_pwm_set(device, channel, 50000, (rt_uint32_t)(500.0f * duty));
}

void setL_speed(float speed)
{
    if(speed>=0) motor_setL_dir(1);
    else if (speed<0) motor_setL_dir(0);
    motor_set_speed(pwm,1,speed);
    motor_set_speed(pwm,2,speed);
}
void setR_speed(float speed)
{
    if(speed>=0) motor_setR_dir(1);
    else if (speed<0) motor_setR_dir(0);
    motor_set_speed(pwm,3,speed);
    motor_set_speed(pwm,4,speed);
}

//1-enc_A1 , 2-enc_A2 ,3-enc_B1 , 4-enc_B2
float get_speed(uint8_t flag)
{
    encoder_t *enc = NULL;

    if (flag == 1)      enc = &enc_A1;
    else if (flag == 2) enc = &enc_A2;
    else if (flag == 3) enc = &enc_B1;
    else if (flag == 4) enc = &enc_B2;

    if (enc == NULL)
        return 0.0f;

    return encoder_GetSpeed(enc);
}
