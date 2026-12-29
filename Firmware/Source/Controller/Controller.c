// Header
#include "Controller.h"

// Includes
#include "DataTable.h"
#include "Board.h"
#include "MemBuffers.h"
#include "BCCIMHighLevel.h"
#include "LowLevel.h"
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
DeviceState CONTROL_State = DS_None;
static Boolean CycleActive = false;
SubState SUB_State = SS_None;
bool IsImpulse = false;
static Int16U GateValues_Counter;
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
void CONTROL_ResetData();
void CONTROL_ResetHardware();
void CONTROL_WatchDogUpdate();
bool CONTROL_IsSafetyEvent();
void CONTROL_InitStoragePointers();
void CONTROL_InitJSONPointers();

// Functions
//
void CONTROL_Init()
{
	// Переменные для конфигурации EndPoint
	Int16U FEPIndexes[FEP_COUNT] = {EP_IT, EP_UT, EP_UG, EP_UG_ERR, EP_IG, EP_UT2, EP_ExtInfoData};

	Int16U FEPSized[FEP_COUNT] = {VALUES_x_SIZE, VALUES_x_SIZE, VALUES_x_SIZE, VALUES_x_SIZE, VALUES_x_SIZE, VALUES_x_SIZE, VALUES_EXT_INFO_SIZE};

	pInt16U FEPCounters[FEP_COUNT] = {(pInt16U)&CONTROL_PowerValues_Counter, (pInt16U)&CONTROL_PowerValues_Counter,
			(pInt16U)&GateValues_Counter, (pInt16U)&GateValues_Counter, (pInt16U)&GateValues_Counter,
			(pInt16U)&CONTROL_PowerValues_Counter, (pInt16U)&CONTROL_ExtInfoCounter};

	pFloat32 FEPDatas[FEP_COUNT] = {(pFloat32)MEMBUF_EP_It, (pFloat32)MEMBUF_EP_Ut, (pFloat32)MEMBUF_EP_Ug,
			(pFloat32)MEMBUF_EP_UgErr, (pFloat32)MEMBUF_EP_Ig, (pFloat32)MEMBUF_EP_Ut_Ch2, (pFloat32)&CONTROL_ExtInfoData};
	
	// Конфигурация сервиса работы DataTable и EEPROM
	EPROMServiceConfig EPROMService = {(FUNC_EPROM_WriteValues)&NFLASH_WriteDT, (FUNC_EPROM_ReadValues)&NFLASH_ReadDT};
	
	// До переноса словаря QSU не восстанавливаем настройки SVTU из Flash.
	DT_Init(EPROMService, true);

	// Инициализация функций связанных с CAN NodeID
	DT_SaveFirmwareInfo(CAN_SLAVE_NID, CAN_MASTER_NID);
	
	// Инициализация device profile
	DEVPROFILE_Init(&CONTROL_DispatchAction, &CycleActive);
	DEVPROFILE_InitFEPService(FEPIndexes, FEPSized, FEPCounters, FEPDatas);
	
	// Сброс значений
	DEVPROFILE_ResetControlSection();
	CONTROL_ResetToDefaults();

	// Инициализация указателей на сохраняемые данные
	CONTROL_InitStoragePointers();
}
//-----------------------------------------------

void CONTROL_ResetToDefaults()
{
	CONTROL_ResetData();
	CONTROL_ResetHardware();
	CONTROL_SetDeviceState(DS_None, SS_None);
}
//-----------------------------------------------

void CONTROL_ResetData()
{
	DataTable[REG_FAULT_REASON] = DF_NONE;
	DataTable[REG_DISABLE_REASON] = DF_NONE;
	DataTable[REG_WARNING] = WARNING_NONE;
	DataTable[REG_PROBLEM] = PROBLEM_NONE;
	DataTable[REG_OP_RESULT] = OPRESULT_NONE;

	DataTable[REG_RESULT_UT] = 0;
	DataTable[REG_RESULT_IT] = 0;
	DataTable[REG_RESULT_UG] = 0;
	DataTable[REG_RESULT_IG] = 0;

	DataTable[REG_BHL_ERROR_CODE] = 0;
	DataTable[REG_BHL_DEVICE] = 0;
	DataTable[REG_BHL_FUNCTION] = 0;
	DataTable[REG_BHL_EXT_DATA] = 0;

	Diagnostic = false;
	DEVPROFILE_ResetScopes(0);
	DEVPROFILE_ResetEPReadState();
}
//-----------------------------------------------

void CONTROL_ResetHardware()
{
	LL_ResetOutputs();
	CONTROL_SyncTimeoutEvent = false;
	CONTROL_OscTurnOnEvent = false;
}
//-----------------------------------------------

static Boolean CONTROL_DispatchAction(Int16U ActionID, pInt16U pUserError)
{
	*pUserError = ERR_NONE;
	
	switch (ActionID)
	{
		// Запуск запрещён до переноса автомата и проверки блокировок QSU.
		case ACT_ENABLE_POWER:
		case ACT_START_TEST:
		case ACT_START_PMXU_DIAG:
		case ACT_START_SELF_TEST:
		case ACT_START_DIAGNOSTIC:
			*pUserError = ERR_OPERATION_BLOCKED;
			break;

		case ACT_DISABLE_POWER:
			CONTROL_ResetHardware();
			if(CONTROL_State == DS_Ready)
				CONTROL_SetDeviceState(DS_None, SS_None);
			break;

		case ACT_FAULT_CLEAR:
			{
				if(CONTROL_State == DS_Fault)
					CONTROL_ResetToDefaults();
			}
			break;
			
		case ACT_WARNING_CLEAR:
			DataTable[REG_WARNING] = 0;
			break;
			
		case ACT_STOP_TEST:
			if(CONTROL_State == DS_InProcess)
				CONTROL_FinishedWithProblem(PROBLEM_FORCED_STOP);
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
	// Проверка флага сохранения во Flash память
	if (RequestSaveToFlash)
	{
		RequestSaveToFlash = false;
		STF_SaveDiagData();
	}

	// Обработка мастер-запросов по интерфейсу
	DEVPROFILE_ProcessRequests();
	
	// Обработка сигнала безопасности
	CONTROL_SafetyProcess();

	CONTROL_WatchDogUpdate();
}
//-----------------------------------------------

void CONTROL_SwitchToFault(Int16U Reason)
{
	CONTROL_ResetToDefaults();

	if(Reason == DF_INTERFACE || Reason == DF_MXU_INTERFACE)
	{
		BHLError Error = BHL_GetError();
		DataTable[REG_BHL_ERROR_CODE] = Error.ErrorCode;
		DataTable[REG_BHL_DEVICE] = Error.Device;
		DataTable[REG_BHL_FUNCTION] = Error.Func;
		DataTable[REG_BHL_EXT_DATA] = Error.ExtData;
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
	
	SUB_State = NewSubState;
	DataTable[REG_SUB_STATE] = NewSubState;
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
	return !LL_GetSafetyState();
}
//-----------------------------------------------

void CONTROL_FinishedWithProblem(Int16U Problem)
{
	DataTable[REG_OP_RESULT] = OPRESULT_FAIL;
	DataTable[REG_PROBLEM] = Problem;
	Diagnostic = false;
	CONTROL_ResetHardware();
	CONTROL_SetDeviceState(DS_Ready, SS_None);
}
//-----------------------------------------------

void CONTROL_SafetyProcess()
{
	if(CONTROL_IsSafetyEvent())
	{
		if(CONTROL_State == DS_InProcess)
			CONTROL_FinishedWithProblem(PROBLEM_SAFETY);
		else
			CONTROL_ResetHardware();
	}
}
// ----------------------------------------

void CONTROL_HandleExternalLamp(bool IsImpulse)
{
	static Int64U ExternalLampCounter = 0;

	if(DataTable[REG_LAMP_CTRL])
	{
		if(CONTROL_State == DS_Fault)
		{
			if(++ExternalLampCounter > TIME_FAULT_LED_BLINK)
			{
				LL_ExtIndicationToggle();
				ExternalLampCounter = 0;
			}
		}
		else
			{
				if(IsImpulse)
				{
					LL_ExtIndication(true);
					ExternalLampCounter = CONTROL_TimeCounter + TIME_EXT_LAMP_ON_STATE;
				}
				else
				{
					if(CONTROL_TimeCounter >= ExternalLampCounter)
						LL_ExtIndication(false);
				}
			}
	}
}
//-----------------------------------------------

void CONTROL_InitStoragePointers()
{
	STF_AssignPointer(0, (Int32U)&DataTable[REG_IT_SETPOINT]);
	STF_AssignPointer(1, (Int32U)&DataTable[REG_UG_SETPOINT]);

	STF_AssignPointer(2, (Int32U)&DataTable[REG_DEV_STATE]);
	STF_AssignPointer(3, (Int32U)&DataTable[REG_FAULT_REASON]);
	STF_AssignPointer(4, (Int32U)&DataTable[REG_DISABLE_REASON]);
	STF_AssignPointer(5, (Int32U)&DataTable[REG_WARNING]);
	STF_AssignPointer(6, (Int32U)&DataTable[REG_PROBLEM]);
	STF_AssignPointer(7, (Int32U)&DataTable[REG_OP_RESULT]);
	STF_AssignPointer(8, (Int32U)&DataTable[REG_SELF_TEST_OP_RESULT]);
	STF_AssignPointer(9, (Int32U)&DataTable[REG_SUB_STATE]);

	STF_AssignPointer(10, (Int32U)MEMBUF_EP_It);
	STF_AssignPointer(11, (Int32U)MEMBUF_EP_Ut);
	STF_AssignPointer(12, (Int32U)MEMBUF_EP_Ug);
	STF_AssignPointer(13, (Int32U)MEMBUF_EP_UgErr);
	STF_AssignPointer(14, (Int32U)MEMBUF_EP_Ig);

	STF_AssignPointer(15, (Int32U)&CONTROL_PowerValues_Counter);
	STF_AssignPointer(16, (Int32U)&GateValues_Counter);
}
//-----------------------------------------------

void CONTROL_InitJSONPointers()
{
	Utm1Min = DataTable[REG_UT_MIN] ? DataTable[REG_UT_MIN] : UT_MIN_VALUE;
	Utm1Max = DataTable[REG_UT_MAX] ? DataTable[REG_UT_MAX] : UT_MAX_VALUE;

	Utm2Min = DataTable[REG_UT_MAX] ? DataTable[REG_UT_MAX] : UT_MAX_VALUE;
	Utm2Max = DataTable[REG_UT2_MAX];

	ItmSetMin = DataTable[REG_IT_MIN] ? DataTable[REG_IT_MIN] : IT_MIN_VALUE;
	ItmSetMax = DataTable[REG_IT_MAX] ? DataTable[REG_IT_MAX] : IT_MAX_VALUE;

	ItmMeas1Min = DataTable[REG_IT_MIN] ? DataTable[REG_IT_MIN] : IT_MIN_VALUE;
	ItmMeas1Max = DataTable[REG_I_R0_THRESHOLD];

	ItmMeas2Min = DataTable[REG_I_R0_THRESHOLD];
	ItmMeas2Max = DataTable[REG_IT_MAX] ? DataTable[REG_IT_MAX] : IT_MAX_VALUE;

	Utm2Active = DataTable[REG_UT2_MAX] ? 1 : 0;

	JSON_AssignPointer(0, &Utm1Min);
	JSON_AssignPointer(1, &Utm1Max);

	JSON_AssignPointer(2, &Utm2Active);

	JSON_AssignPointer(3, &Utm2Min);
	JSON_AssignPointer(4, &Utm2Max);

	JSON_AssignPointer(5, &ItmSetMin);
	JSON_AssignPointer(6, &ItmSetMax);

	JSON_AssignPointer(7, &ItmMeas1Min);
	JSON_AssignPointer(8, &ItmMeas1Max);

	JSON_AssignPointer(9, &ItmMeas2Min);
	JSON_AssignPointer(10, &ItmMeas2Max);
}
//------------------------------------------
