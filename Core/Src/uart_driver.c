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

/* ==================== 发送 ==================== */

void usart1_send(const uint8_t *data, uint16_t len)
{
    if ((data != NULL) && (len > 0U))
    {
        (void)HAL_UART_Transmit(&huart1, data, len, HAL_MAX_DELAY);
    }
}

void usart2_send(const uint8_t *data, uint16_t len)
{
    if ((data != NULL) && (len > 0U))
    {
        (void)HAL_UART_Transmit(&huart2, data, len, HAL_MAX_DELAY);
    }
}