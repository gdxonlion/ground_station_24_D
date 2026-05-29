/**
  ******************************************************************************
  * @file    uart_driver.c
  * @brief   UART驱动模块实现
  * @note    基于串口空闲中断 + DMA接收 + 环形缓冲区
  *          支持USART1和USART2双通道独立收发
  *          提供printf重定向(通过__io_putchar)
  ******************************************************************************
  */

#include "uart_driver.h"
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

/** UART驱动实例数组, 每个通道一个 */
static UartDriver_t s_uart_drv[UART_CH_NUM];

/* ==================== 外部变量 ==================== */

/* usart.c中定义的DMA句柄 */
extern DMA_HandleTypeDef hdma_usart1_rx;
extern DMA_HandleTypeDef hdma_usart2_rx;

/* ==================== 内联辅助函数 ==================== */

/**
 * @brief  获取指定通道的驱动句柄指针
 * @param  channel UART通道号
 * @retval 驱动句柄指针, NULL表示参数错误
 */
static inline UartDriver_t *get_driver(UartChannel_e channel)
{
    if (channel >= UART_CH_NUM)
    {
        return NULL;
    }
    return &s_uart_drv[channel];
}

/* ==================== 初始化 ==================== */

/**
 * @brief  初始化所有UART驱动
 * @note   必须在MX_USARTx_UART_Init()和MX_DMA_Init()之后调用
 *         DMA接收在初始化后立即启动，等待空闲中断触发数据搬运
 */
void UartDriver_InitAll(void)
{
    /* ---- USART1 初始化 ---- */
    s_uart_drv[UART_CH_1].huart          = &huart1;
    s_uart_drv[UART_CH_1].hdma_rx       = &hdma_usart1_rx;
    s_uart_drv[UART_CH_1].rx_dma_buf    = s_uart1_rx_dma_buf;
    s_uart_drv[UART_CH_1].rx_dma_buf_size = UART1_RX_DMA_BUF_SIZE;
    s_uart_drv[UART_CH_1].last_dma_pos  = 0U;

    /* 初始化USART1环形缓冲区 */
    (void)RingBuf_Init(&s_uart_drv[UART_CH_1].rx_ringbuf,
                       s_uart1_ringbuf_data,
                       UART1_RING_BUF_SIZE);

    /* 启动USART1 DMA接收(等待空闲中断) */
    (void)HAL_UART_Receive_DMA(&huart1, s_uart1_rx_dma_buf, UART1_RX_DMA_BUF_SIZE);

    /* 使能USART1空闲中断 */
    __HAL_UART_ENABLE_IT(&huart1, UART_IT_IDLE);

    s_uart_drv[UART_CH_1].is_initialized = 1U;

    /* ---- USART2 初始化 ---- */
    s_uart_drv[UART_CH_2].huart          = &huart2;
    s_uart_drv[UART_CH_2].hdma_rx       = &hdma_usart2_rx;
    s_uart_drv[UART_CH_2].rx_dma_buf    = s_uart2_rx_dma_buf;
    s_uart_drv[UART_CH_2].rx_dma_buf_size = UART2_RX_DMA_BUF_SIZE;
    s_uart_drv[UART_CH_2].last_dma_pos  = 0U;

    /* 初始化USART2环形缓冲区 */
    (void)RingBuf_Init(&s_uart_drv[UART_CH_2].rx_ringbuf,
                       s_uart2_ringbuf_data,
                       UART2_RING_BUF_SIZE);

    /* 启动USART2 DMA接收(等待空闲中断) */
    (void)HAL_UART_Receive_DMA(&huart2, s_uart2_rx_dma_buf, UART2_RX_DMA_BUF_SIZE);

    /* 使能USART2空闲中断 */
    __HAL_UART_ENABLE_IT(&huart2, UART_IT_IDLE);

    s_uart_drv[UART_CH_2].is_initialized = 1U;
}

/* ==================== 空闲中断处理 ==================== */

/**
 * @brief  UART空闲中断处理函数
 * @note   当检测到总线空闲时，计算DMA已接收的数据量，搬入环形缓冲区
 *         必须在USARTx_IRQHandler()中调用
 * @param  channel UART通道号
 */
void UartDriver_IdleIRQHandler(UartChannel_e channel)
{
    UartDriver_t *drv;
    uint32_t dma_remain;
    uint16_t recv_len;
    uint16_t current_pos;

    drv = get_driver(channel);
    if ((drv == NULL) || (drv->is_initialized == 0U))
    {
        return;
    }

    /* 检查是否为空闲中断 */
    if (__HAL_UART_GET_FLAG(drv->huart, UART_FLAG_IDLE) == RESET)
    {
        return;
    }

    /* 清除空闲中断标志(先读SR再读DR) */
    (void)drv->huart->Instance->SR;
    (void)drv->huart->Instance->DR;

    /* 获取DMA剩余未传输的数据量 */
    dma_remain = __HAL_DMA_GET_COUNTER(drv->hdma_rx);

    /* 计算当前DMA写入位置 */
    current_pos = drv->rx_dma_buf_size - (uint16_t)dma_remain;

    /* 计算本次接收的数据长度 */
    if (current_pos >= drv->last_dma_pos)
    {
        recv_len = current_pos - drv->last_dma_pos;
    }
    else
    {
        /* DMA发生了循环回绕 */
        recv_len = drv->rx_dma_buf_size - drv->last_dma_pos + current_pos;
    }

    /* 如果有数据，写入环形缓冲区 */
    if (recv_len > 0U)
    {
        if (drv->last_dma_pos + recv_len <= drv->rx_dma_buf_size)
        {
            /* 数据在DMA缓冲区中是连续的 */
            (void)RingBuf_Write(&drv->rx_ringbuf,
                                &drv->rx_dma_buf[drv->last_dma_pos],
                                recv_len);
        }
        else
        {
            /* 数据跨越DMA缓冲区末尾，分两段写入 */
            uint16_t first_part = drv->rx_dma_buf_size - drv->last_dma_pos;
            uint16_t second_part = recv_len - first_part;

            (void)RingBuf_Write(&drv->rx_ringbuf,
                                &drv->rx_dma_buf[drv->last_dma_pos],
                                first_part);
            (void)RingBuf_Write(&drv->rx_ringbuf,
                                &drv->rx_dma_buf[0],
                                second_part);
        }
    }

    /* 更新上次处理位置 */
    drv->last_dma_pos = current_pos;
}

/* ==================== 数据读取 ==================== */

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

    drv = get_driver(channel);
    if ((drv == NULL) || (buf == NULL) || (len == 0U))
    {
        return 0U;
    }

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

    drv = get_driver(channel);
    if ((drv == NULL) || (drv->is_initialized == 0U))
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

    drv = get_driver(channel);
    if ((drv == NULL) || (data == NULL) || (len == 0U))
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
 * @brief  printf重定向底层字符输出
 * @note   将printf输出重定向到USART1，用于调试打印
 *         该函数覆盖syscalls.c中的weak函数__io_putchar
 * @param  ch 待发送的字符
 * @retval 发送的字符
 */
int UartDriver_PutChar(int ch)
{
    uint8_t c = (uint8_t)ch;
    (void)HAL_UART_Transmit(&huart1, &c, 1U, HAL_MAX_DELAY);
    return ch;
}

/**
 * @brief  __io_putchar实现，供printf/newlib调用
 *         覆盖syscalls.c中的weak定义
 */
int __io_putchar(int ch)
{
    return UartDriver_PutChar(ch);
}