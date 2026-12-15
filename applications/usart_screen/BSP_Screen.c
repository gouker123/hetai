#include "BSP_Screen.h"
#include "app_usart.h"
#include <stdarg.h>
#include <string.h>

#define DBG_TAG "bsp.screen"
#define DBG_LVL DBG_LOG
#include <rtdbg.h>

#define SCREEN_DEV_NAME       "uart4"
#define SCREEN_CMD_BUF_SIZE   256
#define SCREEN_RX_STACK_SIZE  1024

static rt_device_t s_dev = RT_NULL;
static struct rt_mutex s_tx_mutex;
static struct rt_semaphore s_rx_sem;
static Screen_EventCb s_event_cb = RT_NULL;
static rt_bool_t s_inited = RT_FALSE;//防止多次初始化

/* 发送一条指令，自动追加 TJC 协议要求的 3 字节 0xFF 结束符。
 * 互斥锁保证多线程调用时指令字节不交错；
 * 超长指令整条拒绝而非截断，避免屏幕收到半条指令后与结束符错位 */
static rt_err_t screen_send_fmt(const char *fmt, ...)
{
    char buf[SCREEN_CMD_BUF_SIZE];
    va_list args;
    int len;
    rt_err_t ret = RT_EOK;

    if (s_dev == RT_NULL)
        return -RT_ERROR;

    rt_mutex_take(&s_tx_mutex, RT_WAITING_FOREVER);

    va_start(args, fmt);
    len = rt_vsnprintf(buf, sizeof(buf) - 3, fmt, args); // 预留 3 字节结束符
    va_end(args);

    if (len <= 0 || len > (int)sizeof(buf) - 3)
    {
        ret = -RT_EINVAL;
    }
    else
    {
        buf[len] = buf[len + 1] = buf[len + 2] = 0xFF;
        if (rt_device_write(s_dev, 0, buf, len + 3) != (rt_size_t)(len + 3))
            ret = -RT_EIO;
    }

    rt_mutex_release(&s_tx_mutex);
    return ret;
}

/* 事件帧状态机：55 页面ID 控件ID 状态 FF FF FF，固定 7 字节。
 * 失配立即重新同步；失配字节恰为 55 时直接当作新帧头 */
static void screen_parse_byte(rt_uint8_t b)
{
    static rt_uint8_t state = 0;
    static rt_uint8_t frame[3];

    switch (state)
    {
    case 0:
        if (b == 0x55) state = 1;
        break;
    case 1: frame[0] = b; state = 2; break;
    case 2: frame[1] = b; state = 3; break;
    case 3: frame[2] = b; state = 4; break;
    default: // 4/5/6：等待连续 3 个 0xFF 结束符
        if (b == 0xFF)
        {
            state++;
            if (state == 7)
            {
                if (s_event_cb != RT_NULL)
                    s_event_cb(frame[0], frame[1], frame[2]);
                state = 0;
            }
        }
        else
        {
            state = (b == 0x55) ? 1 : 0;
        }
        break;
    }
}

/* 串口接收回调运行在中断上下文，只释放信号量；
 * 帧解析和用户回调放在独立线程，回调里可安全调用阻塞 API */
static rt_err_t screen_rx_indicate(rt_device_t dev, rt_size_t size)
{
    rt_sem_release(&s_rx_sem);
    return RT_EOK;
}

static void screen_rx_thread_entry(void *param)
{
    rt_uint8_t ch;

    while (1)
    {
        if (rt_sem_take(&s_rx_sem, RT_WAITING_FOREVER) != RT_EOK)
            continue;
        while (rt_device_read(s_dev, 0, &ch, 1) == 1)
        {
            screen_parse_byte(ch);
            //app_printf("ceshi\n");
        }

    }
}

rt_err_t BSP_Screen_Init(void)
{
    struct serial_configure cfg = RT_SERIAL_CONFIG_DEFAULT;
    rt_thread_t tid;

    if (s_inited)
        return RT_EOK;

    s_dev = rt_device_find(SCREEN_DEV_NAME);
    if (s_dev == RT_NULL)
    {
        LOG_E("uart4 not found");
        return -RT_ERROR;
    }

    cfg.baud_rate = BAUD_RATE_115200;
    cfg.data_bits = DATA_BITS_8;
    cfg.stop_bits = STOP_BITS_1;
    cfg.parity    = PARITY_NONE;
    rt_device_control(s_dev, RT_DEVICE_CTRL_CONFIG, &cfg);

    if (rt_device_open(s_dev, RT_DEVICE_OFLAG_RDWR | RT_DEVICE_FLAG_INT_RX) != RT_EOK)
    {
        LOG_E("uart4 open failed");
        s_dev = RT_NULL;
        return -RT_ERROR;
    }

    rt_mutex_init(&s_tx_mutex, "scr_tx", RT_IPC_FLAG_PRIO);
    rt_sem_init(&s_rx_sem, "scr_rx", 0, RT_IPC_FLAG_FIFO);
    rt_device_set_rx_indicate(s_dev, screen_rx_indicate);

    tid = rt_thread_create("scr_rx", screen_rx_thread_entry, RT_NULL,
                           SCREEN_RX_STACK_SIZE, 10, 10);
    if (tid != RT_NULL)
        rt_thread_startup(tid);
    else
        LOG_E("scr_rx thread create failed");

    s_inited = RT_TRUE;
    return RT_EOK;
}

void BSP_Screen_SetEventCallback(Screen_EventCb cb)
{
    s_event_cb = cb;
}

rt_err_t BSP_Screen_Page(const char *page)
{
    if (page == RT_NULL)
        return -RT_EINVAL;
    return screen_send_fmt("page %s", page);
}

rt_err_t BSP_Screen_Text(const char *obj, const char *text)
{
    if (obj == RT_NULL || text == RT_NULL)
        return -RT_EINVAL;
    // 文本内的双引号会破坏屏幕指令解析，直接拒绝
    if (strchr(text, '"') != RT_NULL)
        return -RT_EINVAL;
    return screen_send_fmt("%s.txt=\"%s\"", obj, text);
}

rt_err_t BSP_Screen_Num(const char *obj, rt_int32_t val)
{
    if (obj == RT_NULL)
        return -RT_EINVAL;
    // xfloat 控件同样用此接口：按 vvs1 小数位放大后传入（vvs1=2 时传 1950 显示 19.50）
    return screen_send_fmt("%s.val=%d", obj, val);
}

rt_err_t BSP_Screen_Pic(const char *obj, rt_uint32_t pic_id)
{
    if (obj == RT_NULL)
        return -RT_EINVAL;
    // 图片控件属性为 pic 而非 val，pic_id 是 HMI 图库中的图片编号
    return screen_send_fmt("%s.pic=%u", obj, pic_id);
}

rt_err_t BSP_Screen_Vis(const char *obj, rt_uint8_t show)
{
    if (obj == RT_NULL)
        return -RT_EINVAL;
    return screen_send_fmt("vis %s,%d", obj, show ? 1 : 0);
}

rt_err_t BSP_Screen_Tsw(const char *obj, rt_uint8_t enable)
{
    if (obj == RT_NULL)
        return -RT_EINVAL;
    return screen_send_fmt("tsw %s,%d", obj, enable ? 1 : 0);
}

rt_err_t BSP_Screen_SendRaw(const char *cmd)
{
    if (cmd == RT_NULL)
        return -RT_EINVAL;
    return screen_send_fmt("%s", cmd);
}
