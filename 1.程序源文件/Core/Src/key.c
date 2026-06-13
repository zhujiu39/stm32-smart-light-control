/**
 ******************************************************************************
 * @文件：key.c
 * @功能：按键驱动实现 (EXTI中断消抖)
 * @日期：2026-02-07
 * @作者：zhujiu
 * @说明：
 *   - 使用外部中断检测按键下降沿
 *   - 软件消抖：中断触发后延时20ms再确认
 *   - 支持4个按键：模式切换、增加、减少、确认
 * @引脚连接：
 *   - 模式切换按键: PB12 (低电平有效)
 *   - 备用按键: PB13, PB14, PB15
 ******************************************************************************
 */

/* 包含头文件 ----------------------------------------------------------------*/
#include "key.h"

/* 私有宏定义 ----------------------------------------------------------------*/
#define KEY_MIN_INTERVAL_MS     200     /* 按键最小间隔时间，防止连续触发 */

/* 私有变量 ------------------------------------------------------------------*/
static volatile KeyType pending_key = KEY_NONE;     /* 待处理的按键 */
static volatile uint8_t key_triggered = 0;          /* 中断触发标志 */
static volatile uint32_t key_trigger_tick = 0;      /* 触发时刻 */
static volatile uint8_t key_event_ready = 0;        /* 按键事件就绪 */
static KeyType confirmed_key = KEY_NONE;            /* 确认的按键 */
static uint32_t last_key_tick = 0;                  /* 上次按键时刻 */

/* 公有函数实现 --------------------------------------------------------------*/

/**
 ******************************************************************************
 * @功能：按键初始化
 * @参数：无
 * @返回值：无
 ******************************************************************************
 */
void key_init(void)
{
    pending_key = KEY_NONE;
    key_triggered = 0;
    key_event_ready = 0;
    confirmed_key = KEY_NONE;
}

/**
 ******************************************************************************
 * @功能：EXTI中断回调处理
 * @参数：
 *   - gpio_pin: 触发中断的引脚
 * @返回值：无
 ******************************************************************************
 */
void key_exti_callback(uint16_t gpio_pin)
{
    uint32_t current_tick = HAL_GetTick();
    
    /* 如果已有待处理的按键，忽略新的触发 */
    if (key_triggered)
    {
        return;
    }
    
    /* 检查是否在最小间隔时间内 */
    if (current_tick - last_key_tick < KEY_MIN_INTERVAL_MS)
    {
        return;
    }
    
    /* 记录触发的按键和时刻 */
    if (gpio_pin == KEY_MODE_PIN)
    {
        pending_key = KEY_MODE;
        key_triggered = 1;
        key_trigger_tick = current_tick;
    }
    else if (gpio_pin == KEY_UP_PIN)
    {
        pending_key = KEY_UP;
        key_triggered = 1;
        key_trigger_tick = current_tick;
    }
    else if (gpio_pin == KEY_DOWN_PIN)
    {
        pending_key = KEY_DOWN;
        key_triggered = 1;
        key_trigger_tick = current_tick;
    }
    else if (gpio_pin == KEY_CONFIRM_PIN)
    {
        pending_key = KEY_CONFIRM;
        key_triggered = 1;
        key_trigger_tick = current_tick;
    }
}

/**
 ******************************************************************************
 * @功能：按键扫描处理
 * @参数：无
 * @返回值：无
 * @使用说明：在主循环中定期调用
 ******************************************************************************
 */
void key_scan(void)
{
    if (!key_triggered)
    {
        return;
    }
    
    /* 检查消抖时间是否已过 */
    if (HAL_GetTick() - key_trigger_tick < KEY_DEBOUNCE_MS)
    {
        return;
    }
    
    /* 消抖时间已过，确认按键状态 */
    uint8_t key_valid = 0;
    
    switch (pending_key)
    {
        case KEY_MODE:
            if (HAL_GPIO_ReadPin(KEY_MODE_PORT, KEY_MODE_PIN) == GPIO_PIN_RESET)
            {
                key_valid = 1;
            }
            break;
            
        case KEY_UP:
            if (HAL_GPIO_ReadPin(KEY_UP_PORT, KEY_UP_PIN) == GPIO_PIN_RESET)
            {
                key_valid = 1;
            }
            break;
            
        case KEY_DOWN:
            if (HAL_GPIO_ReadPin(KEY_DOWN_PORT, KEY_DOWN_PIN) == GPIO_PIN_RESET)
            {
                key_valid = 1;
            }
            break;
            
        case KEY_CONFIRM:
            if (HAL_GPIO_ReadPin(KEY_CONFIRM_PORT, KEY_CONFIRM_PIN) == GPIO_PIN_RESET)
            {
                key_valid = 1;
            }
            break;
            
        default:
            break;
    }
    
    /* 确认按键有效 */
    if (key_valid)
    {
        confirmed_key = pending_key;
        key_event_ready = 1;
        last_key_tick = HAL_GetTick();  /* 更新上次按键时刻 */
    }
    
    /* 清除触发标志 */
    key_triggered = 0;
    pending_key = KEY_NONE;
}

/**
 ******************************************************************************
 * @功能：检查是否有按键按下
 * @参数：无
 * @返回值：1=有按键事件, 0=无按键事件
 ******************************************************************************
 */
uint8_t key_has_event(void)
{
    return key_event_ready;
}

/**
 ******************************************************************************
 * @功能：获取按下的按键
 * @参数：无
 * @返回值：按键类型
 ******************************************************************************
 */
KeyType key_get_pressed(void)
{
    KeyType key = confirmed_key;
    
    /* 清除事件标志 */
    key_event_ready = 0;
    confirmed_key = KEY_NONE;
    
    return key;
}
