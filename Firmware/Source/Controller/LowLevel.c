// Header
#include "LowLevel.h"

// Include
#include "Board.h"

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
