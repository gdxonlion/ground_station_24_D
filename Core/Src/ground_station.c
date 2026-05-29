/**
  ******************************************************************************
  * @file    ground_station.c
  * @brief   地面站业务逻辑模块实现
  * @note    模式1: USART1接收QR编号(1-24) → 去重分配 → USART2发送显示指令
  *          模式2: USART1接收QR编号 → 直接显示到n0
  *          USART2接收命令帧(AA XX FF FF)切换工作模式
  ******************************************************************************
  */

#include "ground_station.h"
#include "uart_driver.h"
#include <stdio.h>
#include <string.h>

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
static void parse_cmd_byte(uint8_t byte);

/* ==================== 初始化 ==================== */

/**
 * @brief  初始化地面站状态
 * @note   24个QR点坐标初值为0,按路径顺序排列
 */
void GS_Init(void)
{
    uint8_t i;

    (void)memset(&s_gs, 0, sizeof(s_gs));
    s_gs.mode = GS_MODE_1;

    /* 从坐标表赋值,初始化每个QR点 */
    for (i = 0U; i < GS_MAX_QR_NUM; i++)
    {
        s_gs.qr_points[i].index = i;
        s_gs.qr_points[i].id    = 0U;
        s_gs.qr_points[i].x     = s_qr_coords[i][0];
        s_gs.qr_points[i].y     = s_qr_coords[i][1];
        s_gs.qr_points[i].z     = s_qr_coords[i][2];
        s_gs.qr_points[i].valid = 0U;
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

        s_gs.qr_points[s_gs.qr_count].id    = id;
        s_gs.qr_points[s_gs.qr_count].valid = 1U;
        s_gs.qr_count++;

        send_display_cmd(s_gs.qr_points[s_gs.qr_count - 1U].index, id);
    }
    else if (s_gs.mode == GS_MODE_2)
    {
        char coord_buf[32];
        int16_t n;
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

        if (found >= 0)
        {
            /* mode2: 固定发送到n0 */
            send_display_cmd(0U, id);

            /* 通过USART1发送该点对应的坐标: "x, y, z\r\n" */
            n = snprintf(coord_buf, sizeof(coord_buf), "%d, %d, %d\r\n",
                         (int)s_gs.qr_points[found].x,
                         (int)s_gs.qr_points[found].y,
                         (int)s_gs.qr_points[found].z);
            if (n > 0)
            {
                usart1_send((const uint8_t *)coord_buf, (uint16_t)n);
            }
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

static uint8_t parse_number(const uint8_t *data, uint16_t len)
{
    uint16_t value = 0U;
    uint16_t i;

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
            if (len == 1U)
            {
                return data[0];
            }
            return 0U;
        }
    }

    if ((value == 0U) && (len == 1U))
    {
        return data[0];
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
    int16_t n;

    n = snprintf(cmd_buf, sizeof(cmd_buf), "n%u.val=%u\xff\xff\xff",
                 (unsigned int)index, (unsigned int)value);

    if (n > 0)
    {
        usart2_send((const uint8_t *)cmd_buf, (uint16_t)n);
    }
}

static void parse_cmd_byte(uint8_t byte)
{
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
                break;
            case 0x02U:
                s_gs.mode = GS_MODE_2;
                break;
            case 0x09U:
                /* 完全重置: 重新初始化所有状态 */
                GS_Init();
                break;
            default:
                break;
            }
        }

        s_gs.cmd_idx = 0U;
    }
}