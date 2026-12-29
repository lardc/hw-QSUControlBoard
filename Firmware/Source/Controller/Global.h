// ----------------------------------------
// Global definitions
// ----------------------------------------

#ifndef __GLOBAL_H
#define __GLOBAL_H

#include "SysConfig.h"

#define DRCU_CURRENT_MAX			1100	// А

// Параметры интерфейсов
#define SCCI_TIMEOUT_TICKS			100				// Таймаут SCCI Slave, мс
#define SCCIM_TIMEOUT_TICKS			500				// Таймаут SCCI Master, мс
#define BCCIM_TIMEOUT_TICKS			1000			// Таймаут BCCI Master, мс
#define NODEID_SCCI_SCOPE			0				// Адрес осциллографа
#define EP_WRITE_COUNT				0				// Количество массивов для записи
#define EP_COUNT					11				// Осциллограммы и данные по импульсам
#define FEP_COUNT					1				// Количество массивов для чтения типа float
#define ENABLE_LOCKING				FALSE			// Защита паролем
#define SCOPE_VALUES_SIZE			2000			// Отсчёты на одну осциллограмму
#define VALUES_x_SIZE				75				// Размер выходных массивов
#define VALUES_EXT_INFO_SIZE		300				// Размер массива диагностических и выходных данных

// Параметры измерения Qrr
#define QRR_AVG_COUNTER				4				// Импульсов в обычной серии
#define QRR_CAL_COUNTER				2				// Импульсов в калибровочной серии
#define EP_MIN_SCALE				50				// А
#define EP_MAX_SCALE				3200			// А
#define IRR_TO_HIGH					9				// Верхняя граница Irr в А ×10 относительно Idc
#define ID_TO_HIGH					120				// Верхняя граница Idc, % от заданного
#define FALL_MAX_TIME				300				// мкс
#define FALL_DOP_TIME				100				// мкс
#define FALL_MIN_TIME				10				// мкс

// Параметры измерения Tq
#define UNIT_TQ_MEASURE_PULSES		11
#define UNIT_TQ_EXTRA_PULSES		15
#define UNIT_MAX_NUM_OF_PULSES		(UNIT_TQ_MEASURE_PULSES + UNIT_TQ_EXTRA_PULSES)
#define TQ_FIRST_PROBE				100				// мкс
#define TQ_MAX_TIME					1000			// мкс
#define VR_MIN_HIGH					(-100)			// В

// Временные параметры импульса, мкс
#define DC_READY_TIMEOUT_DELAY		5000
#define DC_DRIVER_OFF_DELAY_MIN		200
#define DC_TIME_DRU					100
#define PRE_PROBE_TIME_US_CROVU		100
#define DVDT_RESULT_DELAY_US		500
#define OSV_ON_TIME					200
#define RT_DATA_READ_DELAY			500000UL

// Временные параметры
#define DELAY_COMMUTATION			500				// Пауза перед первой настройкой, мс
#define UNIT_PULSE_TO_PULSE_FAST		700				// Пауза между импульсами, мс
#define VD_HYST_MIN					95				// Порог открытия DUT, % напряжения CROVU
#define TIMEOUT_HL_LOGIC			100000			// Ожидание настройки узлов, мс
#define TIMEOUT_HL_PRE_CONF_LOGIC	600000			// Ожидание готовности до настройки, мс
#define TIMEOUT_HL_LOGIC_SHORT		2000			// Ожидание результатов, мс
#define TIMEOUT_HL_LOGIC_POWER_ON	300000			// Ожидание включения узлов, мс
#define TIME_LED_BLINK				500				// Период моргания светодиода на плате (в мс)
#define TIME_LCSU_UPDATE			10				// Период опроса силовых ячеек (в мс)
#define TIMEOUT_LCSU_SHORT			1000			// Короткий таймаут по операциям с LCSU (в мс)
#define TIME_FAULT_LED_BLINK		250				//
#define TIME_EXT_LAMP_ON_STATE		500				//
#define TIME_LCSU_DELAY_AFTER_SYNC	0.1f			// Пауза в LCSU перед началом формирования (в мс)
#define TIME_DELAY_AFTER_PULSE		0.5f			// Пауза после формирования (в мс)
#define TIME_START_FOR_OSC			0.075f			// Окно оцифровки в конце полки трапеции для осциллографа (в мс)
#define TIME_SINE_DURATION			10				// Длительность импульса в форме синусоиды (в мс)
#define TIME_SINE_MOD_DURATION		20				// Длительность хвоста модифицированного синуса	(в мс)
#define DELAY_ADDITIONAL_TIMEOUT	50				// в мс

// Параметры аналоговой подсистемы
#define ADC_REF_VOLTAGE				3000.0f			// Опорное напряжение (в мВ)
#define ADC_RESOLUTION				4095
#define DAC_REF_VOLTAGE				3000.0f			// Опорное напряжение (в мВ)
#define DAC_RESOLUTION				4095
#define ADC_EMA_FACTOR				0.5f			// Коэффициент экспоненциального скользящего среднего

// Предельный измеряемые значения
#define UT_MIN_VALUE				500				// Минимальное измеряемое напряжение
#define UT_MAX_VALUE				5000			// Максимальное измеряемое напряжение
#define IT_MIN_VALUE				30				// Минимальное измеряемое значение тока
#define IT_MAX_VALUE				1800			// Максимальное измеряемое значение тока
#define IT_MAX_VALUE_SINGLE_LCSU	300				// Максимальный ток, при котором используется только 1 ячейка (в А)

// Различные параметры
#define SELFTEST_ALLOWED_ERROR		10				// Допустимое отключение параметров режима самотестирования
#define MEASUREMENT_POINTS_IT_UT	10				// Количество точек слева или справа от измеряемого индекса

// Параметры DMA
#define VALUES_POWER_DMA_SIZE		1000

#endif // __GLOBAL_H
