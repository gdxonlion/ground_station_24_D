/**
  ******************************************************************************
  * @file    ground_station.h
  * @brief   地面站业务逻辑模块头文件
  * @note    24架无人机地面站系统
  *          USART1: 接收飞控传来的编号(1-24)
  *          USART2: 发送显示指令 + 接收模式切换命令
  ******************************************************************************
  */

#ifndef GROUND_STATION_H
#define GROUND_STATION_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/* ======================== 配置 ======================== */

#define GS_MAX_DRONE_NUM    24U    /**< 最大无人机数量 */
#define GS_CMD_FRAME_SIZE   4U     /**< 命令帧长度(AA XX FF FF) */

/**
 * @brief 系统工作模式枚举
 */
typedef enum {
    GS_MODE_1 = 1U,    /**< 模式1: 接收编号并转发显示 */
    GS_MODE_2 = 2U,    /**< 模式2: 待定 */
} GS_Mode_e;

/**
 * @brief 地面站状态结构体
 */
typedef struct {
    uint8_t     drone_ids[GS_MAX_DRONE_NUM];   /**< 存储接收到的无人机编号 */
    uint8_t     drone_count;                    /**< 当前已存储的编号数量 */
    GS_Mode_e   mode;                           /**< 当前工作模式 */

    /* USART2 命令接收解析 */
    uint8_t     cmd_buf[GS_CMD_FRAME_SIZE];     /**< 命令接收缓冲区 */
    uint8_t     cmd_idx;                        /**< 命令缓冲区索引 */
    uint8_t     cmd_ready;                      /**< 命令接收完成标志 */
} GroundStation_t;

/* ==================== 函数接口 ==================== */

/**
 * @brief  初始化地面站状态
 */
void GS_Init(void);

/**
 * @brief  处理USART1接收到的数据(在回调中调用)
 * @note   解析飞控传来的编号(1-24)，去重后存入数组
 *         每存入一个新编号，通过USART2发送显示指令
 * @param  data 数据指针
 * @param  len  数据长度
 */
void GS_ProcessUart1Rx(const uint8_t *data, uint16_t len);

/**
 * @brief  处理USART2接收到的数据(在回调中调用)
 * @note   解析命令帧: AA 01 FF FF(模式1), AA 02 FF FF(模式2)
 * @param  data 数据指针
 * @param  len  数据长度
 */
void GS_ProcessUart2Rx(const uint8_t *data, uint16_t len);

/**
 * @brief  获取当前工作模式
 * @retval 当前模式
 */
GS_Mode_e GS_GetMode(void);

/**
 * @brief  获取已存储的无人机编号数量
 * @retval 已存储数量
 */
uint8_t GS_GetDroneCount(void);

#ifdef __cplusplus
}
#endif

#endif /* GROUND_STATION_H */