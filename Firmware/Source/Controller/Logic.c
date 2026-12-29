#include "Logic.h"
#include "Common.h"
#include "Controller.h"
#include "DataTable.h"
#include "BCCIMHighLevel.h"
#include "Global.h"
#include "LowLevel.h"
#include "Oscilloscope.h"
#include "Constraints.h"

volatile ExternalDeviceState LOGIC_ExtDeviceState;
volatile DeviceSubState LOGIC_StateRealTime = LSRT_None;
volatile Int32U LOGIC_RealTimeCounter = 0;
static volatile LogicState LOGIC_State = LS_None;
static Int64U Timeout, TimerNewTry;
static DRCUConfig DRCUSettings;
static Int16U MeasurementMode, CROVU_Voltage, CROVU_VoltageRate, FCROVU_IShortCircuit;
static Boolean CROVU_StartConfig;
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

void LOGIC_SafetyProblem()
{
	if(LOGIC_StateRealTime != LSRT_None || CONTROL_State == DS_InProcess)
		PulseProblem = PROBLEM_SAFETY;
	LOGIC_StopPulse();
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
			PulseProblem || !LL_GetSafetyState())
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
	if(!LL_GetSafetyState())
	{
		LOGIC_SafetyProblem();
		return;
	}

	switch(LOGIC_StateRealTime)
	{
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
	if(LOGIC_StateRealTime != LSRT_DirectPulseStart && LOGIC_StateRealTime != LSRT_DirectPulseReady &&
			LOGIC_StateRealTime != LSRT_ReversePulseStart && LOGIC_StateRealTime != LSRT_ReadDataPause)
		return;

	if(!LL_GetSafetyState())
	{
		LOGIC_SafetyProblem();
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
			LOGIC_SafetyProblem();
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
	LOGIC_State = LS_PON_CROVU;
}
// ----------------------------------------

Boolean LOGIC_StartMeasurement(Int16U PulseCount, Int16U TrigTime, Boolean TimeX10)
{
	if(CONTROL_State != DS_Ready || LOGIC_State != LS_None || ScopeStopPending ||
			!PulseCount || !LL_GetSafetyState())
		return FALSE;

	// Qrr и Qrr/Tq используют общую последовательность. Режим dV/dt обрабатывается отдельно.
	float Mode = DataTable[REG_MODE];
	float FallRate = DataTable[REG_CURRENT_FALL_RATE];
	float TimeoutSeconds = DataTable[REG_LONG_TIMEOUT_IN_PROCESS];
	if((Mode != MODE_QRR_ONLY && Mode != MODE_QRR_TQ) ||
			!(FallRate >= REVERSE_RATE_MIN && FallRate <= REVERSE_RATE_MAX && FallRate == (Int16U)FallRate) ||
			!(TimeoutSeconds >= LONG_TIMEOUT_MIN && TimeoutSeconds <= LONG_TIMEOUT_MAX) ||
			!(DataTable[REG_DCU_I_RISE_RATE] > 0 && DataTable[REG_OSV_RATE] > 0))
		return FALSE;

	LOGIC_ResetState();
	CONTROL_ResetData();
	BHL_ResetError();
	PulsesRemain = PulseCount;
	MeasurementTrigTime = TrigTime;
	MeasurementTimeX10 = TimeX10;

	Int64U Now = CONTROL_TimeCounter;
	PulseToPulsePause = Now + DELAY_COMMUTATION;
	GeneralTimeout = Now + (Int64U)TimeoutSeconds * 1000;
	LOGIC_State = LS_WaitCommutation;
	CONTROL_SetDeviceState(DS_InProcess, SS_None);
	return TRUE;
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

void LOGIC_Process()
{
	if(PulseProblem)
	{
		Int16U Problem = PulseProblem;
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

	if(CONTROL_State == DS_InProcess)
	{
		Int64U Now = CONTROL_TimeCounter;
		if(Now >= GeneralTimeout)
		{
			CONTROL_SwitchToFault(FAULT_TIMEOUT_GENERAL);
			LOGIC_State = LS_Error;
			return;
		}

		if(LOGIC_State == LS_WaitCommutation && Now >= PulseToPulsePause)
			LOGIC_ConfigurePrepare();

		if(LOGIC_State == LS_None && LOGIC_StateRealTime == LSRT_WaitForConfig && Now >= PulseToPulsePause)
		{
			if(!LOGIC_GenerateSyncSequence(MeasurementTrigTime, MeasurementTimeX10))
			{
				if(!LL_GetSafetyState() || PulseProblem == PROBLEM_SAFETY)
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
		Timeout = CONTROL_TimeCounter + TIMEOUT_HL_LOGIC_SHORT;
		LOGIC_State = LS_READ_CROVU;
	}

	if(LOGIC_State == LS_None || LOGIC_State == LS_Error || LOGIC_State == LS_WaitCommutation)
		return;

	Boolean PowerOn = LOGIC_State >= LS_PON_CROVU && LOGIC_State <= LS_PON_WaitStates;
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
				LOGIC_State = LS_CFG_FCROVU;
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

				// Номинальные скорости спада Qrrtq в А/мкс ×10.
				static const Int16U FallRates[] = {10, 15, 20, 50, 100, 150, 200, 300, 500, 600, 1000};
				const Int16U Last = sizeof(FallRates) / sizeof(FallRates[0]) - 1;
				Int16U RateIndex = DRCUSettings.CurrentRateNum;
				Int16U FallRate = FallRates[RateIndex < Last ? RateIndex : Last];
				Int16U SamplingTime = (Int32U)DRCUSettings.Current * 10 / FallRate;
				DataTable[REG_DBG_WRITE_SAMLING_TIME] = SamplingTime;

				if(ScopeState == CDS_InProcess && !OSC_Call(ACT_SCOPE_STOP_TEST, FALSE))
				{
					LOGIC_State = LS_Error;
					break;
				}

				// Даже при потере ответа на START осциллограф мог начать регистрацию.
				ScopeStarted = TRUE;
				if(!OSC_Configure(MeasurementMode, DRCUSettings.Current, SamplingTime))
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

			if(PulseProblem || !LL_GetSafetyState())
			{
				CONTROL_FinishedWithProblem(PROBLEM_SAFETY);
				break;
			}

			if(LOGIC_ScopeResult.Problem)
			{
				CONTROL_FinishedWithProblem(PROBLEM_CALC_NONE + LOGIC_ScopeResult.Problem);
				break;
			}

			float TriggerSource = DataTable[REG_DUT_TRIG_SOURCE];
			if(TriggerSource == DUT_TRIG_CROVU)
				LOGIC_ScopeResult.DeviceTriggered = DUTTriggeredByCROVU;
			else if(TriggerSource == DUT_TRIG_QSU)
				LOGIC_ScopeResult.DeviceTriggered = !LOGIC_ExtDeviceState.SCOPE.Emulate &&
						LOGIC_ScopeResult.Vd <= (Int32U)CROVU_Voltage * VD_HYST_MIN / 100;

			++DataTable[REG_PULSES_COUNTER];
			if(--PulsesRemain)
			{
				Int32U Pause = UNIT_PULSE_TO_PULSE_FAST;
				if(MeasurementMode == MODE_QRR_TQ && LOGIC_ScopeResult.DeviceTriggered)
					Pause = DataTable[REG_PULSE_TO_PULSE_LONG];

				PulseToPulsePause = CONTROL_TimeCounter + Pause;
				LOGIC_ConfigurePrepare();
			}
			else
			{
				LOGIC_StopPulse();
				LOGIC_State = LS_None;
				DataTable[REG_OP_RESULT] = OPRESULT_OK;
				CONTROL_SetDeviceState(DS_Ready, SS_None);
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
