#ifndef __BSP_SCREEN_H__
#define __BSP_SCREEN_H__

#include <rtthread.h>
#include <rtdevice.h>

/*
 * 淘晶驰 TJC8048X270_110C 串口屏 BSP（UART4: PA0-TX / PA1-RX, 115200 8N1）
 *
 * 发送：TJC 指令字符串 + 3 字节 0xFF 结束符，本 BSP 自动追加结束符。
 *       屏幕 HMI 工程编码为 UTF-8，源码中的中文文本可直接传入，无需转码。
 * 接收：固定 7 字节事件帧 55 页面ID 控件ID 状态 FF FF FF（状态 01=按下 00=弹起），
 *       需在屏幕控件的按下/弹起事件里用 printh 发出，例如页0控件2按下：
 *       printh 55 00 02 01 ff ff ff
 *
 * 控件参数 obj 统一用字符串，支持控件名("t0")、控件ID("2")、
 * 跨页全局控件("main.t0")。注意 vis/tsw 官方限制只作用于当前页面。
 */

// 事件帧回调：运行在接收线程上下文，可安全使用阻塞 API
typedef void (*Screen_EventCb)(rt_uint8_t page_id, rt_uint8_t obj_id, rt_uint8_t state);

rt_err_t BSP_Screen_Init(void);
void BSP_Screen_SetEventCallback(Screen_EventCb cb);

rt_err_t BSP_Screen_Page(const char *page);                 // 切页：page 名称或ID
rt_err_t BSP_Screen_Text(const char *obj, const char *text); // 文本：obj.txt="text"
rt_err_t BSP_Screen_Num(const char *obj, rt_int32_t val);    // 整数：obj.val=n
rt_err_t BSP_Screen_Pic(const char *obj, rt_uint32_t pic_id); // 图片控件：obj.pic=n（n 为图库图片ID）
rt_err_t BSP_Screen_Vis(const char *obj, rt_uint8_t show);   // 隐藏/显示：vis obj,0/1
rt_err_t BSP_Screen_Tsw(const char *obj, rt_uint8_t enable); // 触摸失能/使能：tsw obj,0/1
rt_err_t BSP_Screen_SendRaw(const char *cmd);                // 自定义指令（自动补结束符）

#endif
