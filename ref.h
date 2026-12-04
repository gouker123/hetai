/*
 * 转发头文件（项目级补丁）
 *
 * 背景：RT-Thread 5.1 在 Cortex-M 上启用 RT_USING_CLK 时，
 *       drivers/clk.h 会 #include <ref.h>，
 *       但 ref.h 位于 rt-thread/components/utilities/libadt/ref/，
 *       只有打开 RT_USING_ADT（RT_USING_ADT_REF）时该目录才加入 include 路径。
 *
 * ref.h 中的 rt_ref_* 均为 static inline 实现，无需额外源文件，
 * 本文件只负责把 include 路径补上。
 */
#ifndef __PROJECT_FORWARD_REF_H__
#define __PROJECT_FORWARD_REF_H__

#include "rt-thread/components/utilities/libadt/ref/ref.h"

#endif /* __PROJECT_FORWARD_REF_H__ */
