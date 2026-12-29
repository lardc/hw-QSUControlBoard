#ifndef __DEV_OBJ_DIC_H
#define __DEV_OBJ_DIC_H

// Команды
#define ACT_ENABLE_POWER				1	// Включение питания
#define ACT_DISABLE_POWER				2	// Отключение питания
#define ACT_CLR_FAULT					3	// Сброс ошибки
#define ACT_CLR_WARNING					4	// Сброс предупреждения
#define ACT_DIAG_READ_REG				10	// Чтение регистра внешнего устройства
#define ACT_DIAG_WRITE_REG				11	// Запись регистра внешнего устройства
#define ACT_DIAG_CALL					12	// Вызов команды внешнего устройства
#define ACT_DIAG_READ_EP				13	// Чтение массива внешнего устройства
// 14
#define ACT_DIAG_FILL_RESULTS			15	// Заполнение регистров результатов
#define ACT_DIAG_PULSE_DUT				20	// Импульс управления DUT
#define ACT_DIAG_PULSE_SW_DUT			21	// Импульс коммутации DUT
#define ACT_DIAG_PULSE_DC_SYNC			22	// Импульс синхронизации DCU
#define ACT_DIAG_PULSE_RC_SYNC			23	// Импульс синхронизации RCU
// 24 - 27
#define ACT_DIAG_PULSE_SCOPE			28	// Импульс синхронизации осциллографа
#define ACT_DIAG_PULSE_FCROVU			29	// Импульс синхронизации FCROVU
#define ACT_DIAG_PULSE_CROVU			30	// Импульс синхронизации CROVU
// 31 - 33
#define ACT_DIAG_QRR_PULSE				34	// Диагностический импульс Qrr
#define ACT_DIAG_QRR_DCU_PULSE			35	// Диагностический импульс DCU
#define ACT_DIAG_SFTY_READ				36	// Чтение входа безопасности
#define ACT_START						100	// Запуск измерения
#define ACT_STOP						101	// Остановка измерения
#define ACT_SINGLE_START				102	// Одиночный импульс
#define ACT_COMMUTATION_FORCED_ON		110	// Включение принудительной коммутации
#define ACT_COMMUTATION_FORCED_OFF		111	// Отключение принудительной коммутации
#define ACT_SAVE_TO_ROM					200	// Сохранение параметров во Flash
#define ACT_RESTORE_FROM_ROM			201	// Восстановление параметров из Flash
#define ACT_RESET_TO_DEFAULT			202	// Сброс параметров в ОЗУ по умолчанию
// 203 - 204
#define ACT_BOOT_LOADER_REQUEST			320	// Переход в загрузчик
#define ACT_FLASH_DIAG_INIT_READ		331	// Начало чтения диагностических данных
#define ACT_FLASH_DIAG_SAVE				332	// Сохранение диагностических данных во Flash
#define ACT_FLASH_DIAG_ERASE			333	// Стирание диагностических данных
#define ACT_FLASH_DIAG_TO_EP			340	// Чтение диагностических данных в FEP
#define ACT_JSON_INIT_READ				341	// Начало чтения JSON
#define ACT_JSON_TO_EP					342	// Чтение JSON в FEP

// Регистры
// Сохраняемые регистры
#define REG_EMULATE_CROVU				0	// Эмуляция CROVU
#define REG_EMULATE_FCROVU				1	// Эмуляция FCROVU
#define REG_EMULATE_DCU					2	// Эмуляция DCU
// 3 - 4
#define REG_EMULATE_RCU					5	// Эмуляция RCU
// 6 - 7
#define REG_EMULATE_SCOPE				8	// Эмуляция осциллографа
// 9
#define REG_CROVU_NODE_ID				10	// Адрес CROVU на шине CAN
#define REG_FCROVU_NODE_ID				11	// Адрес FCROVU на шине CAN
#define REG_DCU_NODE_ID					12	// Адрес DCU на шине CAN
// 13 - 14
#define REG_RCU_NODE_ID					15	// Адрес RCU на шине CAN
// 16 - 17
#define REG_RR_STOP_RCU_EN				18	// Разрешить остановку RCU в точке обратного восстановления
#define REG_RR_STOP_RCU_DELAY			19	// Задержка перед остановкой (в мкс)
#define REG_SAFETY_EN					20	// Совместимость с Qrrtq, не отключает SFTY
// 21 - 25
#define REG_GATE_DRV_TURNON_DELAY		26	// Задержка формирования импульса управления (в мкс)
// 27 - 28
#define REG_DUT_TRIG_SOURCE				29	// Источник определения отпирания DUT
// 30 - 40
#define REG_IRR_MIN						41	// Минимальное измеряемое значение Irr в А
#define REG_FCROVU_TOFFS_20				42	// Сдвиг срабатывания синхронизации FCROVU при 20В/мкс (в мкс x10)
#define REG_FCROVU_TOFFS_50				43	// Сдвиг срабатывания синхронизации FCROVU при 50В/мкс (в мкс x10)
#define REG_FCROVU_TOFFS_100			44	// Сдвиг срабатывания синхронизации FCROVU при 100В/мкс (в мкс x10)
#define REG_FCROVU_TOFFS_200			45	// Сдвиг срабатывания синхронизации FCROVU при 200В/мкс (в мкс x10)
#define REG_TQ_TOFFS_20					46	// Оффсет задания Tq при 20В/мкс
#define REG_TQ_TOFFS_50					47	// Оффсет задания Tq при 50В/мкс
#define REG_TQ_TOFFS_100				48	// Оффсет задания Tq при 100В/мкс
#define REG_TQ_TOFFS_200				49	// Оффсет задания Tq при 200В/мкс
// 50 - 120
#define REG_PULSE_TO_PULSE_LONG			121	// Пауза при открытии прибора в режиме Tq, мс
#define REG_SCOPE_IRR_LOW_AMPL			122	// Диапазон HSS при малом Irr на первом импульсе, А
// 123 - 125
#define REG_LONG_TIMEOUT_IN_PROCESS		126	// Общий таймаут измерения, с
#define REG_DIAG_ALLOW					127	// Разрешение записи диагностики во Flash

// Несохраняемы регистры чтения-записи
#define REG_MODE						128	// Режим измерения
#define REG_DIRECT_CURRENT				129	// Амплитуда прямого тока, А
#define REG_DCU_PULSE_WIDTH				130	// Длительность импульса прямого тока, мкс
#define REG_DCU_I_RISE_RATE				131	// Скорость нарастания тока DCU
#define REG_CURRENT_FALL_RATE			132	// Номер скорости спада тока (0…10)
#define REG_OFF_STATE_VOLTAGE			133	// Напряжение в закрытом состоянии, В
#define REG_OSV_RATE					134	// Скорость нарастания напряжения, В/мкс
#define REG_TRIG_TIME					135	// Время подачи напряжения в одноимпульсном режиме, мкс
#define REG_TRR_DETECTION_MODE			136	// Метод расчёта trr (0 — 90–25 %, 1 — 90–50 %)
#define REG_FCROVU_I_SHORT				137	// Заданный ток короткого замыкания FCROVU, А
// 138 - 139
#define REG_CALIBRATION_PROCESS			140	// Флаг процесса калибровки
#define REG_RCU_CURRENT_CALIBRATION		141	// Время обратного тока для калибровки Irr
// 142 - 149
#define REG_DIAG_NID					150	// Адрес устройства для диагностики
#define REG_DIAG_IN_1					151	// Входной регистр диагностики 1
#define REG_DIAG_IN_2					152	// Входной регистр диагностики 2
#define REG_DIAG_DISABLE_PLOT_READ		153	// Запрет чтения осциллограмм
// 154 - 159
#define REG_DCU_SYNC_DELAY				160	// Задержка синхронизации DCU
#define REG_RCU_SYNC_DELAY				161	// Задержка синхронизации RCU
#define REG_DCU_SYNC_STOP				162	// Момент отключения синхронизации DCU
// 163 - 169
#define REG_DBG							170	// Отладочный регистр 1
#define REG_DBG2						171	// Отладочный регистр 2
#define REG_DBG_READ_CURRENT_SCALE		172	// Значение Irr для коррекции масштаба осциллографа
#define REG_DBG_WRITE_CURRENT_SCALE		173	// Масштаб, переданный осциллографу
#define REG_DBG_WRITE_SAMLING_TIME		174	// Время выборки, переданное осциллографу
#define REG_DBG_DC_ZERO					175	// Момент перехода тока через ноль
#define REG_DBG_RC_MAX					176	// Момент максимума обратного тока
// 177 - 191

// Регистры только для чтения
#define REG_DEV_STATE					192	// Состояние устройства
#define REG_FAULT_REASON				193	// Причина ошибки
#define REG_DISABLE_REASON				194	// Причина блокировки
#define REG_WARNING						195	// Предупреждение
#define REG_PROBLEM						196	// Проблема при измерении
#define REG_FAULT_REASON_EXT			197	// Расширенный код ошибки
#define REG_OP_RESULT					198	// Результат операции
#define REG_PULSES_COUNTER				199	// Счётчик импульсов
#define REG_LOGIC_STATE					200	// Состояние автомата измерения
#define REG_SLAVE_DEVICE				201	// Адрес ведомого устройства
#define REG_SLAVE_FUNC					202	// Код функции ведомого устройства
#define REG_SLAVE_ERR					203	// Код ошибки ведомого устройства
#define REG_SLAVE_EXTDATA				204	// Дополнительные данные ошибки
// 205 - 206
#define REG_RES_TS						207	// Время ts, мкс ×10
#define REG_RES_TF						208	// Время tf, мкс ×10
#define REG_RES_DUT_TRIG				209	// Признак открытия DUT
#define REG_RES_QRR						210	// Расчётный заряд Qrr по ГОСТ, мкКл ×100
#define REG_RES_IRR						211	// Ток обратного восстановления Irr, А ×10
#define REG_RES_TRR						212	// Время обратного восстановления trr, мкс ×10
#define REG_RES_TQ						213	// Время выключения Tq, мкс ×10
#define REG_RES_IDC						214	// Измеренный прямой ток, А
#define REG_RES_DIDT					215	// Измеренная скорость изменения тока, А/мкс ×10
#define REG_RES_QRR_INT					216	// Заряд Qrr по интегралу, мкКл ×10
#define REG_RES_VD						217	// Прямое напряжение, В
#define REG_RES_QRR_32B					218	// Старшее слово расчётного Qrr
#define REG_RES_QRR_INT_32B				219	// Старшее слово Qrr по интегралу
#define REG_CANA_BUSOFF_COUNTER			220	// Счётчик переходов в Bus-Off
#define REG_CANA_STATUS_REG				221	// Регистр состояния CAN
#define REG_CANA_STATUS_REG_32			222	// Старшее слово состояния CAN
#define REG_CANA_DIAG_TEC				223	// Счётчик ошибок передачи CAN
#define REG_CANA_DIAG_REC				224	// Счётчик ошибок приёма CAN
#define REG_CANB_BUSOFF_COUNTER			225	// Счётчик переходов в Bus-Off
#define REG_CANB_STATUS_REG				226	// Регистр состояния CAN
#define REG_CANB_STATUS_REG_32			227	// Старшее слово состояния CAN
#define REG_CANB_DIAG_TEC				228	// Счётчик ошибок передачи CAN
#define REG_CANB_DIAG_REC				229	// Счётчик ошибок приёма CAN
#define REG_DIAG_OUT_1					230	// Выходной регистр диагностики 1
#define REG_DIAG_OUT_2					231	// Выходной регистр диагностики 2
#define REG_DIAG_OUT_3					232	// Выходной регистр диагностики 3
// 233 - 234
#define REG_EP_ELEMENT_FRACT			235	// Длительность элементарного интервала, нс
#define REG_EP_STEP_FRACT_CNT			236	// Число интервалов на шаг осциллограммы
// 237
#define REG_RES_REVVOLT					238	// Амплитуда обратного напряжения, В
// 239 - 255

// Информация о прошивке
#define REG_FWINFO_SLAVE_NID			256	// Адрес CAN в режиме ведомого
#define REG_FWINFO_MASTER_NID			257	// Адрес CAN в режиме ведущего
// 258 - 259
#define REG_FWINFO_STR_LEN				260	// Длина строки с информацией о прошивке
#define REG_FWINFO_STR_BEGIN			261	// Начало строки с информацией о прошивке

// Команды CROVU
#define ACT_CROVU_APPLY_SETTINGS		10	// Применение настроек ячеек
#define ACT_CROVU_ENABLE_EXT_SYNC		106	// Разрешение внешней синхронизации

// Регистры CROVU
#define REG_CROVU_DESIRED_VOLTAGE		128	// Заданное напряжение на полке
#define REG_CROVU_VOLTAGE_RATE			129	// Скорость нарастания напряжения
#define REG_CROVU_CSU_VOLTAGE			130	// Смещение напряжения CSU, В ×10

// Команды FCROVU
#define ACT_FCROVU_CONFIG				10	// Применение настроек FCROVU

// Регистры FCROVU
#define REG_FCROVU_V_RATE_VALUE			129	// Скорость нарастания напряжения, В/мкс
#define REG_FCROVU_I_SHORT_CIRCUIT		130	// Ток короткого замыкания (400, 800, 1200, 1600 А)

// Команды осциллографа
#define ACT_SCOPE_START_TEST			100	// Запуск измерения
#define ACT_SCOPE_STOP_TEST				101	// Остановка измерения

// Регистры осциллографа
#define REG_SCOPE_CURRENT_AMPL			128	// Амплитуда тока, А
#define REG_SCOPE_MEASURE_MODE			129	// Режим регистрации Qrr или Qrr и Tq
#define REG_SCOPE_TR_050_METHOD			130	// Определение trr по уровню 50 % Irr
#define REG_SCOPE_VOLTAGE_AMPL			131	// Амплитуда напряжения, В
#define REG_SCOPE_DC_FALL_TIME			132	// Длительность окна оцифровки спада тока, мкс
#define REG_SCOPE_RESULT_IRR			201	// Амплитуда Irr, А ×10
#define REG_SCOPE_RESULT_TRR			202	// Время trr, мкс ×10
#define REG_SCOPE_RESULT_QRR			203	// Заряд Qrr, мкКл ×10
#define REG_SCOPE_RESULT_ZERO_I			204	// Время перехода тока через ноль, мкс ×10
#define REG_SCOPE_RESULT_ZERO_V			205	// Время перехода напряжения через ноль, мкс ×10
#define REG_SCOPE_RESULT_DIDT			206	// Скорость изменения тока, А/мкс ×10
#define REG_SCOPE_RESULT_IDC			207	// Прямой ток, А
#define REG_SCOPE_RESULT_VD				208	// Прямое напряжение, В
#define REG_SCOPE_RESULT_QRR_32B		209	// Старшее слово Qrr
#define REG_SCOPE_RESULT_TS				210	// Время ts, мкс ×10
#define REG_SCOPE_RESULT_TF				211	// Время tf, мкс ×10
#define REG_SCOPE_RESULT_TIME_0_90		212	// Время нарастания Irr от 0 до 90 %, мкс ×100
#define REG_SCOPE_RESULT_DUT_TRIG		213	// Признак открытия DUT
#define REG_SCOPE_RESULT_VR_MIN			214	// Амплитуда обратного напряжения, В
#define REG_SCOPE_EP_ELEMENT_FRACT		220	// Длительность элементарного интервала, нс
#define REG_SCOPE_EP_STEP_FRACT_CNT		221	// Число интервалов на шаг осциллограммы

// Массивы осциллографа
#define EP_SCOPE_IDC					1	// Осциллограмма тока
#define EP_SCOPE_VD						2	// Осциллограмма напряжения

// Массивы QSU
#define EP_Current						1	// Осциллограмма тока
#define EP_Voltage						2	// Осциллограмма напряжения
#define EP_DIAG1_DevTrig				3
#define EP_DIAG2_OSVTime				4
#define EP_DIAG3_Irr					5
#define EP_DIAG4_Trr					6
#define EP_DIAG5_Qrr					7
#define EP_DIAG6_Idc					8
#define EP_DIAG7_ZeroI					9
#define EP_DIAG8_ZeroV					10
#define EP_DIAG9_dIdt					11
#define EP_SlaveData					12	// Данные ведомого устройства
// 13 - 19
#define FEP_ExtInfoData					20	// Диагностические данные и JSON

// Источники запуска DUT
#define DUT_TRIG_CROVU					0	// По сигналу CROVU
#define DUT_TRIG_QSU					1	// По сигналу QSU
#define DUT_TRIG_SCOPE					2	// По сигналу осциллографа

// Результат операции
#define OPRESULT_NONE					0	// Нет результата
#define OPRESULT_OK						1	// Операция выполнена
#define OPRESULT_FAIL					2	// Ошибка выполнения

// Режимы работы
#define MODE_QRR_ONLY					0	// Измерение Qrr
#define MODE_QRR_TQ						1	// Измерение Qrr и Tq
#define MODE_DVDT_ONLY					2	// Только dV/dt

// Коды ошибок
#define FAULT_NONE						0	// Нет ошибки
#define FAULT_PROTOCOL					1	// Ошибка протокола связи
#define FAULT_LOGIC_GENERAL				2	// Ошибка автомата измерения
#define FAULT_LOGIC_CROVU				3	// Ошибка CROVU
#define FAULT_LOGIC_FCROVU				4	// Ошибка FCROVU
#define FAULT_LOGIC_DCU					5	// Ошибка DCU
#define FAULT_LOGIC_RCU					8	// Ошибка RCU
#define FAULT_LOGIC_SCOPE				11	// Ошибка осциллографа
#define FAULT_PRESSURE					12	// Нет давления
#define FAULT_TIMEOUT_GENERAL			13	// Превышено время измерения

// Дополнительные коды ошибок
#define FAULTEX_NONE					0	// Нет дополнительных данных
#define FAULTEX_PON_WRONG_STATE			1	// Неверное состояние при включении
#define FAULTEX_PON_TIMEOUT				2	// Таймаут включения
#define FAULTEX_CFG_WRONG_STATE			3	// Неверное состояние при настройке
#define FAULTEX_CFG_TIMEOUT				4	// Таймаут настройки
#define FAULTEX_POFF_WRONG_STATE		5	// Неверное состояние при отключении
#define FAULTEX_POFF_TIMEOUT			6	// Таймаут отключения
#define FAULTEX_READ_WRONG_STATE		7	// Неверное состояние при чтении данных
#define FAULTEX_READ_TIMEOUT			8	// Таймаут чтения данных
#define FAULTEX_PRECFG_TIMEOUT			9	// Таймаут предварительной настройки

// Предупреждения
#define WARNING_NONE					0	// Нет предупреждения

// Причины прерывания измерения
#define PROBLEM_NONE					0	// Нет проблемы
#define PROBLEM_MANUAL_STOP				1	// Измерение остановлено оператором
#define PROBLEM_NO_DIRECT_CURRENT		2	// Нет прямого тока
// 3
#define PROBLEM_IRR_TO_HIGH				4	// Слишком большой обратный ток
#define PROBLEM_DEVICE_TRIGGERED		5	// Прибор остался открытым
#define PROBLEM_IRR_TO_LOW				6	// Слишком малый обратный ток
#define PROBLEM_SAFETY					8	// Снято разрешение SFTY
#define PROBLEM_ID_TO_HIGH				9	// Прямой ток выше задаваемого
#define PROBLEM_HIGH_VR_MIN				10	// Обратное напряжение выше порога
#define PROBLEM_NO_RESULT				11	// Нет сохранённых результатов измерения

// Ошибки расчёта
#define PROBLEM_CALC_NONE				20	// Начальный код ошибок расчёта
#define PROBLEM_CALC_IRR				21	// Ошибка расчёта Irr
#define PROBLEM_CALC_IRR_025			22	// Ошибка расчёта уровня 25 % Irr
#define PROBLEM_CALC_IRR_090			23	// Ошибка расчёта уровня 90 % Irr
// 24
#define PROBLEM_CALC_DIDT				25	// Ошибка расчёта dI/dt
#define PROBLEM_CALC_TRR				26	// Ошибка расчёта trr
#define PROBLEM_CALC_QRR				27	// Ошибка расчёта Qrr
#define PROBLEM_CALC_VD_TRIG			28	// Ошибка определения открытия DUT по Vd

// Причины блокировки
#define DISABLE_NONE					0	// Нет блокировки
#define DISABLE_BAD_CLOCK				1001	// Ошибка тактирования

// Ошибки выполнения команд
#define ERR_NONE						0	// Нет ошибки
#define ERR_CONFIGURATION_LOCKED		1	// Запись параметров заблокирована
#define ERR_OPERATION_BLOCKED			2	// Операция недоступна в текущем состоянии
#define ERR_DEVICE_NOT_READY			3	// Устройство не готово
#define ERR_WRONG_PWD					4	// Неверный пароль

#endif // __DEV_OBJ_DIC_H
