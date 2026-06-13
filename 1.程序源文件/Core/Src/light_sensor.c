/**
 ******************************************************************************
 * @文件：light_sensor.c
 * @功能：光敏传感器驱动实现 (ADC1 轮询读取)
 * @日期：2026-02-07
 * @作者：zhujiu
 * @说明：
 *   - 使用ADC1 Channel0 (PA0) 读取光敏电阻模拟值
 *   - 轮询方式读取，简单可靠
 *   - 滑动平均滤波消除ADC噪声
 * @引脚连接：
 *   - 光敏电阻AO: PA0 (ADC1_IN0)
 *   - 电路说明：光敏电阻与固定电阻分压，AO接分压点
 ******************************************************************************
 */

/* 包含头文件 ----------------------------------------------------------------*/
#include "light_sensor.h"
#include "adc.h"

/* 私有宏定义 ----------------------------------------------------------------*/
#define FILTER_BUF_SIZE     4            /* 滤波缓冲区大小，越小响应越快 */

/* 私有变量 ------------------------------------------------------------------*/
static uint16_t filter_buf[FILTER_BUF_SIZE];  /* 滤波缓冲区 */
static uint8_t filter_index = 0;               /* 缓冲区索引 */
static uint16_t adc_filtered_value = 0;        /* 滤波后ADC值 */
static uint8_t filter_ready = 0;               /* 滤波缓冲区已填满 */

/* 公有函数实现 --------------------------------------------------------------*/

/**
 ******************************************************************************
 * @功能：光敏传感器初始化
 * @参数：无
 * @返回值：无
 * @使用说明：初始化ADC
 ******************************************************************************
 */
void light_sensor_init(void)
{
    uint8_t i;
    
    /* 校准ADC */
    HAL_ADCEx_Calibration_Start(&hadc1);
    
    /* 清空滤波缓冲区 */
    for (i = 0; i < FILTER_BUF_SIZE; i++)
    {
        filter_buf[i] = 0;
    }
    filter_index = 0;
    filter_ready = 0;
    adc_filtered_value = 0;
}

/**
 ******************************************************************************
 * @功能：读取ADC值（轮询方式）
 * @参数：无
 * @返回值：ADC原始值 (0-4095)
 ******************************************************************************
 */
static uint16_t light_sensor_read_adc(void)
{
    uint16_t adc_value = 0;
    
    /* 启动ADC转换 */
    HAL_ADC_Start(&hadc1);
    
    /* 等待转换完成 (超时100ms) */
    if (HAL_ADC_PollForConversion(&hadc1, 100) == HAL_OK)
    {
        /* 读取ADC值 */
        adc_value = HAL_ADC_GetValue(&hadc1);
    }
    
    /* 停止ADC */
    HAL_ADC_Stop(&hadc1);
    
    return adc_value;
}

/**
 ******************************************************************************
 * @功能：更新传感器数据
 * @参数：无
 * @返回值：无
 * @使用说明：在主循环中定期调用，读取ADC并计算滤波值
 ******************************************************************************
 */
void light_sensor_update(void)
{
    uint32_t sum = 0;
    uint8_t i;
    uint8_t count;
    
    /* 读取当前ADC值并存入缓冲区 */
    filter_buf[filter_index] = light_sensor_read_adc();
    filter_index++;
    
    if (filter_index >= FILTER_BUF_SIZE)
    {
        filter_index = 0;
        filter_ready = 1;
    }
    
    /* 计算平均值 */
    if (filter_ready)
    {
        count = FILTER_BUF_SIZE;
    }
    else
    {
        count = filter_index;
    }
    
    if (count > 0)
    {
        for (i = 0; i < count; i++)
        {
            sum += filter_buf[i];
        }
        adc_filtered_value = (uint16_t)(sum / count);
    }
}

/**
 ******************************************************************************
 * @功能：获取ADC原始值
 * @参数：无
 * @返回值：ADC原始值 (0-4095)
 * @使用说明：返回经过滤波后的ADC值
 ******************************************************************************
 */
uint16_t light_sensor_get_raw(void)
{
    return adc_filtered_value;
}

/**
 ******************************************************************************
 * @功能：获取光照百分比
 * @参数：无
 * @返回值：光照百分比 (0-100)
 * @使用说明：
 *   - 光敏电阻特性：光照越强→阻值越低→分压越低→ADC值越小
 *   - ADC值高表示暗，ADC值低表示亮
 *   - 返回值：0=最暗(ADC=4095), 100=最亮(ADC=0)
 ******************************************************************************
 */
uint8_t light_sensor_get_percent(void)
{
    uint32_t percent;
    
    /* 反转ADC值：ADC越大→光照越暗→百分比越低 */
    if (adc_filtered_value >= LIGHT_SENSOR_ADC_MAX)
    {
        return 0;  /* 最暗 */
    }
    
    /* 计算百分比: (4095 - ADC) / 4095 * 100 */
    percent = (uint32_t)(LIGHT_SENSOR_ADC_MAX - adc_filtered_value) * 100 / LIGHT_SENSOR_ADC_MAX;
    
    if (percent > 100)
    {
        percent = 100;
    }
    
    return (uint8_t)percent;
}
