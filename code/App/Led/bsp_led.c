/**
 * Project Annotation:
 * File: App/Led/bsp_led.c
 * Role: Status LED and buzzer control implementation.
 * Note: This file belongs to user/application code scope.
 */
/**
  ******************************************************************************
  * @file    bsp_led.c
  * @author  fire
  * @version V1.0
  * @date    2013-xx-xx
  * @brief   ledӦ�ú����ӿ�
  ******************************************************************************
  * @attention
  *
  * ʵ��ƽ̨:���� F103-ָ���� STM32 ������ 
  * ��̳    :http://www.firebbs.cn
  * �Ա�    :https://fire-stm32.taobao.com
  *
  ******************************************************************************
  */
  
#include "bsp_led.h" 

void Delay_Alarm(int num)
{
	while(num--) ;
}

 /**
  * @brief  ��ʼ������LED��IO
  * @param  ��
  * @retval ��
  */
void LED_GPIO_Config(void)
{		
	/*����һ��GPIO_InitTypeDef���͵Ľṹ��*/
	GPIO_InitTypeDef GPIO_InitStructure;

	/*����LED��ص�GPIO����ʱ��*/
	RCC_APB2PeriphClockCmd( LED1_GPIO_CLK | LED2_GPIO_CLK | LED3_GPIO_CLK, ENABLE);
	/*ѡ��Ҫ���Ƶ�GPIO����*/
	GPIO_InitStructure.GPIO_Pin = LED1_GPIO_PIN | LED2_GPIO_PIN | LED3_GPIO_PIN;	
	/*��������ģʽΪͨ���������*/
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;   
	/*������������Ϊ50MHz */   
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz; 
	/*���ÿ⺯������ʼ��GPIO*/
	GPIO_Init(LED1_GPIO_PORT, &GPIO_InitStructure);	
	GPIO_Init(LED2_GPIO_PORT, &GPIO_InitStructure);
	GPIO_Init(LED3_GPIO_PORT, &GPIO_InitStructure);

	/* �ر�����led��	*/
	GPIO_SetBits(LED1_GPIO_PORT, LED1_GPIO_PIN);
	GPIO_SetBits(LED2_GPIO_PORT, LED2_GPIO_PIN);	 
	GPIO_SetBits(LED3_GPIO_PORT, LED3_GPIO_PIN);
}

//BEEP IO��ʼ��
void beep_init(void)
{
	GPIO_InitTypeDef  gp_init;

	RCC_APB2PeriphClockCmd(BEEP_GPIO_CLK_ALLENABLE, ENABLE);	 //ʹ��PA�˿�ʱ��

	gp_init.GPIO_Pin 	= BEEP_CON_IO;				 //LED0-->PA15 �˿�����
	gp_init.GPIO_Mode 	= GPIO_Mode_Out_PP; 		 //�������
	gp_init.GPIO_Speed 	= GPIO_Speed_50MHz;		 //IO���ٶ�Ϊ50MHz
	GPIO_Init(BEEP_GPIO_PORT, &gp_init);

	GPIO_SetBits(BEEP_GPIO_PORT, BEEP_CON_IO);	
}

//ALARM LED IO��ʼ��
void Alarm_Led_init(void)
{
	GPIO_InitTypeDef  gp_init;

	RCC_APB2PeriphClockCmd(LED_ALARM_CLK_ALLENABLE, ENABLE);	 //ʹ��PA�˿�ʱ��

	gp_init.GPIO_Pin 	= LED_ALARM_IO;				 //LED0-->PA15 �˿�����
	gp_init.GPIO_Mode 	= GPIO_Mode_Out_PP; 		 //�������
	gp_init.GPIO_Speed 	= GPIO_Speed_50MHz;		 //IO���ٶ�Ϊ50MHz
	GPIO_Init(LED_ALARM_PORT, &gp_init);

	GPIO_SetBits(LED_ALARM_PORT, LED_ALARM_IO);	
}

//-------------------------------------------------------------------------------------------------------
//	�� �� ��: bsp_beepon
//	����˵��: �򿪷�����
//	��    ��: ��
//	�� �� ֵ: ��
//-------------------------------------------------------------------------------------------------------
void bsp_beepon(void)
{	
	GPIO_ResetBits(BEEP_GPIO_PORT, BEEP_CON_IO); 
    Delay_Alarm(50000);
    Delay_Alarm(50000);
    GPIO_SetBits(BEEP_GPIO_PORT, BEEP_CON_IO); 
    Delay_Alarm(50000);
    Delay_Alarm(50000);
}

//-------------------------------------------------------------------------------------------------------
//	�� �� ��: bsp_beepoff
//	����˵��: �رշ�����
//	��    ��:  
//	�� �� ֵ: ��
//-------------------------------------------------------------------------------------------------------
void bsp_beepoff(void)
{	
	GPIO_SetBits(BEEP_GPIO_PORT, BEEP_CON_IO);
}

//-------------------------------------------------------------------------------------------------------
//	�� �� ��: Alarm_LedOn
//	����˵��: ����ָ����LEDָʾ��,���������
//	��    ��:  
//	�� �� ֵ: ��
//-------------------------------------------------------------------------------------------------------
void Alarm_LedOn(void)
{	
	GPIO_ResetBits(LED_ALARM_PORT, LED_ALARM_IO);
}

//-------------------------------------------------------------------------------------------------------
//	�� �� ��: Alarm_LedOff
//	����˵��: �ر�ָ����LEDָʾ��
//	��    ��:  
//	�� �� ֵ: ��
//-------------------------------------------------------------------------------------------------------
void Alarm_LedOff(void)
{	
	GPIO_SetBits(LED_ALARM_PORT, LED_ALARM_IO);
}
