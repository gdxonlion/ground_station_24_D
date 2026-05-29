/**
  ******************************************************************************
  * @file    ring_buffer.c
  * @brief   通用环形缓冲区模块实现
  * @note    无动态内存分配，无递归，线程安全(单生产者/单消费者模式)
  *          适用于ISR写入 + 主循环读取的场景
  ******************************************************************************
  */

#include "ring_buffer.h"
#include <string.h>

/**
 * @brief  初始化环形缓冲区
 * @param  rb       环形缓冲区指针
 * @param  buf      数据存储区指针
 * @param  buf_size 缓冲区大小(必须为2的幂次方)
 * @retval true 成功, false 失败
 */
bool RingBuf_Init(RingBuf_t *rb, uint8_t *buf, uint16_t buf_size)
{
    /* 参数检查 */
    if ((rb == NULL) || (buf == NULL) || (buf_size == 0))
    {
        return false;
    }

    /* 检查buf_size是否为2的幂次方 */
    if ((buf_size & (buf_size - 1U)) != 0U)
    {
        return false;
    }

    rb->buffer = buf;
    rb->size   = buf_size;
    rb->mask   = buf_size - 1U;
    rb->head   = 0U;
    rb->tail   = 0U;

    /* 清零缓冲区 */
    (void)memset(buf, 0, buf_size);

    return true;
}

/**
 * @brief  向环形缓冲区写入数据(通常在ISR中调用)
 * @param  rb   环形缓冲区指针
 * @param  data 待写入的数据指针
 * @param  len  待写入的数据长度
 * @retval 实际写入的字节数
 */
uint16_t RingBuf_Write(RingBuf_t *rb, const uint8_t *data, uint16_t len)
{
    uint16_t free_space;
    uint16_t write_len;
    uint16_t i;
    uint16_t head;

    if ((rb == NULL) || (data == NULL) || (len == 0U))
    {
        return 0U;
    }

    /* 计算剩余可写空间 */
    free_space = rb->size - (rb->head - rb->tail);

    /* 限制写入长度不超过剩余空间 */
    write_len = (len <= free_space) ? len : free_space;

    head = rb->head;
    for (i = 0U; i < write_len; i++)
    {
        rb->buffer[head & rb->mask] = data[i];
        head++;
    }

    /* 更新head位置，使用赋值保证原子可见性 */
    rb->head = head;

    return write_len;
}

/**
 * @brief  从环形缓冲区读取数据(通常在主循环中调用)
 * @param  rb   环形缓冲区指针
 * @param  data 读取数据的存储指针
 * @param  len  期望读取的数据长度
 * @retval 实际读取的字节数
 */
uint16_t RingBuf_Read(RingBuf_t *rb, uint8_t *data, uint16_t len)
{
    uint16_t available;
    uint16_t read_len;
    uint16_t i;
    uint16_t tail;

    if ((rb == NULL) || (data == NULL) || (len == 0U))
    {
        return 0U;
    }

    /* 计算可读数据量 */
    available = rb->head - rb->tail;

    /* 限制读取长度不超过可读数据量 */
    read_len = (len <= available) ? len : available;

    tail = rb->tail;
    for (i = 0U; i < read_len; i++)
    {
        data[i] = rb->buffer[tail & rb->mask];
        tail++;
    }

    /* 更新tail位置 */
    rb->tail = tail;

    return read_len;
}

/**
 * @brief  获取环形缓冲区中可读取的数据量
 * @param  rb 环形缓冲区指针
 * @retval 可读取的字节数
 */
uint16_t RingBuf_Available(const RingBuf_t *rb)
{
    if (rb == NULL)
    {
        return 0U;
    }

    return (uint16_t)(rb->head - rb->tail);
}

/**
 * @brief  获取环形缓冲区剩余可写空间
 * @param  rb 环形缓冲区指针
 * @retval 剩余可写入的字节数
 */
uint16_t RingBuf_FreeSpace(const RingBuf_t *rb)
{
    if (rb == NULL)
    {
        return 0U;
    }

    return (uint16_t)(rb->size - (rb->head - rb->tail));
}

/**
 * @brief  清空环形缓冲区
 * @param  rb 环形缓冲区指针
 */
void RingBuf_Reset(RingBuf_t *rb)
{
    if (rb != NULL)
    {
        rb->head = 0U;
        rb->tail = 0U;
    }
}