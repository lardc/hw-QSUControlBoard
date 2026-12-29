// Header
#include "InitConfig.h"

// Includes
#include "Board.h"
#include "SysConfig.h"
#include "BCCIxParams.h"

// Functions
//
void INITCFG_ConfigSystemClock()
{
	RCC_PLL_HSE_Config(QUARTZ_FREQUENCY, PREDIV_4, PLL_14);
	RCC_SysCfg_Clk_EN();
}
//------------------------------------

static void InitOutput(GPIO_PortPinSetting Pin)
{
	// Сначала сбросить защёлку, затем переключить вывод в режим выхода.
	GPIO_SetState(Pin, false);
	GPIO_InitPushPullOutput(Pin);
}
//------------------------------------

void INITCFG_ConfigGPIO()
{
	RCC_GPIO_Clk_EN(PORTA);
	RCC_GPIO_Clk_EN(PORTB);

	GPIO_InitInput(GPIO_SFTY, Pull_Down);
	GPIO_InitInput(GPIO_SDC_READY, NoPull);
	GPIO_InitInput(GPIO_CSU_ITRIG, Pull_Down);
	GPIO_InitInput(GPIO_M_PROT_REL, NoPull);

	InitOutput(GPIO_IND);
	InitOutput(GPIO_SDC_SYNC);
	InitOutput(GPIO_SRC1_SYNC);
	InitOutput(GPIO_FCROVU_SYNC);
	InitOutput(GPIO_CROVU_SYNC);
	InitOutput(GPIO_SCOPE_SYNC);
	InitOutput(GPIO_DUT_CTRL);
	InitOutput(GPIO_DUT_SW);
	InitOutput(GPIO_LED);
	InitOutput(GPIO_SRC3_SYNC);
	InitOutput(GPIO_SRC2_SYNC);
	InitOutput(GPIO_CSU_SYNC);
	InitOutput(GPIO_PROT_REL);
	InitOutput(GPIO_I_SYNC);

	GPIO_InitAltFunction(GPIO_ALT_CAN_RX, AltFn_9);
	GPIO_InitAltFunction(GPIO_ALT_CAN_TX, AltFn_9);
	GPIO_InitAltFunction(GPIO_ALT_UART_RX, AltFn_7);
	GPIO_InitAltFunction(GPIO_ALT_UART_TX, AltFn_7);
	GPIO_InitAltFunction(GPIO_ALT_UART3_RX, AltFn_7);
	GPIO_InitAltFunction(GPIO_ALT_UART3_TX, AltFn_7);

	EXTI_Init(EXTI_SFTY, FALL_TRIG);
}
//------------------------------------

void INITCFG_ConfigCAN()
{
	RCC_CAN_Clk_EN(CAN_1_ClkEN);
	NCAN_Init(SYSCLK, CAN_BAUDRATE, false);
	NCAN_FIFOInterrupt(true);
	NCAN_FilterInit(0, CAN_SLAVE_FILTER_ID, CAN_SLAVE_NID_MASK);
	NCAN_FilterInit(1, CAN_MASTER_FILTER_ID, CAN_MASTER_NID_MASK);
}
//------------------------------------

void INITCFG_ConfigUART()
{
	USART_Init(USART1, SYSCLK, USART_BAUDRATE);
	USART_Recieve_Interupt(USART1, 0, true);

	USARTx_Init(USART3, SYSCLK, USART_BAUDRATE);
	USARTx_RecieveInterrupt(USART3, true);
}
//------------------------------------

void INITCFG_ConfigTimer2()
{
	TIM_Clock_En(TIM_2);
	TIM_Config(TIM2, SYSCLK, 1);
	TIM_OnePulseMode(TIM2, true);
	TIM_Interupt(TIM2, 0, true);
	TIM_Stop(TIM2);
}
//------------------------------------

void INITCFG_ConfigTimer3()
{
	TIM_Clock_En(TIM_3);
	TIM_Config(TIM3, SYSCLK, TIMER3_uS);
	// TIM_Config записывает число тактов в ARR, счёт начинается с нуля.
	--TIM3->ARR;
	TIM_Interupt(TIM3, 0, true);
	TIM_Start(TIM3);
}
//------------------------------------

void INITCFG_ConfigTimer4()
{
	TIM_Clock_En(TIM_4);
	TIM_Config(TIM4, SYSCLK, TIMER4_uS);
	--TIM4->ARR;
	TIM_Interupt(TIM4, 0, true);
	TIM_Start(TIM4);
}
//------------------------------------

void INITCFG_ConfigWatchDog()
{
	IWDG_Config();
	IWDG_ConfigureFastUpdate();
}
//------------------------------------
