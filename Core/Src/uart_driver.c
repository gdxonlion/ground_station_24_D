/**
  ******************************************************************************
  * @file    uart_driver.c
  * @brief   UART驱动模块实现
  * @note    使用HAL_UARTEx_ReceiveToIdle_DMA接收 + HAL_UARTEx_RxEventCallback回调
  *          接收完成自动存入环形缓冲区，回调后自动重启DMA接收
  *          禁用DMA半传输中断，仅响应IDLE空闲中断和完整传输中断
  *          printf通过__io_putchar重定向到USART1
  ******************************************************************************
  */

#include "uart_driver.h"
#include "ground_station.h"
#include <string.h>
#include <stdio.h>

/* ==================== 静态变量 ==================== */

/** USART1 DMA接收缓冲区 */
static uint8_t s_uart1_rx_dma_buf[UART1_RX_DMA_BUF_SIZE];

/** USART2 DMA接收缓冲区 */
static uint8_t s_uart2_rx_dma_buf[UART2_RX_DMA_BUF_SIZE];

/** USART1 环形缓冲区数据存储 */
static uint8_t s_uart1_ringbuf_data[UART1_RING_BUF_SIZE];

/** USART2 环形缓冲区数据存储 */
static uint8_t s_uart2_ringbuf_data[UART2_RING_BUF_SIZE];

/** UART驱动实例数组 */
static UartDriver_t s_uart_drv[UART_CH_NUM];

/* ==================== 内部函数声明 ==================== */

static void restart_dma_receive(UartChannel_e channel);

/* ==================== 初始化 ==================== */

/**
 * @brief  初始化所有UART驱动
 * @note   必须在MX_USARTx_UART_Init()和MX_DMA_Init()之后调用
 *         使用HAL_UARTEx_ReceiveToIdle_DMA启动接收
 *         禁用DMA半传输中断(DMA_IT_HT)，仅响应IDLE和TC中断
 */
void UartDriver_InitAll(void)
{
    /* ---- USART1 ---- */
    s_uart_drv[UART_CH_1].huart           = &huart1;
    s_uart_drv[UART_CH_1].rx_dma_buf      = s_uart1_rx_dma_buf;
    s_uart_drv[UART_CH_1].rx_dma_buf_size = UART1_RX_DMA_BUF_SIZE;
    s_uart_drv[UART_CH_1].rx_flag         = 0U;
    s_uart_drv[UART_CH_1].is_initialized  = 0U;

    /* 初始化USART1环形缓冲区 */
    (void)RingBuf_Init(&s_uart_drv[UART_CH_1].rx_ringbuf,
                       s_uart1_ringbuf_data,
                       UART1_RING_BUF_SIZE);

    /* 启动USART1 DMA接收(IDLE中断)并禁用半传输中断 */
    (void)HAL_UARTEx_ReceiveToIdle_DMA(&huart1,
                                        s_uart1_rx_dma_buf,
                                        UART1_RX_DMA_BUF_SIZE);
    __HAL_DMA_DISABLE_IT(huart1.hdmarx, DMA_IT_HT);

    s_uart_drv[UART_CH_1].is_initialized = 1U;

    /* ---- USART2 ---- */
    s_uart_drv[UART_CH_2].huart           = &huart2;
    s_uart_drv[UART_CH_2].rx_dma_buf      = s_uart2_rx_dma_buf;
    s_uart_drv[UART_CH_2].rx_dma_buf_size = UART2_RX_DMA_BUF_SIZE;
    s_uart_drv[UART_CH_2].rx_flag         = 0U;
    s_uart_drv[UART_CH_2].is_initialized  = 0U;

    /* 初始化USART2环形缓冲区 */
    (void)RingBuf_Init(&s_uart_drv[UART_CH_2].rx_ringbuf,
                       s_uart2_ringbuf_data,
                       UART2_RING_BUF_SIZE);

    /* 启动USART2 DMA接收(IDLE中断)并禁用半传输中断 */
    (void)HAL_UARTEx_ReceiveToIdle_DMA(&huart2,
                                        s_uart2_rx_dma_buf,
                                        UART2_RX_DMA_BUF_SIZE);
    __HAL_DMA_DISABLE_IT(huart2.hdmarx, DMA_IT_HT);

    s_uart_drv[UART_CH_2].is_initialized = 1U;
}

/* ==================== 内部函数 ==================== */

/**
 * @brief  重启DMA接收(在回调结束后调用)
 * @param  channel UART通道号
 */
static void restart_dma_receive(UartChannel_e channel)
{
    UartDriver_t *drv;

    if (channel >= UART_CH_NUM)
    {
        return;
    }

    drv = &s_uart_drv[channel];
    if (drv->is_initialized == 0U)
    {
        return;
    }

    /* 重新启动DMA接收 */
    (void)HAL_UARTEx_ReceiveToIdle_DMA(drv->huart,
                                        drv->rx_dma_buf,
                                        drv->rx_dma_buf_size);

    /* 再次禁用半传输中断 */
    __HAL_DMA_DISABLE_IT(drv->huart->hdmarx, DMA_IT_HT);
}

/* ==================== 回调处理 ==================== */

/**
 * @brief  UART接收事件回调处理
 * @note   在HAL_UARTEx_RxEventCallback中被调用
 *         HAL库在IDLE空闲中断或DMA传输完成时触发此回调
 *         回调中将DMA缓冲区数据写入环形缓冲区，然后重启DMA接收
 * @param  huart UART句柄指针
 * @param  Size  本次接收到的数据长度
 */
void UartDriver_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
    UartChannel_e channel;

    /* 识别是哪个UART通道 */
    if (huart->Instance == USART1)
    {
        channel = UART_CH_1;
    }
    else if (huart->Instance == USART2)
    {
        channel = UART_CH_2;
    }
    else
    {
        return;
    }

    /* 将DMA缓冲区中的数据写入环形缓冲区 */
    if (Size > 0U)
    {
        (void)RingBuf_Write(&s_uart_drv[channel].rx_ringbuf,
                            s_uart_drv[channel].rx_dma_buf,
                            Size);
    }

    /* 直接在回调中处理业务数据(事件驱动，无需轮询) */
    if (channel == UART_CH_1)
    {
        GS_ProcessUart1Rx(s_uart_drv[channel].rx_dma_buf, Size);
    }
    else if (channel == UART_CH_2)
    {
        GS_ProcessUart2Rx(s_uart_drv[channel].rx_dma_buf, Size);
    }

    /* 重启DMA接收，等待下一帧数据 */
    restart_dma_receive(channel);
}

/* ==================== 数据查询与读取 ==================== */

/**
 * @brief  查询指定UART通道是否有新数据到达
 * @param  channel UART通道号
 * @retval 1有新数据, 0无新数据
 */
uint8_t UartDriver_IsRxReady(UartChannel_e channel)
{
    if (channel >= UART_CH_NUM)
    {
        return 0U;
    }

    return s_uart_drv[channel].rx_flag;
}

/**
 * @brief  从指定UART通道读取数据
 * @param  channel UART通道号
 * @param  buf     数据存储缓冲区
 * @param  len     期望读取的长度
 * @retval 实际读取的字节数
 */
uint16_t UartDriver_Read(UartChannel_e channel, uint8_t *buf, uint16_t len)
{
    UartDriver_t *drv;

    if (channel >= UART_CH_NUM)
    {
        return 0U;
    }

    drv = &s_uart_drv[channel];
    if ((buf == NULL) || (len == 0U))
    {
        return 0U;
    }

    /* 清除接收标志 */
    drv->rx_flag = 0U;

    return RingBuf_Read(&drv->rx_ringbuf, buf, len);
}

/**
 * @brief  获取指定UART通道可读取的数据量
 * @param  channel UART通道号
 * @retval 可读取的字节数
 */
uint16_t UartDriver_Available(UartChannel_e channel)
{
    UartDriver_t *drv;

    if (channel >= UART_CH_NUM)
    {
        return 0U;
    }

    drv = &s_uart_drv[channel];
    if (drv->is_initialized == 0U)
    {
        return 0U;
    }

    return RingBuf_Available(&drv->rx_ringbuf);
}

/* ==================== 数据发送 ==================== */

/**
 * @brief  通过指定UART通道发送数据(阻塞方式)
 * @param  channel UART通道号
 * @param  data    待发送数据指针
 * @param  len     待发送数据长度
 * @retval HAL_OK成功, 其他失败
 */
HAL_StatusTypeDef UartDriver_Send(UartChannel_e channel, const uint8_t *data, uint16_t len)
{
    UartDriver_t *drv;

    if (channel >= UART_CH_NUM)
    {
        return HAL_ERROR;
    }

    drv = &s_uart_drv[channel];
    if ((data == NULL) || (len == 0U))
    {
        return HAL_ERROR;
    }

    return HAL_UART_Transmit(drv->huart, data, len, HAL_MAX_DELAY);
}

/**
 * @brief  通过指定UART通道发送字符串
 * @param  channel UART通道号
 * @param  str 待发送的字符串(以'\0'结尾)
 */
void UartDriver_SendString(UartChannel_e channel, const char *str)
{
    uint16_t len;

    if (str == NULL)
    {
        return;
    }

    len = (uint16_t)strlen(str);
    if (len > 0U)
    {
        (void)UartDriver_Send(channel, (const uint8_t *)str, len);
    }
}

/* ==================== printf重定向 ==================== */

/**
 * @brief  __io_putchar实现，供printf/newlib调用
 *         覆盖syscalls.c中的weak定义，重定向到USART1
 * @param  ch 待发送的字符
 * @retval 发送的字符
 */
int __io_putchar(int ch)
{
    uint8_t c = (uint8_t)ch;
    (void)HAL_UART_Transmit(&huart1, &c, 1U, HAL_MAX_DELAY);
    return ch;
}