#include "Logic.h"
#include "Common.h"
#include "Controller.h"
#include "DataTable.h"
#include "SaveToFlash.h"
#include "BCCIMHighLevel.h"
#include "Global.h"
#include "LowLevel.h"
#include "MemBuffers.h"
#include "Oscilloscope.h"
#include "Constraints.h"

typedef struct __QrrSeries
{
	Int16U FirstIrr;
	Int16U Idc;
	Int16U dIdt;
	Int16U EPTimeFract;
	Int16U EPTimeFractCnt;
	Int16U AverageCount;
	Int32U SumIrr;
	Int32U SumTrr;
	Int32U SumTs;
	Int32U SumTf;
	Int64U SumQrr;
	Boolean UseLowScale;
} QrrSeries;

typedef struct __TqSeries
{
	Int16U CurrentZero;
	Int16U AdjustedZero;
	Int16U LastHalf;
	Int16U Time;
	Int16U Vd;
	Int16S Vr_min;
	Boolean MaxTimeActive;
	Boolean FinalIncrease;
} TqSeries;

volatile ExternalDeviceState LOGIC_ExtDeviceState;
volatile DeviceSubState LOGIC_StateRealTime = LSRT_None;
volatile Int32U LOGIC_RealTimeCounter = 0;
static volatile LogicState LOGIC_State = LS_None;
static Int64U Timeout, TimerNewTry;
static DRCUConfig DRCUSettings;
static Int16U MeasurementMode, CROVU_Voltage, CROVU_VoltageRate, FCROVU_IShortCircuit;
static Boolean CROVU_StartConfig;
static QrrSeries Qrr;
static TqSeries Tq;
static Boolean MeasurementSinglePulse;
static Int16U PulsesRemain, MeasurementTrigTime;
static Boolean MeasurementTimeX10, DUTTriggeredByCROVU;
static Int64U GeneralTimeout, PulseToPulsePause;
static volatile Boolean ScopeStarted, ScopeStopPending;
ScopeResult LOGIC_ScopeResult;

static volatile Int16U PulseProblem;
static Int16U DriverOffTicks, PlateTicks, ReverseStopTicks;
static Int16U CROVU_TrigTime, FCROVU_TrigOffset;
static bool TqFastThyristor;
static Int32U TimeReverseStart, TimeReverseStop, TimeBeforeDataRead;

LogicState LOGIC_GetState(void)
{
	return LOGIC_State;
}
// ----------------------------------------

static Int16U LOGIC_FindFallRate(Int16U Index)
{
	// Номинальные скорости спада Qrrtq в А/мкс ×10.
	static const Int16U Rates[] = {10, 15, 20, 50, 100, 150, 200, 300, 500, 600, 1000};
	const Int16U Last = sizeof(Rates) / sizeof(Rates[0]) - 1;
	return Rates[Index < Last ? Index : Last];
}
// ----------------------------------------

static Int16U LOGIC_FindFCROVUTrigOffset(Int16U RiseRate)
{
	switch(RiseRate)
	{
		case 200:
			return DataTable[REG_FCROVU_TOFFS_20];

		case 500:
			return DataTable[REG_FCROVU_TOFFS_50];

		case 1000:
			return DataTable[REG_FCROVU_TOFFS_100];

		case 2000:
			return DataTable[REG_FCROVU_TOFFS_200];

		default:
			return DataTable[REG_FCROVU_TOFFS_20];
	}
}
// ----------------------------------------


void LOGIC_StopPulse()
{
	LOGIC_StateRealTime = LSRT_None;
	LL_ResetOutputs();
	if(ScopeStarted)
	{
		ScopeStarted = FALSE;
		ScopeStopPending = TRUE;
	}
}
// ----------------------------------------

static void LOGIC_StartDriver()
{
	LL_DUT_Control(true);
	LOGIC_RealTimeCounter = 0;
	LOGIC_StateRealTime = LSRT_DirectPulseStart;
}
// ----------------------------------------

// TrigTime задаёт момент включения CROVU от начала обратного импульса.
bool LOGIC_GenerateSyncSequence(Int16U TrigTime, bool TimeX10)
{
	if(LOGIC_StateRealTime != LSRT_WaitForConfig || CONTROL_State != DS_InProcess)
		return false;

	Int16U RiseRate = DataTable[REG_DCU_I_RISE_RATE];
	Int16U VoltageRate = DataTable[REG_OSV_RATE];
	Int16U GateDelay = DataTable[REG_GATE_DRV_TURNON_DELAY];
	if(!RiseRate || !VoltageRate || MeasurementMode == MODE_DVDT_ONLY)
		return false;

	Int16U DriverOffUs = DRCUSettings.Current / RiseRate / 2;
	if(DriverOffUs < DC_DRIVER_OFF_DELAY_MIN)
		DriverOffUs = DC_DRIVER_OFF_DELAY_MIN;
	DriverOffTicks = DriverOffUs / TIMER4_uS;

	// В Qrrtq из длительности полки в мкс вычитается именно число тактов драйвера.
	Int16U Width = DataTable[REG_DCU_PULSE_WIDTH];
	Int16U SubtractUs = DC_TIME_DRU + DriverOffTicks;
	PlateTicks = Width > SubtractUs ? (Width - SubtractUs) / TIMER4_uS : 0;
	ReverseStopTicks = (CROVU_Voltage / VoltageRate + PRE_PROBE_TIME_US_CROVU) / TIMER4_uS
			+ OSV_ON_TIME / TIMER4_uS;
	CROVU_TrigTime = TrigTime;
	TqFastThyristor = TimeX10;
	// Сумма двух интервалов Qrrtq до и после переключения CSU_SYNC.
	FCROVU_TrigOffset = 2 * LOGIC_FindFCROVUTrigOffset(CROVU_VoltageRate);

	Int32U Mask = __get_PRIMASK();
	__disable_irq();
	if(CONTROL_State != DS_InProcess || LOGIC_State != LS_None || LOGIC_StateRealTime != LSRT_WaitForConfig ||
			PulseProblem || CONTROL_IsSafetyEvent())
	{
		__set_PRIMASK(Mask);
		return false;
	}

	LL_DCU_Sync(true);
	if(GateDelay)
	{
		LOGIC_StateRealTime = LSRT_GateDelay;
		LL_SetEventDelay(GateDelay, false);
	}
	else
		LOGIC_StartDriver();
	__set_PRIMASK(Mask);
	return true;
}
// ----------------------------------------

void LOGIC_PreciseEvent()
{
	if(CONTROL_State != DS_InProcess)
	{
		LL_StopPreciseEvent();
		return;
	}

	if(CONTROL_IsSafetyEvent())
	{
		CONTROL_SafetyTrip();
		return;
	}

	switch(LOGIC_StateRealTime)
	{
		case LSRT_DvDtSync:
			LL_CROVU_Sync(false);
			LOGIC_StateRealTime = LSRT_DvDtResultPause;
			LL_SetEventDelay(DVDT_RESULT_DELAY_US, false);
			return;

		case LSRT_DvDtResultPause:
			LOGIC_StateRealTime = LSRT_ReadDataReady;
			break;

		case LSRT_GateDelay:
			LOGIC_StartDriver();
			return;

		case LSRT_ReversePulseStart:
			LL_RCU_Sync(false);
			LL_DCU_Sync(true);
			LL_CROVU_Sync(true);
			if(FCROVU_TrigOffset)
			{
				LOGIC_StateRealTime = LSRT_WaitFCROVU;
				LL_SetEventDelay(FCROVU_TrigOffset, true);
				return;
			}
			/* fall through */
		case LSRT_WaitFCROVU:
			LL_FCROVU_Sync(true);
			LOGIC_StateRealTime = LSRT_ReversePulseStart;
			break;

		default:
			break;
	}
	LL_StopPreciseEvent();
}
// ----------------------------------------

void LOGIC_RealTime()
{
	if(CONTROL_State != DS_InProcess)
		return;

	if(LOGIC_StateRealTime != LSRT_DirectPulseStart && LOGIC_StateRealTime != LSRT_DirectPulseReady &&
			LOGIC_StateRealTime != LSRT_ReversePulseStart && LOGIC_StateRealTime != LSRT_ReadDataPause)
		return;

	if(CONTROL_IsSafetyEvent())
	{
		CONTROL_SafetyTrip();
		return;
	}

	if(LOGIC_StateRealTime == LSRT_DirectPulseStart)
	{
		if(LL_DCUReady() || LOGIC_ExtDeviceState.DCU.Emulate)
		{
			TimeReverseStart = LOGIC_RealTimeCounter + PlateTicks;
			LOGIC_StateRealTime = LSRT_DirectPulseReady;
		}
		else if(LOGIC_RealTimeCounter > DC_READY_TIMEOUT_DELAY / TIMER4_uS)
		{
			PulseProblem = PROBLEM_NO_DIRECT_CURRENT;
			LOGIC_StopPulse();
			return;
		}
	}

	if(LOGIC_RealTimeCounter == DriverOffTicks)
		LL_DUT_Control(false);

	if(LOGIC_StateRealTime == LSRT_DirectPulseReady && LOGIC_RealTimeCounter > TimeReverseStart)
	{
		LL_RCU_Sync(true);
		LL_SyncScope(true);
		LL_DUT_Control(false);
		LL_DCU_Sync(false);
		TimeReverseStop = LOGIC_RealTimeCounter + ReverseStopTicks;
		LOGIC_StateRealTime = LSRT_ReversePulseStart;
		if(!LL_StartPreciseEvent(CROVU_TrigTime, TqFastThyristor))
		{
			CONTROL_SafetyTrip();
			return;
		}
		if(!CROVU_TrigTime)
			LOGIC_PreciseEvent();
	}

	if(LOGIC_StateRealTime == LSRT_ReversePulseStart && LOGIC_RealTimeCounter >= TimeReverseStop)
	{
		DataTable[REG_DBG2] = TimeReverseStop;
		LL_CROVU_Sync(false);
		LL_FCROVU_Sync(false);
		LL_SyncScope(false);
		LL_DCU_Sync(false);
		LL_RCU_Sync(false);
		TimeBeforeDataRead = LOGIC_RealTimeCounter + RT_DATA_READ_DELAY / TIMER4_uS;
		LOGIC_StateRealTime = LSRT_ReadDataPause;
	}

	if(LOGIC_StateRealTime == LSRT_ReadDataPause && LOGIC_RealTimeCounter >= TimeBeforeDataRead)
		LOGIC_StateRealTime = LSRT_ReadDataReady;

	++LOGIC_RealTimeCounter;
}
// ----------------------------------------

void LOGIC_ResetState()
{
	LOGIC_ScopeResult = (ScopeResult){0};
	Qrr = (QrrSeries){0};
	Tq = (TqSeries){0};
	PulsesRemain = 0;
	PulseProblem = PROBLEM_NONE;
	LOGIC_StateRealTime = LSRT_None;
	LOGIC_RealTimeCounter = 0;
	LOGIC_State = LS_None;
}
// ----------------------------------------

static void LOGIC_CacheVariables()
{
	LOGIC_ExtDeviceState.CROVU.Emulate	= DataTable[REG_EMULATE_CROVU];
	LOGIC_ExtDeviceState.FCROVU.Emulate	= DataTable[REG_EMULATE_FCROVU];
	LOGIC_ExtDeviceState.DCU.Emulate	= DataTable[REG_EMULATE_DCU];
	LOGIC_ExtDeviceState.RCU.Emulate	= DataTable[REG_EMULATE_RCU];
	LOGIC_ExtDeviceState.SCOPE.Emulate	= DataTable[REG_EMULATE_SCOPE];
}
// ----------------------------------------

void LOGIC_FaultResetPrepare()
{
	LOGIC_CacheVariables();
	BHL_ResetError();
	LOGIC_State = LS_CLR_CROVU;
}
// ----------------------------------------

void LOGIC_PowerOnPrepare()
{
	LOGIC_CacheVariables();
	TimerNewTry = 0;
	Timeout = CONTROL_TimeCounter + TIMEOUT_HL_LOGIC_POWER_ON;
	LOGIC_State = LS_PON_CROVU;
}
// ----------------------------------------

static Boolean LOGIC_CheckSettings(const Int16U *Addresses, Int16U Count)
{
	for(Int16U i = 0; i < Count; ++i)
	{
		Int16U Address = Addresses[i];
		float Value = DataTable[Address];
		if(!(Value >= Constraint[Address].Min && Value <= Constraint[Address].Max && Value == (Int16U)Value))
			return FALSE;
	}
	return TRUE;
}
// ----------------------------------------

Boolean LOGIC_StartMeasurement(Int16U PulseCount, Int16U TrigTime, Boolean TimeX10)
{
	if(CONTROL_State != DS_Ready || LOGIC_State != LS_None || ScopeStopPending ||
			!PulseCount || CONTROL_IsSafetyEvent())
		return FALSE;

	static const Int16U CommonSettings[] =
	{
		REG_MODE, REG_OFF_STATE_VOLTAGE, REG_OSV_RATE, REG_LONG_TIMEOUT_IN_PROCESS
	};
	static const Int16U PulseSettings[] =
	{
		REG_DIRECT_CURRENT, REG_DCU_PULSE_WIDTH, REG_DCU_I_RISE_RATE, REG_CURRENT_FALL_RATE,
		REG_GATE_DRV_TURNON_DELAY, REG_DUT_TRIG_SOURCE, REG_RR_STOP_RCU_EN, REG_RR_STOP_RCU_DELAY,
		REG_FCROVU_TOFFS_20, REG_FCROVU_TOFFS_50, REG_FCROVU_TOFFS_100, REG_FCROVU_TOFFS_200,
		REG_FCROVU_I_SHORT, REG_TRR_DETECTION_MODE, REG_SCOPE_IRR_LOW_AMPL, REG_IRR_MIN,
		REG_CALIBRATION_PROCESS, REG_RCU_CURRENT_CALIBRATION, REG_PULSE_TO_PULSE_LONG
	};

	if(!LOGIC_CheckSettings(CommonSettings, sizeof(CommonSettings) / sizeof(CommonSettings[0])))
		return FALSE;

	if(DataTable[REG_MODE] == MODE_DVDT_ONLY)
	{
		if(PulseCount != 1)
			return FALSE;
	}
	else if(DataTable[REG_DCU_I_RISE_RATE] == 0 ||
			!LOGIC_CheckSettings(PulseSettings, sizeof(PulseSettings) / sizeof(PulseSettings[0])))
		return FALSE;

	LOGIC_StopPulse();
	LOGIC_ResetState();
	CONTROL_ResetData();
	BHL_ResetError();
	PulsesRemain = PulseCount;
	MeasurementSinglePulse = PulseCount == 1;
	MeasurementTrigTime = TrigTime;
	MeasurementTimeX10 = TimeX10;

	Int64U Now = CONTROL_TimeCounter;
	PulseToPulsePause = Now + DELAY_COMMUTATION;
	GeneralTimeout = Now + (Int64U)DataTable[REG_LONG_TIMEOUT_IN_PROCESS] * 1000;
	LOGIC_State = LS_WaitCommutation;
	CONTROL_SetDeviceState(DS_InProcess, SS_None);
	return TRUE;
}
// ----------------------------------------

Boolean LOGIC_StartQrr(Boolean SinglePulse)
{
	if(DataTable[REG_MODE] != MODE_QRR_ONLY)
		return FALSE;

	float Current = DataTable[REG_DIRECT_CURRENT];
	float RateIndex = DataTable[REG_CURRENT_FALL_RATE];
	Boolean Calibration = DataTable[REG_CALIBRATION_PROCESS] == 1;
	float CalibrationTime = DataTable[REG_RCU_CURRENT_CALIBRATION];
	if(!(Current >= DIRECT_CURRENT_MIN && Current <= DRCU_CURRENT_MAX) ||
			!(RateIndex >= REVERSE_RATE_MIN && RateIndex <= REVERSE_RATE_MAX && RateIndex == (Int16U)RateIndex) ||
			(Calibration && !(CalibrationTime >= 0 && CalibrationTime <= RCU_CALIBRATION_TIME_MAX)))
		return FALSE;

	Int16U ZeroPoint = (Int32U)(Int16U)Current * 10 / LOGIC_FindFallRate((Int16U)RateIndex);
	Int16U TrigTime;
	if(Calibration && CalibrationTime > 0)
		TrigTime = ZeroPoint + (Int16U)CalibrationTime;
	else if(ZeroPoint > FALL_MAX_TIME)
		TrigTime = ZeroPoint + FALL_MAX_TIME;
	else
		TrigTime = ZeroPoint * 2 + FALL_DOP_TIME;

	if(TrigTime < FALL_MIN_TIME)
		TrigTime = FALL_MIN_TIME;

	Int16U Count = SinglePulse ? 1 : (Calibration ? QRR_CAL_COUNTER : QRR_AVG_COUNTER);
	if(!LOGIC_StartMeasurement(Count, TrigTime, FALSE))
		return FALSE;

	if(Calibration && CalibrationTime > 0)
	{
		DataTable[REG_DBG_DC_ZERO] = ZeroPoint;
		DataTable[REG_DBG_RC_MAX] = TrigTime;
	}
	return TRUE;
}
// ----------------------------------------

Boolean LOGIC_StartQrrTq(Boolean SinglePulse)
{
	if(DataTable[REG_MODE] != MODE_QRR_TQ)
		return FALSE;

	float Current = DataTable[REG_DIRECT_CURRENT];
	float RateIndex = DataTable[REG_CURRENT_FALL_RATE];
	float VoltageRate = DataTable[REG_OSV_RATE];
	float SingleDelay = DataTable[REG_TRIG_TIME];
	if(!(Current >= DIRECT_CURRENT_MIN && Current <= DRCU_CURRENT_MAX) ||
			!(RateIndex >= REVERSE_RATE_MIN && RateIndex <= REVERSE_RATE_MAX && RateIndex == (Int16U)RateIndex) ||
			!(VoltageRate >= OSV_RATE_MIN && VoltageRate <= OSV_RATE_MAX) ||
			(SinglePulse && !(SingleDelay >= TQ_SINGLE_PULSE_MIN && SingleDelay <= TQ_SINGLE_PULSE_MAX)))
		return FALSE;

	float Offset;
	switch((Int16U)(VoltageRate * 10))
	{
		case 500:
			Offset = DataTable[REG_TQ_TOFFS_50];
			break;
		case 1000:
			Offset = DataTable[REG_TQ_TOFFS_100];
			break;
		case 2000:
			Offset = DataTable[REG_TQ_TOFFS_200];
			break;
		default:
			Offset = DataTable[REG_TQ_TOFFS_20];
			break;
	}
	if(!(Offset >= 0 && Offset <= MAX_TQ_OFFSET))
		return FALSE;

	Int16U ZeroPoint = (Int32U)(Int16U)Current * 10 / LOGIC_FindFallRate((Int16U)RateIndex);
	Int16U AdjustedZero = ZeroPoint > (Int16U)Offset ? ZeroPoint - (Int16U)Offset : 0;
	Int16U Delay = AdjustedZero + (SinglePulse ? (Int16U)SingleDelay : TQ_FIRST_PROBE);
	if(!LOGIC_StartMeasurement(SinglePulse ? 1 : UNIT_TQ_MEASURE_PULSES, Delay, FALSE))
		return FALSE;

	Tq.CurrentZero = ZeroPoint;
	Tq.AdjustedZero = AdjustedZero;
	return TRUE;
}
// ----------------------------------------

static void LOGIC_TrimTqDelay(Boolean Increase)
{
	if(Increase)
		MeasurementTrigTime += Tq.LastHalf;
	else
		MeasurementTrigTime = MeasurementTrigTime > Tq.LastHalf ? MeasurementTrigTime - Tq.LastHalf : 0;

	Tq.LastHalf >>= 1;
	DataTable[REG_DBG] = MeasurementTrigTime;

	// В быстром режиме Qrrtq ограничивает поиск фактической расчётной точкой нуля.
	if(MeasurementTimeX10 && MeasurementTrigTime < Tq.CurrentZero * 10U)
		MeasurementTrigTime = Tq.CurrentZero * 10U;
}
// ----------------------------------------

// Вызывается после учёта текущего импульса в счётчиках серии.
static Int16U LOGIC_ContinueTqSearch(Boolean DeviceTriggered)
{
	if(Tq.MaxTimeActive)
	{
		Tq.MaxTimeActive = FALSE;
		if(DeviceTriggered)
		{
			PulsesRemain = 0;
			return PROBLEM_DEVICE_TRIGGERED;
		}
	}

	if(PulsesRemain)
	{
		if(PulsesRemain + 1 == UNIT_TQ_MEASURE_PULSES)
		{
			if(DeviceTriggered)
			{
				MeasurementTrigTime = Tq.AdjustedZero + TQ_MAX_TIME;
				Tq.LastHalf = TQ_MAX_TIME >> 1;
				Tq.MaxTimeActive = TRUE;
			}
			else
			{
				MeasurementTimeX10 = TRUE;
				--PulsesRemain;
				MeasurementTrigTime = (Tq.AdjustedZero + TQ_FIRST_PROBE) * 10;
				Tq.LastHalf = (TQ_FIRST_PROBE * 10) >> 1;
				LOGIC_TrimTqDelay(FALSE);
			}
		}
		else
			LOGIC_TrimTqDelay(DeviceTriggered);
	}
	else if(DataTable[REG_PULSES_COUNTER] < UNIT_MAX_NUM_OF_PULSES)
	{
		if(DeviceTriggered)
		{
			Tq.FinalIncrease = TRUE;
			PulsesRemain = 1;
			++MeasurementTrigTime;
		}
		else if(!Tq.FinalIncrease && MeasurementTrigTime)
		{
			PulsesRemain = 1;
			--MeasurementTrigTime;
		}
	}

	return !PulsesRemain && DeviceTriggered ? PROBLEM_DEVICE_TRIGGERED : PROBLEM_NONE;
}
// ----------------------------------------

static Int16U LOGIC_ScopeCurrentScale()
{
	if(MeasurementMode != MODE_QRR_ONLY || DataTable[REG_PULSES_COUNTER] == 0)
		return DRCUSettings.Current;

	Int16U LowScale = DataTable[REG_SCOPE_IRR_LOW_AMPL];
	Int16U Current = Qrr.UseLowScale ? LowScale : Qrr.FirstIrr / 10;
	DataTable[REG_DBG_READ_CURRENT_SCALE] = Current;

	if(Current <= LowScale)
		return LowScale;
	if(Current < EP_MIN_SCALE)
		return EP_MIN_SCALE;
	return Current > EP_MAX_SCALE ? EP_MAX_SCALE : Current;
}
// ----------------------------------------

static Int16U LOGIC_CollectQrr()
{
	const ScopeResult *Result = &LOGIC_ScopeResult;
	Boolean First = DataTable[REG_PULSES_COUNTER] == 0;
	Boolean CanUseLowScale = MeasurementMode == MODE_QRR_ONLY && First &&
			!MeasurementSinglePulse && PulsesRemain > 1;

	if(!LOGIC_ExtDeviceState.SCOPE.Emulate)
	{
		if(Result->Problem)
		{
			if(!CanUseLowScale || Result->Problem != PROBLEM_CALC_IRR - PROBLEM_CALC_NONE)
				return PROBLEM_CALC_NONE + Result->Problem;
			Qrr.UseLowScale = TRUE;
		}
		else if(Result->Irr > (Int32U)Result->Idc * IRR_TO_HIGH && !DataTable[REG_CALIBRATION_PROCESS])
			return PROBLEM_IRR_TO_HIGH;
		else if(MeasurementMode == MODE_QRR_ONLY && Result->Irr < DataTable[REG_IRR_MIN] * 10)
		{
			if(!CanUseLowScale)
				return PROBLEM_IRR_TO_LOW;
			Qrr.UseLowScale = TRUE;
		}
		else if(Result->Idc > (Int32U)DRCUSettings.Current * ID_TO_HIGH / 100)
			return PROBLEM_ID_TO_HIGH;
		else if(MeasurementMode == MODE_QRR_TQ && Result->Vr_min > VR_MIN_HIGH)
			return PROBLEM_HIGH_VR_MIN;
	}

	if(MeasurementMode == MODE_QRR_TQ)
	{
		Tq.Time = (Int16U)(Result->ZeroV - Result->ZeroI);
		Tq.Vd = Result->Vd;
		Tq.Vr_min = Result->Vr_min;
	}

	if(First)
	{
		Qrr.FirstIrr = Result->Irr;
		Qrr.Idc = Result->Idc;
		Qrr.dIdt = Result->dIdt;
	}

	if(!First || MeasurementSinglePulse)
	{
		Qrr.SumIrr += Result->Irr;
		Qrr.SumTrr += Result->Trr;
		Qrr.SumTs += Result->Ts;
		Qrr.SumTf += Result->Tf;
		Qrr.SumQrr += Result->Qrr;
		++Qrr.AverageCount;
	}

	Qrr.EPTimeFract = Result->EPTimeFract;
	Qrr.EPTimeFractCnt = Result->EPTimeFractCnt;
	return PROBLEM_NONE;
}
// ----------------------------------------

static void LOGIC_SaveQrrResults()
{
	Int16U Count = Qrr.AverageCount ? Qrr.AverageCount : 1;
	Int32U Irr = Qrr.SumIrr / Count;
	Int32U Trr = Qrr.SumTrr / Count;
	Int32U IntegralQrr = Qrr.SumQrr / Count;
	// Сохраняем формулу Qrrtq и делим число на слова до записи во float.
	Int32U CalcQrr = (((Int64U)Irr * 10 * Trr) >> 1) / 100;

	if(MeasurementMode == MODE_QRR_TQ)
	{
		DataTable[REG_RES_TQ] = Tq.Time;
		DataTable[REG_RES_VD] = Tq.Vd;
		DataTable[REG_RES_REVVOLT] = (Int16U)Tq.Vr_min;
	}

	DataTable[REG_RES_QRR] = CalcQrr & 0xFFFF;
	DataTable[REG_RES_QRR_32B] = CalcQrr >> 16;
	DataTable[REG_RES_QRR_INT] = IntegralQrr & 0xFFFF;
	DataTable[REG_RES_QRR_INT_32B] = IntegralQrr >> 16;
	DataTable[REG_RES_IRR] = Irr;
	DataTable[REG_RES_TRR] = Trr;
	DataTable[REG_RES_IDC] = Qrr.Idc;
	DataTable[REG_RES_DIDT] = Qrr.dIdt;
	DataTable[REG_RES_TS] = Qrr.SumTs / Count;
	DataTable[REG_RES_TF] = Qrr.SumTf / Count;
	DataTable[REG_EP_ELEMENT_FRACT] = Qrr.EPTimeFract;
	DataTable[REG_EP_STEP_FRACT_CNT] = Qrr.EPTimeFractCnt;
}
// ----------------------------------------

static void LOGIC_ConfigurePrepare()
{
	DUTTriggeredByCROVU = FALSE;
	LOGIC_StateRealTime = LSRT_WaitForConfig;
	LOGIC_CacheVariables();
	MeasurementMode = DataTable[REG_MODE];
	CROVU_Voltage = DataTable[REG_OFF_STATE_VOLTAGE];
	CROVU_VoltageRate = DataTable[REG_OSV_RATE] * 10;
	CROVU_StartConfig = TRUE;

	if(MeasurementMode != MODE_DVDT_ONLY)
	{
		DRCUSettings.Current = DataTable[REG_DIRECT_CURRENT];
		DRCUSettings.CurrentRateNum = DataTable[REG_CURRENT_FALL_RATE];
		// Нейтральные поправки RCU. Коэффициент усиления тока в тысячных долях.
		DRCUSettings.V_Offset = 0;
		DRCUSettings.V_K = 0;
		DRCUSettings.V_K2 = 0;
		DRCUSettings.I_Ctrl_Offset = 0;
		DRCUSettings.I_Ctrl_K = 1000;

		FCROVU_IShortCircuit = DataTable[REG_FCROVU_I_SHORT];
		if(!FCROVU_IShortCircuit)
			FCROVU_IShortCircuit = DRCUSettings.Current / 2;
	}

	Timeout = CONTROL_TimeCounter + TIMEOUT_HL_PRE_CONF_LOGIC;
	LOGIC_State = LS_CFG_WaitReady;
}
// ----------------------------------------

void LOGIC_PowerOffPrepare()
{
	LOGIC_CacheVariables();
	LOGIC_State = LS_POFF_CROVU;
}
// ----------------------------------------

static Boolean LOGIC_UpdateDeviceState(Boolean PowerOn)
{
	if(!CMN_UpdateNodeState(REG_CROVU_NODE_ID, &LOGIC_ExtDeviceState.CROVU))
		return FALSE;

	if(!CMN_UpdateNodeState(REG_FCROVU_NODE_ID, &LOGIC_ExtDeviceState.FCROVU))
		return FALSE;

	if(!CMN_UpdateNodeState(REG_DCU_NODE_ID, &LOGIC_ExtDeviceState.DCU))
		return FALSE;

	if(!CMN_UpdateNodeState(REG_RCU_NODE_ID, &LOGIC_ExtDeviceState.RCU))
		return FALSE;

	if(LOGIC_ExtDeviceState.SCOPE.Emulate || (PowerOn && CONTROL_TimeCounter < TimerNewTry))
		return TRUE;

	Int16U State;
	if(OSC_ReadState(&State, PowerOn))
	{
		LOGIC_ExtDeviceState.SCOPE.State = State;
		TimerNewTry = 0;
	}
	else if(PowerOn)
	{
		// При включении осциллограф может ещё загружаться.
		LOGIC_ExtDeviceState.SCOPE.State = DS_SCOPE_DUMMY;
		TimerNewTry = CONTROL_TimeCounter + TIMEOUT_HL_LOGIC;
	}
	else
	{
		LOGIC_State = LS_Error;
		return FALSE;
	}
	return TRUE;
}
// ----------------------------------------

static void LOGIC_ReadFault(Int16U Reason, Int16U Detail)
{
	CONTROL_SwitchToFault(Reason);
	DataTable[REG_FAULT_REASON_EXT] = Detail;
	LOGIC_State = LS_Error;
}
// ----------------------------------------

static Boolean LOGIC_StartDvDtPulse()
{
	Int16U SyncTime = (Int32U)CROVU_Voltage * 10 / CROVU_VoltageRate + PRE_PROBE_TIME_US_CROVU;

	Int32U Mask = __get_PRIMASK();
	__disable_irq();
	if(PulseProblem || CONTROL_IsSafetyEvent())
	{
		__set_PRIMASK(Mask);
		return FALSE;
	}

	if(LOGIC_ExtDeviceState.CROVU.Emulate)
		LOGIC_StateRealTime = LSRT_ReadDataReady;
	else
	{
		LOGIC_StateRealTime = LSRT_DvDtSync;
		LL_CROVU_Sync(true);
		LL_SetEventDelay(SyncTime, false);
	}
	__set_PRIMASK(Mask);
	return TRUE;
}
// ----------------------------------------

static void LOGIC_FinishMeasurement(Int16U Result)
{
	Int32U Mask = __get_PRIMASK();
	__disable_irq();
	if(CONTROL_IsSafetyEvent())
	{
		__set_PRIMASK(Mask);
		CONTROL_FinishedWithProblem(PROBLEM_SAFETY);
		return;
	}

	LOGIC_StopPulse();
	PulsesRemain = 0;
	LOGIC_State = LS_None;
	DataTable[REG_OP_RESULT] = Result;
	CONTROL_SetDeviceState(DS_Ready, SS_None);
	__set_PRIMASK(Mask);
}
// ----------------------------------------

static void LOGIC_ReadDvDtResult()
{
	Int16U Result = OPRESULT_OK;
	if(!LOGIC_ExtDeviceState.CROVU.Emulate &&
			!BHL_ReadRegister(DataTable[REG_CROVU_NODE_ID], COMM_REG_OP_RESULT, &Result))
	{
		LOGIC_ReadFault(FAULT_PROTOCOL, FAULTEX_READ_TIMEOUT);
		return;
	}

	LOGIC_FinishMeasurement(Result);
}
// ----------------------------------------

static void LOGIC_LogData()
{
	Int16U Index = CONTROL_ValDiag_Counter;
	if(Index >= UNIT_MAX_NUM_OF_PULSES)
		return;

	const ScopeResult *Result = &LOGIC_ScopeResult;
	CONTROL_ValDiag[0][Index] = Result->DeviceTriggered ? 1 : 0;
	CONTROL_ValDiag[1][Index] = CROVU_TrigTime * (TqFastThyristor ? 1 : 10);
	CONTROL_ValDiag[2][Index] = Result->Irr;
	CONTROL_ValDiag[3][Index] = Result->Trr;
	CONTROL_ValDiag[4][Index] = Result->Qrr > INT16U_MAX ? 0 : (Int16U)Result->Qrr;
	CONTROL_ValDiag[5][Index] = Result->Idc;
	CONTROL_ValDiag[6][Index] = Result->ZeroI;
	CONTROL_ValDiag[7][Index] = Result->ZeroV;
	CONTROL_ValDiag[8][Index] = Result->dIdt;
	++CONTROL_ValDiag_Counter;
}
// ----------------------------------------

static Boolean LOGIC_ReadScopePlots()
{
	Int16U CurrentCount = 0, VoltageCount = 0;
	Boolean ReadOK = OSC_ReadPlot(EP_SCOPE_IDC, CONTROL_Values_1, SCOPE_VALUES_SIZE, &CurrentCount);
	if(ReadOK && MeasurementMode == MODE_QRR_TQ && CONTROL_State == DS_InProcess &&
			!PulseProblem && !CONTROL_IsSafetyEvent())
		ReadOK = OSC_ReadPlot(EP_SCOPE_VD, CONTROL_Values_2, SCOPE_VALUES_SIZE, &VoltageCount);

	if(CONTROL_State != DS_InProcess)
	{
		if(CONTROL_State == DS_Fault)
			LOGIC_State = LS_Error;
		return FALSE;
	}

	if(PulseProblem || CONTROL_IsSafetyEvent())
	{
		CONTROL_FinishedWithProblem(PROBLEM_SAFETY);
		return FALSE;
	}

	// Публикуем длины после чтения всех запрошенных массивов.
	if(ReadOK)
	{
		CONTROL_Values_1_Counter = CurrentCount;
		CONTROL_Values_2_Counter = VoltageCount;
	}
	return ReadOK;
}
// ----------------------------------------

void LOGIC_Process()
{
	if(PulseProblem)
	{
		Int16U Problem = CONTROL_IsSafetyEvent() ? PROBLEM_SAFETY : PulseProblem;
		PulseProblem = PROBLEM_NONE;
		if(CONTROL_State == DS_InProcess)
			CONTROL_FinishedWithProblem(Problem);
		return;
	}

	if(ScopeStopPending)
	{
		ScopeStopPending = FALSE;
		OSC_Call(ACT_SCOPE_STOP_TEST, TRUE);
	}

	if((CONTROL_State == DS_InProcess || CONTROL_State == DS_PowerOn) && CONTROL_IsSafetyEvent())
	{
		CONTROL_FinishedWithProblem(PROBLEM_SAFETY);
		return;
	}

	if(CONTROL_State == DS_InProcess)
	{
		Int64U Now = CONTROL_TimeCounter;
		if(Now >= GeneralTimeout)
		{
			LOGIC_StopPulse();
			if(DataTable[REG_DIAG_ALLOW] == 1)
			{
				DataTable[REG_LOGIC_STATE] = LOGIC_State;
				STF_SaveDiagData();
			}
			CONTROL_SwitchToFault(FAULT_TIMEOUT_GENERAL);
			LOGIC_State = LS_Error;
			return;
		}

		if(LOGIC_State == LS_WaitCommutation && Now >= PulseToPulsePause)
			LOGIC_ConfigurePrepare();

		if(LOGIC_State == LS_None && LOGIC_StateRealTime == LSRT_WaitForConfig && Now >= PulseToPulsePause)
		{
			Boolean Started = MeasurementMode == MODE_DVDT_ONLY ? LOGIC_StartDvDtPulse() :
					LOGIC_GenerateSyncSequence(MeasurementTrigTime, MeasurementTimeX10);
			if(!Started)
			{
				if(CONTROL_IsSafetyEvent())
					CONTROL_FinishedWithProblem(PROBLEM_SAFETY);
				else
				{
					CONTROL_SwitchToFault(FAULT_LOGIC_GENERAL);
					LOGIC_State = LS_Error;
				}
			}
			return;
		}
	}

	if(LOGIC_StateRealTime == LSRT_ReadDataReady && LOGIC_State == LS_None)
	{
		if(MeasurementMode == MODE_DVDT_ONLY)
		{
			BHL_ResetError();
			LOGIC_ReadDvDtResult();
			return;
		}
		Timeout = CONTROL_TimeCounter + TIMEOUT_HL_LOGIC_SHORT;
		LOGIC_State = LS_READ_CROVU;
	}

	if(LOGIC_State == LS_None || LOGIC_State == LS_Error || LOGIC_State == LS_WaitCommutation)
		return;

	Boolean PowerOn = LOGIC_State >= LS_PON_CROVU && LOGIC_State <= LS_PON_WaitStates;
	if(PowerOn && LOGIC_State != LS_PON_WaitStates && CONTROL_TimeCounter >= Timeout)
	{
		CONTROL_SwitchToFault(FAULT_LOGIC_GENERAL);
		DataTable[REG_FAULT_REASON_EXT] = FAULTEX_PON_TIMEOUT;
		LOGIC_State = LS_Error;
		return;
	}

	BHL_ResetError();
	if(LOGIC_State != LS_READ_SCOPE && !LOGIC_UpdateDeviceState(PowerOn))
	{
		if(LOGIC_State != LS_Error)
		{
			CONTROL_SwitchToFault(FAULT_PROTOCOL);
			LOGIC_State = LS_Error;
		}
		return;
	}

	// Опрос узлов мог занять время. Проверяем разрешение перед следующим действием.
	if((CONTROL_State == DS_InProcess || CONTROL_State == DS_PowerOn) && CONTROL_IsSafetyEvent())
	{
		CONTROL_FinishedWithProblem(PROBLEM_SAFETY);
		return;
	}

	switch(LOGIC_State)
	{
		case LS_CLR_CROVU:
			CMN_ResetNodeFault(REG_CROVU_NODE_ID, &LOGIC_ExtDeviceState.CROVU, &LOGIC_State, LS_CLR_FCROVU);
			break;

		case LS_CLR_FCROVU:
			CMN_ResetNodeFault(REG_FCROVU_NODE_ID, &LOGIC_ExtDeviceState.FCROVU, &LOGIC_State, LS_CLR_DCU);
			break;

		case LS_CLR_DCU:
			CMN_ResetNodeFault(REG_DCU_NODE_ID, &LOGIC_ExtDeviceState.DCU, &LOGIC_State, LS_CLR_RCU);
			break;

		case LS_CLR_RCU:
			CMN_ResetNodeFault(REG_RCU_NODE_ID, &LOGIC_ExtDeviceState.RCU, &LOGIC_State, LS_CLR_SCOPE);
			break;

		case LS_CLR_SCOPE:
			if(LOGIC_ExtDeviceState.SCOPE.Emulate || LOGIC_ExtDeviceState.SCOPE.State != CDS_Fault ||
					OSC_Call(COMM_ACT_FAULT_CLEAR, FALSE))
				LOGIC_State = LS_None;
			else
				LOGIC_State = LS_Error;
			break;

		case LS_PON_CROVU:
			CMN_NodePowerOn(REG_CROVU_NODE_ID, &LOGIC_ExtDeviceState.CROVU, &LOGIC_State,
					FAULT_LOGIC_CROVU, LS_PON_FCROVU);
			break;

		case LS_PON_FCROVU:
			CMN_NodePowerOn(REG_FCROVU_NODE_ID, &LOGIC_ExtDeviceState.FCROVU, &LOGIC_State,
					FAULT_LOGIC_FCROVU, LS_PON_DCU);
			break;

		case LS_PON_DCU:
			CMN_NodePowerOn(REG_DCU_NODE_ID, &LOGIC_ExtDeviceState.DCU, &LOGIC_State,
					FAULT_LOGIC_DCU, LS_PON_RCU);
			break;

		case LS_PON_RCU:
			CMN_NodePowerOn(REG_RCU_NODE_ID, &LOGIC_ExtDeviceState.RCU, &LOGIC_State,
					FAULT_LOGIC_RCU, LS_PON_SCOPE);
			break;

		case LS_PON_SCOPE:
			if(!LOGIC_ExtDeviceState.SCOPE.Emulate)
			{
				switch(LOGIC_ExtDeviceState.SCOPE.State)
				{
					case CDS_Fault:
						if(!OSC_Call(COMM_ACT_FAULT_CLEAR, FALSE))
						{
							LOGIC_State = LS_Error;
							return;
						}
						break;
					case CDS_Disabled:
						CONTROL_SwitchToFault(FAULT_LOGIC_SCOPE);
						DataTable[REG_FAULT_REASON_EXT] = FAULTEX_PON_WRONG_STATE;
						LOGIC_State = LS_Error;
						return;
					case CDS_InProcess:
						if(!OSC_Call(ACT_SCOPE_STOP_TEST, FALSE))
						{
							LOGIC_State = LS_Error;
							return;
						}
						break;
				}
			}
			Timeout = CONTROL_TimeCounter + TIMEOUT_HL_LOGIC_POWER_ON;
			LOGIC_State = LS_PON_WaitStates;
			break;

		case LS_PON_WaitStates:
			CMN_WaitNodesReadyPowerOn(CONTROL_TimeCounter, Timeout, &LOGIC_ExtDeviceState, &LOGIC_State);
			break;

		case LS_CFG_WaitReady:
			CMN_WaitNodesReadyPreConfig(CONTROL_TimeCounter, Timeout, &LOGIC_ExtDeviceState, &LOGIC_State, LS_CFG_CROVU);
			break;

		case LS_CFG_CROVU:
		{
			if(LOGIC_ExtDeviceState.CROVU.Emulate || MeasurementMode == MODE_QRR_ONLY)
				LOGIC_State = MeasurementMode == MODE_DVDT_ONLY ? LS_None : LS_CFG_FCROVU;
			else
			{
				Int16U Node = DataTable[REG_CROVU_NODE_ID];
				if(CROVU_StartConfig)
				{
					if(BHL_WriteRegister(Node, REG_CROVU_DESIRED_VOLTAGE, CROVU_Voltage) &&
							BHL_WriteRegister(Node, REG_CROVU_VOLTAGE_RATE, CROVU_VoltageRate) &&
							BHL_WriteRegister(Node, REG_CROVU_CSU_VOLTAGE, 0) &&
							BHL_Call(Node, ACT_CROVU_APPLY_SETTINGS))
						CROVU_StartConfig = FALSE;
				}
				else if(LOGIC_ExtDeviceState.CROVU.State == CDS_Ready && BHL_Call(Node, ACT_CROVU_ENABLE_EXT_SYNC))
					LOGIC_State = MeasurementMode == MODE_DVDT_ONLY ? LS_None : LS_CFG_FCROVU;
			}
			break;
		}

		case LS_CFG_FCROVU:
		{
			if(!LOGIC_ExtDeviceState.FCROVU.Emulate && MeasurementMode != MODE_QRR_ONLY)
			{
				Int16U Node = DataTable[REG_FCROVU_NODE_ID];
				if(!BHL_WriteRegister(Node, REG_FCROVU_V_RATE_VALUE, CROVU_VoltageRate) ||
						!BHL_WriteRegister(Node, REG_FCROVU_I_SHORT_CIRCUIT, FCROVU_IShortCircuit) ||
						!BHL_Call(Node, ACT_FCROVU_CONFIG))
					break;
			}
			Timeout = CONTROL_TimeCounter + TIMEOUT_HL_LOGIC;
			LOGIC_State = LS_CFG_DCU;
			break;
		}

		case LS_CFG_DCU:
			CMN_ConfigDRCU(REG_DCU_NODE_ID, &LOGIC_ExtDeviceState.DCU, &DRCUSettings, &LOGIC_State, LS_CFG_RCU,
					CONTROL_TimeCounter, Timeout, FAULT_LOGIC_DCU);
			break;

		case LS_CFG_RCU:
			CMN_ConfigDRCU(REG_RCU_NODE_ID, &LOGIC_ExtDeviceState.RCU, &DRCUSettings, &LOGIC_State, LS_CFG_SCOPE,
					CONTROL_TimeCounter, Timeout, FAULT_LOGIC_RCU);
			break;

		case LS_CFG_SCOPE:
			if(!LOGIC_ExtDeviceState.SCOPE.Emulate)
			{
				if(CONTROL_TimeCounter >= Timeout)
				{
					CONTROL_SwitchToFault(FAULT_LOGIC_SCOPE);
					DataTable[REG_FAULT_REASON_EXT] = FAULTEX_CFG_TIMEOUT;
					LOGIC_State = LS_Error;
					break;
				}

				Int16U ScopeState = LOGIC_ExtDeviceState.SCOPE.State;
				if(ScopeState != CDS_None && ScopeState != CDS_InProcess)
					break;

				Int16U SamplingTime = (Int32U)DRCUSettings.Current * 10 / LOGIC_FindFallRate(DRCUSettings.CurrentRateNum);
				Int16U CurrentScale = LOGIC_ScopeCurrentScale();
				DataTable[REG_DBG_WRITE_SAMLING_TIME] = SamplingTime;
				DataTable[REG_DBG_WRITE_CURRENT_SCALE] = CurrentScale;

				if(ScopeState == CDS_InProcess && !OSC_Call(ACT_SCOPE_STOP_TEST, FALSE))
				{
					LOGIC_State = LS_Error;
					break;
				}

				// Даже при потере ответа на START осциллограф мог начать регистрацию.
				ScopeStarted = TRUE;
				if(!OSC_Configure(MeasurementMode, CurrentScale, SamplingTime))
				{
					LOGIC_State = LS_Error;
					break;
				}
			}

			Timeout = CONTROL_TimeCounter + TIMEOUT_HL_LOGIC;
			LOGIC_State = LS_CFG_WaitStates;
			break;

		case LS_CFG_WaitStates:
			CMN_WaitNodesReadyConfig(CONTROL_TimeCounter, Timeout, &LOGIC_ExtDeviceState, &LOGIC_State,
					MeasurementMode == MODE_QRR_ONLY);
			break;

		case LS_POFF_CROVU:
			CMN_NodePowerOff(REG_CROVU_NODE_ID, &LOGIC_ExtDeviceState.CROVU, &LOGIC_State,
					FAULT_LOGIC_CROVU, LS_POFF_FCROVU);
			break;

		case LS_POFF_FCROVU:
			CMN_NodePowerOff(REG_FCROVU_NODE_ID, &LOGIC_ExtDeviceState.FCROVU, &LOGIC_State,
					FAULT_LOGIC_FCROVU, LS_POFF_DCU);
			break;

		case LS_POFF_DCU:
			CMN_NodePowerOff(REG_DCU_NODE_ID, &LOGIC_ExtDeviceState.DCU, &LOGIC_State,
					FAULT_LOGIC_DCU, LS_POFF_RCU);
			break;

		case LS_POFF_RCU:
			CMN_NodePowerOff(REG_RCU_NODE_ID, &LOGIC_ExtDeviceState.RCU, &LOGIC_State,
					FAULT_LOGIC_RCU, LS_POFF_SCOPE);
			break;

		case LS_POFF_SCOPE:
			if(LOGIC_ExtDeviceState.SCOPE.Emulate || LOGIC_ExtDeviceState.SCOPE.State != CDS_InProcess ||
					OSC_Call(ACT_SCOPE_STOP_TEST, FALSE))
				LOGIC_State = LS_None;
			else
				LOGIC_State = LS_Error;
			break;

		case LS_READ_CROVU:
		{
			if(LOGIC_ExtDeviceState.CROVU.Emulate || MeasurementMode == MODE_QRR_ONLY)
			{
				LOGIC_State = LS_READ_FCROVU;
				break;
			}

			Int16U State = LOGIC_ExtDeviceState.CROVU.State;
			if(State == CDS_Fault)
				LOGIC_ReadFault(FAULT_LOGIC_CROVU, FAULTEX_READ_WRONG_STATE);
			else if(State == CDS_Ready)
			{
				Int16U Result;
				if(BHL_ReadRegister(DataTable[REG_CROVU_NODE_ID], COMM_REG_OP_RESULT, &Result))
				{
					if(Result == OPRESULT_NONE)
						LOGIC_ReadFault(FAULT_LOGIC_CROVU, FAULTEX_READ_WRONG_STATE);
					else
					{
						DUTTriggeredByCROVU = Result != OPRESULT_OK;
						LOGIC_State = LS_READ_FCROVU;
					}
				}
			}
			else if(CONTROL_TimeCounter >= Timeout)
				LOGIC_ReadFault(FAULT_LOGIC_CROVU, FAULTEX_READ_TIMEOUT);
			break;
		}

		case LS_READ_FCROVU:
			if(LOGIC_ExtDeviceState.FCROVU.Emulate || MeasurementMode == MODE_QRR_ONLY ||
					LOGIC_ExtDeviceState.FCROVU.State == CDS_Ready)
				LOGIC_State = LS_READ_DCU;
			else if(LOGIC_ExtDeviceState.FCROVU.State == CDS_Fault)
				LOGIC_ReadFault(FAULT_LOGIC_FCROVU, FAULTEX_READ_WRONG_STATE);
			else if(CONTROL_TimeCounter >= Timeout)
				LOGIC_ReadFault(FAULT_LOGIC_FCROVU, FAULTEX_READ_TIMEOUT);
			break;

		case LS_READ_DCU:
			if(!LOGIC_ExtDeviceState.DCU.Emulate && LOGIC_ExtDeviceState.DCU.State == CDS_Fault)
				LOGIC_ReadFault(FAULT_LOGIC_DCU, FAULTEX_READ_WRONG_STATE);
			else
				LOGIC_State = LS_READ_RCU;
			break;

		case LS_READ_RCU:
			if(!LOGIC_ExtDeviceState.RCU.Emulate && LOGIC_ExtDeviceState.RCU.State == CDS_Fault)
				LOGIC_ReadFault(FAULT_LOGIC_RCU, FAULTEX_READ_WRONG_STATE);
			else
				LOGIC_State = LS_READ_SCOPE;
			break;

		case LS_READ_SCOPE:
		{
			if(LOGIC_ExtDeviceState.SCOPE.Emulate)
				LOGIC_ScopeResult = (ScopeResult){0};
			else
			{
				if(CONTROL_TimeCounter >= Timeout)
				{
					LOGIC_ReadFault(FAULT_LOGIC_SCOPE, FAULTEX_READ_TIMEOUT);
					break;
				}

				Int16U ScopeState;
				if(!OSC_ReadState(&ScopeState, FALSE))
				{
					LOGIC_State = LS_Error;
					break;
				}
				LOGIC_ExtDeviceState.SCOPE.State = ScopeState;
				if(ScopeState != CDS_None)
					break;

				ScopeStarted = FALSE;
				if(!OSC_ReadResults(&LOGIC_ScopeResult))
				{
					LOGIC_State = LS_Error;
					break;
				}
			}

			if(PulseProblem || CONTROL_IsSafetyEvent())
			{
				CONTROL_FinishedWithProblem(PROBLEM_SAFETY);
				break;
			}

			Int16U Problem = LOGIC_CollectQrr();
			if(Problem)
			{
				if(DataTable[REG_PULSES_COUNTER])
					LOGIC_SaveQrrResults();
				CONTROL_FinishedWithProblem(Problem);
				break;
			}

			float TriggerSource = DataTable[REG_DUT_TRIG_SOURCE];
			if(TriggerSource == DUT_TRIG_CROVU)
				LOGIC_ScopeResult.DeviceTriggered = DUTTriggeredByCROVU;
			else if(TriggerSource == DUT_TRIG_QSU)
				LOGIC_ScopeResult.DeviceTriggered = !LOGIC_ExtDeviceState.SCOPE.Emulate &&
						LOGIC_ScopeResult.Vd <= (Int32U)CROVU_Voltage * VD_HYST_MIN / 100;

			if(!LOGIC_ExtDeviceState.SCOPE.Emulate)
				LOGIC_LogData();

			++DataTable[REG_PULSES_COUNTER];
			--PulsesRemain;
			if(MeasurementMode == MODE_QRR_TQ && !MeasurementSinglePulse && !LOGIC_ExtDeviceState.SCOPE.Emulate)
				Problem = LOGIC_ContinueTqSearch(LOGIC_ScopeResult.DeviceTriggered);

			if(!PulsesRemain && !LOGIC_ExtDeviceState.SCOPE.Emulate && DataTable[REG_DIAG_DISABLE_PLOT_READ] == 0 &&
					!LOGIC_ReadScopePlots())
				break;

			if(Problem)
			{
				LOGIC_SaveQrrResults();
				CONTROL_FinishedWithProblem(Problem);
				break;
			}

			if(PulsesRemain)
			{
				Int32U Pause = UNIT_PULSE_TO_PULSE_FAST;
				if(MeasurementMode == MODE_QRR_TQ && LOGIC_ScopeResult.DeviceTriggered)
					Pause = DataTable[REG_PULSE_TO_PULSE_LONG];

				PulseToPulsePause = CONTROL_TimeCounter + Pause;
				LOGIC_ConfigurePrepare();
			}
			else
			{
				LOGIC_SaveQrrResults();
				LOGIC_FinishMeasurement(OPRESULT_OK);
			}
			break;
		}

		default:
			break;
	}

	if(BHL_GetError().ErrorCode != ERR_NO_ERROR)
	{
		CONTROL_SwitchToFault(FAULT_PROTOCOL);
		LOGIC_State = LS_Error;
	}
}
// ----------------------------------------
