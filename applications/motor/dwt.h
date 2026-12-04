#ifndef __BSP_DWT_H
#define __BSP_DWT_H

/* 本头文件只需要 uint32_t/uint64_t 类型。
   不要包含 main.h：其中的 Error_Handler 函数声明会与 drv_common.h
   定义的 0 参数宏 Error_Handler() 冲突（先包含 board.h 的编译单元会报错） */
#include <stdint.h>


/*
 在Cortex-M里面有一个外设叫DWT(Data Watchpoint and Trace)，该外设有一个32位的寄存器叫CYCCNT，它是一个向上的计数器，记录的是内核时钟运行的个数，
 假设内核频率为72M，内核跳一次的时间大概为1/72M=14ns（最长能记录的时间为：60s=2 的32 次方/72000000）。当CYCCNT溢出之后，会清0重新开始向上计数。
 使能CYCCNT计数的操作步骤：
 
 1、先使能DWT外设准备，这个由另外内核调试寄存器DEMCR的位24控制，写1使能
 2、使能CYCCNT寄存器之前，先清0
 3、使能CYCCNT计数器，这个由DWT_CTRL(代码上宏定义为DWT_CR)的位0控制，写1使能
 4、CYCCNT和us互相转换：1/SystemCoreClock*CYCCNT（S）  = 1000/SystemCoreClock*CYCCNT（MS）= 1000000/SystemCoreClock*CYCCNT（US） = (X)US

*/


/* DWT时间戳相关寄存器定义。
   宏名不能与 CMSIS 结构体成员同名（如 core_cm4.h 的 CoreDebug_Type.DEMCR），
   否则本头文件先于 HAL 头文件被包含时，成员名会被宏展开导致语法错误 */
#define DWT_REG_DEMCR   (*(uint32_t *)(0xE000EDFC))
#define DWT_REG_CTRL    (*(uint32_t *)(0xE0001000))
#define DWT_REG_CYCCNT  (*(uint32_t *)(0xE0001004))

#define DEMCR_TRCENA            (1<<24)
#define DWT_CTRL_CYCCNTENA      (1<<0)


void DWT_Init(void);
uint32_t DWT_GetTick(void);
uint32_t DWT_TickToMicrosecond(uint32_t tick,uint32_t frequency);

void DWT_DelayUs(uint32_t time);
void DWT_DelayMs(uint32_t time);
void DWT_DelayS(uint32_t time);

uint32_t DWT_GetTick_Us(void);
uint64_t DWT_GetTick_Us64(void);  /* 64位扩展微秒时间戳，消除59秒溢出限制 */


#endif /* __BSP_DWT_H  */
