/**
 * Project Annotation:
 * File: App/adc/adc.h
 * Role: ADC module public interface.
 * Note: This file belongs to user/application code scope.
 */
#ifndef __ADC_H
#define __ADC_H


#ifdef __GNUC__
#define PUTCHAR_PROTOTYPE int __io_putchar(int ch)
#else
#define PUTCHAR_PROTOTYPE int fputc(int ch, FILE *f)
#endif 

#define TEMP_SETVAL  300	//ʵ���¶�30��, Ϊ�˷������С��, ������ 10 ��


void AD_Init(void);
uint16_t AD_GetValue(uint8_t ADC_Channel);

#endif
