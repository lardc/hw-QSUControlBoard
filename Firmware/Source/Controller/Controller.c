// Header
#include "Controller.h"

// Includes
#include "DataTable.h"
#include "Board.h"
#include "MemBuffers.h"
#include "BCCIMHighLevel.h"
#include "LowLevel.h"
#include "Logic.h"
#include "BCCIxParams.h"
#include "math.h"
#include "Constraints.h"
#include "JSONDescription.h"
#include "SaveToFlash.h"
#include "Delay.h"
#include "SysConfig.h"

// Types
//
typedef void (*FUNC_AsyncDelegate)();


// Variables
volatile DeviceState CONTROL_State = DS_None;
static Boolean CycleActive = false;
static volatile Boolean SafetyTripPending = false;
SubState SUB_State = SS_None;
bool IsImpulse = false;
bool Diagnostic = false;
static Boolean RequestSaveToFlash = false;

volatile Int16U CONTROL_PowerValues_Counter = 0;
volatile Int64U CONTROL_TimeCounter = 0;
volatile Int64U CONTROL_Timeout = 0;
volatile Int16U CONTROL_ExtInfoCounter = 0;
volatile bool CONTROL_SyncTimeoutEvent = false;
volatile bool CONTROL_OscTurnOnEvent = false;

// Forward functions
static Boolean CONTROL_DispatchAction(Int16U ActionID, pInt16U pUserError);
void CONTROL_SetDeviceState(DeviceState NewState, SubState NewSubState);
void CONTROL_ResetToDefaults();
void CONTROL_ResetHardware();
void CONTROL_WatchDogUpdate();
void CONTROL_InitStoragePointers();
void CONTROL_InitJSONPointers();

// Functions
//
void CONTROL_Init()
{
	// 16-битные массивы осциллограмм и данных по импульсам.
	Int16U EPIndexes[EP_COUNT] =
	{
		EP_Current, EP_Voltage, EP_DIAG1_DevTrig, EP_DIAG2_OSVTime, EP_DIAG3_Irr, EP_DIAG4_Trr,
		EP_DIAG5_Qrr, EP_DIAG6_Idc, EP_DIAG7_ZeroI, EP_DIAG8_ZeroV, EP_DIAG9_dIdt
	};
	Int16U EPSizes[EP_COUNT] =
	{
		SCOPE_VALUES_SIZE, SCOPE_VALUES_SIZE,
		UNIT_MAX_NUM_OF_PULSES, UNIT_MAX_NUM_OF_PULSES, UNIT_MAX_NUM_OF_PULSES,
		UNIT_MAX_NUM_OF_PULSES, UNIT_MAX_NUM_OF_PULSES, UNIT_MAX_NUM_OF_PULSES,
		UNIT_MAX_NUM_OF_PULSES, UNIT_MAX_NUM_OF_PULSES, UNIT_MAX_NUM_OF_PULSES
	};
	pInt16U EPCounters[EP_COUNT] =
	{
		&CONTROL_Values_1_Counter, &CONTROL_Values_2_Counter,
		&CONTROL_ValDiag_Counter, &CONTROL_ValDiag_Counter, &CONTROL_ValDiag_Counter,
		&CONTROL_ValDiag_Counter, &CONTROL_ValDiag_Counter, &CONTROL_ValDiag_Counter,
		&CONTROL_ValDiag_Counter, &CONTROL_ValDiag_Counter, &CONTROL_ValDiag_Counter
	};
	pInt16U EPDatas[EP_COUNT] =
	{
		CONTROL_Values_1, CONTROL_Values_2, CONTROL_ValDiag[0], CONTROL_ValDiag[1], CONTROL_ValDiag[2],
		CONTROL_ValDiag[3], CONTROL_ValDiag[4], CONTROL_ValDiag[5], CONTROL_ValDiag[6],
		CONTROL_ValDiag[7], CONTROL_ValDiag[8]
	};

	Int16U FEPIndexes[FEP_COUNT] = {FEP_ExtInfoData};
	Int16U FEPSized[FEP_COUNT] = {VALUES_EXT_INFO_SIZE};
	pInt16U FEPCounters[FEP_COUNT] = {(pInt16U)&CONTROL_ExtInfoCounter};
	pFloat32 FEPDatas[FEP_COUNT] = {(pFloat32)CONTROL_ExtInfoData};

	// Конфигурация сервиса работы DataTable и EEPROM
	EPROMServiceConfig EPROMService = {(FUNC_EPROM_WriteValues)&NFLASH_WriteDT, (FUNC_EPROM_ReadValues)&NFLASH_ReadDT};
	
	DT_Init(EPROMService, false);

	// Инициализация функций связанных с CAN NodeID
	DT_SaveFirmwareInfo(CAN_SLAVE_NID, CAN_MASTER_NID);
	
	// Инициализация device profile
	DEVPROFILE_Init(&CONTROL_DispatchAction, &CycleActive);
	DEVPROFILE_InitEPService(EPIndexes, EPSizes, EPCounters, EPDatas);
	DEVPROFILE_InitFEPService(FEPIndexes, FEPSized, FEPCounters, FEPDatas);
	
	// Сброс значений
	DEVPROFILE_ResetControlSection();
	CONTROL_ResetToDefaults();

	// Инициализация указателей на сохраняемые данные
	CONTROL_InitStoragePointers();
	CONTROL_InitJSONPointers();
}
//-----------------------------------------------

void CONTROL_ResetToDefaults()
{
	CONTROL_ResetHardware();
	LOGIC_ResetState();
	CONTROL_ResetData();
	CONTROL_SetDeviceState(DS_None, SS_None);
}
//-----------------------------------------------

void CONTROL_ResetData()
{
	DataTable[REG_FAULT_REASON] = FAULT_NONE;
	DataTable[REG_DISABLE_REASON] = DISABLE_NONE;
	DataTable[REG_WARNING] = WARNING_NONE;
	DataTable[REG_PROBLEM] = PROBLEM_NONE;
	DataTable[REG_OP_RESULT] = OPRESULT_NONE;

	DataTable[REG_FAULT_REASON_EXT] = FAULTEX_NONE;
	DataTable[REG_PULSES_COUNTER] = 0;
	DataTable[REG_LOGIC_STATE] = 0;
	for(Int16U i = REG_RES_TS; i <= REG_RES_QRR_INT_32B; ++i)
		DataTable[i] = 0;
	DataTable[REG_EP_ELEMENT_FRACT] = 0;
	DataTable[REG_EP_STEP_FRACT_CNT] = 0;
	DataTable[REG_RES_REVVOLT] = 0;

	DataTable[REG_SLAVE_ERR] = 0;
	DataTable[REG_SLAVE_DEVICE] = 0;
	DataTable[REG_SLAVE_FUNC] = 0;
	DataTable[REG_SLAVE_EXTDATA] = 0;

	Diagnostic = false;
	DEVPROFILE_ResetScopes(0);
	DEVPROFILE_ResetEPReadState();
}
//-----------------------------------------------

void CONTROL_ResetHardware()
{
	LOGIC_StopPulse();
	CONTROL_SyncTimeoutEvent = false;
	CONTROL_OscTurnOnEvent = false;
}
//-----------------------------------------------

static Boolean CONTROL_CheckNodeAddresses()
{
	const Int16U Emulate[] = {REG_EMULATE_CROVU, REG_EMULATE_FCROVU, REG_EMULATE_DCU, REG_EMULATE_RCU};
	const Int16U Address[] = {REG_CROVU_NODE_ID, REG_FCROVU_NODE_ID, REG_DCU_NODE_ID, REG_RCU_NODE_ID};
	const Int16U MaxAddress = CAN_SLAVE_NID_MASK >> CAN_SLAVE_NID_MPY;

	for(Int16U i = 0; i < sizeof(Address) / sizeof(Address[0]); ++i)
	{
		float Emulation = DataTable[Emulate[i]];
		if(Emulation == 1)
			continue;

		float NodeID = DataTable[Address[i]];
		if(Emulation != 0 || !(NodeID >= 0 && NodeID <= MaxAddress && NodeID == (Int16U)NodeID))
			return FALSE;
	}

	return DataTable[REG_EMULATE_SCOPE] == 0 || DataTable[REG_EMULATE_SCOPE] == 1;
}
//-----------------------------------------------

static Boolean CONTROL_DispatchAction(Int16U ActionID, pInt16U pUserError)
{
	*pUserError = ERR_NONE;
	
	switch (ActionID)
	{
		case ACT_ENABLE_POWER:
			if(CONTROL_IsSafetyEvent() || BOOT_LOADER_VARIABLE == BOOT_LOADER_REQUEST ||
					!CONTROL_CheckNodeAddresses())
				*pUserError = ERR_OPERATION_BLOCKED;
			else if(CONTROL_State == DS_None && LOGIC_GetState() == LS_None)
			{
				CONTROL_SetDeviceState(DS_PowerOn, SS_None);
				LOGIC_PowerOnPrepare();
			}
			else if(CONTROL_State != DS_PowerOn && CONTROL_State != DS_Ready)
				*pUserError = ERR_OPERATION_BLOCKED;
			break;

		case ACT_START:
		case ACT_SINGLE_START:
		{
			if(CONTROL_State != DS_Ready)
			{
				*pUserError = ERR_DEVICE_NOT_READY;
				break;
			}
			if(CONTROL_IsSafetyEvent() || BOOT_LOADER_VARIABLE == BOOT_LOADER_REQUEST ||
					!CONTROL_CheckNodeAddresses())
			{
				*pUserError = ERR_OPERATION_BLOCKED;
				break;
			}

			Boolean Started = FALSE;
			Boolean SinglePulse = ActionID == ACT_SINGLE_START;
			float Mode = DataTable[REG_MODE];
			if(Mode == MODE_QRR_ONLY)
				Started = LOGIC_StartQrr(SinglePulse);
			else if(Mode == MODE_QRR_TQ)
				Started = LOGIC_StartQrrTq(SinglePulse);
			else if(Mode == MODE_DVDT_ONLY)
				Started = LOGIC_StartMeasurement(1, 0, FALSE);

			if(!Started)
				*pUserError = ERR_OPERATION_BLOCKED;
			break;
		}

		case ACT_COMMUTATION_FORCED_ON:
		case ACT_COMMUTATION_FORCED_OFF:
			*pUserError = ERR_OPERATION_BLOCKED;
			break;

		case ACT_DISABLE_POWER:
			if(CONTROL_State == DS_Ready || CONTROL_State == DS_PowerOn)
			{
				CONTROL_ResetHardware();
				LOGIC_ResetState();
				CONTROL_SetDeviceState(DS_None, SS_None);
				LOGIC_PowerOffPrepare();
			}
			else if(CONTROL_State != DS_None)
				*pUserError = ERR_DEVICE_NOT_READY;
			break;

		case ACT_CLR_FAULT:
			if(CONTROL_State == DS_Fault)
			{
				CONTROL_ResetToDefaults();
				LOGIC_FaultResetPrepare();
			}
			break;
			
		case ACT_CLR_WARNING:
			DataTable[REG_WARNING] = 0;
			break;
			
		case ACT_STOP:
			if(CONTROL_State == DS_InProcess || CONTROL_State == DS_PowerOn)
				CONTROL_FinishedWithProblem(CONTROL_IsSafetyEvent() ? PROBLEM_SAFETY : PROBLEM_MANUAL_STOP);
			else
				CONTROL_ResetHardware();
			break;

		default:
			return false;
	}

	return true;
}
//-----------------------------------------------

void CONTROL_Idle()
{
	if(BOOT_LOADER_VARIABLE == BOOT_LOADER_REQUEST)
		return;

	if(LOGIC_StateRealTime == LSRT_ReversePulseStart)
	{
		// В окне обратного импульса опрашиваем CSU_TRIG до обработки запросов.
		if(DataTable[REG_RR_STOP_RCU_EN] == 1 && (TIM2->CR1 & TIM_CR1_CEN) &&
				GPIO_GetState(GPIO_SRC1_SYNC) && GPIO_GetState(GPIO_CSU_TRIG) == CSU_TRIG_ACTIVE_LEVEL)
		{
			float Delay = DataTable[REG_RR_STOP_RCU_DELAY];
			if(Delay >= 0 && Delay <= 50 && Delay == (Int16U)Delay)
			{
				if(Delay)
					DELAY_US((Int16U)Delay);

				// За время задержки TIM2 или SFTY могли завершить импульс.
				Int32U Mask = __get_PRIMASK();
				__disable_irq();
				if(LOGIC_StateRealTime == LSRT_ReversePulseStart && (TIM2->CR1 & TIM_CR1_CEN) &&
						!CONTROL_IsSafetyEvent())
				{
					LL_RCU_Sync(false);
					LL_DCU_Sync(true);
				}
				__set_PRIMASK(Mask);
			}
		}
		return;
	}

	// Проверка флага сохранения во Flash память
	if (RequestSaveToFlash)
	{
		RequestSaveToFlash = false;
		STF_SaveDiagData();
	}

	// Обработка мастер-запросов по интерфейсу
	DEVPROFILE_ProcessRequests();
	if(BOOT_LOADER_VARIABLE == BOOT_LOADER_REQUEST)
		return;
	
	// Обработка сигнала безопасности
	CONTROL_SafetyProcess();

	LOGIC_Process();
	if(CONTROL_State == DS_PowerOn || CONTROL_State == DS_InProcess)
		CONTROL_SafetyProcess();

	DataTable[REG_LOGIC_STATE] = LOGIC_GetState();
	if(CONTROL_State == DS_PowerOn && LOGIC_GetState() == LS_None && !CONTROL_IsSafetyEvent())
		CONTROL_SetDeviceState(DS_Ready, SS_None);

	CONTROL_WatchDogUpdate();
}
//-----------------------------------------------

void CONTROL_SwitchToFault(Int16U Reason)
{
	Boolean InterruptedBySafety = (CONTROL_State == DS_InProcess || CONTROL_State == DS_PowerOn) &&
			CONTROL_IsSafetyEvent();
	CONTROL_ResetToDefaults();
	if(InterruptedBySafety)
		DataTable[REG_PROBLEM] = PROBLEM_SAFETY;

	if(Reason == FAULT_PROTOCOL)
	{
		BHLError Error = BHL_GetError();
		DataTable[REG_SLAVE_ERR] = Error.ErrorCode;
		DataTable[REG_SLAVE_DEVICE] = Error.Device;
		DataTable[REG_SLAVE_FUNC] = Error.Func;
		DataTable[REG_SLAVE_EXTDATA] = Error.ExtData;
	}
	
	CONTROL_SetDeviceState(DS_Fault, SS_None);
	DataTable[REG_FAULT_REASON] = Reason;
	DataTable[REG_OP_RESULT] = OPRESULT_FAIL;
}
//-----------------------------------------------

void CONTROL_SetDeviceState(DeviceState NewState, SubState NewSubState)
{
	CONTROL_State = NewState;
	DataTable[REG_DEV_STATE] = NewState;
	
	// REG_LOGIC_STATE заполняет автомат измерений Qrrtq, независимо от SUB_State.
	SUB_State = NewSubState;
}
//-----------------------------------------------

void CONTROL_WatchDogUpdate()
{
	if(BOOT_LOADER_VARIABLE != BOOT_LOADER_REQUEST)
		IWDG_Refresh();
}
//-----------------------------------------------

bool CONTROL_IsSafetyEvent()
{
	return SafetyTripPending || !LL_GetSafetyState() || (EXTI->PR & (1UL << EXTI_SFTY.Channel));
}
//-----------------------------------------------

void CONTROL_SafetyTrip()
{
	SafetyTripPending = true;
	LOGIC_StopPulse();
}
//-----------------------------------------------

void CONTROL_FinishedWithProblem(Int16U Problem)
{
	Boolean PowerOn = CONTROL_State == DS_PowerOn;
	CONTROL_ResetHardware();
	LOGIC_ResetState();
	DataTable[REG_OP_RESULT] = OPRESULT_FAIL;
	DataTable[REG_PROBLEM] = Problem;
	Diagnostic = false;

	if(PowerOn)
	{
		CONTROL_SetDeviceState(DS_None, SS_None);
		LOGIC_PowerOffPrepare();
	}
	else
		CONTROL_SetDeviceState(DS_Ready, SS_None);
}
//-----------------------------------------------

void CONTROL_SafetyProcess()
{
	if(!CONTROL_IsSafetyEvent())
		return;

	SafetyTripPending = false;
	if(CONTROL_State == DS_InProcess || CONTROL_State == DS_PowerOn)
		CONTROL_FinishedWithProblem(PROBLEM_SAFETY);
	else
		CONTROL_ResetHardware();
}
// ----------------------------------------

void CONTROL_HandleExternalLamp(bool IsImpulse)
{
	static Int64U ExternalLampCounter = 0;

	if(CONTROL_State == DS_Fault)
	{
		if(++ExternalLampCounter > TIME_FAULT_LED_BLINK)
		{
			LL_ExtIndicationToggle();
			ExternalLampCounter = 0;
		}
	}
	else if(IsImpulse)
	{
		LL_ExtIndication(true);
		ExternalLampCounter = CONTROL_TimeCounter + TIME_EXT_LAMP_ON_STATE;
	}
	else if(CONTROL_TimeCounter >= ExternalLampCounter)
		LL_ExtIndication(false);
}
//-----------------------------------------------

void CONTROL_InitStoragePointers()
{
	STF_AssignPointer(0, (Int32U)&DataTable[REG_DEV_STATE]);
	STF_AssignPointer(1, (Int32U)&DataTable[REG_FAULT_REASON]);
	STF_AssignPointer(2, (Int32U)&DataTable[REG_DISABLE_REASON]);
	STF_AssignPointer(3, (Int32U)&DataTable[REG_WARNING]);
	STF_AssignPointer(4, (Int32U)&DataTable[REG_PROBLEM]);
	STF_AssignPointer(5, (Int32U)&DataTable[REG_FAULT_REASON_EXT]);
	STF_AssignPointer(6, (Int32U)&DataTable[REG_OP_RESULT]);
	STF_AssignPointer(7, (Int32U)&DataTable[REG_PULSES_COUNTER]);
	STF_AssignPointer(8, (Int32U)&DataTable[REG_LOGIC_STATE]);
	STF_AssignPointer(9, (Int32U)&DataTable[REG_SLAVE_DEVICE]);
	STF_AssignPointer(10, (Int32U)&DataTable[REG_SLAVE_FUNC]);
	STF_AssignPointer(11, (Int32U)&DataTable[REG_SLAVE_ERR]);
	STF_AssignPointer(12, (Int32U)&DataTable[REG_SLAVE_EXTDATA]);
}
//-----------------------------------------------

void CONTROL_InitJSONPointers()
{
	JSON_AssignPointer(0, (void*)&Constraint[REG_DIRECT_CURRENT].Min);
	JSON_AssignPointer(1, (void*)&Constraint[REG_DIRECT_CURRENT].Max);
	JSON_AssignPointer(2, (void*)&Constraint[REG_DCU_PULSE_WIDTH].Min);
	JSON_AssignPointer(3, (void*)&Constraint[REG_DCU_PULSE_WIDTH].Max);
	JSON_AssignPointer(4, (void*)&Constraint[REG_OFF_STATE_VOLTAGE].Min);
	JSON_AssignPointer(5, (void*)&Constraint[REG_OFF_STATE_VOLTAGE].Max);
	JSON_AssignPointer(6, (void*)&Constraint[REG_OSV_RATE].Min);
	JSON_AssignPointer(7, (void*)&Constraint[REG_OSV_RATE].Max);
}
//-----------------------------------------------
