#ifndef __BOARD_H
#define __BOARD_H

#include "stm32f30x.h"

#include "ZwRCC.h"
#include "ZwGPIO.h"
#include "ZwNCAN.h"
#include "ZwTIM.h"
#include "ZwEXTI.h"
#include "ZwSCI.h"
#include "ZwUSART.h"
#include "ZwIWDG.h"
#include "ZwNFLASH.h"

// Входы
GPIO_PortPinSettingMacro GPIO_SDC_READY        = {GPIOA, Pin_1};
GPIO_PortPinSettingMacro GPIO_SFTY             = {GPIOA, Pin_3};
GPIO_PortPinSettingMacro GPIO_CSU_ITRIG        = {GPIOB, Pin_7};
GPIO_PortPinSettingMacro GPIO_M_PROT_REL       = {GPIOB, Pin_8};
EXTI_PortChannelSettingMacro EXTI_SFTY    = {EXTI_PA, EXTI_3};
#define CSU_ITRIG_ACTIVE_LEVEL true

// Выходы
GPIO_PortPinSettingMacro GPIO_IND              = {GPIOA, Pin_0};
GPIO_PortPinSettingMacro GPIO_SDC_SYNC         = {GPIOA, Pin_2};
GPIO_PortPinSettingMacro GPIO_SRC1_SYNC        = {GPIOA, Pin_6};
GPIO_PortPinSettingMacro GPIO_FCROVU_SYNC      = {GPIOA, Pin_7};
GPIO_PortPinSettingMacro GPIO_CROVU_SYNC       = {GPIOB, Pin_0};
GPIO_PortPinSettingMacro GPIO_SCOPE_SYNC       = {GPIOB, Pin_2};
GPIO_PortPinSettingMacro GPIO_DUT_CTRL         = {GPIOB, Pin_3};
GPIO_PortPinSettingMacro GPIO_DUT_SW           = {GPIOB, Pin_4};
GPIO_PortPinSettingMacro GPIO_LED              = {GPIOB, Pin_12};

// Не используются в цикле QSU, при запуске устанавливаются в 0
GPIO_PortPinSettingMacro GPIO_SRC3_SYNC        = {GPIOA, Pin_4};
GPIO_PortPinSettingMacro GPIO_SRC2_SYNC        = {GPIOA, Pin_5};
GPIO_PortPinSettingMacro GPIO_CSU_SYNC         = {GPIOB, Pin_1};
GPIO_PortPinSettingMacro GPIO_PROT_REL         = {GPIOB, Pin_5};
GPIO_PortPinSettingMacro GPIO_I_SYNC           = {GPIOB, Pin_6};

// Альтернативные функции. USART1 — ПК, USART3 — осциллограф
GPIO_PortPinSettingMacro GPIO_ALT_CAN_RX       = {GPIOA, Pin_11};
GPIO_PortPinSettingMacro GPIO_ALT_CAN_TX       = {GPIOA, Pin_12};
GPIO_PortPinSettingMacro GPIO_ALT_UART_RX      = {GPIOA, Pin_10};
GPIO_PortPinSettingMacro GPIO_ALT_UART_TX      = {GPIOA, Pin_9};
GPIO_PortPinSettingMacro GPIO_ALT_UART3_RX     = {GPIOB, Pin_11};
GPIO_PortPinSettingMacro GPIO_ALT_UART3_TX     = {GPIOB, Pin_10};

#endif // __BOARD_H
