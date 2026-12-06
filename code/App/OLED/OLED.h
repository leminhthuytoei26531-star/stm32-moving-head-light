/**
 * Project Annotation:
 * File: App/OLED/OLED.h
 * Role: OLED drawing API declarations.
 * Note: This file belongs to user/application code scope.
 */
#ifndef __OLED_H
#define __OLED_H

void OLED_Init(void);
void OLED_Clear(void);
void OLED_ShowChar(uint8_t Line, uint8_t Column, char Char);
void OLED_ShowString(uint8_t Line, uint8_t Column, char *String);
void OLED_ShowNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length);
void OLED_ShowSignedNum(uint8_t Line, uint8_t Column, int32_t Number, uint8_t Length);
void OLED_ShowHexNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length);
void OLED_ShowBinNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length);
/* Font使用16x16行列式(C51格式)字模，函数内部自动转换为SSD1306页格式 */
void OLED_ShowChinese16x16(uint8_t Line, uint8_t Column, const uint8_t *Font);

#endif
