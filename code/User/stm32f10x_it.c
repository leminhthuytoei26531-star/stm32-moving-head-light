#include "stm32f10x_it.h"

#define STEPPER_TOTAL_STEPS_PER_REV    4096
#define STEPPER_TIM_PRESCALER           7200U   
#define STEPPER_SPEED_CAL_PERMILLE      1000U
#define STEPPER_H_MAX_ANGLE10           1800
#define STEPPER_V_MAX_ANGLE10            900
#define STEPPER_H_MAX_STEP              ((STEPPER_TOTAL_STEPS_PER_REV * STEPPER_H_MAX_ANGLE10 + 1800) / 3600)
#define STEPPER_V_MAX_STEP              ((STEPPER_TOTAL_STEPS_PER_REV * STEPPER_V_MAX_ANGLE10 + 1800) / 3600)

#define MOTOR_H                          0
#define MOTOR_V                          1

static const uint8_t Stepper_Sequence[8][4] =
{
  {1, 0, 0, 0},
  {1, 1, 0, 0},
  {0, 1, 0, 0},
  {0, 1, 1, 0},
  {0, 0, 1, 0},
  {0, 0, 1, 1},
  {0, 0, 0, 1},
  {1, 0, 0, 1}
};

static const uint16_t Motor1Pins[4] = {GPIO_Pin_1, GPIO_Pin_2, GPIO_Pin_3, GPIO_Pin_4};
static const uint16_t Motor2Pins[4] = {GPIO_Pin_5, GPIO_Pin_6, GPIO_Pin_7, GPIO_Pin_11};
static const int32_t MotorStepLimit[2] = {STEPPER_H_MAX_STEP, STEPPER_V_MAX_STEP};
static const uint16_t MotorAngleLimit10[2] = {STEPPER_H_MAX_ANGLE10, STEPPER_V_MAX_ANGLE10};

static volatile int32_t MotorStepCount[2] = {0, 0};
static volatile uint8_t MotorStepIndex[2] = {0, 0};
static volatile int32_t MotorTargetStep[2] = {0, 0};
static volatile int8_t MotorDirection[2] = {1, 1};
static volatile uint8_t MotorMoveEnable[2] = {0, 0};
static volatile uint16_t MotorSpeed10[2] = {0, 0};
static volatile uint32_t SystemMsTick = 0;
static volatile uint32_t StepperTimBaseHz = 10000;

void TimingDelay_Decrement(void);

static uint32_t Stepper_GetTimerInputClockHz(void)
{
  RCC_ClocksTypeDef clocks;

  RCC_GetClocksFreq(&clocks);
  if ((RCC->CFGR & RCC_CFGR_PPRE1) == RCC_CFGR_PPRE1_DIV1)
  {
    return clocks.PCLK1_Frequency;
  }

  return clocks.PCLK1_Frequency * 2U;
}

static void Stepper_UpdateTimerBaseHz(void)
{
  uint32_t timClk = Stepper_GetTimerInputClockHz();

  StepperTimBaseHz = (timClk + (STEPPER_TIM_PRESCALER / 2U)) / STEPPER_TIM_PRESCALER;
  if (StepperTimBaseHz == 0)
  {
    StepperTimBaseHz = 1;
  }
}

static TIM_TypeDef *Stepper_GetTimByIndex(uint8_t motorIndex)
{
  return (motorIndex == MOTOR_H) ? TIM2 : TIM3;
}

static int32_t Stepper_ClampStepByIndex(uint8_t motorIndex, int32_t step)
{
  if (step < 0)
  {
    return 0;
  }
  if (step > MotorStepLimit[motorIndex])
  {
    return MotorStepLimit[motorIndex];
  }
  return step;
}

static uint16_t Stepper_Speed10ToArr(uint8_t motorIndex, uint16_t speed10)
{
  uint32_t stepPerSec;
  uint32_t arr;

  if (speed10 == 0)
  {
    speed10 = 1;
  }

  stepPerSec = ((uint32_t)speed10 * (uint32_t)MotorStepLimit[motorIndex] + (uint32_t)MotorAngleLimit10[motorIndex] / 2U) /
               (uint32_t)MotorAngleLimit10[motorIndex];
  stepPerSec = (stepPerSec * STEPPER_SPEED_CAL_PERMILLE + 500U) / 1000U;
  if (stepPerSec == 0)
  {
    stepPerSec = 1;
  }

  arr = (StepperTimBaseHz + stepPerSec / 2U) / stepPerSec;
  if (arr == 0)
  {
    arr = 1;
  }
  arr -= 1;

  if (arr > 65535)
  {
    arr = 65535;
  }

  return (uint16_t)arr;
}

static void Stepper_ApplySpeedByIndex(uint8_t motorIndex, uint16_t speed10)
{
  uint16_t arr = Stepper_Speed10ToArr(motorIndex, speed10);
  TIM_TypeDef *tim = Stepper_GetTimByIndex(motorIndex);

  TIM_SetAutoreload(tim, arr);
  TIM_SetCounter(tim, 0);
}

static int32_t Stepper_Angle10ToStepByIndex(uint8_t motorIndex, int32_t angle10)
{
  int32_t angleLimit = (int32_t)MotorAngleLimit10[motorIndex];

  if (angle10 < 0)
  {
    angle10 = 0;
  }
  if (angle10 > angleLimit)
  {
    angle10 = angleLimit;
  }

  return (angle10 * MotorStepLimit[motorIndex] + angleLimit / 2) / angleLimit;
}

static int32_t Stepper_StepToAngle10ByIndex(uint8_t motorIndex, int32_t step)
{
  if (step < 0)
  {
    step = 0;
  }
  if (step > MotorStepLimit[motorIndex])
  {
    step = MotorStepLimit[motorIndex];
  }

  return (step * (int32_t)MotorAngleLimit10[motorIndex] + MotorStepLimit[motorIndex] / 2) / MotorStepLimit[motorIndex];
}

static void Stepper_WriteState(const uint16_t *pins, uint8_t stepIndex)
{
  uint16_t setMask = 0;
  uint16_t resetMask = 0;
  uint8_t i;

  for (i = 0; i < 4; i++)
  {
    if (Stepper_Sequence[stepIndex][i])
    {
      setMask |= pins[i];
    }
    else
    {
      resetMask |= pins[i];
    }
  }

  GPIO_SetBits(GPIOA, setMask);
  GPIO_ResetBits(GPIOA, resetMask);
}

static void Stepper_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStructure;

  RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
  GPIO_InitStructure.GPIO_Pin = GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3 | GPIO_Pin_4 |
                 GPIO_Pin_5 | GPIO_Pin_6 | GPIO_Pin_7 | GPIO_Pin_11;
  GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
  GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
  GPIO_Init(GPIOA, &GPIO_InitStructure);

  GPIO_ResetBits(GPIOA, GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3 | GPIO_Pin_4 |
               GPIO_Pin_5 | GPIO_Pin_6 | GPIO_Pin_7 | GPIO_Pin_11);
}

static void Stepper_TIM2_Init(void)
{
  TIM_TimeBaseInitTypeDef TIM_TimeBaseStructure;
  NVIC_InitTypeDef NVIC_InitStructure;

  RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE);
  TIM_TimeBaseStructure.TIM_Prescaler = STEPPER_TIM_PRESCALER - 1;
  TIM_TimeBaseStructure.TIM_Period = 80 - 1;
  TIM_TimeBaseStructure.TIM_ClockDivision = TIM_CKD_DIV1;
  TIM_TimeBaseStructure.TIM_CounterMode = TIM_CounterMode_Up;
  TIM_TimeBaseInit(TIM2, &TIM_TimeBaseStructure);
  TIM_ClearITPendingBit(TIM2, TIM_IT_Update);
  TIM_ITConfig(TIM2, TIM_IT_Update, ENABLE);

  NVIC_InitStructure.NVIC_IRQChannel = TIM2_IRQn;
  NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
  NVIC_InitStructure.NVIC_IRQChannelSubPriority = 0;
  NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
  NVIC_Init(&NVIC_InitStructure);

  TIM_Cmd(TIM2, ENABLE);
}

static void Stepper_TIM3_Init(void)
{
  TIM_TimeBaseInitTypeDef TIM_TimeBaseStructure;
  NVIC_InitTypeDef NVIC_InitStructure;

  RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM3, ENABLE);
  TIM_TimeBaseStructure.TIM_Prescaler = STEPPER_TIM_PRESCALER - 1;
  TIM_TimeBaseStructure.TIM_Period = 80 - 1;
  TIM_TimeBaseStructure.TIM_ClockDivision = TIM_CKD_DIV1;
  TIM_TimeBaseStructure.TIM_CounterMode = TIM_CounterMode_Up;
  TIM_TimeBaseInit(TIM3, &TIM_TimeBaseStructure);
  TIM_ClearITPendingBit(TIM3, TIM_IT_Update);
  TIM_ITConfig(TIM3, TIM_IT_Update, ENABLE);

  NVIC_InitStructure.NVIC_IRQChannel = TIM3_IRQn;
  NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
  NVIC_InitStructure.NVIC_IRQChannelSubPriority = 1;
  NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
  NVIC_Init(&NVIC_InitStructure);

  TIM_Cmd(TIM3, ENABLE);
}

static void Stepper_StartOrStopTimerByIndex(uint8_t motorIndex, uint8_t enable)
{
  TIM_Cmd(Stepper_GetTimByIndex(motorIndex), enable ? ENABLE : DISABLE);
}

static void Stepper_MoveToStepByIndex(uint8_t motorIndex, int32_t targetStep, uint16_t speed10)
{
  targetStep = Stepper_ClampStepByIndex(motorIndex, targetStep);

  __disable_irq();
  MotorTargetStep[motorIndex] = targetStep;

  if (MotorStepCount[motorIndex] < targetStep)
  {
    MotorDirection[motorIndex] = 1;
    MotorMoveEnable[motorIndex] = 1;
  }
  else if (MotorStepCount[motorIndex] > targetStep)
  {
    MotorDirection[motorIndex] = -1;
    MotorMoveEnable[motorIndex] = 1;
  }
  else
  {
    MotorMoveEnable[motorIndex] = 0;
  }

  if (MotorMoveEnable[motorIndex])
  {
    MotorSpeed10[motorIndex] = speed10;
    Stepper_ApplySpeedByIndex(motorIndex, speed10);
    Stepper_StartOrStopTimerByIndex(motorIndex, 1);
  }
  else
  {
    MotorSpeed10[motorIndex] = 0;
    Stepper_StartOrStopTimerByIndex(motorIndex, 0);
  }
  __enable_irq();
}

void Stepper_DualMotor_Init(void)
{
  NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
  Stepper_UpdateTimerBaseHz();

  MotorStepCount[MOTOR_H] = 0;
  MotorStepCount[MOTOR_V] = 0;
  MotorStepIndex[MOTOR_H] = 0;
  MotorStepIndex[MOTOR_V] = 0;
  MotorTargetStep[MOTOR_H] = 0;
  MotorTargetStep[MOTOR_V] = 0;
  MotorDirection[MOTOR_H] = 1;
  MotorDirection[MOTOR_V] = 1;
  MotorMoveEnable[MOTOR_H] = 0;
  MotorMoveEnable[MOTOR_V] = 0;
  MotorSpeed10[MOTOR_H] = 0;
  MotorSpeed10[MOTOR_V] = 0;

  Stepper_GPIO_Init();
  Stepper_WriteState(Motor1Pins, MotorStepIndex[MOTOR_H]);
  Stepper_WriteState(Motor2Pins, MotorStepIndex[MOTOR_V]);
  Stepper_TIM2_Init();
  Stepper_TIM3_Init();
}

void Stepper_MoveToAngle10(uint8_t motorId, uint16_t angle10, uint16_t speed10)
{
  uint8_t motorIndex;
  int32_t targetStep;

  if ((motorId != 1) && (motorId != 2))
  {
    return;
  }

  motorIndex = motorId - 1;
  targetStep = Stepper_Angle10ToStepByIndex(motorIndex, (int32_t)angle10);
  Stepper_MoveToStepByIndex(motorIndex, targetStep, speed10);
}

void Stepper_StopAll(void)
{
  __disable_irq();
  MotorMoveEnable[MOTOR_H] = 0;
  MotorMoveEnable[MOTOR_V] = 0;
  MotorSpeed10[MOTOR_H] = 0;
  MotorSpeed10[MOTOR_V] = 0;
  Stepper_StartOrStopTimerByIndex(MOTOR_H, 0);
  Stepper_StartOrStopTimerByIndex(MOTOR_V, 0);
  __enable_irq();
}

uint8_t Stepper_IsMotorBusy(uint8_t motorId)
{
  if ((motorId != 1) && (motorId != 2))
  {
    return 0;
  }

  return MotorMoveEnable[motorId - 1];
}

int32_t Stepper_GetMotor1Angle10(void)
{
  return Stepper_StepToAngle10ByIndex(MOTOR_H, MotorStepCount[MOTOR_H]);
}

int32_t Stepper_GetMotor2Angle10(void)
{
  return Stepper_StepToAngle10ByIndex(MOTOR_V, MotorStepCount[MOTOR_V]);
}

uint16_t Stepper_GetMotor1Speed10(void)
{
  return MotorMoveEnable[MOTOR_H] ? MotorSpeed10[MOTOR_H] : 0;
}

uint16_t Stepper_GetMotor2Speed10(void)
{
  return MotorMoveEnable[MOTOR_V] ? MotorSpeed10[MOTOR_V] : 0;
}

uint32_t Stepper_GetMsTick(void)
{
  return SystemMsTick;
}

static void Stepper_MotorStepByIndex(uint8_t motorIndex)
{
  if (!MotorMoveEnable[motorIndex])
  {
    return;
  }

  if (MotorDirection[motorIndex] > 0)
  {
    if (MotorStepCount[motorIndex] < MotorTargetStep[motorIndex])
    {
      MotorStepIndex[motorIndex] = (MotorStepIndex[motorIndex] + 1) & 0x07;
      MotorStepCount[motorIndex]++;
    }
  }
  else
  {
    if (MotorStepCount[motorIndex] > MotorTargetStep[motorIndex])
    {
      MotorStepIndex[motorIndex] = (MotorStepIndex[motorIndex] + 7) & 0x07;
      MotorStepCount[motorIndex]--;
    }
  }

  if (motorIndex == MOTOR_H)
  {
    Stepper_WriteState(Motor1Pins, MotorStepIndex[motorIndex]);
  }
  else
  {
    Stepper_WriteState(Motor2Pins, MotorStepIndex[motorIndex]);
  }

  if (MotorStepCount[motorIndex] == MotorTargetStep[motorIndex])
  {
    MotorMoveEnable[motorIndex] = 0;
    MotorSpeed10[motorIndex] = 0;
    Stepper_StartOrStopTimerByIndex(motorIndex, 0);
  }
}

/** @addtogroup STM32F10x_StdPeriph_Template
  * @{
  */

/* Private typedef -----------------------------------------------------------*/
/* Private define ------------------------------------------------------------*/
/* Private macro -------------------------------------------------------------*/
/* Private variables ---------------------------------------------------------*/
/* Private function prototypes -----------------------------------------------*/
/* Private functions ---------------------------------------------------------*/

/******************************************************************************/
/*            Cortex-M3 Processor Exceptions Handlers                         */
/******************************************************************************/

/**
  * @brief  This function handles NMI exception.
  * @param  None
  * @retval None
  */
void NMI_Handler(void)
{
}

/**
  * @brief  This function handles Hard Fault exception.
  * @param  None
  * @retval None
  */
void HardFault_Handler(void)
{
  /* Go to infinite loop when Hard Fault exception occurs */
  while (1)
  {
  }
}

/**
  * @brief  This function handles Memory Manage exception.
  * @param  None
  * @retval None
  */
void MemManage_Handler(void)
{
  /* Go to infinite loop when Memory Manage exception occurs */
  while (1)
  {
  }
}

/**
  * @brief  This function handles Bus Fault exception.
  * @param  None
  * @retval None
  */
void BusFault_Handler(void)
{
  /* Go to infinite loop when Bus Fault exception occurs */
  while (1)
  {
  }
}

/**
  * @brief  This function handles Usage Fault exception.
  * @param  None
  * @retval None
  */
void UsageFault_Handler(void)
{
  /* Go to infinite loop when Usage Fault exception occurs */
  while (1)
  {
  }
}

/**
  * @brief  This function handles SVCall exception.
  * @param  None
  * @retval None
  */
void SVC_Handler(void)
{
}

/**
  * @brief  This function handles Debug Monitor exception.
  * @param  None
  * @retval None
  */
void DebugMon_Handler(void)
{
}

/**
  * @brief  This function handles PendSVC exception.
  * @param  None
  * @retval None
  */
void PendSV_Handler(void)
{
}

/**
  * @brief  This function handles SysTick Handler.
  * @param  None
  * @retval None
  */
void SysTick_Handler(void)
{
  static uint8_t tick10us = 0;

  TimingDelay_Decrement();
  tick10us++;
  if (tick10us >= 100)
  {
    tick10us = 0;
    SystemMsTick++;
  }
}

/******************************************************************************/
/*                 STM32F10x Peripherals Interrupt Handlers                   */
/*  Add here the Interrupt Handler for the used peripheral(s) (PPP), for the  */
/*  available peripheral interrupt handler's name please refer to the startup */
/*  file (startup_stm32f10x_xx.s).                                            */
/******************************************************************************/

/**
  * @brief  This function handles PPP interrupt request.
  * @param  None
  * @retval None
  */
/*void PPP_IRQHandler(void)
{
}*/

void TIM2_IRQHandler(void)
{
  if (TIM_GetITStatus(TIM2, TIM_IT_Update) != RESET)
  {
    TIM_ClearITPendingBit(TIM2, TIM_IT_Update);
    Stepper_MotorStepByIndex(MOTOR_H);
  }
}

void TIM3_IRQHandler(void)
{
  if (TIM_GetITStatus(TIM3, TIM_IT_Update) != RESET)
  {
    TIM_ClearITPendingBit(TIM3, TIM_IT_Update);
    Stepper_MotorStepByIndex(MOTOR_V);
  }
}

/**
  * @}
  */ 


/******************* (C) COPYRIGHT 2011 STMicroelectronics *****END OF FILE****/
