/*
 * 转发头文件（项目级补丁）
 *
 * 背景：RT-Thread 5.1 在 Cortex-M 上启用 RT_USING_DM 时，
 *       drivers/pic.h 会 #include <bitmap.h>，
 *       但 bitmap.h 位于 rt-thread/components/utilities/libadt/bitmap/，
 *       该目录只在打开 RT_USING_ADT 时才加入 include 路径。
 *
 * 本文件位于项目根目录（已在编译 include 路径中），只负责补上路径。
 */
#ifndef __PROJECT_FORWARD_BITMAP_H__
#define __PROJECT_FORWARD_BITMAP_H__

#include "rt-thread/components/utilities/libadt/bitmap/bitmap.h"

#endif /* __PROJECT_FORWARD_BITMAP_H__ */
