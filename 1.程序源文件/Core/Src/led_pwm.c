/**
 ******************************************************************************
 * @文件：led_pwm.c
 * @功能：LED PWM调光驱动实现
 * @日期：2026-02-07
 * @作者：zhujiu
 * @说明：
 *   - 使用TIM3 CH1 (PA6) 输出1kHz PWM信号
 *   - 亮度范围0-100，映射到CCR值0-999
 *   - 支持渐变调光效果
 * @引脚连接：
 *   - LED PWM输出: PA6 (TIM3_CH1)
 ******************************************************************************
 */

/* 包含头文件 ----------------------------------------------------------------*/
#include "led_pwm.h"
#include "tim.h"

/* 私有变量 ------------------------------------------------------------------*/
static uint8_t current_brightness = 0;   /* 当前亮度 (0-100) */
static uint8_t saved_brightness = 50;    /* 保存的亮度值，用于开关时恢复 */
static uint8_t led_is_on = 0;            /* LED开关状态 */

/* 公有函数实现 --------------------------------------------------------------*/

/**
 ******************************************************************************
 * @功能：LED PWM初始化
 * @参数：无
 * @返回值：无
 * @使用说明：启动TIM3 CH1 PWM输出
 ******************************************************************************
 */
void led_pwm_init(void)
{
    /* 启动PWM输出 */
    HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1);
    
    /* 初始化为关闭状态 */
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, 0);
    current_brightness = 0;
    led_is_on = 0;
}

/**
 ******************************************************************************
 * @功能：设置LED亮度
 * @参数：
 *   - brightness: 亮度值 (0-100)
 * @返回值：无
 * @使用说明：
 *   - LED驱动电路为低电平触发（共阳极接法或N-MOS接VCC负极）
 *   - PWM占空比需要反转：亮度100% → CCR=0（低电平最长）→ LED最亮
 *   - 亮度0% → CCR=999（高电平最长）→ LED最暗/关闭
 ******************************************************************************
 */
void led_pwm_set_brightness(uint8_t brightness)
{
    uint32_t ccr_value;
    
    /* 限制亮度范围 */
    if (brightness > LED_BRIGHTNESS_MAX)
    {
        brightness = LED_BRIGHTNESS_MAX;
    }
    
    current_brightness = brightness;
    
    /* 
     * 亮度映射到CCR值 (反转)
     * 低电平触发电路：占空比越高→高电平时间越长→LED越暗
     * 所以需要反转：brightness=100 → ccr=0, brightness=0 → ccr=999
     * 公式: ccr = 周期 - (brightness * 周期 / 100)
     */
    ccr_value = LED_PWM_PERIOD - ((uint32_t)brightness * LED_PWM_PERIOD / LED_BRIGHTNESS_MAX);
    
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, ccr_value);
    
    /* 更新开关状态 */
    if (brightness > 0)
    {
        led_is_on = 1;
        saved_brightness = brightness;
    }
    else
    {
        led_is_on = 0;
    }
}

/**
 ******************************************************************************
 * @功能：获取当前LED亮度
 * @参数：无
 * @返回值：当前亮度值 (0-100)
 ******************************************************************************
 */
uint8_t led_pwm_get_brightness(void)
{
    return current_brightness;
}

/**
 ******************************************************************************
 * @功能：开启LED
 * @参数：无
 * @返回值：无
 * @使用说明：恢复到上次设置的亮度
 ******************************************************************************
 */
void led_pwm_on(void)
{
    if (saved_brightness == 0)
    {
        saved_brightness = 50;  /* 默认50%亮度 */
    }
    led_pwm_set_brightness(saved_brightness);
    led_is_on = 1;
}

/**
 ******************************************************************************
 * @功能：关闭LED
 * @参数：无
 * @返回值：无
 ******************************************************************************
 */
void led_pwm_off(void)
{
    /* 保存当前亮度 */
    if (current_brightness > 0)
    {
        saved_brightness = current_brightness;
    }
    
    led_pwm_set_brightness(0);
    led_is_on = 0;
}

/**
 ******************************************************************************
 * @功能：渐变调节亮度
 * @参数：
 *   - target_brightness: 目标亮度 (0-100)
 *   - step_delay_ms: 每步延时毫秒数
 * @返回值：无
 * @使用说明：平滑过渡到目标亮度
 ******************************************************************************
 */
void led_pwm_fade_to(uint8_t target_brightness, uint16_t step_delay_ms)
{
    /* 限制目标亮度 */
    if (target_brightness > LED_BRIGHTNESS_MAX)
    {
        target_brightness = LED_BRIGHTNESS_MAX;
    }
    
    /* 渐变到目标亮度 */
    while (current_brightness != target_brightness)
    {
        if (current_brightness < target_brightness)
        {
            current_brightness++;
        }
        else
        {
            current_brightness--;
        }
        
        led_pwm_set_brightness(current_brightness);
        HAL_Delay(step_delay_ms);
    }
}
