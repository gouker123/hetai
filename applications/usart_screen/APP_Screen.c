/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-11-30     g2006       the first version
 */
#include "APP_Screen.h"
#include "BSP_Screen.h"
#include "hx711_Task.h"
#include "string.h"
#include "stdio.h"
#include "BSP_maxicam.h"
#include "app_usart.h"

#define SCREEN_EVT_QUEUE_LEN   8      // 事件队列最多缓存几条按键事件
#define SCREEN_REFRESH_PERIOD  100    // 没有按键事件时的周期刷新间隔(ms)
#define ROWS   5//行
#define COLS   4//列


static but_flag button={0};//按钮事件标志位

// 商品表(可写)：app_screen_Init() 从模板拷入，运行时的数量/重量改在这里
product_t product_list[PRODUCT_NUM];

static uint8_t page=1;                     // 综合页总页数，每次整页重画时更新
static uint8_t row_product[ROWS]={0xFF,0xFF,0xFF,0xFF,0xFF};   // 综合页每一行画的是 product_list 的第几个，0xFF=空行

//购物车控件名排布
static const char *const cell_name[ROWS][COLS] = {
    {"t6", "t25", "t20", "t19"},
    {"t7", "t26", "t21", "t15"},
    {"t14", "t27", "t22", "t16"},
    {"t13", "t28", "t23", "t17"},
    {"t12", "t29", "t24", "t18"},
};

uint8_t num;//最近一次扫到的商品编号(1~PRODUCT_NUM)
static product_t *cur_product = RT_NULL;   //商品页正在显示的商品，RT_NULL=不在商品页

//综合页每行删除键的控件名
static const char *const cart_del_name[ROWS] = { "b3", "b4", "b5", "b6", "b7" };

static void page_total_refresh(void);
static void cart_delete(uint8_t row);
static void cart_clear(void);
static void page_total_buf(uint8_t num);
static void page_piece_refresh(product_t *product);
static void page_weight_refresh(product_t *product);
static rt_bool_t page_switch(uint8_t page_num);

// 事件队列：回调只入队，处理交给 app_screen 线程，连发多个按键也不会互相覆盖
// 每条消息除对齐后的数据外还带一个队列节点头(链表指针+长度)，RT_MQ_BUF_SIZE 已含这部分开销，
// 手工按 sizeof(void*) 估算会少算，导致实际可缓存条数小于 SCREEN_EVT_QUEUE_LEN
static struct rt_messagequeue s_evt_mq;
static char s_evt_pool[RT_MQ_BUF_SIZE(sizeof(Rx), SCREEN_EVT_QUEUE_LEN)];

// 跑在 BSP 的 scr_rx 线程里，只入队；队列满就丢弃这一帧，不能让接收线程堵住
static void callback(rt_uint8_t page_id, rt_uint8_t obj_id, rt_uint8_t state)
{
    Rx evt={page_id,obj_id,state};
    //app_printf("ceshi1\n");
    rt_mq_send(&s_evt_mq, &evt, sizeof(evt));
}

static uint8_t shown_page = 0xFF;   //已下发给屏幕的 page_num，0xFF=还没发过

//按 page_num 切页；目标页没变就不发，避免周期刷新反复重载页面
//page_num 就是屏幕页面 ID：0=待机 1=综合 2=付款 3=计件商品 4=称重商品 5=扫码错误
static rt_bool_t page_switch(uint8_t page_num)
{
    char id[4];

    if(shown_page==page_num) return RT_FALSE;

    //同步与屏幕的开关
    if(shown_page==4)
    {
        hx711_enable(RT_FALSE);
        button.w_zero_flag=0;
    }

    snprintf(id,sizeof(id),"%u",(unsigned)page_num);
    BSP_Screen_Page(id);
    shown_page=page_num;
    return RT_TRUE;
}
//处理一条按键事件（app_screen 线程从事件队列取出后调用，每条事件只处理一次）
//开关——01，去皮——02，确认——03，<——04，>——05，+——06，- ——07
static void app_screen_Rx(Rx sturct_rx)
{
    button.page_num=sturct_rx.page_id;//同步页面信息
    shown_page=sturct_rx.page_id;

    if(sturct_rx.obj_id==1)
    {
        if(sturct_rx.state==0)//称重关闭
        {
            hx711_enable(RT_FALSE);
            button.w_zero_flag=0;
        }
        else if(sturct_rx.state==1)//称重开启
        {
            hx711_enable(RT_TRUE);
            button.w_zero_flag=1;
        }
    }
    else if(sturct_rx.obj_id==2)
    {
        hx711_request_zero();
    }
    else if(sturct_rx.obj_id==3)//确认
    {
        //app_printf("ceshi\n");
        if(button.page_num==5)//错误页：确认键离开，回待机页
        {
            button.page_num=0;
            page_switch(0);
            return;
        }
        if(button.page_num==2)//付款页：确认付款，清空购物车后回待机页
        {
            cart_clear();
            button.page_num=0;
            page_switch(0);
            return;
        }
        if(button.page_num==0)//待机页：确认键进入综合页
        {
            button.page_num=1;
            page_switch(1);
            page_total_refresh();//整页重画，显示购物车当前内容
            return;
        }
        if(button.page_num!=3 && button.page_num!=4) return;//只有商品页的确认才入车

        //加减是置标志、由周期刷新结算的，先把挂起的数量结算掉再入车
        if(button.page_num==3 && cur_product!=RT_NULL) page_piece_refresh(cur_product);

        button.confirm_flag=1;
        page_total_buf(num);//按下确认时，更新购物车
        button.page_num=1;
        page_switch(1);     //立刻切到综合页
        page_total_refresh();//整页重画
    }
    else if(sturct_rx.obj_id==4)
    {
        if(button.RL_flag>0)
        {
            button.RL_flag--;
            page_total_refresh();   // 翻页必须重画，否则屏幕不变
        }
    }
    else if(sturct_rx.obj_id==5)
    {
        // RL_flag 从 0 开始，最大只能是 page-1；下一页存在才翻
        if(button.RL_flag+1<page)
        {
            button.RL_flag++;
            page_total_refresh();
        }
    }
    else if(sturct_rx.obj_id==6)
    {
        button.sum_flag=1;
    }
    else if(sturct_rx.obj_id==7)
    {
        button.sum_flag=2;
    }
   //删除按钮：obj_id 8~12 = 综合页第 0~4 行，收到就删
    else if(sturct_rx.obj_id==8)
    {
        cart_delete(0);
    }
    else if(sturct_rx.obj_id==9)
    {
        cart_delete(1);
    }
    else if(sturct_rx.obj_id==10)
    {
        cart_delete(2);
    }
    else if(sturct_rx.obj_id==11)
    {
        cart_delete(3);
    }
    else if(sturct_rx.obj_id== 12)
    {
        cart_delete(4);
    }
}

/* 扫码编号 ↔ 商品 一一对应。编号 = product_list 下标 + 1，0 非法
 * 计件：1=薯片  2=方便面  3=面包  4=饼干  5=辣条  6=海苔  7=瓜子
 * 称重：8=豆干  9=红富士苹果  10=香蕉
 * 商品清单以 app_screen_Init() 里的模板为准，改商品时这里同步更新 */
static product_t *maxicam_receive(uint8_t code)
{
    // 编号 = 下标 + 1；合法性由调用者先判断
    if (code >= 1 && code <= PRODUCT_NUM) return &product_list[code - 1];
    return RT_NULL;
}

//返回值留整数保证总价格精度
//单位g
static uint16_t weight_get(void)
{
    float w = hx711_get_weight();                // 只读一次缓存，避免读的过程中被测量线程刷新
    return (w > 0) ? (uint16_t)(w * 10) : 0;     // 负重量是零漂，钳到0；直接强转uint16_t会回绕成极大值
}

//计算总价并写入 product->total，单位分，整数运算保证精度
//称重商品用存下来的 product->weight 算，不实时读秤：确认后重量冻结，总价也跟着冻结
static void total_price(product_t *product)
{
    if(product->type==TYPE_PACK) product->total=(uint32_t)product->price*product->unit;//计件商品
    else product->total=(uint32_t)(((uint64_t)product->price*product->weight)/10000);//称重：分/kg × 0.1g / 10000
}

//下发商品页标题 t0：商品名 + 单价（计件=元/包，称重=元/kg）
static void title_refresh(product_t *product)
{
    char buf[48];

    snprintf(buf,sizeof(buf),"%s  %.1f元/%s",product->id,product->price/100.0,
             (product->type==TYPE_PACK)?"包":"kg");
    BSP_Screen_Text("t0",buf);
}


//计件商品页面刷新
static void page_piece_refresh(product_t *product)
{
    if(button.sum_flag==1)
    {
        product->unit++;
        button.sum_flag=0;
    }
    else if(button.sum_flag==2)
    {
        if(product->unit>0) product->unit--;
        button.sum_flag=0;
    }
    //分别刷新总价格，数量，图片
    total_price(product);
    BSP_Screen_Num("x0",product->total);
    BSP_Screen_Num("n0",product->unit);
    BSP_Screen_Pic("p0",product->pic_id);
}

//称重上品页面刷新
static void page_weight_refresh(product_t *product)
{
    //未按确认是重量实时改变,按下后记录的值为按下确认前最后一刻的值
    if(button.confirm_flag!=1)
    {
        product->weight=weight_get();
    }
    total_price(product);
    //分别刷新总价格，重量，图片
    BSP_Screen_Num("x0",product->total);
    BSP_Screen_Num("x1",product->weight);
    BSP_Screen_Pic("p0",product->pic_id);
}

//拼接后发送的时字符串，与小数组件不同，能直接用%f
//product 传 RT_NULL 表示空行：4 列都要写空串，清掉进页/删行后残留的占位文字
static void text_sprintf(uint8_t row,product_t *product)
{
    static text line;//综合页面一行
    uint8_t i;

    if(product==RT_NULL)//传入空则清理屏幕
    {
        for(i=0;i<COLS;i++)
        {
            BSP_Screen_Text(cell_name[row][i],"");
        }
        return;
    }

    snprintf(line.id,sizeof(line.id),"%s",product->id);
    if(product->type==TYPE_PACK)//计件商品
    {
        snprintf(line.price,sizeof(line.price),"%.1f元/包",product->price/100.0);
        snprintf(line.weight_uint,sizeof(line.weight_uint),"%d包",product->unit);
        snprintf(line.total,sizeof(line.total),"%.1f元",product->total/100.0);
    }
    else//称重商品
    {
        snprintf(line.price,sizeof(line.price),"%.1f元/kg",product->price/100.0);
        snprintf(line.weight_uint,sizeof(line.weight_uint),"%.1fg",product->weight/10.0);
        snprintf(line.total,sizeof(line.total),"%.1f元",product->total/100.0);
    }

    for(i=0;i<COLS;i++)
    {
        switch(i)
        {
            case 0: BSP_Screen_Text(cell_name[row][i],line.id);
            break;
            case 1: BSP_Screen_Text(cell_name[row][i],line.price);
            break;
            case 2: BSP_Screen_Text(cell_name[row][i],line.weight_uint);
            break;
            case 3: BSP_Screen_Text(cell_name[row][i],line.total);
            break;
        }
    }
}

//查询表里面的商品是否被录入过
static rt_bool_t in_cart(const product_t *p)
{
    return (p->type == TYPE_PACK) ? (p->unit > 0) : (p->weight > 0);
}

static void delete_show(uint8_t row,uint8_t show)
{
    BSP_Screen_Vis(cart_del_name[row],show);
}

//购物车：按扫码先后存 product_list 下标(0起)。去重后一种商品最多一个槽，PRODUCT_NUM 个足够
static uint8_t buf_num[PRODUCT_NUM]={0};
static uint8_t flag=0;                          // 购物车里已用了几个槽

//从购物车里删掉下标为 idx 的槽：后面的槽依次前移一位
static void buf_remove(uint8_t idx)
{
    uint8_t i;

    for (i = 0; i < flag; i++)
    {
        if (buf_num[i] != idx) continue;

        for (; i + 1 < flag; i++)           // 找到后，从这里开始把后面的整体前移
        {
            buf_num[i] = buf_num[i + 1];
        }
        flag--;
        return;
    }
}

//清空购物车：所有商品的数量/重量/总价归零(数量为 0 即视为不在车里)，槽位和页码复位
//付款页确认后调用。综合页控件不主动清，下次进综合页时 page_total_refresh() 会整页重画
static void cart_clear(void)
{
    uint8_t i;

    for(i=0;i<PRODUCT_NUM;i++)
    {
        product_list[i].unit=0;
        product_list[i].weight=0;
        product_list[i].total=0;
    }
    flag=0;
    button.RL_flag=0;
}

//购物车商品记录。参数是扫码编号 1~10，函数内减 1 变成下标
//在"确认"时调用：此时数量/重量已是最终值。保证 buf_num 里没有数量为 0 的死槽
static void page_total_buf(uint8_t num)
{
    uint8_t i;

    if (num < 1 || num > PRODUCT_NUM) return;   // 非法编号直接丢弃，否则 num-1 下溢成 255
    num = num - 1;

    if (!in_cart(&product_list[num]))
    {
        // 不在车里(数量为 0)：不占槽；若有旧槽就删掉，否则会一直留一个空行
        buf_remove(num);
        return;
    }

    // 在车里：已有槽就保持原位，数量继续累加；没有就排到末尾
    for (i = 0; i < flag; i++)
    {
        if (buf_num[i] == num) return;
    }
    if (flag < PRODUCT_NUM)                 // 防止写越界
    {
        buf_num[flag++] = num;
    }
}

static void page_total_refresh(void)
{
    uint32_t total = 0;      // 总价(分)
    uint8_t count = 0;       // 项数
    uint8_t line = 0;        // 这是购物车里的第几行（跨页累计）
    uint8_t first = button.RL_flag * ROWS;   // 当前页从购物车第几行开始
    uint8_t i, row;
    char buf[10];

    for(i=0;i<flag;i++)
    {
        if (!in_cart(&product_list[buf_num[i]])) continue;   // 不在购物车里的直接跳过
        total += product_list[buf_num[i]].total;
        count++;
        if (line >= first && line - first < ROWS)   // 只有落在当前页的才画
        {
            row = line - first;
            text_sprintf(row, &product_list[buf_num[i]]);
            delete_show(row, 1);                    // 这一行有商品，删除键显示
            row_product[row] = buf_num[i];                   // 记住这一行画的是谁，删除键要用
        }
        line++;
    }

    // 本页没画满的行清空。line < first 时不能直接相减（无符号数下溢）
    row = (line > first) ? (line - first) : 0;
    for (; row < ROWS; row++)
    {
        text_sprintf(row, RT_NULL);
        delete_show(row, 0);                        // 空行的删除键隐藏
        row_product[row] = 0xFF;
    }

    page = (count + ROWS - 1) / ROWS;               // 总页数，向上取整
    if (page == 0) page = 1;
    snprintf(buf, sizeof(buf), "%d/%d", button.RL_flag + 1, page);   // 页码从 1 开始显示

    BSP_Screen_Num("n1", count);
    BSP_Screen_Num("x0", total);
    BSP_Screen_Text("t11", buf);
}

//删除综合页第 row 行：row_product 记录了这一行画的是谁，删掉后整页重画
static void cart_delete(uint8_t row)
{
    uint8_t idx;
    product_t *p;

    if (row >= ROWS) return;
    idx = row_product[row];
    if (idx == 0xFF) return;            // 空行，没有可删的

    p = &product_list[idx];
    p->unit = 0;
    p->weight = 0;
    p->total = 0;                       // 数量清零 = 从购物车消失
    buf_remove(idx);                    // 槽位也删掉，后面的前移；重新扫入会排到末尾

    page_total_refresh();               // 重画：后面的行自动顶上来

    // 这一页删空了且不是第 1 页：页码退一，再画一次
    if (button.RL_flag > 0 && row_product[0] == 0xFF)
    {
        button.RL_flag--;
        page_total_refresh();
    }
}

//页面刷新
//周期刷新：每 100ms 没有按键事件时调用一次
//扫码是"读走清零"，所以这里的 code 只会是新码：0=没有新码
static void page_refresh(void)
{
    uint8_t code = BSP_maxcam_get();
    rt_bool_t switched;

    if(code==0xFF)//非法码：切错误页，等确认键离开
    {
        button.page_num=5;
        page_switch(5);
        return;
    }
    if(code!=0)//新码：进对应商品页
    {
        num=code;
        cur_product=maxicam_receive(code);
        if(cur_product==RT_NULL)
        {
            button.page_num=5;
            page_switch(5);
            return;
        }
        button.confirm_flag=0;   //新一轮称重：重量重新实时变
        button.page_num=(cur_product->type==TYPE_PACK)?3:4;
    }

    switched=page_switch(button.page_num);//页号没变就不重发 page

    switch(button.page_num)
    {
    case 1:
        if(switched) page_total_refresh();//综合页只在刚进入时整页重画，之后没有会自己变的值
        break;
    case 3:
        if(cur_product!=RT_NULL)
        {
            if(switched) title_refresh(cur_product);//刚进页：下发商品名和单价
            page_piece_refresh(cur_product);
        }
        break;
    case 4:
        if(cur_product!=RT_NULL)
        {
            if(switched) title_refresh(cur_product);
            page_weight_refresh(cur_product);
        }
        break;
    default:
        break;
    }
}

void app_screen_thread_entry(void *parameter)
{
    Rx evt;

    while (1)
    {
        // RT-Thread 5.x 的 rt_mq_recv 成功时返回实际拷贝的字节数(>0)，超时返回负值；
        if (rt_mq_recv(&s_evt_mq, &evt, sizeof(evt), rt_tick_from_millisecond(SCREEN_REFRESH_PERIOD)) > 0)
        {
            app_screen_Rx(evt);
            continue;   // 队列里还有事件就先处理完，不插周期刷新
        }
        page_refresh(); // 超时无事件：周期刷新
    }
}

rt_err_t app_screen_Init(void)
{
    /* 商品模板。编号 = 下标 + 1，扫码解析按 id 字符串匹配，二维码内容须与 id 一致
     * pic_id 与商品编号一一对应，即 HMI 图库中的图片编号
     * price 单位是分；unit/weight 是运行时数据，不在这里初始化，保持 0 */
    static const product_t product_init[] = {
        { .id = "薯片",       .pic_id = 2,  .type = TYPE_PACK,   .price = 650  },   // 6.50 元/包
        { .id = "方便面",     .pic_id = 9,  .type = TYPE_PACK,   .price = 450  },   // 4.50 元/包
        { .id = "面包",       .pic_id = 10,  .type = TYPE_PACK,   .price = 550  },   // 5.50 元/包
        { .id = "饼干",       .pic_id = 11,  .type = TYPE_PACK,   .price = 880  },   // 8.80 元/包
        { .id = "辣条",       .pic_id = 12,  .type = TYPE_PACK,   .price = 300  },   // 3.00 元/包
        { .id = "海苔",       .pic_id = 13,  .type = TYPE_PACK,   .price = 990  },   // 9.90 元/包
        { .id = "瓜子",       .pic_id = 14,  .type = TYPE_PACK,   .price = 890  },   // 8.90 元/包
        { .id = "豆干",       .pic_id = 7,  .type = TYPE_WEIGHT, .price = 1500 },   // 15.00 元/kg
        { .id = "红富士苹果", .pic_id = 15,  .type = TYPE_WEIGHT, .price = 1580 },   // 15.80 元/kg
        { .id = "香蕉",       .pic_id = 16, .type = TYPE_WEIGHT, .price = 690  },   // 6.90 元/kg
    };

    // 必须在建线程之前完成，否则线程可能读到还没填充的商品
    memcpy(product_list, product_init, sizeof(product_init));

    rt_mq_init(&s_evt_mq, "scr_evt", s_evt_pool, sizeof(Rx), sizeof(s_evt_pool), RT_IPC_FLAG_FIFO);
    if (BSP_Screen_Init() != RT_EOK)
        return -RT_ERROR;   // 屏幕不在位：main 跳过 scr_rx / scr_app 两个线程
    BSP_Screen_SetEventCallback(callback);   // 队列就绪后再注册回调
    return RT_EOK;
}
