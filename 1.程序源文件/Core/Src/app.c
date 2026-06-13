/**
 ******************************************************************************
 * @文件：app.c
 * @功能：应用层实现 - 智能灯光控制逻辑
 * @日期：2026-02-07
 * @作者：zhujiu
 * @说明：
 *   - 自动模式：根据光照强度自动调节LED亮度
 *   - 手动模式：通过蓝牙APP或按键控制LED
 *   - OLED显示当前状态信息
 ******************************************************************************
 */

/* 包含头文件 ----------------------------------------------------------------*/
#include "app.h"
#include "oled.h"
#include "light_sensor.h"
#include "led_pwm.h"
#include "bluetooth.h"
#include "key.h"

/* 私有变量 ------------------------------------------------------------------*/
static AppMode current_mode = APP_MODE_AUTO;        /* 当前模式 */
static uint8_t threshold_low = APP_LIGHT_THRESHOLD_LOW;    /* 低阈值 */
static uint8_t threshold_high = APP_LIGHT_THRESHOLD_HIGH;  /* 高阈值 */

static uint32_t last_update_tick = 0;       /* 上次更新时刻 */
static uint32_t last_oled_tick = 0;         /* 上次OLED刷新时刻 */
static uint32_t last_report_tick = 0;       /* 上次状态上报时刻 */

static uint8_t light_percent = 0;           /* 当前光照百分比 */
static uint8_t led_brightness = 0;          /* 当前LED亮度 */

/* 私有函数声明 --------------------------------------------------------------*/
static void app_process_auto_mode(void);
static void app_process_bluetooth(void);
static void app_process_key(void);
static void app_update_oled(void);

/* 公有函数实现 --------------------------------------------------------------*/

/**
 ******************************************************************************
 * @功能：应用初始化
 * @参数：无
 * @返回值：无
 ******************************************************************************
 */
void app_init(void)
{
    /* 初始化OLED */
    oled_init();
    
    /* 初始化光敏传感器 */
    light_sensor_init();
    
    /* 初始化LED PWM */
    led_pwm_init();
    
    /* 初始化蓝牙 */
    bluetooth_init();
    
    /* 初始化按键 */
    key_init();
    
    /* 显示启动界面 */
    oled_clear();
    
    /* 显示标题: "智能灯光控制" */
    oled_show_chinese(0, 0, 0);   /* 智 */
    oled_show_chinese(16, 0, 1);  /* 能 */
    oled_show_chinese(32, 0, 2);  /* 灯 */
    oled_show_chinese(48, 0, 3);  /* 光 */
    oled_show_chinese(64, 0, 4);  /* 控 */
    oled_show_chinese(80, 0, 5);  /* 制 */
    
    /* 显示版本信息 */
    oled_show_string(24, 4, "Ver 1.0", 12);
    oled_show_string(16, 6, "Loading...", 12);
    
    oled_refresh();
    HAL_Delay(1000);
    
    /* 清屏准备正常显示 */
    oled_clear();
    
    /* 设置LED灯灭 */
    led_pwm_set_brightness(0);
    
    /* 初始化完成 */
    current_mode = APP_MODE_AUTO;
}

/**
 ******************************************************************************
 * @功能：应用主循环更新
 * @参数：无
 * @返回值：无
 ******************************************************************************
 */
void app_update(void)
{
    uint32_t current_tick = HAL_GetTick();
    
    /* 定时更新 (100ms) */
    if (current_tick - last_update_tick >= APP_UPDATE_PERIOD_MS)
    {
        last_update_tick = current_tick;
        
        /* 更新传感器数据 */
        light_sensor_update();
        light_percent = light_sensor_get_percent();
        led_brightness = led_pwm_get_brightness();
        
        /* 处理自动模式 */
        if (current_mode == APP_MODE_AUTO)
        {
            app_process_auto_mode();
        }
    }
    
    /* 处理蓝牙命令 */
    app_process_bluetooth();
    
    /* 处理按键 */
    key_scan();
    app_process_key();
    
    /* 定时刷新OLED (500ms) */
    if (current_tick - last_oled_tick >= APP_OLED_REFRESH_MS)
    {
        last_oled_tick = current_tick;
        app_update_oled();
    }
    
    /* 定时上报状态 (1000ms) */
    if (current_tick - last_report_tick >= APP_STATUS_REPORT_MS)
    {
        last_report_tick = current_tick;
        bluetooth_send_status(light_percent, led_brightness, current_mode);
    }
}

/**
 ******************************************************************************
 * @功能：设置工作模式
 * @参数：
 *   - mode: APP_MODE_AUTO 或 APP_MODE_MANUAL
 * @返回值：无
 ******************************************************************************
 */
void app_set_mode(AppMode mode)
{
    current_mode = mode;
}

/**
 ******************************************************************************
 * @功能：获取当前工作模式
 * @参数：无
 * @返回值：当前模式
 ******************************************************************************
 */
AppMode app_get_mode(void)
{
    return current_mode;
}

/**
 ******************************************************************************
 * @功能：设置光照阈值
 * @参数：
 *   - low: 低阈值 (0-100)
 *   - high: 高阈值 (0-100)
 * @返回值：无
 ******************************************************************************
 */
void app_set_threshold(uint8_t low, uint8_t high)
{
    if (low < high && low <= 100 && high <= 100)
    {
        threshold_low = low;
        threshold_high = high;
    }
}

/**
 ******************************************************************************
 * @功能：获取低阈值
 * @参数：无
 * @返回值：低阈值
 ******************************************************************************
 */
uint8_t app_get_threshold_low(void)
{
    return threshold_low;
}

/**
 ******************************************************************************
 * @功能：获取高阈值
 * @参数：无
 * @返回值：高阈值
 ******************************************************************************
 */
uint8_t app_get_threshold_high(void)
{
    return threshold_high;
}

/* 私有函数实现 --------------------------------------------------------------*/

/**
 ******************************************************************************
 * @功能：处理自动模式逻辑
 * @参数：无
 * @返回值：无
 * @使用说明：根据光照强度自动调节LED亮度
 ******************************************************************************
 */
static void app_process_auto_mode(void)
{
    uint8_t target_brightness = 0;
    
    if (light_percent < threshold_low)
    {
        /* 光照低于低阈值，需要开灯 */
        /* 亮度与光照成反比：光照越低→亮度越高 */
        /* 计算公式：亮度 = 100 - (光照 / 低阈值) * 100 */
        target_brightness = 100 - (uint8_t)((uint32_t)light_percent * 100 / threshold_low);
        
        /* 限制最小亮度为10% */
        if (target_brightness < 10)
        {
            target_brightness = 10;
        }
    }
    else if (light_percent >= threshold_high)
    {
        /* 光照高于高阈值，关灯 */
        target_brightness = 0;
    }
    else
    {
        /* 光照在阈值范围内，根据当前状态决定 */
        /* 如果灯亮着就保持，如果灯灭着就保持 */
        target_brightness = led_brightness;
    }
    
    /* 设置亮度 (带平滑过渡，步进5%) */
    if (led_brightness != target_brightness)
    {
        int8_t diff = (int8_t)target_brightness - (int8_t)led_brightness;
        
        if (diff > 5)
        {
            led_pwm_set_brightness(led_brightness + 5);
        }
        else if (diff < -5)
        {
            led_pwm_set_brightness(led_brightness - 5);
        }
        else
        {
            led_pwm_set_brightness(target_brightness);
        }
    }
}

/**
 ******************************************************************************
 * @功能：处理蓝牙命令
 * @参数：无
 * @返回值：无
 ******************************************************************************
 */
static void app_process_bluetooth(void)
{
    if (!bluetooth_has_command())
    {
        return;
    }
    
    BtCommand cmd = bluetooth_get_command();
    
    switch (cmd.type)
    {
        case BT_CMD_MODE_AUTO:
            current_mode = APP_MODE_AUTO;
            bluetooth_send_string("OK:AUTO\r\n");
            break;
            
        case BT_CMD_MODE_MANUAL:
            current_mode = APP_MODE_MANUAL;
            bluetooth_send_string("OK:MANUAL\r\n");
            break;
            
        case BT_CMD_SET_BRIGHTNESS:
            if (current_mode == APP_MODE_MANUAL)
            {
                led_pwm_set_brightness(cmd.value);
                bluetooth_send_string("OK:BRIGHT\r\n");
            }
            else
            {
                bluetooth_send_string("ERR:AUTO_MODE\r\n");
            }
            break;
            
        case BT_CMD_GET_STATUS:
            bluetooth_send_status(light_percent, led_brightness, current_mode);
            break;
            
        case BT_CMD_LED_ON:
            if (current_mode == APP_MODE_MANUAL)
            {
                led_pwm_on();
                bluetooth_send_string("OK:ON\r\n");
            }
            break;
            
        case BT_CMD_LED_OFF:
            if (current_mode == APP_MODE_MANUAL)
            {
                led_pwm_off();
                bluetooth_send_string("OK:OFF\r\n");
            }
            break;
            
        default:
            bluetooth_send_string("ERR:UNKNOWN\r\n");
            break;
    }
}

/**
 ******************************************************************************
 * @功能：处理按键事件
 * @参数：无
 * @返回值：无
 ******************************************************************************
 */
static void app_process_key(void)
{
    if (!key_has_event())
    {
        return;
    }
    
    KeyType key = key_get_pressed();
    
    switch (key)
    {
        case KEY_MODE:
            /* 模式切换 */
            if (current_mode == APP_MODE_AUTO)
            {
                current_mode = APP_MODE_MANUAL;
            }
            else
            {
                current_mode = APP_MODE_AUTO;
            }
            break;
            
        case KEY_UP:
            /* 增加亮度 (仅手动模式) */
            if (current_mode == APP_MODE_MANUAL)
            {
                uint8_t brightness = led_pwm_get_brightness();
                if (brightness <= 90)
                {
                    led_pwm_set_brightness(brightness + 10);
                }
                else
                {
                    led_pwm_set_brightness(100);
                }
            }
            break;
            
        case KEY_DOWN:
            /* 减少亮度 (仅手动模式) */
            if (current_mode == APP_MODE_MANUAL)
            {
                uint8_t brightness = led_pwm_get_brightness();
                if (brightness >= 10)
                {
                    led_pwm_set_brightness(brightness - 10);
                }
                else
                {
                    led_pwm_set_brightness(0);
                }
            }
            break;
            
        case KEY_CONFIRM:
            /* 开关灯 (仅手动模式) */
            if (current_mode == APP_MODE_MANUAL)
            {
                if (led_pwm_get_brightness() > 0)
                {
                    led_pwm_off();
                }
                else
                {
                    led_pwm_on();
                }
            }
            break;
            
        default:
            break;
    }
}

/**
 ******************************************************************************
 * @功能：更新OLED显示
 * @参数：无
 * @返回值：无
 ******************************************************************************
 */
static void app_update_oled(void)
{
    oled_clear();
    
    /* 第一行: 显示标题 "智能灯光" */
    oled_show_chinese(24, 0, 0);   /* 智 */
    oled_show_chinese(40, 0, 1);   /* 能 */
    oled_show_chinese(56, 0, 2);   /* 灯 */
    oled_show_chinese(72, 0, 3);   /* 光 */
    
    /* 第二行: 显示 "光照:xx%" */
    oled_show_chinese(0, 2, 3);    /* 光 */
    oled_show_chinese(16, 2, 6);   /* 照 */
    oled_show_string(32, 2, ":", 12);
    oled_show_num(40, 2, light_percent, 3, 12);
    oled_show_string(58, 2, "%", 12);
    
    /* 第三行: 显示 "亮度:xx%" */
    oled_show_chinese(0, 4, 7);    /* 亮 */
    oled_show_chinese(16, 4, 8);   /* 度 */
    oled_show_string(32, 4, ":", 12);
    oled_show_num(40, 4, led_brightness, 3, 12);
    oled_show_string(58, 4, "%", 12);
    
    /* 第四行: 显示模式 */
    oled_show_chinese(0, 6, 9);    /* 模 */
    oled_show_chinese(16, 6, 10);  /* 式 */
    oled_show_string(32, 6, ":", 12);
    
    if (current_mode == APP_MODE_AUTO)
    {
        oled_show_chinese(40, 6, 11);  /* 自 */
        oled_show_chinese(56, 6, 12);  /* 动 */
    }
    else
    {
        oled_show_chinese(40, 6, 13);  /* 手 */
        oled_show_chinese(56, 6, 12);  /* 动 */
    }
    
    oled_refresh();
}
