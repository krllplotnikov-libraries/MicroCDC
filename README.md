# MicroCDC

Минималистичный USB Device стек только для класса CDC ACM — виртуальный COM-порт. Аналог TinyUSB, сведённый к одной задаче: перечисление устройства и поток байтов в обе стороны. Устройство без драйверов определяется в Windows 10+ (usbser), Linux (cdc_acm) и macOS.

- Аппаратно-независимая библиотека: вся работа с USB-периферией идёт через функции из дескриптора, их реализация находится в `Board.c`.
- ISR только регистрирует событие (`…FromISR` кладёт его в кольцевую очередь), вся обработка выполняется в неблокирующем `MicroCDC_Run`.
- Дескрипторы устройства и конфигурации строятся автоматически из `MicroCDC_Config_st`.
- Кольцевые буферы приёма и передачи, API как у UART: `Write` / `Read` / `GetRxCount` / `GetTxFree`.
- Аппаратный flow control приёма: если буфер приёма полон, пакет не теряется — конечная точка не перевзводится, хост получает NAK до тех пор, пока приложение не прочитает данные.
- Автоматическая разбивка на пакеты и пакет нулевой длины (ZLP) после передачи, закончившейся полным пакетом.
- `SET/GET_LINE_CODING`, `SET_CONTROL_LINE_STATE` (DTR/RTS), `SEND_BREAK`, уведомление `SERIAL_STATE`, `ENDPOINT_HALT`, suspend/resume.
- Нет глобальных переменных и динамической памяти, всё состояние хранится в `MicroCDC_st` (≈ 1 КБ RAM при настройках по умолчанию, из них 512 байт — буферы данных).
- Заголовок компилируется в C++.

## Состав

```
MicroCDC.h          ← объект, дескриптор, API
MicroCDC.c          ← ядро: control-передачи, стандартные и CDC-запросы, буферы
Examples/STM32F103/ ← Board (HAL PCD), приложение Device (эхо), фрагмент main.c
tests/              ← host-тест на MicroTest с эмуляцией USB-хоста (make -C tests)
```

## Аппаратные функции (дескриптор)

| Поле | Назначение |
|---|---|
| `setConnection` | подключить/отключить устройство от шины (pull-up, запуск контроллера) |
| `setAddress` | установить адрес. Вызывается **до** статусной стадии SET_ADDRESS; если контроллер требует применять адрес после неё (STM32 USB FS), это делает порт (HAL делает это сам) |
| `openEndpoint` / `closeEndpoint` | открыть/закрыть конечную точку (control, bulk, interrupt) |
| `transmit` | начать IN-передачу (≤ max packet size). Буфер остаётся валидным до завершения. `BUSY` — повторить позже: библиотека повторит передачу данных в следующем `Run` |
| `receive` | подготовить приём OUT-пакета в буфер |
| `getReceivedSize` | размер последнего принятого OUT-пакета |
| `setStall` | установить/снять STALL |

События от контроллера (вызываются из ISR/колбэков HAL в `Board.c`):
`MicroCDC_ResetFromISR`, `MicroCDC_SetupFromISR`, `MicroCDC_DataInFromISR`, `MicroCDC_DataOutFromISR`, `MicroCDC_SuspendFromISR`, `MicroCDC_ResumeFromISR`.

Конечные точки фиксированы: `0x81` — interrupt IN уведомлений, `0x02` / `0x82` — bulk OUT / IN данных.

## Жизненный цикл

1. `Board_Init` вызывает `MicroCDC_Init` с аппаратными функциями; колбэки = `NULL`.
2. Приложение в своём `_Init` подписывается (`MicroCDC_Set…Callback`) и вызывает `MicroCDC_Start(&usbCdc, &config)`. Конфигурация — `static const` таблица приложения, она должна жить всё время работы.
3. `Device_Run` вызывает `MicroCDC_Run`. Вызывать как можно чаще (≤ 1 мс): после сброса шины хост ждёт ответа на SETUP.

```c
static const MicroCDC_Config_st usbCdcConfig = {
	.vendorId         = 0x1209,
	.productId        = 0x0002,
	.deviceVersionBcd = 0x0100,
	.manufacturer     = "MicroCDC",
	.product          = "MicroCDC Virtual COM Port",
	.serialNumber     = "000001",
	.maxPowerMa       = 100,
	.selfPowered      = false,
};
```

## Обмен данными

```c
// Передача: копирует в буфер передачи сколько поместится, отправка идёт в фоне
uint16_t written = 0;
MicroCDC_Result_et result = MicroCDC_Write(usbCdc, data, size, &written);

// Приём: забирает из буфера приёма до size байт
uint16_t read = 0;
(void)MicroCDC_Read(usbCdc, buffer, sizeof(buffer), &read);
```

| Функция | Поведение |
|---|---|
| `MicroCDC_Write` / `MicroCDC_WriteString` | `OK` и `written ≤ size` — сколько поместилось в буфер; `BUSY` — буфер полон; `ERROR_NOT_READY` — устройство не сконфигурировано |
| `MicroCDC_Read` | `OK` и `read` — сколько прочитано (может быть 0) |
| `MicroCDC_GetRxCount` / `MicroCDC_GetTxFree` | заполненность буферов — чтобы писать целиком или не писать вовсе |
| `MicroCDC_IsTxEmpty` | всё передано хосту, включая ZLP |
| `MicroCDC_ClearRx` / `MicroCDC_ClearTx` | сбросить буфер (уже отправленный в конечную точку пакет не отзывается) |
| `MicroCDC_IsConnected` | сконфигурировано, не в suspend и терминал открыл порт (DTR = 1) |
| `MicroCDC_GetLineCoding` | скорость, стоп-биты, чётность, биты данных, заданные хостом (по умолчанию 115200 8N1) — для моста USB-UART |
| `MicroCDC_GetControlLineState` | биты `MICROCDC_CONTROL_LINE_DTR` / `_RTS` |
| `MicroCDC_SendSerialState` | уведомление хосту о состоянии линий (`MICROCDC_SERIAL_STATE_DCD`, `_DSR`, `_RING`, ошибки); `BUSY`, пока предыдущее не забрано |

Пока терминал не открыл порт, хост обычно не читает bulk IN: переданные данные ждут в буфере и придут при открытии. Если старые данные не нужны — проверяйте `MicroCDC_IsConnected` перед записью или вызывайте `MicroCDC_ClearTx` при снятии DTR (так делает пример).

## Колбэки

| Колбэк | Когда |
|---|---|
| `eventCallback` | `RESET`, `CONFIGURED`, `UNCONFIGURED`, `SUSPEND`, `RESUME`, `LINE_CODING_CHANGED` (только при изменении), `CONTROL_LINE_STATE_CHANGED` (только при изменении), `BREAK` (длительность — `MicroCDC_GetBreakDuration`), `DATA_RECEIVED` (в буфер приёма добавлены данные), `DATA_SENT` (буфер передачи полностью передан) |
| `errorCallback` | `ERROR_HARDWARE` (отказ аппаратной функции), `ERROR_OVERFLOW` (переполнение очереди событий ISR) |

Все колбэки вызываются только из `MicroCDC_Run`, внутри них можно вызывать `Read`/`Write`.

## Настройки (`#define` до подключения или `-D`)

| Макрос | По умолчанию |
|---|---|
| `MICROCDC_ENDPOINT0_SIZE` | 64 |
| `MICROCDC_DATA_ENDPOINT_SIZE` | 64 (8, 16, 32 или 64) |
| `MICROCDC_NOTIFICATION_ENDPOINT_SIZE` | 16 (не меньше 10) |
| `MICROCDC_NOTIFICATION_INTERVAL_MS` | 16 |
| `MICROCDC_RX_BUFFER_SIZE` | 256 (не меньше размера пакета данных) |
| `MICROCDC_TX_BUFFER_SIZE` | 256 |
| `MICROCDC_CONTROL_BUFFER_SIZE` | 128 (дескриптор конфигурации — 67 байт, длина строк) |
| `MICROCDC_EVENT_QUEUE_SIZE` | 16 |

## Порт STM32F103 (HAL PCD)

См. `Examples/STM32F103`. В CubeMX включить USB Device FS **без** Middleware USB_DEVICE и прерывание USB. `Board.c` реализует аппаратные функции поверх `HAL_PCD_*` и переопределяет weak-колбэки `HAL_PCD_*Callback`. PMA распределяется статически по 64 байта на направление: EP0 + уведомления + данные занимают 448 из 512 байт.

Приложение `Device` — эхо: при открытии порта терминалом печатает приветствие и возвращает всё, что получило.

На Blue Pill резистор подтяжки D+ впаян, программного отключения нет: для переподключения после прошивки передёрните кабель или реализуйте `HAL_PCDEx_SetConnectionState` в `Board.c`, если на плате есть ключ.

Под другие контроллеры (STM32 OTG, GD32, CH32, nRF и т.д.) переписывается только `Board.c`.

## Тесты

Нужна установленная в систему библиотека [MicroTest](https://github.com/krllplotnikov-libraries/MicroTest).

```
make -C tests
```

Тест эмулирует USB-хост: перечисление, дескрипторы, CDC-запросы, приём с flow control, передачу с разбивкой на пакеты и ZLP, ENDPOINT_HALT, suspend/resume, переполнение очереди. Дополнительно сборка проверяет ядро и пример с `-Wconversion` и компиляцию заголовка в C++.

## Не реализовано

- Несколько портов CDC в одном устройстве (композит с IAD) и комбинация с другими классами.
- High-Speed, remote wakeup, альтернативные настройки интерфейсов.
- Команды AT / Call Management (`SEND_ENCAPSULATED_COMMAND` и т.п.) — не нужны для виртуального COM-порта.
