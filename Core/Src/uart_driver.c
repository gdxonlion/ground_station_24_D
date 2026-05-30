/**
  ******************************************************************************
  * @file    uart_driver.c
  * @brief   UART驱动 - DMA+IDLE接收
  ******************************************************************************
  */

#include "uart_driver.h"
#include <string.h>

/* ==================== 变量 ==================== */

uint8_t usart1_rx_dma_buf[USART_RX_BUF_SIZE];
uint8_t usart2_rx_dma_buf[USART_RX_BUF_SIZE];

volatile uint8_t usart1_rx_flag = 0U;
volatile uint16_t usart1_rx_len = 0U;

volatile uint8_t usart2_rx_flag = 0U;
volatile uint16_t usart2_rx_len = 0U;

/* ==================== 初始化 ==================== */

/**
 * @brief  启动两个串口的DMA空闲中断接收
 */
void usart_rx_init(void)
{
    /* USART1 DMA+IDLE接收 */
    HAL_UARTEx_ReceiveToIdle_DMA(&huart1, usart1_rx_dma_buf, USART_RX_BUF_SIZE);
    __HAL_DMA_DISABLE_IT(huart1.hdmarx, DMA_IT_HT);

    /* USART2 DMA+IDLE接收 */
    HAL_UARTEx_ReceiveToIdle_DMA(&huart2, usart2_rx_dma_buf, USART_RX_BUF_SIZE);
    __HAL_DMA_DISABLE_IT(huart2.hdmarx, DMA_IT_HT);
}

/* ==================== 接收回调 ==================== */

/**
 * @brief  UART接收事件回调(两个串口共用)
 */
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
    if (huart->Instance == USART1)
    {
        usart1_rx_len = Size;
        usart1_rx_flag = 1U;

        HAL_UARTEx_ReceiveToIdle_DMA(&huart1, usart1_rx_dma_buf, USART_RX_BUF_SIZE);
        __HAL_DMA_DISABLE_IT(huart1.hdmarx, DMA_IT_HT);
    }
    else if (huart->Instance == USART2)
    {
        usart2_rx_len = Size;
        usart2_rx_flag = 1U;

        HAL_UARTEx_ReceiveToIdle_DMA(&huart2, usart2_rx_dma_buf, USART_RX_BUF_SIZE);
        __HAL_DMA_DISABLE_IT(huart2.hdmarx, DMA_IT_HT);
    }
}

/* ==================== 内部辅助函数 ==================== */

/**
 * @brief  重启指定串口的DMA+IDLE接收
 */
static void restart_uart_rx_dma(UART_HandleTypeDef *huart,
                                uint8_t *buf,
                                DMA_HandleTypeDef *hdma)
{
    /* 先中止所有正在进行的传输 */
    (void)HAL_UART_AbortReceive(huart);

    /* 重新启动DMA+IDLE接收 */
    (void)HAL_UARTEx_ReceiveToIdle_DMA(huart, buf, USART_RX_BUF_SIZE);
    __HAL_DMA_DISABLE_IT(hdma, DMA_IT_HT);
}

/* ==================== 错误回调 ==================== */

/**
 * @brief  UART错误回调(ORE/Framing/Noise等)
 * @note   清除错误标志,中止异常状态并重启DMA接收,防止串口死锁
 */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1)
    {
        usart1_rx_flag = 0U;
        restart_uart_rx_dma(&huart1, usart1_rx_dma_buf, huart1.hdmarx);
    }
    else if (huart->Instance == USART2)
    {
        usart2_rx_flag = 0U;
        restart_uart_rx_dma(&huart2, usart2_rx_dma_buf, huart2.hdmarx);
    }
}

/* ==================== 发送 ==================== */

void usart1_send(const uint8_t *data, uint16_t len)
{
    if ((data != NULL) && (len > 0U))
    {
        /* 确保UART处于就绪状态,否则中止后重试 */
        if (huart1.gState != HAL_UART_STATE_READY)
        {
            (void)HAL_UART_Abort(&huart1);
            /* 重启DMA接收 */
            (void)HAL_UARTEx_ReceiveToIdle_DMA(&huart1, usart1_rx_dma_buf, USART_RX_BUF_SIZE);
            __HAL_DMA_DISABLE_IT(huart1.hdmarx, DMA_IT_HT);
        }
        (void)HAL_UART_Transmit(&huart1, data, len, 100U);
    }
}

void usart2_send(const uint8_t *data, uint16_t len)
{
    if ((data != NULL) && (len > 0U))
    {
        if (huart2.gState != HAL_UART_STATE_READY)
        {
            (void)HAL_UART_Abort(&huart2);
            (void)HAL_UARTEx_ReceiveToIdle_DMA(&huart2, usart2_rx_dma_buf, USART_RX_BUF_SIZE);
            __HAL_DMA_DISABLE_IT(huart2.hdmarx, DMA_IT_HT);
        }
        (void)HAL_UART_Transmit(&huart2, data, len, 100U);
    }
}
