// Header
#include "StorageDescription.h"
#include "Global.h"

// Variables
RecordDescription StorageDescription[] =
{
	{"REG_DEV_STATE",	DT_Float,	1},
	{"REG_FAULT_REASON",	DT_Float,	1},
	{"REG_DISABLE_REASON",	DT_Float,	1},
	{"REG_WARNING",	DT_Float,	1},
	{"REG_PROBLEM",	DT_Float,	1},
	{"REG_FAULT_REASON_EXT",	DT_Float,	1},
	{"REG_OP_RESULT",	DT_Float,	1},
	{"REG_PULSES_COUNTER",	DT_Float,	1},
	{"REG_LOGIC_STATE",	DT_Float,	1},
	{"REG_SLAVE_DEVICE",	DT_Float,	1},
	{"REG_SLAVE_FUNC",	DT_Float,	1},
	{"REG_SLAVE_ERR",	DT_Float,	1},
	{"REG_SLAVE_EXTDATA",	DT_Float,	1},
};
Int32U TablePointers[sizeof(StorageDescription) / sizeof(StorageDescription[0])] = {0};
const Int16U StorageSize = sizeof(StorageDescription) / sizeof(StorageDescription[0]);
