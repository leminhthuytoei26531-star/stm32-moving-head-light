/**
 * Project Annotation:
 * File: App/key/KEY.h
 * Role: Key event interface definitions.
 * Note: This file belongs to user/application code scope.
 */
#ifndef __KEY_H
#define __KEY_H

#include "stm32f10x.h"

void KEY_Init(void);
uint8_t KEY_GetEvent(void);
uint8_t KEY_GETNUM(void);

#endif
