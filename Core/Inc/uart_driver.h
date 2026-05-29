/**
  ******************************************************************************
  * @file    uart_driver.h
  * @brief   UART驱动 - 最简DMA+IDLE接收
  ******************************************************************************
  */

#ifndef UART_DRIVER_H
#define UART_DRIVER_H

#ifdef __cplusplus
extern "C" {
#endif

#include "usart.h"

#define USART_RX_BUF_SIZE    256U

/* 外部变量 */
extern uint8_t  usart1_rx_dma_buf[USART_RX_BUF_SIZE];
extern uint8_t  usart2_rx_dma_buf[USART_RX_BUF_SIZE];

extern volatile uint8_t  usart1_rx_flag;
extern volatile uint16_t usart1_rx_len;

extern volatile uint8_t  usart2_rx_flag;
extern volatile uint16_t usart2_rx_len;

/* 函数接口 */
void usart_rx_init(void);
void usart1_send(const uint8_t *data, uint16_t len);
void usart2_send(const uint8_t *data, uint16_t len);

#ifdef __cplusplus
}
#endif

#endif /* UART_DRIVER_H */