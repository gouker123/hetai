#include "encoder.h"
#include <rtthread.h>
#include <board.h>
#include <rtdevice.h>

/* ============================================================ */
/* 内部辅助函数                                                   */
/* ============================================================ */

/*
 * 正交解码 —— 根据 A/B 相电平判断本次方向
 * 原理：A 相触发中断时读取 B 相电平，
 *       A≠B → 正转（A 超前 B），A=B → 反转（B 超前 A）
 * 返回：1=正转，-1=反转
 */
static int8_t encoder_decode(uint8_t a_level, uint8_t b_level)
{
    if ((a_level == 1 && b_level == 0) || (a_level == 0 && b_level == 1))
        return 1;   /* A≠B → 正转 */
    else
        return -1;  /* A=B → 反转 */
}

/*
 * 5 点滑动窗口平均滤波
 * 将 raw 加入环形缓冲区，返回当前窗口均值
 * 前 5 次只对已有样本求平均（cnt 逐步增长到 5）
 */
static float encoder_filter(encoder_t* enc, float raw)
{
    enc->sum -= enc->buf[enc->idx];
    enc->buf[enc->idx] = raw;
    enc->sum += raw;
    enc->idx = (enc->idx + 1) % 5;
    if (enc->cnt < 5) enc->cnt++;
    return enc->sum / enc->cnt;
}

/* 角度因子：每脉冲对应度数 = 360 / pole_pairs / 2（倍频）/ gear_ratio */
static float encoder_angle_factor(const encoder_t* enc)
{
    return 360.0f / (float)enc->pole_pairs / 2.0f / (float)enc->gear_ratio;
}

/*
 * 速度系数：每脉冲弧度 × tick_per_second
 * 推导：每脉冲角度 = 2π / pole_pairs / 2（倍频）/ gear_ratio（rad）
 *       速度 = 每脉冲角度 × direction / (T / tick_per_second)
 *            = direction × 2π × tick_per_second / pole_pairs / 2 / gear_ratio / T
 *            = direction × π × tick_per_second / pole_pairs / gear_ratio / T
 */
static float encoder_speed_factor(const encoder_t* enc)
{
    return 3.141592653589793f * (float)enc->tick_per_second
           / (float)enc->pole_pairs
           / (float)enc->gear_ratio;
}

/* ============================================================ */
/* 对外 API                                                      */
/* ============================================================ */

/*
 * 初始化编码器实例
 * 清零所有状态、存储配置参数、清空滤波器
 */
void encoder_Init(encoder_t* enc, const encoder_cfg_t* cfg)
{
    /* 清零运行状态 */
    enc->count     = 0;
    enc->direction = 0;
    enc->speed     = 0.0f;
    enc->t1        = 0;
    enc->t2        = 0;

    /* 存储配置 */
//    enc->a_port          = cfg->a_port;
//    enc->a_pin           = cfg->a_pin;
//    enc->b_port          = cfg->b_port;
//    enc->b_pin           = cfg->b_pin;
    enc->a_pin           = cfg->a_pin;
    enc->b_pin           = cfg->b_pin;
    enc->pole_pairs      = cfg->pole_pairs;
    enc->gear_ratio      = cfg->gear_ratio;
    enc->tick_per_second = cfg->tick_per_second;
    enc->get_tick        = cfg->get_tick;

    /* 清空滑动窗口滤波器 */
    enc->idx = 0;
    enc->sum = 0.0f;
    enc->cnt = 0;
    for (uint8_t i = 0; i < 5; i++) {
        enc->buf[i] = 0.0f;
    }

}

/* 获取累计角度（度） */
float encoder_GetAngle(const encoder_t* enc)
{
    return (float)enc->count * encoder_angle_factor(enc);
}

/*
 * 获取瞬时速度（rad/s）
 * 内部关全局中断保护 t1/t2/direction 的原子读取
 * 含 5 点滑动窗口平均滤波，可在主循环中调用
 */
float encoder_GetSpeed(encoder_t* enc)
{
    /* 原子读取 ISR 共享变量（防止读到半更新值） */
    __disable_irq();
    uint64_t copy_t1 = enc->t1;
    uint64_t copy_t2 = enc->t2;
    int8_t   dir     = enc->direction;
    __enable_irq();

    uint64_t now = enc->get_tick();
    uint64_t T;

    /*
     * 选择时间间隔：
     *   - 优先用两次中断间隔 (copy_t1 - copy_t2)
     *   - 若距上次中断的时间更短，则用 (now - copy_t1)
     * 这样能在高速和低速下都获得合理的 T
     */
    if ((copy_t1 > copy_t2) && ((copy_t1 - copy_t2) > (now - copy_t1)))
        T = copy_t1 - copy_t2;
    else
        T = now - copy_t1;

    if (T == 0) return enc->speed; /* 除零保护 */

    /* 瞬时速度 = 系数 × 方向 / 周期 */
    float raw = encoder_speed_factor(enc) * dir / (float)T;
    enc->speed = encoder_filter(enc, raw);
    return enc->speed;
}

/* 获取原始脉冲计数（调试用） */
int32_t encoder_GetRawCount(const encoder_t* enc)
{
    return enc->count;
}

/*
 * 编码器中断处理入口
 * ======================
 * 请在 HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin) 中根据触发引脚调用本函数。
 * 
 * 调用示例（写在 stm32f1xx_it.c 或 main.c 中）：
 *
 *   void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
 *   {
 *       if (GPIO_Pin == ENC_R_A_Pin) {
 *           encoder_ISR_Handler(&enc_R);
 *       }
 *       if (GPIO_Pin == ENC_L_A_Pin) {
 *           encoder_ISR_Handler(&enc_L);
 *       }
 *   }
 *
 * 前提：A 相引脚必须配置为 EXTI 上升/下降双边沿中断，
 *       B 相引脚配置为普通输入模式。
 *
 * 本函数在 ISR 上下文中执行，仅做：时间戳 → 读 A/B 相 → 正交解码 → 计数 + 方向更新。
 * 不做浮点运算和滤波（由主循环中 encoder_GetSpeed 完成）。
 */
void encoder_ISR_Handler(encoder_t* enc)
{
    uint8_t a_level, b_level;
    int8_t  dir_this;

    /* ---- 第 1 步：记录时间戳 ---- */
    enc->t2 = enc->t1;
    enc->t1 = enc->get_tick();

    /* ---- 第 2 步：读取 A/B 相电平 ---- */
    a_level = (uint8_t)rt_pin_read(enc->a_pin);
    b_level = (uint8_t)rt_pin_read(enc->b_pin);

    /* ---- 第 3 步：正交解码，判断本次方向 ---- */
    dir_this = encoder_decode(a_level, b_level);

    /* ---- 第 4 步：更新脉冲计数与方向标记 ---- */
    if (dir_this == 1) {
        enc->count++;
        /*
         * 方向标记逻辑：
         *   上次反转(-1) 本次正转 → 换向瞬间(0)，否则保持正转(1)
         */
        if (enc->direction == -1)
            enc->direction = 0;
        else
            enc->direction = 1;
    } else {
        enc->count--;
        /*
         *   上次正转(1) 本次反转 → 换向瞬间(0)，否则保持反转(-1)
         */
        if (enc->direction == 1)
            enc->direction = 0;
        else
            enc->direction = -1;
    }
}
