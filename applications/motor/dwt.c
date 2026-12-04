#include "dwt.h"
#include "main.h"   /* SystemCoreClock 声明来自 HAL 头文件；本编译单元未包含 drv_common.h，无宏冲突 */

/* 64位扩展时间戳 —— 消除32位CYCCNT的59秒溢出问题 */
static uint64_t g_tick64      = 0;   /* 累计原始tick总数 */
static uint32_t g_last_cyccnt = 0;   /* 上次CYCCNT值，用于检测溢出回绕 */


/**
  * @brief  初始化DWT计数器
  * @param  无
  * @retval 无
  * @note   使用延时函数前，必须调用本函数
  */
void DWT_Init(void)
{
    /* 使能DWT外设 */
    DWT_REG_DEMCR |= (uint32_t)DEMCR_TRCENA;
    
    /* DWT CYCCNT寄存器计数清0 */
    DWT_REG_CYCCNT = (uint32_t)0U;      //使能CYCCNT寄存器之前，先清0
    
    /* 使能Cortex-M DWT CYCCNT寄存器 */
    DWT_REG_CTRL  |=(uint32_t)DWT_CTRL_CYCCNTENA;

    /* 初始化64位扩展时间戳状态 */
    g_tick64 = 0;
    g_last_cyccnt = 0;
}


/**
  * @brief  读取当前时间戳
  * @param  无
  * @retval 当前时间戳，即DWT_REG_CYCCNT寄存器的值
  */
uint32_t DWT_GetTick(void)
{ 
    return ((uint32_t)DWT_REG_CYCCNT);
}

/**
  * @brief  节拍数转化时间间隔(微妙单位)
  * @param  tick :需要转换的节拍数
  * @param  frequency :内核时钟频率
  * @retval 当前时间戳(微妙单位)
  * 采用先乘后除顺序，避免整数除法截断（1000000/frequency=0）
  */
uint32_t DWT_TickToMicrosecond(uint32_t tick,uint32_t frequency)
{ 
    return (uint32_t)((uint64_t)tick * 1000000ULL / (uint64_t)frequency);
}

//获取系统时间
//单位Us
//溢出时间59秒
uint32_t DWT_GetTick_Us(void)
{
	return DWT_TickToMicrosecond(DWT_GetTick(),SystemCoreClock);
}

/**
  * @brief  获取64位扩展的微秒时间戳，消除32位CYCCNT 59秒溢出问题
  * @param  无
  * @retval 64位微秒时间戳（约2.97天才会溢出）
  * @note   需在上电后至少每59秒被调用一次（编码器ISR满足此条件）。
  *         内部关中断保护，可在ISR和主循环中安全调用。
  */
uint64_t DWT_GetTick_Us64(void)
{
    uint32_t now;
    uint32_t delta;

    __disable_irq();
    now = DWT_GetTick();
    delta = now - g_last_cyccnt;  /* 无符号减法自动处理CYCCNT溢出回绕 */
    g_tick64 += (uint64_t)delta;
    g_last_cyccnt = now;

    uint64_t result = g_tick64 * 1000000ULL / (uint64_t)SystemCoreClock;
    __enable_irq();

    return result;
}

/**
  * @brief  DWT计数实现精确延时，32位计数器
  * @param  time : 延迟长度，单位1 us
  * @retval 无
  * @note   无
  */
void DWT_DelayUs(uint32_t time)
{
    /* 将微秒转化为对应的时钟计数值*/
    uint32_t tick_duration= time * (SystemCoreClock / 1000000) ;
    uint32_t tick_start = DWT_GetTick();         /* 刚进入时的计数器值 */
    
    while(DWT_GetTick() - tick_start < tick_duration);
}

/**
  * @brief  DWT计数实现精确延时，32位计数器
  * @param  time : 延迟长度，单位1 ms
  * @retval 无
  */
void DWT_DelayMs(uint32_t time)
{
    for(uint32_t i = 0; i < time; i++)
    {
        DWT_DelayUs(1000);
    }
}


/**
  * @brief  DWT计数实现精确延时，32位计数器
  * @param  time : 延迟长度，单位1 S
  * @retval 无
  */
void DWT_DelayS(uint32_t time)
{
    for(uint32_t i = 0; i < time; i++)
    {
        DWT_DelayMs(1000);
    }
}
