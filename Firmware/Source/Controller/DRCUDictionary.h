#ifndef __DRCU_DICTIONARY_H
#define __DRCU_DICTIONARY_H

// Команды
#define DRCU_ACT_CONFIG						100	// Применение настроек

// Регистры
#define DRCU_REG_I_MAX_VALUE				128	// Заданный ток, А
#define DRCU_REG_I_RATE_INDEX				129	// Номер скорости спада комплекса (0…10)

#define DRCU_REG_I_TO_V_INTPS_EXT_OFFSET	132
#define DRCU_REG_I_TO_V_INTPS_EXT_K			133
#define DRCU_REG_I_TO_V_INTPS_EXT_K2		134
#define DRCU_REG_CTRL_EXT_OFFSET			135
#define DRCU_REG_CTRL_EXT_K					136

#define DRCU_REG_CURRENT					202	// Измеренный ток, А ×10

// Состояния
typedef enum __DRCUDeviceState
{
	DRCU_DS_InProcess 	= 5,
	DRCU_DS_ConfigReady = 4,
} DRCUDeviceState;

#endif // __DRCU_DICTIONARY_H
