/**
  ******************************************************************************
  * @file    timesync.c
  * @brief   串口对时（USART1，115200-8-N-1）
  *
  * 数据流：
  *   USART1 中断 -> 逐字节接收 -> 组帧状态机 -> 队列 -> 对时任务
  *   对时任务解析/校验/写 RTC -> 用中断方式回 $OK / $ERR
  *
  * 为什么不用 DMA：
  *   对时是人工触发的低频操作，一帧几十字节，115200 下约 30 次中断，
  *   开销可以忽略；而 USART1 RX 的 DMA 流没在 CubeMX 里配置，不用改 .ioc。
  *
  * 为什么 ACK 用中断发送：
  *   本任务是低优先级，HAL_UART_Transmit 是忙等 + 超时，GUI 渲染期间
  *   有可能被抢占导致超时把帧截断。HAL_UART_Transmit_IT 在后台完成。
  ******************************************************************************
  */
#include "App/bsp/timesync/timesync.h"
#include "App/bsp/rtc/rtc_clock.h"
#include "cmsis_os2.h"
#include <string.h>

/* ---------------------------- 配置 ---------------------------- */
#define TS_FRAME_MAX     64U    /* 单帧缓冲上限（含 '$'） */
#define TS_QUEUE_DEPTH   2U     /* 完帧队列深度：满了丢帧 */
#define TS_TASK_STACK    384U   /* 任务栈，单位 words（384*4 = 1536 字节） */

/* 一帧完整数据（中断上下文组装，投递给任务） */
typedef struct
{
    uint8_t len;
    char    data[TS_FRAME_MAX];
} TsFrame_t;

/* ---------------------------- 状态 ---------------------------- */
static UART_HandleTypeDef *s_huart = NULL;
static osMessageQueueId_t  s_queue = NULL;

/* 接收状态机（中断上下文） */
static uint8_t s_rx_byte;                       /* HAL 逐字节接收落点，必须是静态的 */
static char    s_frame[TS_FRAME_MAX];
static uint8_t s_frame_len;
static uint8_t s_in_frame;

/* 发送（任务上下文组帧，中断上下文发送完成回调） */
static char             s_tx_buf[TS_FRAME_MAX];
static volatile uint8_t s_tx_busy;

/* ==================================================================
 * 中断回调
 * ================================================================== */

/**
  * @brief  单字节接收完成（逐字节接收，每次回调都要重新挂）
  */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    uint8_t ch;

    if (huart != s_huart)
    {
        return;
    }

    /* 溢出/帧错误：这一帧的字节已经不可信，整帧丢弃。
       注意：这个判断必须在重新 HAL_UART_Receive_IT 之前做，
       因为重挂会把 ErrorCode 清零 */
    if ((huart->ErrorCode != HAL_UART_ERROR_NONE) && (s_in_frame != 0U))
    {
        s_in_frame  = 0U;
        s_frame_len = 0U;
    }

    ch = s_rx_byte;

    if (ch == (uint8_t)'$')
    {
        /* 帧头：重新开始（天然支持断帧重同步） */
        s_in_frame  = 1U;
        s_frame_len = 0U;
        s_frame[s_frame_len++] = '$';
    }
    else if (s_in_frame != 0U)
    {
        if ((ch == (uint8_t)'\r') || (ch == (uint8_t)'\n'))
        {
            /* 一帧结束：至少要有 $X*CC 共 4 个字节 */
            if ((s_frame_len >= 4U) && (s_queue != NULL))
            {
                TsFrame_t msg;

                msg.len = s_frame_len;
                memcpy(msg.data, s_frame, s_frame_len);

                /* 中断里投递：cmis-os2 要求 timeout 必须为 0，队列满就丢 */
                (void)osMessageQueuePut(s_queue, &msg, 0U, 0U);
            }
            s_in_frame  = 0U;
            s_frame_len = 0U;
        }
        else if (s_frame_len < TS_FRAME_MAX)
        {
            s_frame[s_frame_len++] = (char)ch;
        }
        else
        {
            /* 超长帧：丢弃，重新等 '$' */
            s_in_frame  = 0U;
            s_frame_len = 0U;
        }
    }

    /* 重新挂接收 */
    (void)HAL_UART_Receive_IT(huart, &s_rx_byte, 1U);
}

/**
  * @brief  串口错误（溢出、帧错误、噪声等）
  * @note   只有接收状态机已经停下（READY）时才重挂。
  *         FE/NE 属于非阻塞错误，此时 RxState 仍是 BUSY_RX，
  *         重挂会返回 HAL_BUSY，反而打断正在跑的接收。
  */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart != s_huart)
    {
        return;
    }

    s_in_frame  = 0U;
    s_frame_len = 0U;

    if (huart->RxState == HAL_UART_STATE_READY)
    {
        (void)HAL_UART_Receive_IT(huart, &s_rx_byte, 1U);
    }
}

/**
  * @brief  发送完成：释放发送缓冲
  */
void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart == s_huart)
    {
        s_tx_busy = 0U;
    }
}

/**
  * @brief  USART1 中断入口
  * @note   启动文件里 USART1_IRQHandler 是 weak 的 Default_Handler，
  *         这里的强定义会覆盖它。写在 timesync.c 而不是
  *         stm32f4xx_it.c，CubeMX 重新生成工程时不会丢。
  */
void USART1_IRQHandler(void)
{
    if (s_huart != NULL)
    {
        HAL_UART_IRQHandler(s_huart);
    }
}

/* ==================================================================
 * 小工具
 * ================================================================== */

static uint8_t hex_val(char c)
{
    if ((c >= '0') && (c <= '9')) return (uint8_t)(c - '0');
    if ((c >= 'A') && (c <= 'F')) return (uint8_t)(c - 'A' + 10);
    if ((c >= 'a') && (c <= 'f')) return (uint8_t)(c - 'a' + 10);
    return 0xFFU;
}

static char *put_u2(char *p, uint8_t v)
{
    *p++ = (char)('0' + (v / 10U));
    *p++ = (char)('0' + (v % 10U));
    return p;
}

static char *put_u4(char *p, uint16_t v)
{
    *p++ = (char)('0' + ((v / 1000U) % 10U));
    *p++ = (char)('0' + ((v / 100U) % 10U));
    *p++ = (char)('0' + ((v / 10U) % 10U));
    *p++ = (char)('0' + (v % 10U));
    return p;
}

/**
  * @brief  读一个 1~4 位十进制数
  * @param  pp   输入输出：当前解析位置
  * @param  end  缓冲区结束位置（不含）
  * @param  out  结果
  * @retval 1 = 成功，0 = 没有数字或位数过多
  */
static uint8_t parse_num(const char **pp, const char *end, uint16_t *out)
{
    const char *p = *pp;
    uint32_t    v = 0U;
    uint8_t     n = 0U;

    while ((p < end) && (*p >= '0') && (*p <= '9'))
    {
        v = (v * 10U) + (uint32_t)(*p - '0');
        p++;
        n++;
        if (n > 4U)
        {
            return 0U;
        }
    }

    if (n == 0U)
    {
        return 0U;
    }

    *out = (uint16_t)v;
    *pp  = p;
    return 1U;
}

/**
  * @brief  取下一个逗号分隔字段
  */
static uint8_t next_field(const char **pp, const char *end,
                          uint16_t *out, uint8_t is_last)
{
    if (parse_num(pp, end, out) == 0U)
    {
        return 0U;
    }

    if (is_last == 0U)
    {
        if ((*pp >= end) || (**pp != ','))
        {
            return 0U;
        }
        (*pp)++;
    }

    return 1U;
}

/* 日期工具和触摸调时共用 rtc_clock.c 里的 RTC_DaysInMonth / RTC_WeekdayOf */

/* ==================================================================
 * 应答发送
 * ================================================================== */

/**
  * @brief  发送一条应答：$<body>*CS\r\n
  * @note   上一帧还没发完就丢弃本帧（对时是低频操作，不影响使用）
  */
static void ts_send_body(const char *body)
{
    static const char hex[] = "0123456789ABCDEF";
    const char *q = body;
    char   *p = s_tx_buf;
    uint8_t cs = 0U;
    uint8_t n  = 0U;

    if ((s_huart == NULL) || (s_tx_busy != 0U))
    {
        return;
    }

    *p++ = '$';
    while ((*q != '\0') && (n < (TS_FRAME_MAX - 6U)))
    {
        cs ^= (uint8_t)(*q);
        *p++ = *q++;
        n++;
    }

    *p++ = '*';
    *p++ = hex[(cs >> 4) & 0x0FU];
    *p++ = hex[cs & 0x0FU];
    *p++ = '\r';
    *p++ = '\n';

    s_tx_busy = 1U;
    if (HAL_UART_Transmit_IT(s_huart, (uint8_t *)s_tx_buf,
                             (uint16_t)(p - s_tx_buf)) != HAL_OK)
    {
        s_tx_busy = 0U;
    }
}

static void ts_send_ok(const RTC_Time_t *t)
{
    char  body[32];
    char *p = body;

    *p++ = 'O';
    *p++ = 'K';
    *p++ = ',';
    p = put_u4(p, t->year);
    *p++ = '-';
    p = put_u2(p, t->month);
    *p++ = '-';
    p = put_u2(p, t->day);
    *p++ = ' ';
    p = put_u2(p, t->hour);
    *p++ = ':';
    p = put_u2(p, t->minute);
    *p++ = ':';
    p = put_u2(p, t->second);
    *p = '\0';

    ts_send_body(body);
}

static void ts_send_err(uint8_t code)
{
    char body[8];

    body[0] = 'E';
    body[1] = 'R';
    body[2] = 'R';
    body[3] = ',';
    body[4] = (char)('0' + code);
    body[5] = '\0';

    ts_send_body(body);
}

/* ==================================================================
 * 帧处理
 * ================================================================== */

static void ts_handle_frame(const TsFrame_t *fx)
{
    const char *s   = fx->data;
    const char *end = fx->data + fx->len;
    const char *star;
    const char *p;
    uint8_t     cs;
    uint8_t     hi;
    uint8_t     lo;
    uint16_t    year, month, day, hour, minute, second;
    RTC_Time_t  t;

    if ((fx->len < 4U) || (s[0] != '$'))
    {
        return;
    }

    /* ---- 找校验分隔符 '*' ---- */
    star = NULL;
    for (p = s + 1; p < end; p++)
    {
        if (*p == '*')
        {
            star = p;
            break;
        }
    }

    if ((star == NULL) || ((end - star) < 3U))
    {
        ts_send_err(TS_ERR_FORMAT);
        return;
    }

    /* ---- 校验和：'T' 到 '*' 之前逐字节异或 ---- */
    cs = 0U;
    for (p = s + 1; p < star; p++)
    {
        cs ^= (uint8_t)(*p);
    }

    hi = hex_val(star[1]);
    lo = hex_val(star[2]);

    if ((hi == 0xFFU) || (lo == 0xFFU) || (((hi << 4) | lo) != cs))
    {
        ts_send_err(TS_ERR_CHECKSUM);
        return;
    }

    /* ---- 查询：$TIME?*CS ---- */
    if (((size_t)(star - (s + 1)) == 5U) &&
        (memcmp(s + 1, "TIME?", 5U) == 0))
    {
        if (RTC_Clock_GetTime(&t) == 0U)
        {
            ts_send_ok(&t);
        }
        else
        {
            ts_send_err(TS_ERR_RANGE);
        }
        return;
    }

    /* ---- 设时：$TIME,YYYY,MM,DD,hh,mm,ss*CS ---- */
    if (((size_t)(star - (s + 1)) < 5U) ||
        (memcmp(s + 1, "TIME,", 5U) != 0))
    {
        ts_send_err(TS_ERR_FORMAT);
        return;
    }

    p = s + 6;

    if ((next_field(&p, star, &year,   0U) == 0U) ||
        (next_field(&p, star, &month,  0U) == 0U) ||
        (next_field(&p, star, &day,    0U) == 0U) ||
        (next_field(&p, star, &hour,   0U) == 0U) ||
        (next_field(&p, star, &minute, 0U) == 0U) ||
        (next_field(&p, star, &second, 1U) == 0U))
    {
        ts_send_err(TS_ERR_FORMAT);
        return;
    }

    /* ---- 范围校验 ---- */
    if ((year < 2000U) || (year > 2099U) ||
        (month < 1U) || (month > 12U) ||
        (day < 1U) || (day > RTC_DaysInMonth(year, (uint8_t)month)) ||
        (hour > 23U) || (minute > 59U) || (second > 59U))
    {
        ts_send_err(TS_ERR_RANGE);
        return;
    }

    /* ---- 写 RTC，回 OK（带上写入后的时间） ---- */
    t.year    = year;
    t.month   = (uint8_t)month;
    t.day     = (uint8_t)day;
    t.hour    = (uint8_t)hour;
    t.minute  = (uint8_t)minute;
    t.second  = (uint8_t)second;
    t.weekday = RTC_WeekdayOf(year, (uint8_t)month, (uint8_t)day);

    RTC_Clock_SetTime(&t);
    ts_send_ok(&t);
}

/* ==================================================================
 * 任务与初始化
 * ================================================================== */

static void ts_task(void *argument)
{
    TsFrame_t msg;

    (void)argument;

    for (;;)
    {
        if (osMessageQueueGet(s_queue, &msg, NULL, osWaitForever) == osOK)
        {
            ts_handle_frame(&msg);
        }
    }
}

void TimeSync_Init(UART_HandleTypeDef *huart)
{
    s_huart = huart;

    /* 中断优先级必须 >= configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY（本工程为 5），
       否则在 ISR 里调用 FreeRTOS API 会触发断言死循环。
       和工程里 EXTI、DMA 的优先级保持一致。 */
    HAL_NVIC_SetPriority(USART1_IRQn, 5U, 0U);
    HAL_NVIC_EnableIRQ(USART1_IRQn);
}

void TimeSync_Task_Start(void)
{
    static const osThreadAttr_t s_tsTask_attr =
    {
        .name       = "timeSync",
        .stack_size = TS_TASK_STACK * 4U,
        .priority   = (osPriority_t)osPriorityLow,
    };

    s_queue = osMessageQueueNew(TS_QUEUE_DEPTH, sizeof(TsFrame_t), NULL);
    if (s_queue == NULL)
    {
        return;   /* 内存不足：放弃对时功能，系统其余部分照常运行 */
    }

    if (osThreadNew(ts_task, NULL, &s_tsTask_attr) == NULL)
    {
        return;
    }

    /* 队列和任务都就绪后，才真正开始接收 */
    if ((s_huart != NULL) && (s_huart->RxState == HAL_UART_STATE_READY))
    {
        (void)HAL_UART_Receive_IT(s_huart, &s_rx_byte, 1U);
    }
}
