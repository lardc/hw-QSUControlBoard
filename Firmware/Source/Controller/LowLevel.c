// Header
#include "LowLevel.h"

// Include
#include "Board.h"
#include "SysConfig.h"

static volatile bool PeriodicTimersPaused = false;

// Functions
//
void LL_ToggleBoardLED()
{
	GPIO_SetState(GPIO_LED, !GPIO_GetState(GPIO_LED));
}
//------------------------------------

void LL_ResetOutputs()
{
	GPIO_SetState(GPIO_IND, false);
	GPIO_SetState(GPIO_SDC_SYNC, false);
	GPIO_SetState(GPIO_SRC1_SYNC, false);
	GPIO_SetState(GPIO_FCROVU_SYNC, false);
	GPIO_SetState(GPIO_CROVU_SYNC, false);
	GPIO_SetState(GPIO_SCOPE_SYNC, false);
	GPIO_SetState(GPIO_DUT_CTRL, false);
	GPIO_SetState(GPIO_DUT_SW, false);
	LL_StopPreciseEvent();
}
//------------------------------------

void LL_DCU_Sync(bool State)
{
	GPIO_SetState(GPIO_SDC_SYNC, State);
}
//------------------------------------

void LL_RCU_Sync(bool State)
{
	GPIO_SetState(GPIO_SRC1_SYNC, State);
}
//------------------------------------

void LL_DUT_Control(bool State)
{
	GPIO_SetState(GPIO_DUT_CTRL, State);
	GPIO_SetState(GPIO_DUT_SW, State);
}
//------------------------------------

void LL_CROVU_Sync(bool State)
{
	GPIO_SetState(GPIO_CROVU_SYNC, State);
}
//------------------------------------

void LL_FCROVU_Sync(bool State)
{
	GPIO_SetState(GPIO_FCROVU_SYNC, State);
}
//------------------------------------

// TIM2 работает в однократном режиме. Задержка в мкс или в десятых долях мкс.
void LL_SetEventDelay(Int16U Delay, bool TimeX10)
{
	const Int32U TicksPerUnit = TimeX10 ? SYSCLK / 10000000U : SYSCLK / 1000000U;
	TIM2->ARR = Delay * TicksPerUnit - 1U;
	TIM_Reset(TIM2);
	TIM_Start(TIM2);
}
//------------------------------------

bool LL_StartPreciseEvent(Int16U Delay, bool TimeX10)
{
	if(PeriodicTimersPaused)
		return false;

	// Не допускать отмены события между остановкой периодических таймеров и пуском TIM2.
	Int32U Mask = __get_PRIMASK();
	__disable_irq();
	if(!LL_GetSafetyState() || (EXTI->PR & (1UL << EXTI_SFTY.Channel)))
	{
		__set_PRIMASK(Mask);
		return false;
	}

	TIM_Stop(TIM3);
	TIM_Stop(TIM4);
	TIM_StatusClear(TIM3);
	TIM_StatusClear(TIM4);
	NVIC_ClearPendingIRQ(TIM3_IRQn);
	NVIC_ClearPendingIRQ(TIM4_IRQn);

	PeriodicTimersPaused = true;
	if(Delay)
		LL_SetEventDelay(Delay, TimeX10);
	__set_PRIMASK(Mask);
	return true;
}
//------------------------------------

void LL_StopPreciseEvent()
{
	Int32U Mask = __get_PRIMASK();
	__disable_irq();
	TIM_Stop(TIM2);
	TIM_StatusClear(TIM2);
	NVIC_ClearPendingIRQ(TIM2_IRQn);
	if(!PeriodicTimersPaused)
	{
		__set_PRIMASK(Mask);
		return;
	}
	PeriodicTimersPaused = false;

	// Как в Qrrtq, продолжить с полных периодов без пересчёта пропущенных тиков.
	TIM_Reset(TIM3);
	TIM_Reset(TIM4);
	TIM_Start(TIM3);
	TIM_Start(TIM4);
	__set_PRIMASK(Mask);
}
//------------------------------------

void LL_SyncScope(bool State)
{
	GPIO_SetState(GPIO_SCOPE_SYNC, State);
}
//------------------------------------

void LL_ExtIndication(bool State)
{
	GPIO_SetState(GPIO_IND, State);
}
//------------------------------------

void LL_ExtIndicationToggle()
{
	GPIO_SetState(GPIO_IND, !GPIO_GetState(GPIO_IND));
}
//------------------------------------

bool LL_GetSafetyState()
{
	return GPIO_GetState(GPIO_SFTY);
}
//------------------------------------

bool LL_DCUReady()
{
	return GPIO_GetState(GPIO_SDC_READY);
}
//------------------------------------

bool LL_CSU_ITrig()
{
	return GPIO_GetState(GPIO_CSU_ITRIG) == CSU_ITRIG_ACTIVE_LEVEL;
}
//------------------------------------
