/**
 * Project Annotation:
 * File: App/adc/adc.c
 * Role: ADC sampling implementation.
 * Note: This file belongs to user/application code scope.
 */
#include "stm32f10x.h"
#include "adc.h"
void AD_Init(void)
{
	//给ADC和GPIO口使能
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_ADC1,ENABLE);
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA,ENABLE);
	RCC_ADCCLKConfig(RCC_PCLK2_Div6);
    
	GPIO_InitTypeDef GPIO_InitStruct;
	GPIO_InitStruct.GPIO_Mode = GPIO_Mode_AIN; //在AIN模式下GPIO口是无效的，因此是ADC的专属模式
	GPIO_InitStruct.GPIO_Pin = GPIO_Pin_0|GPIO_Pin_1;	
	GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
	
	GPIO_Init(GPIOA,&GPIO_InitStruct);
	
	//给序列的每个位置填写对应的通道
    ADC_RegularChannelConfig(ADC1,ADC_Channel_0,1,ADC_SampleTime_55Cycles5);
    ADC_InitTypeDef ADC_InitStruect;
	ADC_InitStruect.ADC_ContinuousConvMode =DISABLE;     //单次转换还是连续
	ADC_InitStruect.ADC_DataAlign = ADC_DataAlign_Right;  //右对齐
	ADC_InitStruect.ADC_ExternalTrigConv = ADC_ExternalTrigConv_None  ;   //软件触发，不使用外部触发启动ADC转换，触发控制的触发源
	ADC_InitStruect.ADC_Mode = ADC_Mode_Independent;//独立模式   
	ADC_InitStruect.ADC_NbrOfChannel = 1;     //通道数目
	ADC_InitStruect.ADC_ScanConvMode = DISABLE;  //扫描还是非扫描
	
	ADC_Init(ADC1,&ADC_InitStruect);
	ADC_Cmd(ADC1,ENABLE);
	
	//对ADC进行校准 复位校准
    ADC_ResetCalibration(ADC1);  //
    while(ADC_GetResetCalibrationStatus(ADC1) == SET);
	//启动校准
    ADC_StartCalibration(ADC1);
    //获取校准状态 ---是否校准完成
	while(ADC_GetCalibrationStatus(ADC1) == SET);
}
uint16_t AD_GetValue(uint8_t ADC_Channel)
{
	//给序列的每个位置填写对应的通道
   ADC_RegularChannelConfig(ADC1,ADC_Channel,1,ADC_SampleTime_55Cycles5);
	//软件触发
	ADC_SoftwareStartConvCmd(ADC1,ENABLE);
	//获取标志位状态  ，在转换后获取             ==0 表示转换未完成
	while(ADC_GetFlagStatus(ADC1,ADC_FLAG_EOC)  == RESET);
	//获取ADC转换值 ，就是读取DR数据寄存器的值
	return ADC_GetConversionValue(ADC1);  //获取已经完成转换的AD值
}
