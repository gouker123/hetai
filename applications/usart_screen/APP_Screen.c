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

#define SCREEN_EVT_QUEUE_LEN   8      // 事件队列最多缓存几条按键事件
#define SCREEN_APP_STACK_SIZE  2048
#define SCREEN_REFRESH_PERIOD  100    // 没有按键事件时的周期刷新间隔(ms)
#define ROWS   5//行
#define COLS   4//列


static but_flag button={0};//按钮事件标志位

#define PRODUCT_NUM  10     // 商品总数：编号 1~7 计件，8~10 称重

// 商品表(可写)：app_screen_Init() 从模板拷入，运行时的数量/重量改在这里
static product_t product_list[PRODUCT_NUM];

uint8_t page=1;//一共有多少页

//购物车控件名排布
static const char *const cell_name[ROWS][COLS] = {
    {"t6", "t25", "t20", "t19"},
    {"t7", "t26", "t21", "t15"},
    {"t14", "t27", "t22", "t16"},
    {"t13", "t28", "t23", "t17"},
    {"t12", "t29", "t24", "t18"},
};

// 事件队列：回调只入队，处理交给 app_screen 线程，连发多个按键也不会互相覆盖
// 每条消息实际占"对齐后的Rx长度 + 队列内部链表指针"，所以缓冲区比 队列长度*sizeof(Rx) 大
static struct rt_messagequeue s_evt_mq;
static char s_evt_pool[SCREEN_EVT_QUEUE_LEN * (RT_ALIGN(sizeof(Rx), RT_ALIGN_SIZE) + sizeof(void *))];

// 跑在 BSP 的 scr_rx 线程里，只入队；队列满就丢弃这一帧，不能让接收线程堵住
static void callback(rt_uint8_t page_id, rt_uint8_t obj_id, rt_uint8_t state)
{
    Rx evt={page_id,obj_id,state};
    rt_mq_send(&s_evt_mq, &evt, sizeof(evt));
}

//处理一条按键事件（app_screen 线程从事件队列取出后调用，每条事件只处理一次）
//开关——01，去皮——02，确认——03，<——04，>——05，+——06，- ——07
static void app_screen_Rx(Rx sturct_rx)
{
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
    else if(sturct_rx.obj_id==3)
    {
        button.confirm_flag=1;
        button.page_num=1;
        //切换页面屏幕状态不保存，同步清零mcu防止状态不同步
        sturct_rx.state=0;
    }
    else if(sturct_rx.obj_id==4)
    {
        if(button.RL_flag>0) button.RL_flag--;
    }
    else if(sturct_rx.obj_id==5)
    {
        if(button.RL_flag<page) button.RL_flag++;
    }
    else if(sturct_rx.obj_id==6)
    {
        button.sum_flag=1;
    }
    else if(sturct_rx.obj_id==7)
    {
        button.sum_flag=2;
    }
   //删除按钮
    else if(sturct_rx.obj_id==8)
    {
        button.delete_row=0;
    }
    else if(sturct_rx.obj_id==9)
    {
        button.delete_row=1;
    }
    else if(sturct_rx.obj_id==10)
    {
        button.delete_row=2;
    }
    else if(sturct_rx.obj_id==11)
    {
        button.delete_row=3;
    }
    else if(sturct_rx.obj_id== 12)
    {
        button.delete_row=4;
    }
}

/* 扫码编号 ↔ 商品 一一对应。编号 = product_list 下标 + 1，0 非法
 * 计件：1=薯片  2=可乐  3=矿泉水  4=方便面  5=面包  6=牛奶  7=饼干
 * 称重：8=豆干  9=红富士苹果  10=五花肉
 * 商品清单以 app_screen_Init() 里的模板为准，改商品时这里同步更新 */
static product_t *maxicam_receive(void)
{
    uint8_t num = BSP_maxcam_get();
    // 编号 = 下标 + 1；0 和超出 PRODUCT_NUM 的都是非法码
    if (num >= 1 && num <= PRODUCT_NUM) return &product_list[num - 1];
    else BSP_Screen_Page("5");//切换到扫码错误界面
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
        snprintf(line.weight_uint,sizeof(line.weight_uint),"%d件",product->unit);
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

static void delete_show(uint8_t row,uint8_t bool)
{
    char buf[15];
    snprintf(buf,sizeof(buf),"vis b%d,%d",row,bool);
    BSP_Screen_SendRaw(buf);
}

static void page_total_refresh(void)
{
    uint32_t total = 0;      // 初值必须是 0，你现在的 total 没初始化
    uint8_t count = 0;       // 项数
    uint8_t line = 0;        // 这是购物车里的第几行（跨页累计）
    uint8_t first = button.RL_flag * ROWS;   // 当前页从购物车第几行开始/初值是0页
    uint8_t i, row;
    uint8_t row_product[row];

    for(int i=0;i<PRODUCT_NUM;i++)
    {
        if (!in_cart(&product_list[i])) continue;   // 不在购物车里的直接跳过
        total += product_list[i].total;
        count++;
        if (line >= first && line - first < ROWS)   // 只有落在当前页的才画
        {
            row = line - first;
            text_sprintf(row, &product_list[i]);
            row_product[row] = i;                   // 记住这一行画的是谁
        }
        line++;
    }
    // 本页没画满的行清空。line < first 时不能直接相减（无符号数下溢）
    row = (line > first) ? (line - first) : 0;
    for (; row < ROWS; row++)
    {
        text_sprintf(row, RT_NULL);
        delete_show(row, 0);
        row_product[row] = 0xFF;
    }
    for(int i=0;i<row;i++)
    {
        delete_show(i,1);
    }

    char buf[10];
    page=count/5+1;//页数
    snprintf(buf[10],sizeof(buf[10]),"%d/%d",button.RL_flag,page);

    BSP_Screen_Num("n1", count);
    BSP_Screen_Num("x0", total);
    BSP_Screen_Text("t11",buf);

    //删除
    if (row_product[button.delete_row] == 0xFF);                 // 空行，没东西可删
    product_t *p = &product_list[row_product[button.delete_row]];
    p->unit = 0;  p->weight = 0;  p->total = 0;           // 清零 = 从购物车消失

}

//页面刷新
static void page_refresh(void)
{
    //TODO 按 button.page_num 分发到 page_piece_refresh / page_weight_refresh / page_total_refresh
}

static void app_screen_thread_entry(void *parameter)
{
    Rx evt;

    while (1)
    {
        if (rt_mq_recv(&s_evt_mq, &evt, sizeof(evt), rt_tick_from_millisecond(SCREEN_REFRESH_PERIOD)) == RT_EOK)
        {
            app_screen_Rx(evt);
            continue;   // 队列里还有事件就先处理完，不插周期刷新
        }
        page_refresh(); // 超时无事件：周期刷新
    }
}

void app_screen_Init(void)
{
    rt_thread_t tid;

    /* 商品模板。编号 = 下标 + 1，与 maxicam_receive() 的 case 对应
     * pic_id 是占位值，后续按图库实际编号改；price 单位是分
     * unit/weight 是运行时数据，不在这里初始化，保持 0 */
    static const product_t product_init[] = {
        { .id = "薯片",       .pic_id = 1,  .type = TYPE_PACK,   .price = 650  },   // 6.50 元/包
        { .id = "可乐",       .pic_id = 2,  .type = TYPE_PACK,   .price = 350  },   // 3.50
        { .id = "矿泉水",     .pic_id = 3,  .type = TYPE_PACK,   .price = 200  },   // 2.00
        { .id = "方便面",     .pic_id = 4,  .type = TYPE_PACK,   .price = 450  },   // 4.50
        { .id = "面包",       .pic_id = 5,  .type = TYPE_PACK,   .price = 550  },   // 5.50
        { .id = "牛奶",       .pic_id = 6,  .type = TYPE_PACK,   .price = 1200 },   // 12.00
        { .id = "饼干",       .pic_id = 7,  .type = TYPE_PACK,   .price = 880  },   // 8.80
        { .id = "豆干",       .pic_id = 8,  .type = TYPE_WEIGHT, .price = 1500 },   // 15.00 元/kg
        { .id = "红富士苹果", .pic_id = 9,  .type = TYPE_WEIGHT, .price = 1580 },   // 15.80
        { .id = "五花肉",     .pic_id = 10, .type = TYPE_WEIGHT, .price = 2990 },   // 29.90
    };

    // 必须在建线程之前完成，否则线程可能读到还没填充的商品
    memcpy(product_list, product_init, sizeof(product_init));

    rt_mq_init(&s_evt_mq, "scr_evt", s_evt_pool, sizeof(Rx), sizeof(s_evt_pool), RT_IPC_FLAG_FIFO);
    BSP_Screen_Init();
    BSP_Screen_SetEventCallback(callback);   // 队列就绪后再注册回调

    tid = rt_thread_create("scr_app", app_screen_thread_entry, RT_NULL,
                           SCREEN_APP_STACK_SIZE, 11, 10);
    if (tid != RT_NULL)
        rt_thread_startup(tid);
}
