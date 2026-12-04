#ifndef PID_H
#define PID_H

#include <stdint.h>

/* ========== 位置式PID ========== */
typedef struct {
    float Kp;
    float Ki;
    float Kd;
    float delta_t;                  // 采样周期
    float setdata;                  // 设定值
    float updateLimit;              // 输出上限
    float lowLimit;                 // 输出下限
    float err_k_1;                  // e(k-1)
    float err_int;                  // 积分累加器
    float err_dev;                  // 微分滤波器状态
    float integral_sep_threshold;   // 积分分离阈值
    uint8_t first_call;             // 首次调用标志
} pos_pid_t;

void pos_pid_init(pos_pid_t *pid, float Kp, float Ki, float Kd, float delta_t);
void pos_pid_set(pos_pid_t *pid, float setdata, float updateLimit, float lowLimit);
void pos_pid_set_integral_sep(pos_pid_t *pid, float threshold);
float pos_pid_compute(pos_pid_t *pid, float FB);
void pos_pid_reset(pos_pid_t *pid);

/* ========== 增量式PID ========== */
typedef struct {
    float Kp;
    float Ki;
    float Kd;
    float delta_t;                  // 采样周期
    float setdata;                  // 设定值
    float updateLimit;              // 输出上限
    float lowLimit;                 // 输出下限
    float err_k_1;                  // e(k-1)
    float err_k_2;                  // e(k-2)
    float delta_output;             // 增量累积输出
    float err_dev_inc;              // 微分滤波器状态
    uint8_t second_call;            // 前两次丢弃计数
} inc_pid_t;

void inc_pid_init(inc_pid_t *pid, float Kp, float Ki, float Kd, float delta_t);
void inc_pid_set(inc_pid_t *pid, float setdata, float updateLimit, float lowLimit);
float inc_pid_compute(inc_pid_t *pid, float FB);
void inc_pid_reset(inc_pid_t *pid);

#endif
