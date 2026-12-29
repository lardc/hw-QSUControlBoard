#ifndef __COMMON_DICTIONARY_H
#define __COMMON_DICTIONARY_H

// Команды
#define COMM_ACT_ENABLE_POWER				1	// Включение питания
#define COMM_ACT_DISABLE_POWER				2	// Отключение питания
#define COMM_ACT_FAULT_CLEAR				3	// Сброс ошибки
#define COMM_ACT_WARNING_CLEAR				4	// Сброс предупреждения

// Регистры
#define COMM_REG_DEV_STATE					192	// Регистр состояния
#define COMM_REG_FAULT_REASON				193	// Причина ошибки
#define COMM_REG_DISABLE_REASON				194	// Причина блокировки
#define COMM_REG_WARNING					195	// Предупреждение
#define COMM_REG_PROBLEM					196	// Причина прерывания измерения
#define COMM_REG_OP_RESULT					198	// Регистр результата операции

// Результаты операции
#define COMM_OPRESULT_NONE					0	// Нет результата
#define COMM_OPRESULT_OK					1	// Операция выполнена
#define COMM_OPRESULT_FAIL					2	// Ошибка операции

// Состояния
typedef enum __CommonDeviceState
{
	CDS_None = 0,
	CDS_Fault,
	CDS_Disabled,
	CDS_Ready,
	CDS_InProcess,
	CDS_ConfigReady,
	CDS_BatteryCharging

} CommonDeviceState;

#define DS_SCOPE_DUMMY						255

#endif // __COMMON_DICTIONARY_H
