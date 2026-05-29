/**
  ******************************************************************************
  * @file    ground_station.c
  * @brief   地面站业务逻辑模块实现
  * @note    模式1: USART1接收飞控编号(1-24) → 去重存储 → USART2发送显示指令
  *          USART2接收命令帧(AA XX FF FF)切换工作模式
  *          所有数据处理均在回调中完成，无需主循环轮询
  ******************************************************************************
  */

#include "ground_station.h"
#include "uart_driver.h"
#include <stdio.h>
#include <string.h>

/* ==================== 静态变量 ==================== */

/** 地面站状态实例 */
static GroundStation_t s_gs;

/* ==================== 内部函数声明 ==================== */

static uint8_t parse_number(const uint8_t *data, uint16_t len);
static uint8_t is_id_exists(uint8_t id);
static void send_display_cmd(uint8_t index, uint8_t value);
static void parse_cmd_byte(uint8_t byte);

/* ==================== 初始化 ==================== */

/**
 * @brief  初始化地面站状态
 */
void GS_Init(void)
{
    (void)memset(&s_gs, 0, sizeof(s_gs));
    s_gs.mode = GS_MODE_1;  /* 默认模式1 */
}

/* ==================== USART1数据处理(飞控编号) ==================== */

/**
 * @brief  处理USART1接收到的飞控编号数据
 * @note   协议: 直接数字传输(1-24)
 *         - 解析接收到的数字编号
 *         - 检查是否已存在(去重)
 *         - 不存在则存入数组并通过USART2发送显示指令
 *         - 每收到一帧数据立即处理，完全回调驱动
 * @param  data 数据指针
 * @param  len  数据长度
 */
void GS_ProcessUart1Rx(const uint8_t *data, uint16_t len)
{
    uint8_t id;

    if ((data == NULL) || (len == 0U))
    {
        return;
    }

    /* 仅在模式1下处理编号 */
    if (s_gs.mode != GS_MODE_1)
    {
        return;
    }

    /* 已存满则不再处理 */
    if (s_gs.drone_count >= GS_MAX_DRONE_NUM)
    {
        return;
    }

    /* 解析编号(直接数字) */
    id = parse_number(data, len);

    /* 检查范围 1-24 */
    if ((id < 1U) || (id > 24U))
    {
        return;
    }

    /* 检查是否已存在(去重) */
    if (is_id_exists(id) != 0U)
    {
        return;
    }

    /* 存入数组 */
    s_gs.drone_ids[s_gs.drone_count] = id;
    s_gs.drone_count++;

    /* 通过USART2发送显示指令: n<x>.val=<y>\xff\xff\xff */
    send_display_cmd((uint8_t)(s_gs.drone_count - 1U), id);
}

/* ==================== USART2数据处理(命令帧) ==================== */

/**
 * @brief  处理USART2接收到的命令数据
 * @note   协议: AA 01 FF FF(模式1), AA 02 FF FF(模式2)
 *         逐字节解析，匹配帧头AA和帧尾FFFF
 * @param  data 数据指针
 * @param  len  数据长度
 */
void GS_ProcessUart2Rx(const uint8_t *data, uint16_t len)
{
    uint16_t i;

    if ((data == NULL) || (len == 0U))
    {
        return;
    }

    /* 逐字节送入命令解析状态机 */
    for (i = 0U; i < len; i++)
    {
        parse_cmd_byte(data[i]);
    }
}

/**
 * @brief  获取当前工作模式
 */
GS_Mode_e GS_GetMode(void)
{
    return s_gs.mode;
}

/**
 * @brief  获取已存储的无人机编号数量
 */
uint8_t GS_GetDroneCount(void)
{
    return s_gs.drone_count;
}

/* ==================== 内部函数实现 ==================== */

/**
 * @brief  从接收数据中解析数字编号
 * @note   支持单字节(1-24直接值)和多字节(ASCII "1"~"24")两种格式
 * @param  data 数据指针
 * @param  len  数据长度
 * @retval 解析出的编号, 0表示解析失败
 */
static uint8_t parse_number(const uint8_t *data, uint16_t len)
{
    uint16_t value = 0U;
    uint16_t i;

    /* 尝试ASCII数字解析 */
    for (i = 0U; i < len; i++)
    {
        if ((data[i] >= (uint8_t)'0') && (data[i] <= (uint8_t)'9'))
        {
            value = value * 10U + (uint16_t)(data[i] - (uint8_t)'0');
        }
        else if (data[i] == (uint8_t)'\r' || data[i] == (uint8_t)'\n')
        {
            /* 忽略换行符 */
        }
        else
        {
            /* 非数字字符，如果是单字节则当作直接值 */
            if (len == 1U)
            {
                return data[0];
            }
            return 0U;
        }
    }

    /* 如果没有解析到任何数字，且只有1字节，当作直接值 */
    if ((value == 0U) && (len == 1U))
    {
        return data[0];
    }

    return (uint8_t)value;
}

/**
 * @brief  检查编号是否已存在于数组中
 * @param  id 待检查的编号
 * @retval 1已存在, 0不存在
 */
static uint8_t is_id_exists(uint8_t id)
{
    uint8_t i;

    for (i = 0U; i < s_gs.drone_count; i++)
    {
        if (s_gs.drone_ids[i] == id)
        {
            return 1U;
        }
    }

    return 0U;
}

/**
 * @brief  通过USART2发送Nextion显示指令
 * @note   格式: n<x>.val=<y>\xff\xff\xff
 *         x = 0~23 (序号)
 *         y = 编号值(1-24)
 * @param  index 序号(0-23)
 * @param  value 编号值(1-24)
 */
static void send_display_cmd(uint8_t index, uint8_t value)
{
    char cmd_buf[32];
    int16_t n;

    /* 格式: n0.val=5\xff\xff\xff */
    n = snprintf(cmd_buf, sizeof(cmd_buf), "n%u.val=%u\xff\xff\xff",
                 (unsigned int)index, (unsigned int)value);

    if (n > 0)
    {
        (void)UartDriver_Send(UART_CH_2, (const uint8_t *)cmd_buf, (uint16_t)n);
    }
}

/**
 * @brief  命令帧逐字节解析状态机
 * @note   帧格式: AA <cmd> FF FF
 *         - 第0字节: 帧头 0xAA
 *         - 第1字节: 命令字(01=模式1, 02=模式2)
 *         - 第2,3字节: 帧尾 0xFF 0xFF
 * @param  byte 接收到的字节
 */
static void parse_cmd_byte(uint8_t byte)
{
    /* 如果缓冲区已满但未识别到有效帧，重置 */
    if (s_gs.cmd_idx >= GS_CMD_FRAME_SIZE)
    {
        s_gs.cmd_idx = 0U;
    }

    s_gs.cmd_buf[s_gs.cmd_idx] = byte;
    s_gs.cmd_idx++;

    /* 接收满4字节，检查帧格式 */
    if (s_gs.cmd_idx >= GS_CMD_FRAME_SIZE)
    {
        /* 检查帧头和帧尾 */
        if ((s_gs.cmd_buf[0U] == 0xAAU) &&
            (s_gs.cmd_buf[2U] == 0xFFU) &&
            (s_gs.cmd_buf[3U] == 0xFFU))
        {
            /* 解析命令字 */
            switch (s_gs.cmd_buf[1U])
            {
            case 0x01U:
                s_gs.mode = GS_MODE_1;
                break;
            case 0x02U:
                s_gs.mode = GS_MODE_2;
                break;
            default:
                /* 未知命令，忽略 */
                break;
            }
        }

        /* 重置索引，准备接收下一帧 */
        s_gs.cmd_idx = 0U;
    }
}