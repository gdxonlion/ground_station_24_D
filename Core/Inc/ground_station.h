/**
  ******************************************************************************
  * @file    ground_station.h
  * @brief   地面站业务逻辑模块头文件
  * @note    24架无人机QR地面站系统
  *          USART1: 接收飞控传来的QR编号(1-24)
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

#define GS_MAX_QR_NUM       24U    /**< 最大QR点数量 */
#define GS_CMD_FRAME_SIZE   4U     /**< 命令帧长度(AA XX FF FF) */

/* ======================== 数据结构 ======================== */

/**
 * @brief QR点信息结构体
 * @note  每个QR点有固定位置(按接收顺序)和固定坐标
 *        QR编号(id)是动态分配的,坐标由路径决定
 */
typedef struct {
    uint8_t  index;     /**< 位置序号 (0~23, 按接收顺序固定) */
    uint8_t  id;        /**< QR编号 (1~24, 由USART1接收) */
    int16_t  x;         /**< X坐标 (单位: cm) */
    int16_t  y;         /**< Y坐标 (单位: cm) */
    int16_t  z;         /**< Z坐标 (单位: cm) */
    uint8_t  valid;     /**< 有效标志: 0=空, 1=已分配QR编号 */
} QR_Point_t;

/**
 * @brief 系统工作模式枚举
 */
typedef enum {
    GS_MODE_1 = 1U,    /**< 模式1: 接收编号并转发显示 */
    GS_MODE_2 = 2U,    /**< 模式2: 直接显示到n0 */
} GS_Mode_e;

/**
 * @brief 地面站状态结构体
 */
typedef struct {
    QR_Point_t  qr_points[GS_MAX_QR_NUM];  /**< QR点数组(按接收顺序) */
    uint8_t     qr_count;                    /**< 当前已分配的QR点数量 */
    GS_Mode_e   mode;                        /**< 当前工作模式 */

    /* USART2 命令接收解析 */
    uint8_t     cmd_buf[GS_CMD_FRAME_SIZE]; /**< 命令接收缓冲区 */
    uint8_t     cmd_idx;                    /**< 命令缓冲区索引 */
} GroundStation_t;

/* ==================== 函数接口 ==================== */

/**
 * @brief  初始化地面站状态
 */
void GS_Init(void);

/**
 * @brief  处理USART1接收到的数据(QR编号)
 * @param  data 数据指针
 * @param  len  数据长度
 */
void GS_ProcessUart1Rx(const uint8_t *data, uint16_t len);

/**
 * @brief  处理USART2接收到的数据(命令帧)
 * @param  data 数据指针
 * @param  len  数据长度
 */
void GS_ProcessUart2Rx(const uint8_t *data, uint16_t len);

/**
 * @brief  获取当前工作模式
 */
GS_Mode_e GS_GetMode(void);

/**
 * @brief  获取已分配的QR点数量
 */
uint8_t GS_GetQRCount(void);

#ifdef __cplusplus
}
#endif

#endif /* GROUND_STATION_H */