#include "stm32f10x.h"
#include "bsp_SysTick.h"
#include "sys.h"
#include "bsp_usart.h"
#include "bsp_led.h"
#include "OLED.h"
#include "key.h"
#include "stm32f10x_it.h"

/* 电机编号：与 Stepper_* 接口约定一致（1=水平，2=垂直） */
#define MOTOR_ID_HORIZONTAL 1
#define MOTOR_ID_VERTICAL   2

/* 系统工作模式 */
typedef enum
{
	MODE_STANDBY = 0, /* 待机模式 */
	MODE_MEETING,     /* 会议模式 */
	MODE_SHOW,        /* 演出模式 */
	MODE_TRAINING     /* 培训模式 */
} SystemMode;

/* 系统运行状态 */
typedef enum
{
	RUN_STOPPED = 0, /* 停止运行 */
	RUN_RUNNING      /* 正在运行 */
} RunState;

/* 会议模式分阶段状态机（含 30°/60° 停留） */
typedef enum
{
	MEETING_FWD_TO_30 = 0, /* 前进到 30° */
	MEETING_FWD_DWELL_30,  /* 在 30° 停留 */
	MEETING_FWD_TO_60,     /* 前进到 60° */
	MEETING_FWD_DWELL_60,  /* 在 60° 停留 */
	MEETING_FWD_TO_90,     /* 前进到 90° */
	MEETING_REV_TO_60,     /* 回程到 60° */
	MEETING_REV_DWELL_60,  /* 回程在 60° 停留 */
	MEETING_REV_TO_30,     /* 回程到 30° */
	MEETING_REV_DWELL_30,  /* 回程在 30° 停留 */
	MEETING_REV_TO_00      /* 回程到 0° */
} MeetingPhase;

/* 演出模式分阶段状态机（高速一循环 + 中速一循环） */
typedef enum
{
	SHOW_FAST_TO_MIN = 0, /* 高速循环起点（0°） */
	SHOW_FAST_TO_MAX,     /* 高速到 90° */
	SHOW_FAST_BACK_TO_MIN,/* 高速回到 0° */
	SHOW_MED_TO_MAX,      /* 中速到 90° */
	SHOW_MED_BACK_TO_MIN  /* 中速回到 0° */
} ShowPhase;

/* 培训模式分阶段状态机 */
typedef enum
{
	TRAIN_TO_MAX = 0, /* 运动到上限 */
	TRAIN_TO_MIN      /* 运动到下限 */
} TrainPhase;

/*
 * 16x16 中文字模（标准行列式/C51格式，已与 OLED 驱动转换逻辑匹配）
 * 用途：状态栏中文显示（模式名、运行状态、水平/垂直/速度标签）。
 */
static const uint8_t HZ_DAI[32]   = {0x02,0x10,0x04,0x10,0x08,0xFF,0x12,0x10,0x02,0x10,0x05,0xFF,0x0C,0x04,0x14,0x04,0x25,0xFF,0x04,0x04,0x04,0x84,0x04,0x44,0x04,0x44,0x04,0x14,0x04,0x08,0x00,0x00};
static const uint8_t HZ_JI[32]    = {0x04,0x7C,0x04,0x44,0x04,0x44,0x3F,0x44,0x04,0x44,0x0C,0x44,0x0E,0x44,0x15,0x44,0x15,0x44,0x24,0x44,0x04,0x44,0x04,0x44,0x04,0x84,0x04,0x83,0x05,0x00,0x00,0x00};
static const uint8_t HZ_HUI[32]   = {0x00,0x40,0x00,0xA0,0x01,0x10,0x02,0x08,0x0C,0x06,0x33,0xF9,0x00,0x00,0x00,0x00,0x1F,0xFF,0x00,0x80,0x01,0x00,0x02,0x08,0x04,0x04,0x0F,0xFE,0x04,0x02,0x00,0x00};
static const uint8_t HZ_YI[32]    = {0x08,0x12,0x04,0x92,0x04,0x82,0x00,0x82,0x00,0x44,0x3C,0x44,0x04,0x44,0x04,0x28,0x04,0x28,0x04,0x10,0x05,0x10,0x06,0x28,0x04,0x44,0x00,0x82,0x03,0x01,0x00,0x00};
static const uint8_t HZ_YAN[32]   = {0x08,0x10,0x05,0xFF,0x05,0x01,0x20,0x00,0x10,0xFE,0x10,0x10,0x04,0xFE,0x04,0x92,0x08,0xFE,0x38,0x92,0x08,0xFE,0x08,0x00,0x08,0x44,0x08,0x82,0x01,0x01,0x00,0x00};
static const uint8_t HZ_CHU[32]   = {0x00,0x40,0x08,0x42,0x08,0x42,0x08,0x42,0x08,0x42,0x0F,0xFE,0x00,0x42,0x00,0x40,0x00,0x40,0x10,0x41,0x10,0x41,0x10,0x41,0x10,0x41,0x1F,0xFF,0x00,0x01,0x00,0x00};
static const uint8_t HZ_PEI[32]   = {0x04,0x08,0x04,0x7F,0x04,0x00,0x04,0x42,0x3F,0x24,0x04,0x00,0x04,0xFF,0x04,0x00,0x04,0x00,0x04,0x7F,0x07,0x41,0x38,0x41,0x10,0x41,0x00,0x7F,0x00,0x41,0x00,0x00};
static const uint8_t HZ_XUN[32]   = {0x08,0x49,0x04,0x49,0x04,0x49,0x00,0x49,0x00,0x49,0x3C,0x49,0x04,0x49,0x04,0x49,0x04,0x49,0x04,0x49,0x05,0x49,0x06,0x49,0x04,0x89,0x00,0x81,0x01,0x01,0x00,0x00};
static const uint8_t HZ_YUN[32]   = {0x08,0xFE,0x04,0x00,0x04,0x00,0x00,0x00,0x01,0xFF,0x3C,0x10,0x04,0x20,0x04,0x44,0x04,0x82,0x05,0xFF,0x04,0x81,0x04,0x00,0x0A,0x00,0x11,0xFF,0x00,0x00,0x00,0x00};
static const uint8_t HZ_XING[32]  = {0x02,0x7F,0x04,0x00,0x08,0x00,0x12,0x00,0x02,0x00,0x04,0xFF,0x0C,0x08,0x14,0x08,0x24,0x08,0x04,0x08,0x04,0x08,0x04,0x08,0x04,0x08,0x04,0x28,0x04,0x10,0x00,0x00};
static const uint8_t HZ_TING[32]  = {0x04,0x10,0x05,0xFF,0x08,0x00,0x08,0xFE,0x18,0x82,0x18,0xFE,0x28,0x00,0x0B,0xFF,0x0A,0x00,0x08,0xFE,0x08,0x10,0x08,0x10,0x08,0x10,0x08,0x50,0x08,0x20,0x00,0x00};
static const uint8_t HZ_ZHI[32]   = {0x00,0x40,0x00,0x40,0x00,0x40,0x04,0x40,0x04,0x40,0x04,0x7E,0x04,0x40,0x04,0x40,0x04,0x40,0x04,0x40,0x04,0x40,0x04,0x40,0x04,0x40,0x3F,0xFF,0x00,0x00,0x00,0x00};
static const uint8_t HZ_SHUI[32]  = {0x00,0x40,0x00,0x40,0x00,0x42,0x00,0x42,0x1F,0x64,0x01,0x68,0x02,0x50,0x02,0x50,0x04,0x48,0x04,0x44,0x08,0x42,0x10,0x41,0x20,0x40,0x01,0x40,0x00,0x80,0x00,0x00};
static const uint8_t HZ_PING[32]  = {0x1F,0xFF,0x00,0x40,0x00,0x40,0x04,0x44,0x02,0x44,0x02,0x48,0x00,0x40,0x3F,0xFF,0x00,0x40,0x00,0x40,0x00,0x40,0x00,0x40,0x00,0x40,0x00,0x40,0x00,0x40,0x00,0x00};
static const uint8_t HZ_CHUI[32]  = {0x00,0x3E,0x0F,0xC0,0x00,0x40,0x00,0x40,0x1F,0xFF,0x02,0x48,0x02,0x48,0x3F,0xFF,0x02,0x48,0x02,0x48,0x1F,0xFF,0x00,0x40,0x00,0x40,0x0F,0xFE,0x00,0x00,0x00,0x00};
static const uint8_t HZ_ZHI_AXIS[32] = {0x00,0x40,0x1F,0xFF,0x00,0x40,0x07,0xFC,0x04,0x04,0x04,0x04,0x07,0xFC,0x04,0x04,0x07,0xFC,0x04,0x04,0x07,0xFC,0x04,0x04,0x04,0x04,0x3F,0xFF,0x00,0x00,0x00,0x00};
static const uint8_t HZ_SU[32]    = {0x08,0x10,0x05,0xFF,0x04,0x10,0x00,0xFE,0x00,0x92,0x3C,0x92,0x04,0xFE,0x04,0x38,0x04,0x54,0x04,0x92,0x05,0x11,0x04,0x10,0x0A,0x00,0x11,0xFF,0x00,0x00,0x00,0x00};

/* 当前系统模式、运行状态以及全局速度比例（50%~200%）。 */
static SystemMode gMode = MODE_STANDBY;
static RunState gRunState = RUN_STOPPED;
static uint16_t gSpeedScale = 100;

/* 各模式内部子状态。 */
static MeetingPhase gMeetingPhase = MEETING_FWD_TO_30;
static ShowPhase gShowPhase = SHOW_FAST_TO_MIN;
static TrainPhase gTrainPhase = TRAIN_TO_MAX;
/* 用于“停留阶段”的到期时间戳（毫秒）。 */
static uint32_t gHoldDeadlineMs = 0;

/* 当前一次运动命令的目标角度与基准速度（不含比例缩放）。 */
static uint16_t gTargetHAngle10 = 0;
static uint16_t gTargetVAngle10 = 0;
static uint16_t gBaseHSpeed10 = 0;
static uint16_t gBaseVSpeed10 = 0;

/* UI 缓存：用于“变化驱动刷新”，避免无变化时重绘。 */
static uint8_t gUiInitialized = 0;
static SystemMode gUiLastMode = (SystemMode)0xFF;
static RunState gUiLastRunState = (RunState)0xFF;
static uint16_t gUiLastHAngle10 = 0xFFFF;
static uint16_t gUiLastVAngle10 = 0xFFFF;
static uint16_t gUiLastHSpeed10 = 0xFFFF;
static uint16_t gUiLastVSpeed10 = 0xFFFF;

/**
 * @brief 判断两轴是否均已停止（即无进行中的插补运动）。
 * @retval 1: 两轴空闲  0: 至少一轴仍在运动
 */
static uint8_t Motion_IsIdle(void)
{
	return (Stepper_IsMotorBusy(MOTOR_ID_HORIZONTAL) == 0) && (Stepper_IsMotorBusy(MOTOR_ID_VERTICAL) == 0);
}

/**
 * @brief 对输入基准速度应用全局比例缩放。
 * @param baseSpeed10 基准速度，单位 0.1°/s。
 * @retval 缩放后的速度，最小保证为 1（防止下发 0 速度）。
 */
static uint16_t Motion_ScaledSpeed(uint16_t baseSpeed10)
{
	uint32_t scaled = (uint32_t)baseSpeed10 * gSpeedScale / 100;
	if (scaled == 0)
	{
		scaled = 1;
	}
	return (uint16_t)scaled;
}

/**
 * @brief 下发双轴目标角度与目标速度，并缓存本次命令参数。
 * @details 该函数是所有模式动作的统一出口，便于后续调速重应用。
 */
static void Motion_Command(uint16_t hAngle10, uint16_t vAngle10, uint16_t hSpeed10, uint16_t vSpeed10)
{
	gTargetHAngle10 = hAngle10;
	gTargetVAngle10 = vAngle10;
	gBaseHSpeed10 = hSpeed10;
	gBaseVSpeed10 = vSpeed10;

	Stepper_MoveToAngle10(MOTOR_ID_HORIZONTAL, hAngle10, Motion_ScaledSpeed(hSpeed10));
	Stepper_MoveToAngle10(MOTOR_ID_VERTICAL, vAngle10, Motion_ScaledSpeed(vSpeed10));
}

/**
 * @brief 在运行过程中重新应用速度比例（PB3/PB4 调速后调用）。
 * @details 仅在“系统运行中且电机未停稳”时重下发速度。
 */
static void Motion_ReapplyScaledSpeed(void)
{
	if ((gRunState == RUN_RUNNING) && !Motion_IsIdle())
	{
		Stepper_MoveToAngle10(MOTOR_ID_HORIZONTAL, gTargetHAngle10, Motion_ScaledSpeed(gBaseHSpeed10));
		Stepper_MoveToAngle10(MOTOR_ID_VERTICAL, gTargetVAngle10, Motion_ScaledSpeed(gBaseVSpeed10));
	}
}

/**
 * @brief 进入当前模式时的初始化动作。
 * @details 重置模式子状态与停留计时，并发出该模式第一条运动命令。
 */
static void Motion_StartCurrentMode(void)
{
	gHoldDeadlineMs = 0;

	if (gMode == MODE_MEETING)
	{
		gMeetingPhase = MEETING_FWD_TO_30;
		Motion_Command(600, 300, 50, 30);
	}
	else if (gMode == MODE_SHOW)
	{
		gShowPhase = SHOW_FAST_TO_MIN;
		Motion_Command(0, 0, 200, 150);
	}
	else if (gMode == MODE_TRAINING)
	{
		gTrainPhase = TRAIN_TO_MAX;
		Motion_Command(1800, 900, 80, 50);
	}
}

/**
 * @brief 会议模式状态机更新。
 * @param nowMs 当前毫秒计时。
 * @details 轨迹：0→30(停)→60(停)→90→60(停)→30(停)→0 循环。
 */
static void Motion_UpdateMeeting(uint32_t nowMs)
{
	switch (gMeetingPhase)
	{
		case MEETING_FWD_TO_30:
			/* 到达 30° 后进入停留计时 */
			if (Motion_IsIdle())
			{
				gHoldDeadlineMs = nowMs + 2000;
				gMeetingPhase = MEETING_FWD_DWELL_30;
			}
			break;

		case MEETING_FWD_DWELL_30:
			/* 30° 停留结束后前进到 60° */
			if ((int32_t)(nowMs - gHoldDeadlineMs) >= 0)
			{
				Motion_Command(1200, 600, 50, 30);
				gMeetingPhase = MEETING_FWD_TO_60;
			}
			break;

		case MEETING_FWD_TO_60:
			/* 到达 60° 后进入停留计时 */
			if (Motion_IsIdle())
			{
				gHoldDeadlineMs = nowMs + 2000;
				gMeetingPhase = MEETING_FWD_DWELL_60;
			}
			break;

		case MEETING_FWD_DWELL_60:
			/* 60° 停留结束后继续前进到上限 */
			if ((int32_t)(nowMs - gHoldDeadlineMs) >= 0)
			{
				Motion_Command(1800, 900, 50, 30);
				gMeetingPhase = MEETING_FWD_TO_90;
			}
			break;

		case MEETING_FWD_TO_90:
			/* 到达上限后开始回程 */
			if (Motion_IsIdle())
			{
				Motion_Command(1200, 600, 50, 30);
				gMeetingPhase = MEETING_REV_TO_60;
			}
			break;

		case MEETING_REV_TO_60:
			/* 回程到 60° 后停留 */
			if (Motion_IsIdle())
			{
				gHoldDeadlineMs = nowMs + 2000;
				gMeetingPhase = MEETING_REV_DWELL_60;
			}
			break;

		case MEETING_REV_DWELL_60:
			/* 停留结束后继续回程 */
			if ((int32_t)(nowMs - gHoldDeadlineMs) >= 0)
			{
				Motion_Command(600, 300, 50, 30);
				gMeetingPhase = MEETING_REV_TO_30;
			}
			break;

		case MEETING_REV_TO_30:
			/* 回程到 30° 后停留 */
			if (Motion_IsIdle())
			{
				gHoldDeadlineMs = nowMs + 2000;
				gMeetingPhase = MEETING_REV_DWELL_30;
			}
			break;

		case MEETING_REV_DWELL_30:
			/* 停留结束后回到 0°，完成一轮 */
			if ((int32_t)(nowMs - gHoldDeadlineMs) >= 0)
			{
				Motion_Command(0, 0, 50, 30);
				gMeetingPhase = MEETING_REV_TO_00;
			}
			break;

		case MEETING_REV_TO_00:
			/* 回到起点后再次进入下一轮扫描 */
			if (Motion_IsIdle())
			{
				Motion_Command(600, 300, 50, 30);
				gMeetingPhase = MEETING_FWD_TO_30;
			}
			break;

		default:
			/* 异常相位兜底：重置到首相位，保证状态机可恢复 */
			gMeetingPhase = MEETING_FWD_TO_30;
			Motion_Command(600, 300, 50, 30);
			break;
	}
}

/**
 * @brief 演出模式状态机更新。
 * @param nowMs 当前毫秒计时（本模式暂不使用，仅保留接口统一）。
 * @details 轨迹范围固定为双轴 0°~90°：
 *          先高速完整循环一次，再中速完整循环一次，随后重复。
 */
static void Motion_UpdateShow(uint32_t nowMs)
{
	(void)nowMs;

	if (!Motion_IsIdle())
	{
		return;
	}

	switch (gShowPhase)
	{
		case SHOW_FAST_TO_MIN:
			/* 高速：0° -> 90° */
			Motion_Command(900, 900, 200, 150);
			gShowPhase = SHOW_FAST_TO_MAX;
			break;

		case SHOW_FAST_TO_MAX:
			/* 高速：90° -> 0°，高速循环完成 */
			Motion_Command(0, 0, 200, 150);
			gShowPhase = SHOW_FAST_BACK_TO_MIN;
			break;

		case SHOW_FAST_BACK_TO_MIN:
			/* 中速：0° -> 90° */
			Motion_Command(900, 900, 100, 80);
			gShowPhase = SHOW_MED_TO_MAX;
			break;

		case SHOW_MED_TO_MAX:
			/* 中速：90° -> 0°，中速循环完成 */
			Motion_Command(0, 0, 100, 80);
			gShowPhase = SHOW_MED_BACK_TO_MIN;
			break;

		case SHOW_MED_BACK_TO_MIN:
			/* 下一轮从高速阶段重新开始 */
			Motion_Command(900, 900, 200, 150);
			gShowPhase = SHOW_FAST_TO_MAX;
			break;

		default:
			/* 异常相位兜底恢复 */
			gShowPhase = SHOW_FAST_TO_MIN;
			Motion_Command(0, 0, 200, 150);
			break;
	}
}

/**
 * @brief 培训模式状态机更新。
 * @details 在最小/最大位置之间往返，强调范围训练。
 */
static void Motion_UpdateTraining(void)
{
	if ((gTrainPhase == TRAIN_TO_MAX) && Motion_IsIdle())
	{
		Motion_Command(0, 0, 80, 50);
		gTrainPhase = TRAIN_TO_MIN;
	}
	else if ((gTrainPhase == TRAIN_TO_MIN) && Motion_IsIdle())
	{
		Motion_Command(1800, 900, 80, 50);
		gTrainPhase = TRAIN_TO_MAX;
	}
}

/**
 * @brief 根据当前模式分发对应状态机更新。
 * @param nowMs 当前毫秒计时。
 */
static void Motion_Update(uint32_t nowMs)
{
	if (gRunState != RUN_RUNNING)
	{
		return;
	}

	if (gMode == MODE_MEETING)
	{
		Motion_UpdateMeeting(nowMs);
	}
	else if (gMode == MODE_SHOW)
	{
		Motion_UpdateShow(nowMs);
	}
	else if (gMode == MODE_TRAINING)
	{
		Motion_UpdateTraining();
	}
}

/**
 * @brief 在 OLED 上显示一位小数格式数值。
 * @param line 行号（1~4）
 * @param column 起始列
 * @param value10 定点值（扩大 10 倍）
 * @param intWidth 整数部分显示宽度
 */
static void UI_ShowFixed1(uint8_t line, uint8_t column, uint16_t value10, uint8_t intWidth)
{
	OLED_ShowNum(line, column, value10 / 10, intWidth);
	OLED_ShowChar(line, column + intWidth, '.');
	OLED_ShowNum(line, column + intWidth + 1, value10 % 10, 1);
}

/**
 * @brief 显示当前模式中文名称。
 */
static void UI_ShowModeCN(void)
{
	if (gMode == MODE_STANDBY)
	{
		OLED_ShowChinese16x16(1, 1, HZ_DAI);
		OLED_ShowChinese16x16(1, 3, HZ_JI);
	}
	else if (gMode == MODE_MEETING)
	{
		OLED_ShowChinese16x16(1, 1, HZ_HUI);
		OLED_ShowChinese16x16(1, 3, HZ_YI);
	}
	else if (gMode == MODE_SHOW)
	{
		OLED_ShowChinese16x16(1, 1, HZ_YAN);
		OLED_ShowChinese16x16(1, 3, HZ_CHU);
	}
	else
	{
		OLED_ShowChinese16x16(1, 1, HZ_PEI);
		OLED_ShowChinese16x16(1, 3, HZ_XUN);
	}
}

/**
 * @brief 显示当前运行状态中文名称（运行/停止）。
 */
static void UI_ShowStateCN(void)
{
	if (gRunState == RUN_RUNNING)
	{
		OLED_ShowChinese16x16(1, 9, HZ_YUN);
		OLED_ShowChinese16x16(1, 11, HZ_XING);
	}
	else
	{
		OLED_ShowChinese16x16(1, 9, HZ_TING);
		OLED_ShowChinese16x16(1, 11, HZ_ZHI);
	}
}

/**
 * @brief 绘制界面静态标签（只需初始化时执行一次）。
 */
static void UI_DrawStaticLabels(void)
{
	OLED_Clear();
	OLED_ShowChinese16x16(2, 1, HZ_SHUI);
	OLED_ShowChinese16x16(2, 3, HZ_PING);
	OLED_ShowChar(2, 5, ':');

	OLED_ShowChinese16x16(3, 1, HZ_CHUI);
	OLED_ShowChinese16x16(3, 3, HZ_ZHI_AXIS);
	OLED_ShowChar(3, 5, ':');

	OLED_ShowChinese16x16(4, 1, HZ_SU);
	OLED_ShowChar(4, 3, 'H');
	OLED_ShowChar(4, 4, ':');
	OLED_ShowChar(4, 9, 'V');
	OLED_ShowChar(4, 10, ':');
}

/**
 * @brief 仅在数据变化时更新 OLED 动态区域。
 * @param forceUpdate 非 0 表示强制刷新全部动态字段。
 * @details 通过缓存上次值减少重绘，降低闪烁与通信开销。
 */
static void UI_UpdateIfChanged(uint8_t forceUpdate)
{
	uint16_t hAngle10 = (uint16_t)Stepper_GetMotor1Angle10();
	uint16_t vAngle10 = (uint16_t)Stepper_GetMotor2Angle10();
	uint16_t hSpeed10 = Stepper_GetMotor1Speed10();
	uint16_t vSpeed10 = Stepper_GetMotor2Speed10();

	if (!gUiInitialized)
	{
		UI_DrawStaticLabels();
		gUiInitialized = 1;
		forceUpdate = 1;
	}

	if (forceUpdate || (gUiLastMode != gMode) || (gUiLastRunState != gRunState))
	{
		OLED_ShowString(1, 1, "                ");
		UI_ShowModeCN();
		UI_ShowStateCN();
		gUiLastMode = gMode;
		gUiLastRunState = gRunState;
	}

	if (forceUpdate || (gUiLastHAngle10 != hAngle10))
	{
		UI_ShowFixed1(2, 6, hAngle10, 3);
		gUiLastHAngle10 = hAngle10;
	}

	if (forceUpdate || (gUiLastVAngle10 != vAngle10))
	{
		UI_ShowFixed1(3, 6, vAngle10, 3);
		gUiLastVAngle10 = vAngle10;
	}

	if (forceUpdate || (gUiLastHSpeed10 != hSpeed10))
	{
		UI_ShowFixed1(4, 5, hSpeed10, 2);
		gUiLastHSpeed10 = hSpeed10;
	}

	if (forceUpdate || (gUiLastVSpeed10 != vSpeed10))
	{
		UI_ShowFixed1(4, 11, vSpeed10, 2);
		gUiLastVSpeed10 = vSpeed10;
	}
}

/**
 * @brief 处理按键事件并更新系统状态。
 * @param keyEvent 按键事件码：1启动停止 2模式切换 3加速 4减速
 */
static void App_HandleKey(uint8_t keyEvent)
{
	if (keyEvent == 1)
	{
		if (gRunState == RUN_RUNNING)
		{
			Stepper_StopAll();
			gRunState = RUN_STOPPED;
		}
		else if (gMode != MODE_STANDBY)
		{
			gRunState = RUN_RUNNING;
			Motion_StartCurrentMode();
		}
	}
	else if (keyEvent == 2)
	{
		gMode = (SystemMode)(((uint8_t)gMode + 1) % 4);
		if (gMode == MODE_STANDBY)
		{
			Stepper_StopAll();
			gRunState = RUN_STOPPED;
		}
		else if (gRunState == RUN_RUNNING)
		{
			Motion_StartCurrentMode();
		}
	}
	else if (keyEvent == 3)
	{
		if (gSpeedScale < 200)
		{
			gSpeedScale += 10;
		}
		Motion_ReapplyScaledSpeed();
	}
	else if (keyEvent == 4)
	{
		if (gSpeedScale > 50)
		{
			gSpeedScale -= 10;
		}
		Motion_ReapplyScaledSpeed();
	}
}

/**
 * @brief 应用程序主入口。
 * @details 完成硬件初始化、状态机驱动、按键事件处理与OLED变化刷新。
 */
int main(void)
{
	uint32_t nowMs;
	uint8_t keyEvent;

	SysTick_Init();		//延时函数初始化
	beep_init();		//BEEP初始化
	Alarm_Led_init();	//报警提示LED初始化
	KEY_Init();		//按键中断初始化(PB1~PB4)
	OLED_Init();		//屏幕初始化
	Stepper_DualMotor_Init();	//上电待机，不自动转动

	UI_UpdateIfChanged(1);

	while (1)
	{
		/* 采集系统时基与按键事件 */
		nowMs = Stepper_GetMsTick();
		keyEvent = KEY_GetEvent();
		if (keyEvent != 0)
		{
			App_HandleKey(keyEvent);
		}

		/* 驱动模式状态机并按需刷新显示 */
		Motion_Update(nowMs);
		UI_UpdateIfChanged(0);

		/* 主循环节拍，降低CPU占用 */
		Delay_ms(2);
	}
}
