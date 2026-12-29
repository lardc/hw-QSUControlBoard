#ifndef __CONSTRAINTS_H
#define __CONSTRAINTS_H

// Include
#include "stdinc.h"
#include "DataTable.h"
#include "Global.h"

// Definitions
//
#define YES							1
#define NO							0
//
#define MAX_GATE_DRV_TURN_ON_DELAY	500		// мкс
//
#define MAX_FCROVU_TRIG_OFFSET		500		// мкс ×10
//
#define LONG_TIMEOUT_MIN			10		// с
#define LONG_TIMEOUT_MAX			1000	// с
#define LONG_TIMEOUT_DEF			180		// с
//
#define MAX_TQ_OFFSET				15		// мкс
//
#define TQ_SINGLE_PULSE_MIN			3		// мкс
#define TQ_SINGLE_PULSE_MAX			1000	// мкс
#define TQ_SINGLE_PULSE_DEF			100		// мкс
//
#define DCU_I_RISE_RATE_MAX			300		// Скорость нарастания тока DCU
#define DCU_I_RISE_RATE_DEF			66		// Скорость нарастания тока DCU
//
#define DIRECT_CURRENT_MIN			100		// А
#define DIRECT_CURRENT_DEF			300		// А
//
#define SCOPE_IRR_LOW_AMPL_MIN		10		// А
#define SCOPE_IRR_LOW_AMPL_MAX		300		// А
#define SCOPE_IRR_LOW_AMPL_DEF		75		// А
//
#define IDC_PULSE_WIDTH_MIN			100		// мкс
#define IDC_PULSE_WIDTH_MAX			5000	// мкс
#define IDC_PULSE_WIDTH_DEF			2000	// мкс
//
#define IRR_MIN_MAX					3300	// А
//
#define RCU_CALIBRATION_TIME_MAX	3300	// мкс
//
#define REVERSE_RATE_MIN			0		// Номер скорости спада
#define REVERSE_RATE_MAX			10		// Номер скорости спада
#define REVERSE_RATE_DEF			4		// Номер скорости спада
//
#define OS_VOLTAGE_MIN				400		// В
#define OS_VOLTAGE_MAX				4400	// В
#define OS_VOLTAGE_DEF				500		// В
//
#define OSV_RATE_MIN				20		// В/мкс
#define OSV_RATE_MAX				200		// В/мкс
#define OSV_RATE_DEF				50		// В/мкс
//
#define OSV_CURRENT_MIN				0		// А
#define OSV_CURRENT_MAX				1600	// А
#define OSV_CURRENT_DEF				0		// А
//
#define PULSE_TO_PULSE_DEF			5000	// мс

// Types
typedef struct __TableItemConstraint
{
	float Min;
	float Max;
	float Default;
} TableItemConstraint;

// Variables
extern const TableItemConstraint Constraint[];

#endif // __CONSTRAINTS_H
