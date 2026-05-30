/**
  ******************************************************************************
  * @file    ground_station.c
  * @brief   地面站业务逻辑模块实现
  * @note    模式1: USART1接收QR编号(1-24) → 去重分配 → USART2发送显示指令
  *          模式2: USART1接收QR编号 → 直接显示到n0 + 回显坐标
  *          USART2接收命令帧(AA XX FF FF)切换工作模式
  ******************************************************************************
  */

#include "ground_station.h"
#include "uart_driver.h"
#include "main.h"    /* for HAL_GetTick */
#include <stdio.h>
#include <string.h>

/* ==================== 配置常量 ==================== */

#define GS_CMD_TIMEOUT_MS   500U  /**< 命令帧字节间超时(ms) */
#define GS_TX_TIMEOUT_MS    100U  /**< UART发送超时(ms) */

/* ==================== 24个QR点的固定路径坐标 ==================== */
/* TODO: 根据实际路径填入每个点的xyz坐标(单位: cm) */
static const int16_t s_qr_coords[GS_MAX_QR_NUM][3U] = {
    /*  x,    y,    z   */
    {   5,    9,    1},    /* 点0  */
    {   2,    2,    2},    /* 点1  */
    {   3,    3,    3},    /* 点2  */
    {   0,    0,    0},    /* 点3  */
    {   0,    0,    0},    /* 点4  */
    {   0,    0,    0},    /* 点5  */
    {   0,    0,    0},    /* 点6  */
    {   0,    0,    0},    /* 点7  */
    {   0,    0,    0},    /* 点8  */
    {   0,    0,    0},    /* 点9  */
    {   0,    0,    0},    /* 点10 */
    {   0,    0,    0},    /* 点11 */
    {   0,    0,    0},    /* 点12 */
    {   0,    0,    0},    /* 点13 */
    {   0,    0,    0},    /* 点14 */
    {   0,    0,    0},    /* 点15 */
    {   0,    0,    0},    /* 点16 */
    {   0,    0,    0},    /* 点17 */
    {   0,    0,    0},    /* 点18 */
    {   0,    0,    0},    /* 点19 */
    {   0,    0,    0},    /* 点20 */
    {   0,    0,    0},    /* 点21 */
    {   0,    0,    0},    /* 点22 */
    {   0,    0,    0},    /* 点23 */
};

/* ==================== 静态变量 ==================== */

static GroundStation_t s_gs;

/* ==================== 内部函数声明 ==================== */

static uint8_t parse_number(const uint8_t *data, uint16_t len);
static uint8_t is_id_exists(uint8_t id);
static void send_display_cmd(uint8_t index, uint8_t value);
static void send_mode_feedback(GS_Mode_e mode);
static void parse_cmd_byte(uint8_t byte);

/* ==================== 初始化 ==================== */

void GS_Init(void)
{
    uint8_t i;

    (void)memset(&s_gs, 0, sizeof(s_gs));
    s_gs.mode = GS_MODE_1;

    for (i = 0U; i < GS_MAX_QR_NUM; i++)
    {
        s_gs.qr_points[i].id = 0U;
        s_gs.qr_points[i].x  = s_qr_coords[i][0];
        s_gs.qr_points[i].y  = s_qr_coords[i][1];
        s_gs.qr_points[i].z  = s_qr_coords[i][2];
    }
}

/* ==================== USART1数据处理(QR编号) ==================== */

void GS_ProcessUart1Rx(const uint8_t *data, uint16_t len)
{
    uint8_t id;

    if ((data == NULL) || (len == 0U))
    {
        return;
    }

    id = parse_number(data, len);

    /* 严格检查: id必须在1-24范围 */
    if ((id < 1U) || (id > 24U))
    {
        return;
    }

    if (s_gs.mode == GS_MODE_1)
    {
        if (s_gs.qr_count >= GS_MAX_QR_NUM)
        {
            return;
        }

        if (is_id_exists(id) != 0U)
        {
            return;
        }

        s_gs.qr_points[s_gs.qr_count].id = id;
        s_gs.qr_count++;

        /* index = qr_count-1 (数组下标) */
        send_display_cmd((uint8_t)(s_gs.qr_count - 1U), id);
    }
    else if (s_gs.mode == GS_MODE_2)
    {
        char coord_buf[32];
        int n;
        uint8_t i;
        int8_t found = -1;

        /* 在已分配的qr_points中查找匹配的id */
        for (i = 0U; i < s_gs.qr_count; i++)
        {
            if (s_gs.qr_points[i].id == id)
            {
                found = (int8_t)i;
                break;
            }
        }

        /* mode2: 固定发送到n0 */
        send_display_cmd(0U, id);

        if (found >= 0)
        {
            /* 已注册: 发送该点的坐标 */
            n = snprintf(coord_buf, sizeof(coord_buf), "%d, %d, %d\r\n",
                         (int)s_gs.qr_points[found].x,
                         (int)s_gs.qr_points[found].y,
                         (int)s_gs.qr_points[found].z);
        }
        else
        {
            /* 未注册: 从坐标表按id-1查找 */
            n = snprintf(coord_buf, sizeof(coord_buf), "%d, %d, %d\r\n",
                         (int)s_qr_coords[id - 1U][0],
                         (int)s_qr_coords[id - 1U][1],
                         (int)s_qr_coords[id - 1U][2]);
        }

        if (n > 0)
        {
            usart1_send((const uint8_t *)coord_buf, (uint16_t)n);
        }
    }
    else
    {
        /* 未知模式 */
    }
}

/* ==================== USART2数据处理(命令帧) ==================== */

void GS_ProcessUart2Rx(const uint8_t *data, uint16_t len)
{
    uint16_t i;

    if ((data == NULL) || (len == 0U))
    {
        return;
    }

    for (i = 0U; i < len; i++)
    {
        parse_cmd_byte(data[i]);
    }
}

GS_Mode_e GS_GetMode(void)
{
    return s_gs.mode;
}

uint8_t GS_GetQRCount(void)
{
    return s_gs.qr_count;
}

/* ==================== 内部函数实现 ==================== */

/**
 * @brief  从接收数据中解析数字编号
 * @note   只接受纯ASCII数字(1-24),忽略\r\n
 *         非数字字符直接返回0(非法)
 */
static uint8_t parse_number(const uint8_t *data, uint16_t len)
{
    uint16_t value = 0U;
    uint16_t i;
    uint8_t has_digit = 0U;

    for (i = 0U; i < len; i++)
    {
        if ((data[i] >= (uint8_t)'0') && (data[i] <= (uint8_t)'9'))
        {
            value = value * 10U + (uint16_t)(data[i] - (uint8_t)'0');
            has_digit = 1U;
        }
        else if (data[i] == (uint8_t)'\r' || data[i] == (uint8_t)'\n')
        {
            /* 忽略换行符 */
        }
        else
        {
            /* 非法字符 */
            return 0U;
        }
    }

    if (has_digit == 0U)
    {
        return 0U;
    }

    return (uint8_t)value;
}

static uint8_t is_id_exists(uint8_t id)
{
    uint8_t i;

    for (i = 0U; i < s_gs.qr_count; i++)
    {
        if (s_gs.qr_points[i].id == id)
        {
            return 1U;
        }
    }

    return 0U;
}

static void send_display_cmd(uint8_t index, uint8_t value)
{
    char cmd_buf[32];
    int n;

    n = snprintf(cmd_buf, sizeof(cmd_buf), "n%u.val=%u\xff\xff\xff",
                 (unsigned int)index, (unsigned int)value);

    if (n > 0)
    {
        usart2_send((const uint8_t *)cmd_buf, (uint16_t)n);
    }
}

/**
 * @brief  发送模式切换确认反馈
 * @param  mode 当前模式
 */
static void send_mode_feedback(GS_Mode_e mode)
{
    const char *msg = "";

    switch (mode)
    {
    case GS_MODE_1: msg = "MODE:1\r\n"; break;
    case GS_MODE_2: msg = "MODE:2\r\n"; break;
    default:        msg = "MODE:?\r\n"; break;
    }

    usart1_send((const uint8_t *)msg, (uint16_t)strlen(msg));
}

/**
 * @brief  命令帧逐字节解析状态机(带超时同步)
 * @note   帧格式: AA <cmd> FF FF
 *         超时500ms未收到完整帧则重置解析状态
 */
static void parse_cmd_byte(uint8_t byte)
{
    uint32_t now = HAL_GetTick();

    /* 超时检查: 字节间间隔超过阈值则重置 */
    if ((s_gs.cmd_idx > 0U) &&
        ((now - s_gs.cmd_last_tick) > GS_CMD_TIMEOUT_MS))
    {
        s_gs.cmd_idx = 0U;
    }

    s_gs.cmd_last_tick = now;

    if (s_gs.cmd_idx >= GS_CMD_FRAME_SIZE)
    {
        s_gs.cmd_idx = 0U;
    }

    s_gs.cmd_buf[s_gs.cmd_idx] = byte;
    s_gs.cmd_idx++;

    if (s_gs.cmd_idx >= GS_CMD_FRAME_SIZE)
    {
        if ((s_gs.cmd_buf[0U] == 0xAAU) &&
            (s_gs.cmd_buf[2U] == 0xFFU) &&
            (s_gs.cmd_buf[3U] == 0xFFU))
        {
            switch (s_gs.cmd_buf[1U])
            {
            case 0x01U:
                s_gs.mode = GS_MODE_1;
                send_mode_feedback(GS_MODE_1);
                break;
            case 0x02U:
                s_gs.mode = GS_MODE_2;
                send_mode_feedback(GS_MODE_2);
                break;
            case 0x09U:
                GS_Init();
                send_mode_feedback(GS_MODE_1);
                break;
            default:
                break;
            }
        }

        s_gs.cmd_idx = 0U;
    }
}