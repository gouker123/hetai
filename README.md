# 智能跟随购物车

基于 **STM32F407VE + RT-Thread 5.1.0** 的智能跟随购物车：扫码选购、称重计费、串口屏结算、四轮底盘驱动与编码器测速。

跟随以 **UWB 角度/距离**为主依据，**VL53L5CX 负责避障急停**，并规划了陀螺仪 + ToF、视觉辅助两级降级方案。

配套淘晶驰串口屏工程文件：[ht1.HMI](./ht1.HMI)

## 功能概览

| 模块 | 状态 | 说明 |
| --- | --- | --- |
| 扫码选购 | 已完成（BSP_maxicam 验证通过） | MaxiCam 摄像头模块经 UART3 输出商品名，按 `\n` 分帧，24 字节滑动窗口匹配商品表 |
| 称重计费 | 已完成 | HX711 24 位 ADC，8 点滑动平均，去皮零点，标定 184.8 counts/g |
| 购物车结算 | 已完成 | 最多 10 种商品，5 行/页翻页，行删除，总价与项数实时刷新 |
| 串口屏交互 | 已完成 | 淘晶驰 TJC8048X270_110C（800×480），6 个页面，7 字节事件帧 |
| 电机驱动 | 已完成 | 四路直流电机，TIM4 四通道 PWM 20 kHz，方向 GPIO 控制 |
| 编码器测速 | 已完成 | A 相双边沿中断 + B 相电平判向，4 倍频，5 点滑动窗口滤波，输出 rad/s |
| UWB 跟随（主策略） | 规划 | 成品 UWB 模块（一基站一标签，PDoA 双天线测角）串口输出角度与距离，接入 `control_Task` 做差速闭环 |
| VL53L5CX 避障急停 | 数据链路已完成 | I2C1，4×4 @10 Hz，读取任务已跑通；急停距离阈值待实测确定 |
| PID 控制 | 框架就绪 | 位置式/增量式 PID，含积分分离与输出限幅，等待 UWB 输入 |
| 降级跟随 A | 规划 | UWB 实测不理想时，用 BMI088 陀螺仪航向 + VL53L5CX 分区目标判断辅助跟随 |
| 降级跟随 B | 远期 | 再退一级用 MaxiCam2 视觉辅助定位 |
| IMU | 预留 | BMI088（SPI1），采样线程已写好但默认关闭 |

## 硬件平台

- **主控**：STM32F407VE（Cortex-M4F，RT-Thread 官方 f407ve BSP）
- **系统**：RT-Thread 5.1.0，Serial V1，Finsh/MSH 控制台
- **工具链**：arm-none-eabi-gcc（RT-Thread Studio / Eclipse ARM Cross GCC）
- **外设模块**：UWB 测距模块、MaxiCam 扫码模块、HX711 称重模块、VL53L5CX 8×8 ToF、BMI088 IMU、TJC8048X270_110C 串口屏、四路带编码器直流减速电机

### 外设与引脚分配

| 功能 | 外设资源 | 引脚 |
| --- | --- | --- |
| 控制台（MSH） | UART1 | PA9(TX) / PA10(RX) |
| PC 调试打印 | UART2 | PA2(TX) / PA3(RX) |
| MaxiCam 扫码 | UART3 115200 8N1 | PC10(TX) / PC11(RX) |
| 串口屏 | UART4 115200 8N1 | PA0(TX) / PA1(RX) |
| HX711 | GPIO | PE8(SCK) / PE9(DOUT) / PE7(去皮键) |
| VL53L5CX | I2C1（软件模拟） | PB6(SCL) / PB7(SDA) |
| BMI088 | SPI1 | PA5/PA6/PA7，片选 PB14/PB15 |
| 电机 PWM | TIM4 CH1~CH4 | PD12 / PD13 / PD14 / PD15 |
| 方向控制 | GPIO | A1: PC8/PC9，A2: PD10/PD11，B1: PE14/PE15，B2: PE10/PE11 |
| 编码器 | EXTI + GPIO | A1: PC7/PC6，A2: PD9/PD8，B1: PB10/PB11，B2: PE12/PE13 |

电机分组：`setL_speed()` 驱动 A2+B2（PWM CH1/CH2），`setR_speed()` 驱动 A1+B1（PWM CH3/CH4），占空比按 `|speed|/100` 换算，周期 50 µs（20 kHz）。

## UWB 跟随接口（预留）

- **模块形态**：成品 UWB 模块，一基站一标签
- **测角方式**：PDoA（到达相位差），双天线
- **输出数据**：目标方位角与距离，经模块串口输出
- **接入计划**：新增一路 UART 接收线程，按模块帧格式解析出 `(angle, distance)`，交由 `control_Task` 换算左右差速；角度用于转向修正，距离用于目标速度
- **串口资源**：当前 UART1/2/3/4 已全部占用，UWB 需再开一路空闲串口（具体外设与引脚以硬件接线为准）
- **状态**：模块帧格式与串口协议待确定，尚未编写代码

## 软件架构

按 RT-Thread 工程惯例分层：

- **BSP 层**（`drivers/board.c`、`usart_screen/BSP_*.c`、`motor/`）：串口、I2C、PWM 配置与设备驱动封装
- **应用层**（`applications/*.c`）：称重、扫码解析、界面状态机、购物车数据模型
- **算法层**（`pid.c`、`encoder.c`、`qmath.c`）：PID、测速、三角函数查表实现

模块间通过 PIN/Serial/PWM/I2C 设备框架解耦。独占资源（HX711、屏幕、扫码口）由各自的接收/测量线程统一访问，其他线程只置标志位。

## 目录结构

```
f407ve_Demo/
├── applications/
│   ├── app_usart.c/h        PC 调试串口与 app_printf
│   ├── main.c               模块初始化与线程创建
│   ├── hx711_Task.c/h       称重采样、滤波、去皮
│   ├── control_Task.c/h     跟随控制线程（待实现）
│   ├── pid.c/h              位置式/增量式 PID
│   ├── qmath.c/h            定点三角函数
│   ├── key/                 按键驱动与去皮按键应用
│   ├── motor/               电机驱动、正交编码器、DWT 微秒延时
│   ├── usart_screen/        串口屏 BSP、界面应用、MaxiCam 解析
│   └── vl53l5cx/            ST 官方 ToF API 与适配层
├── drivers/                 RT-Thread BSP（时钟、引脚、外设）
├── libraries/               STM32F4 HAL 与 CMSIS
├── rt-thread/               RT-Thread 5.1.0 内核
├── packages/                BMI088、CMSIS-Core 包（已随仓库入库）
├── ht1.HMI                  淘晶驰串口屏工程
└── .cproject / .project     RT-Thread Studio 工程文件
```

## 关键实现说明

**扫码识别**：UART3 中断接收，信号量唤醒解析线程；以 `\n` 为帧结束符，一帧内多字节内容写入 24 字节滑动窗口，逐条 `strstr` 匹配商品名。命中即置编号（1~10），整帧无命中置 `0xFF`（非法码）。`BSP_maxcam_get()` 读走清零并关中断保护，保证同一个码只消费一次。

**称重**：DOUT 低电平表示数据就绪，超时 200 ms 防死等；SCK 高电平脉宽控制在 1 µs 左右并关中断，避免超过 60 µs 触发芯片掉电。原始值经 8 点滑动平均，按 `(raw - zero) / (134820 / 184.8)` 换算为克。去皮与称重开关均由标志位请求，实际采样只在测量线程内执行。

**串口屏协议**：发送为 TJC 指令字符串 + `FF FF FF`，由 BSP 自动追加结束符；接收为固定 7 字节事件帧 `55 page obj state FF FF FF`，屏幕控件事件中用 `printh` 发出。事件回调只入消息队列，界面处理与周期刷新（100 ms）都在 `scr_app` 线程完成。

**购物车模型**：商品表 10 项（编号 = 下标 + 1），1~7 计件、8~10 称重。确认时结算数量/重量并写入槽位数组，删除采用槽位前移压缩，保证无空槽；总价全部用整数分运算，避免浮点误差。重量确认后冻结，总价随之固定。

**屏幕页面**：0 待机、1 综合（购物车）、2 付款、3 计件商品、4 称重商品、5 扫码错误。控件 `x0/x1` 为虚拟浮点（`vvs1` 控制小数位），商品图为 HMI 图库编号。

## 线程与任务

| 线程 | 优先级 | 栈（字节） | 职责 |
| --- | --- | --- | --- |
| max_rx | 10 | 2048 | 扫码数据解析 |
| scr_rx | 10 | 1024 | 屏幕事件帧解析 |
| scr_app | 11 | 3036 | 界面事件处理与周期刷新 |
| hx711 | 12 | 2048 | 称重采样（100 ms 周期） |
| l5cx_read | 10 | 2048 | ToF 障碍检测数据源（避障急停 / 降级跟随） |
| l5cx_init | 31 | 2048 | ToF 固件初始化（完成后自删除） |
| bmi088 | 8 | 2048 | IMU 采样（陀螺仪航向，降级跟随用） |
| control | 5 | 2048 | 跟随控制（UWB 输入 → 差速输出，待实现） |
| Key | 11 | 2048 | 按键扫描 |

> 当前 `main.c` 仅启动 `hx711` 线程（屏幕、按键、跟随、IMU 线程的创建语句处于注释状态），各模块底层初始化均已调用。

## 构建与烧录

1. RT-Thread Studio → `File → Import → RT-Thread Studio Project`，选择本目录
2. `Project → Clean` 后 `Build`（修改 `rtconfig.h` 或包配置后必须 Clean，避免增量编译不一致）
3. 下载：工程已内置 DAP-Link / J-Link / ST-Link 三种调试配置，任选其一烧录
4. 串口屏：用淘晶驰 USART HMI 软件打开 `ht1.HMI`，下载到屏幕（工程编码 UTF-8）

## 当前进度与后续计划

- [x] MaxiCam 扫码识别链路验证完成
- [x] HX711 称重与去皮
- [x] 串口屏六个页面与购物车结算
- [x] 四轮电机 PWM 驱动与编码器测速
- [x] VL53L5CX I2C 数据读取链路
- [ ] UWB 串口接入与角度/距离解析
- [ ] UWB 跟随主策略接入 `control_Task`，速度环/转向环整定
- [ ] VL53L5CX 避障急停：分区距离判定 + 电机立即停车（阈值待实测确定）
- [ ] 降级方案 A：BMI088 航向 + ToF 目标判断辅助跟随
- [ ] 降级方案 B：MaxiCam2 视觉辅助（远期）
- [ ] 屏幕端「付款/待机」流程联调

## 说明

- 传感器分工：UWB 负责跟随目标的角度与距离；VL53L5CX 只做安全层（避障急停），不参与正常跟随控制；陀螺仪与视觉仅作为 UWB 失效时的降级手段
- `packages/` 下 BMI088 与 CMSIS-Core 已作为普通源码文件入库，克隆后无需通过 RT-Thread Settings 重新拉取
- 串口屏与扫码口均依赖 `RT_DEVICE_FLAG_INT_RX`，缺失该标志时接收回调不会触发
- 引脚分配以 `drivers/board.h`、`applications/motor/motor.c`、`applications/hx711_Task.h` 为准
