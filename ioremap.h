/*
 * 转发头文件（项目级补丁）
 *
 * 背景：RT-Thread 5.1 在 Cortex-M 上启用 RT_USING_DM 时，
 *       drivers/core/dm.h 会 #include <ioremap.h>，
 *       但 ioremap.h 位于 rt-thread/components/mm/，
 *       该目录只在 ARCH_MM_MMU（Cortex-A/RISCV64）时才加入 include 路径。
 *
 * 本文件位于项目根目录（已在编译 include 路径中），
 * 使 <ioremap.h> 能被解析到真正的实现头文件，仅提供声明，不引入额外代码。
 */
#ifndef __PROJECT_FORWARD_IOREMAP_H__
#define __PROJECT_FORWARD_IOREMAP_H__

#include "rt-thread/components/mm/ioremap.h"

#endif /* __PROJECT_FORWARD_IOREMAP_H__ */
