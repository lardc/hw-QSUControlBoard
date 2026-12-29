// Include
#include "Interrupts.h"
//
#include "LowLevel.h"
#include "Board.h"
#include "Controller.h"
#include "Logic.h"
#include "Global.h"

// Потеря SFTY. Сбрасываем только EXTI3, не затрагивая другие линии.
void EXTI3_IRQHandler()
{
	EXTI->PR = 1UL << EXTI_SFTY.Channel;
	LOGIC_SafetyProblem();
}
//-----------------------------------------

void USART1_IRQHandler()
{
	if(ZwSCI_RecieveCheck(USART1))
	{
		ZwSCI_RegisterToFIFO(USART1);
		ZwSCI_RecieveFlagClear(USART1);
	}
}
//-----------------------------------------

void USART3_IRQHandler()
{
	if(USARTx_RecieveCheck(USART3))
	{
		if(USART3_GetBytesToReceive() < USART_FIFOlen)
			USARTx_RegisterToFIFO(USART3);
		else
			(void)USART3->RDR;
	}
	USARTx_OverrunFlagClear(USART3);
}
//-----------------------------------------

void USB_LP_CAN_RX0_IRQHandler()
{
	if(NCAN_RecieveCheck())
	{
		NCAN_RecieveData();
		NCAN_RecieveFlagReset();
	}
}
//-----------------------------------------

void TIM2_IRQHandler()
{
	if(TIM_StatusCheck(TIM2))
	{
		TIM_StatusClear(TIM2);
		LOGIC_PreciseEvent();
	}
}
//-----------------------------------------

void TIM3_IRQHandler()
{
	static Int16U LED_BlinkTimeCounter = 0;
	
	if(TIM_StatusCheck(TIM3))
	{
		TIM_StatusClear(TIM3);
		CONTROL_TimeCounter++;
		if(++LED_BlinkTimeCounter > TIME_LED_BLINK)
		{
			LL_ToggleBoardLED();
			LED_BlinkTimeCounter = 0;
		}
	}
}
//-----------------------------------------

void TIM4_IRQHandler()
{
	if(TIM_StatusCheck(TIM4))
	{
		TIM_StatusClear(TIM4);
		LOGIC_RealTime();
	}
}
//-----------------------------------------
