/**
 * Project Annotation:
 * File: App/Tim2/TIM2.h
 * Role: Legacy timer helper interface.
 * Note: This file belongs to user/application code scope.
 */
#ifndef TIME_TEST_H
#define TIME_TEST_H

#include "stm32f10x.h"
 
//#define START_TIME  time=0;RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2 , ENABLE);TIM_Cmd(TIM2, ENABLE)
//#define STOP_TIME  TIM_Cmd(TIM2, DISABLE);RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2 , DISABLE)

void TIM2_NVIC_Configuration(void);
void TIM2_Configuration(void);
void TIM3_Configuration(void);
void TIM4_Configuration(void);

void Stepper_DualMotor_Init(void);
int32_t Stepper_GetMotor1Angle10(void);
int32_t Stepper_GetMotor2Angle10(void);
void Stepper_TIM2_IRQHandler(void);
void Stepper_TIM3_IRQHandler(void);

void pwm_init_timer1(uint16_t tim_psc, uint16_t tim_arr);
void pwm_set_duty(uint16_t duty_val1, uint16_t duty_val2);
void Timer1Init(void);

#endif	/* TIME_TEST_H */
