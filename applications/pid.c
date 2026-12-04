#include "pid.h"

/* ================================================================
 *                    位置式 PID
 * ================================================================ */

void pos_pid_init(pos_pid_t *pid, float Kp, float Ki, float Kd, float delta_t)
{
    pid->Kp   = Kp;
    pid->Ki   = Ki;
    pid->Kd   = Kd;
    pid->delta_t = delta_t;
    pid->setdata  = 0;
    pid->updateLimit = 1e+34f;
    pid->lowLimit    = -1e+34f;
    pid->err_k_1 = 0;
    pid->err_int = 0;
    pid->err_dev = 0;
    pid->integral_sep_threshold = 1e+34f;
    pid->first_call = 1;
}

void pos_pid_set(pos_pid_t *pid, float setdata, float updateLimit, float lowLimit)
{
    pid->setdata     = setdata;
    pid->updateLimit = updateLimit;
    pid->lowLimit    = lowLimit;
}

void pos_pid_set_integral_sep(pos_pid_t *pid, float threshold)
{
    pid->integral_sep_threshold = threshold;
}

float pos_pid_compute(pos_pid_t *pid, float FB)
{
    float err, KP, KI, KD, err_dev_1, output;

    err = pid->setdata - FB;
    KP  = pid->Kp * err;

    // 舍弃第一次积分值
    if (pid->first_call) {
        pid->err_int    = 0;
        pid->first_call = 0;
    }

    // 积分分离：误差在阈值内才积分
    if (err < pid->integral_sep_threshold && err > -pid->integral_sep_threshold) {
        pid->err_int += (pid->err_k_1 + err) * pid->delta_t / 2.0f;  // 梯形积分
    }

    // 抗积分饱和
    if (pid->Ki != 0.0f) {
        float int_limit_up  = pid->updateLimit / pid->Ki;
        float int_limit_low = pid->lowLimit    / pid->Ki;
        float int_up, int_low;
        if (int_limit_up >= int_limit_low) {
            int_up  = int_limit_up;
            int_low = int_limit_low;
        } else {
            int_up  = int_limit_low;
            int_low = int_limit_up;
        }
        if (pid->err_int > int_up)  pid->err_int = int_up;
        if (pid->err_int < int_low) pid->err_int = int_low;
    }

    KI = pid->Ki * pid->err_int;

    // 微分项 + 一阶低通滤波
    err_dev_1    = (err - pid->err_k_1) / pid->delta_t;
    pid->err_dev = 0.5f * err_dev_1 + 0.5f * pid->err_dev;
    KD = pid->Kd * pid->err_dev;

    pid->err_k_1 = err;

    output = KP + KI + KD;

    // 输出限幅
    if (output > pid->updateLimit) output = pid->updateLimit;
    if (output < pid->lowLimit)    output = pid->lowLimit;

    return output;
}

void pos_pid_reset(pos_pid_t *pid)
{
    pid->err_k_1 = 0;
    pid->err_int = 0;
    pid->err_dev = 0;
    pid->first_call = 1;
}


/* ================================================================
 *                    增量式 PID
 * ================================================================ */

void inc_pid_init(inc_pid_t *pid, float Kp, float Ki, float Kd, float delta_t)
{
    pid->Kp   = Kp;
    pid->Ki   = Ki;
    pid->Kd   = Kd;
    pid->delta_t = delta_t;
    pid->setdata  = 0;
    pid->updateLimit = 1e+34f;
    pid->lowLimit    = -1e+34f;
    pid->err_k_1  = 0;
    pid->err_k_2  = 0;
    pid->delta_output = 0;
    pid->err_dev_inc  = 0;
    pid->second_call  = 0;
}

void inc_pid_set(inc_pid_t *pid, float setdata, float updateLimit, float lowLimit)
{
    pid->setdata     = setdata;
    pid->updateLimit = updateLimit;
    pid->lowLimit    = lowLimit;
}
float inc_pid_compute(inc_pid_t *pid, float FB)
{
    float err = 0, KP, KI, KD, err_dev_raw;
    float delta;

    err = pid->setdata - FB;

    // 前两次丢弃：等 err_k_1 和 err_k_2 积累有效的历史值
    if (pid->second_call < 2) {
        pid->err_k_2 = pid->err_k_1;
        pid->err_k_1 = err;
        pid->second_call++;
        return pid->delta_output;
    }

    KP = pid->Kp * (err - pid->err_k_1);
    KI = pid->Ki * pid->delta_t * err;

    // 微分项 + 一阶低通滤波
    err_dev_raw      = (err - 2.0f * pid->err_k_1 + pid->err_k_2) / pid->delta_t;
    pid->err_dev_inc = 0.5f * err_dev_raw + 0.5f * pid->err_dev_inc;
    KD = pid->Kd * pid->err_dev_inc;

    delta = KP + KI + KD;
    pid->delta_output += delta;

    // 输出限幅
    if (pid->delta_output > pid->updateLimit) pid->delta_output = pid->updateLimit;
    if (pid->delta_output < pid->lowLimit)    pid->delta_output = pid->lowLimit;

    pid->err_k_2 = pid->err_k_1;
    pid->err_k_1 = err;

    return pid->delta_output;
}

void inc_pid_reset(inc_pid_t *pid)
{
    pid->err_k_1  = 0;
    pid->err_k_2  = 0;
    pid->delta_output = 0;
    pid->err_dev_inc  = 0;
    pid->second_call  = 0;
}
