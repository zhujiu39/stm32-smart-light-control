/**
 ******************************************************************************
 * @文件：bluetooth.c
 * @功能：JDY-09蓝牙模块驱动实现
 * @日期：2026-02-07
 * @作者：zhujiu
 * @说明：
 *   - 使用USART1中断接收蓝牙数据
 *   - 解析APP发送的控制命令
 *   - 上报设备状态到APP
 * @引脚连接：
 *   - JDY-09 TX → PA10 (USART1_RX)
 *   - JDY-09 RX → PA9  (USART1_TX)
 ******************************************************************************
 */

/* 包含头文件 ----------------------------------------------------------------*/
#include "bluetooth.h"
#include "usart.h"
#include <string.h>
#include <stdio.h>

/* 私有变量 ------------------------------------------------------------------*/
static uint8_t rx_buffer[BT_RX_BUF_SIZE];   /* 接收缓冲区 */
static uint8_t rx_index = 0;                 /* 接收索引 */
static uint8_t rx_byte = 0;                  /* 单字节接收缓冲 */
static volatile uint8_t cmd_ready = 0;       /* 命令就绪标志 */
static BtCommand current_cmd = {BT_CMD_NONE, 0};  /* 当前命令 */

/* 私有函数声明 --------------------------------------------------------------*/
static void parse_command(void);

/* 公有函数实现 --------------------------------------------------------------*/

/**
 ******************************************************************************
 * @功能：蓝牙模块初始化
 * @参数：无
 * @返回值：无
 ******************************************************************************
 */
void bluetooth_init(void)
{
    /* 清空缓冲区 */
    memset(rx_buffer, 0, BT_RX_BUF_SIZE);
    rx_index = 0;
    cmd_ready = 0;
    
    /* 启动中断接收 */
    HAL_UART_Receive_IT(&huart1, &rx_byte, 1);
}

/**
 ******************************************************************************
 * @功能：UART接收回调处理
 * @参数：无
 * @返回值：无
 * @使用说明：在HAL_UART_RxCpltCallback中调用
 ******************************************************************************
 */
void bluetooth_rx_callback(void)
{
    /* 存储接收到的字节 */
    if (rx_index < BT_RX_BUF_SIZE - 1)
    {
        rx_buffer[rx_index++] = rx_byte;
        
        /* 检测命令结束符 (回车或换行) */
        if (rx_byte == '\r' || rx_byte == '\n')
        {
            rx_buffer[rx_index] = '\0';
            parse_command();
            rx_index = 0;
            memset(rx_buffer, 0, BT_RX_BUF_SIZE);
        }
    }
    else
    {
        /* 缓冲区溢出，清空重新接收 */
        rx_index = 0;
        memset(rx_buffer, 0, BT_RX_BUF_SIZE);
    }
    
    /* 继续接收下一个字节 */
    HAL_UART_Receive_IT(&huart1, &rx_byte, 1);
}

/**
 ******************************************************************************
 * @功能：检查是否收到新命令
 * @参数：无
 * @返回值：1=有新命令, 0=无新命令
 ******************************************************************************
 */
uint8_t bluetooth_has_command(void)
{
    return cmd_ready;
}

/**
 ******************************************************************************
 * @功能：获取接收到的命令
 * @参数：无
 * @返回值：命令结构体
 ******************************************************************************
 */
BtCommand bluetooth_get_command(void)
{
    BtCommand cmd = current_cmd;
    
    /* 清除命令标志 */
    cmd_ready = 0;
    current_cmd.type = BT_CMD_NONE;
    current_cmd.value = 0;
    
    return cmd;
}

/**
 ******************************************************************************
 * @功能：发送状态数据到APP
 * @参数：
 *   - light_percent: 光照百分比
 *   - brightness: LED亮度
 *   - mode: 当前模式
 * @返回值：无
 ******************************************************************************
 */
void bluetooth_send_status(uint8_t light_percent, uint8_t brightness, uint8_t mode)
{
    char tx_buf[BT_TX_BUF_SIZE];
    
    /* 格式化状态字符串 */
    sprintf(tx_buf, "L:%d,B:%d,M:%d\r\n", light_percent, brightness, mode);
    
    /* 发送数据 */
    HAL_UART_Transmit(&huart1, (uint8_t *)tx_buf, strlen(tx_buf), 100);
}

/**
 ******************************************************************************
 * @功能：发送字符串到蓝牙
 * @参数：
 *   - str: 要发送的字符串
 * @返回值：无
 ******************************************************************************
 */
void bluetooth_send_string(const char *str)
{
    HAL_UART_Transmit(&huart1, (uint8_t *)str, strlen(str), 100);
}

/* 私有函数实现 --------------------------------------------------------------*/

/**
 ******************************************************************************
 * @功能：解析接收到的命令
 * @参数：无
 * @返回值：无
 ******************************************************************************
 */
static void parse_command(void)
{
    /* 跳过空命令 */
    if (rx_buffer[0] == '\0' || rx_buffer[0] == '\r' || rx_buffer[0] == '\n')
    {
        return;
    }
    
    /* 解析命令 */
    if (rx_buffer[0] == 'M' || rx_buffer[0] == 'm')
    {
        /* 模式切换命令: M0 或 M1 */
        if (rx_buffer[1] == '0')
        {
            current_cmd.type = BT_CMD_MODE_AUTO;
            current_cmd.value = 0;
            cmd_ready = 1;
        }
        else if (rx_buffer[1] == '1')
        {
            current_cmd.type = BT_CMD_MODE_MANUAL;
            current_cmd.value = 1;
            cmd_ready = 1;
        }
    }
    else if (rx_buffer[0] == 'B' || rx_buffer[0] == 'b')
    {
        /* 亮度设置命令: Bxx (00-99) */
        uint8_t val = 0;
        uint8_t i = 1;
        
        /* 解析数字 */
        while (rx_buffer[i] >= '0' && rx_buffer[i] <= '9')
        {
            val = val * 10 + (rx_buffer[i] - '0');
            i++;
        }
        
        /* 限制范围 */
        if (val > 100)
        {
            val = 100;
        }
        
        current_cmd.type = BT_CMD_SET_BRIGHTNESS;
        current_cmd.value = val;
        cmd_ready = 1;
    }
    else if (rx_buffer[0] == 'S' || rx_buffer[0] == 's')
    {
        /* 请求状态命令 */
        current_cmd.type = BT_CMD_GET_STATUS;
        current_cmd.value = 0;
        cmd_ready = 1;
    }
    else if ((rx_buffer[0] == 'O' || rx_buffer[0] == 'o') && 
             (rx_buffer[1] == 'N' || rx_buffer[1] == 'n'))
    {
        /* 开灯命令: ON */
        current_cmd.type = BT_CMD_LED_ON;
        current_cmd.value = 0;
        cmd_ready = 1;
    }
    else if ((rx_buffer[0] == 'O' || rx_buffer[0] == 'o') && 
             (rx_buffer[1] == 'F' || rx_buffer[1] == 'f'))
    {
        /* 关灯命令: OFF */
        current_cmd.type = BT_CMD_LED_OFF;
        current_cmd.value = 0;
        cmd_ready = 1;
    }
    else
    {
        /* 未知命令 */
        current_cmd.type = BT_CMD_UNKNOWN;
        cmd_ready = 1;
    }
}
