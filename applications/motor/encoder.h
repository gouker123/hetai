#ifndef ENCODER_H
#define ENCODER_H

#include "main.h"
#include <rtthread.h>

/* ============================================================
 * encoder 模块 —— 增量式编码器驱动（正交解码 + 速度/角度计算）
 *
 * 功能：
 *   - 正交编码（A/B 相），4 倍频计数与方向判断
 *   - 累计角度计算（度），基于磁极对数和减速比
 *   - 瞬时速度计算（rad/s），带 5 点滑动窗口平均滤波
 *   - 换向瞬间检测（方向标记为 0）
 *   - 实例化设计：每个编码器一个 encoder_t 实例，左右电机独立
 *
 * 依赖：HAL_GPIO_ReadPin / HAL_GPIO_Init（STM32 HAL 库）
 *       时间戳函数（如 DWT_GetTick_Us，由用户注入）
 *
 * 使用方式：
 *   1. 定义实例：encoder_t enc_L, enc_R;
 *   2. 填充配置：encoder_cfg_t cfg = { .a_port = GPIOA, .a_pin = GPIO_PIN_8,
 *                                      .b_port = GPIOB, .b_pin = GPIO_PIN_13,
 *                                      .pole_pairs = 13, .gear_ratio = 20,
 *                                      .tick_per_second = 1000000,
 *                                      .get_tick = DWT_GetTick_Us };
 *   3. 初始化：encoder_Init(&enc_L, &cfg);
 *               // 用户自行配置 GPIO + EXTI
 *   4. 在 HAL_GPIO_EXTI_Callback 中调用 encoder_ISR_Handler：
 *      void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin) {
 *          if (GPIO_Pin == ENC_L_A_Pin) encoder_ISR_Handler(&enc_L);
 *          if (GPIO_Pin == ENC_R_A_Pin) encoder_ISR_Handler(&enc_R);
 *      }
 *   5. 定期读取：encoder_GetAngle / encoder_GetSpeed
 * ============================================================ */

/* 编码器硬件配置（初始化时传入，初始化后不再使用该结构体） */
typedef struct {
//    GPIO_TypeDef* a_port;          /* A 相 GPIO 端口（需配置为 EXTI 上下边沿中断） */
//    uint16_t      a_pin;           /* A 相 GPIO 引脚 */
//    GPIO_TypeDef* b_port;          /* B 相 GPIO 端口（普通输入，用于电平判断） */
//    uint16_t      b_pin;           /* B 相 GPIO 引脚 */
    rt_base_t     a_pin;            /* A 相：GET_PIN(C,7)，由 PIN 框架负责 EXTI 配置 */
    rt_base_t     b_pin;            /* B 相：GET_PIN(C,6)，普通输入 */
    uint16_t      pole_pairs;      /* 电机磁极对数（例：13 对极 → 13） */
    uint16_t      gear_ratio;      /* 减速比（例：20:1 → 20） */
    uint32_t      tick_per_second; /* 时间戳单位转换：每秒 tick 数（微秒时间戳 → 1000000，毫秒 → 1000） */
    uint64_t    (*get_tick)(void); /* 时间戳获取函数（返回值单位需与 tick_per_second 匹配） */
} encoder_cfg_t;

/* 编码器实例（每个物理编码器对应一个） */
typedef struct {
    volatile int32_t count;        /* 脉冲计数（正转++，反转--） */
    volatile int8_t  direction;    /* 当前方向：1=正转，-1=反转，0=换向瞬间 */
    volatile float   speed;        /* 最新滤波后速度值 (rad/s) */

    volatile uint64_t t1;        /* 上次中断时间戳 */
    volatile uint64_t t2;        /* 上上次中断时间戳 */
    uint64_t    (*get_tick)(void); /* 时间戳函数指针 */

    uint16_t pole_pairs;           /* 磁极对数 */
    uint16_t gear_ratio;           /* 减速比 */
    uint32_t tick_per_second;      /* 每秒 tick 数（用于速度单位转换） */

    /* 引脚信息（ISR 中读取电平用） */
//    GPIO_TypeDef* a_port;
//    uint16_t      a_pin;
//    GPIO_TypeDef* b_port;
//    uint16_t      b_pin;

    rt_base_t     a_pin;            /* A 相：GET_PIN(C,7)，由 PIN 框架负责 EXTI 配置 */
    rt_base_t     b_pin;            /* B 相：GET_PIN(C,6)，普通输入 */

    /* 滑动窗口滤波（5 点平均） */
    float    buf[5];
    uint8_t  idx;
    float    sum;
    uint8_t  cnt;
} encoder_t;

/* ---- 对外 API ---- */

/* 初始化编码器实例
 * enc : 编码器实例指针（由调用者分配）
 * cfg : 硬件配置（引脚、磁极对数、减速比、时间戳参数）
 * 注意：本函数只初始化软件状态，GPIO/EXTI 由用户自行配置 */
void encoder_Init(encoder_t* enc, const encoder_cfg_t* cfg);

/* 获取累计角度
 * 单位：度（°）
 * 计算公式：count × 360 / pole_pairs / 2（倍频）/ gear_ratio */
float encoder_GetAngle(const encoder_t* enc);

/* 获取瞬时速度（含 5 点滑动窗口滤波）
 * 单位：rad/s
 * 注意：本函数内部会关全局中断保护数据读取，可在主循环中任意调用 */
float encoder_GetSpeed(encoder_t* enc);

/* 获取原始脉冲计数（调试用） */
int32_t encoder_GetRawCount(const encoder_t* enc);

/* ============================================================
 * 编码器中断处理入口 —— 请在 HAL_GPIO_EXTI_Callback 中调用
 *
 * 本函数完成：时间戳记录 → A/B 相正交解码 → 脉冲计数 → 方向更新
 * 速度计算不在此处（由 encoder_GetSpeed 在主循环中完成，避免 ISR 浮点运算）
 *
 * 调用示例（写在 stm32f1xx_it.c 或 main.c 中）：
 *
 *   void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
 *   {
 *       // 右电机编码器 —— A 相 EXTI 触发
 *       if (GPIO_Pin == ENC_R_A_Pin) {
 *           encoder_ISR_Handler(&enc_R);
 *       }
 *       // 左电机编码器 —— A 相 EXTI 触发
 *       if (GPIO_Pin == ENC_L_A_Pin) {
 *           encoder_ISR_Handler(&enc_L);
 *       }
 *   }
 *
 * 前提：A 相引脚必须配置为 EXTI 上升/下降双边沿中断，
 *       B 相引脚配置为普通输入模式。GPIO 和 EXTI 初始化
 *       不由本模块完成，需用户自行编写。
 * ============================================================ */
void encoder_ISR_Handler(encoder_t* enc);

#endif
