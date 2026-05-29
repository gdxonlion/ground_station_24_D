/**
  ******************************************************************************
  * @file    uart_driver.h
  * @brief   UART驱动模块头文件
  * @note    基于串口空闲中断 + DMA接收 + 环形缓冲区
  *          支持USART1和USART2双通道独立收发
  *          提供printf重定向到USART1功能
  ******************************************************************************
  */

#ifndef UART_DRIVER_H
#define UART_DRIVER_H

#ifdef __cplusplus
extern "C" {
#endif

#include "ring_buffer.h"
#include "usart.h"

/* ======================== 用户配置区 ======================== */

/** UART接收DMA缓冲区大小(根据实际需求调整) */
#define UART1_RX_DMA_BUF_SIZE    256U
#define UART2_RX_DMA_BUF_SIZE    256U

/** 环形缓冲区大小(必须为2的幂次方) */
#define UART1_RING_BUF_SIZE      512U
#define UART2_RING_BUF_SIZE      512U

/* ============================================================ */

/**
 * @brief UART通道枚举
 */
typedef enum {
    UART_CH_1 = 0U,    /**< USART1通道 */
    UART_CH_2 = 1U,    /**< USART2通道 */
    UART_CH_NUM        /**< 通道数量(仅用于数组大小) */
} UartChannel_e;

/**
 * @brief UART驱动句柄结构体(每个UART通道一个实例)
 */
typedef struct {
    UART_HandleTypeDef  *huart;         /**< HAL库UART句柄指针 */
    DMA_HandleTypeDef   *hdma_rx;       /**< HAL库DMA接收句柄指针 */

    uint8_t             *rx_dma_buf;    /**< DMA接收缓冲区指针 */
    uint16_t            rx_dma_buf_size;/**< DMA接收缓冲区大小 */

    RingBuf_t           rx_ringbuf;     /**< 接收环形缓冲区 */
    uint16_t            last_dma_pos;   /**< 上次处理的DMA位置(用于空闲中断计算) */

    uint8_t             is_initialized; /**< 初始化标志 */
} UartDriver_t;

/* ==================== 函数接口 ==================== */

/**
 * @brief  初始化所有UART驱动(USART1 + USART2)
 * @note   在MX_USARTx_UART_Init()之后调用
 */
void UartDriver_InitAll(void);

/**
 * @brief  UART空闲中断处理函数(在ISR中调用)
 * @param  channel UART通道号
 */
void UartDriver_IdleIRQHandler(UartChannel_e channel);

/**
 * @brief  从指定UART通道读取接收到的数据
 * @param  channel UART通道号
 * @param  buf     数据存储缓冲区
 * @param  len     期望读取的长度
 * @retval 实际读取的字节数
 */
uint16_t UartDriver_Read(UartChannel_e channel, uint8_t *buf, uint16_t len);

/**
 * @brief  获取指定UART通道可读取的数据量
 * @param  channel UART通道号
 * @retval 可读取的字节数
 */
uint16_t UartDriver_Available(UartChannel_e channel);

/**
 * @brief  通过指定UART通道发送数据(阻塞方式)
 * @param  channel UART通道号
 * @param  data    待发送数据指针
 * @param  len     待发送数据长度
 * @retval HAL_OK成功, 其他失败
 */
HAL_StatusTypeDef UartDriver_Send(UartChannel_e channel, const uint8_t *data, uint16_t len);

/**
 * @brief  通过USART1发送字符串(阻塞方式)
 * @param  str 待发送的字符串(以'\0'结尾)
 */
void UartDriver_SendString(UartChannel_e channel, const char *str);

/**
 * @brief  printf重定向底层实现 - 选择输出到USART1
 * @param  ch 待发送的字符
 * @retval 发送的字符
 */
int UartDriver_PutChar(int ch);

#ifdef __cplusplus
}
#endif

#endif /* UART_DRIVER_H */