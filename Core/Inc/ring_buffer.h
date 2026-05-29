/**
  ******************************************************************************
  * @file    ring_buffer.h
  * @brief   通用环形缓冲区模块头文件
  * @note    用于UART接收数据的缓冲存储，支持不同大小的缓冲区实例
  *          缓冲区大小必须为2的幂次方，以利用位运算优化取模操作
  ******************************************************************************
  */

#ifndef RING_BUFFER_H
#define RING_BUFFER_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

/**
 * @brief 环形缓冲区结构体
 * @note  size必须为2的幂次方，mask = size - 1用于快速取模
 */
typedef struct {
    uint8_t *buffer;        /**< 缓冲区数据指针 */
    uint16_t size;          /**< 缓冲区总大小(必须为2的幂) */
    uint16_t mask;          /**< size - 1，用于位运算取模 */
    volatile uint16_t head; /**< 写入位置(生产者端修改 - ISR) */
    volatile uint16_t tail; /**< 读取位置(消费者端修改 - 主循环) */
} RingBuf_t;

/**
 * @brief  初始化环形缓冲区
 * @param  rb      环形缓冲区指针
 * @param  buf     数据存储区指针
 * @param  buf_size 缓冲区大小(必须为2的幂次方)
 * @retval true 初始化成功, false 参数错误
 */
bool RingBuf_Init(RingBuf_t *rb, uint8_t *buf, uint16_t buf_size);

/**
 * @brief  向环形缓冲区写入数据(通常在ISR中调用)
 * @param  rb   环形缓冲区指针
 * @param  data 待写入的数据指针
 * @param  len  待写入的数据长度
 * @retval 实际写入的字节数
 */
uint16_t RingBuf_Write(RingBuf_t *rb, const uint8_t *data, uint16_t len);

/**
 * @brief  从环形缓冲区读取数据(通常在主循环中调用)
 * @param  rb   环形缓冲区指针
 * @param  data 读取数据的存储指针
 * @param  len  期望读取的数据长度
 * @retval 实际读取的字节数
 */
uint16_t RingBuf_Read(RingBuf_t *rb, uint8_t *data, uint16_t len);

/**
 * @brief  获取环形缓冲区中可读取的数据量
 * @param  rb 环形缓冲区指针
 * @retval 可读取的字节数
 */
uint16_t RingBuf_Available(const RingBuf_t *rb);

/**
 * @brief  获取环形缓冲区剩余可写空间
 * @param  rb 环形缓冲区指针
 * @retval 剩余可写入的字节数
 */
uint16_t RingBuf_FreeSpace(const RingBuf_t *rb);

/**
 * @brief  清空环形缓冲区
 * @param  rb 环形缓冲区指针
 */
void RingBuf_Reset(RingBuf_t *rb);

#ifdef __cplusplus
}
#endif

#endif /* RING_BUFFER_H */