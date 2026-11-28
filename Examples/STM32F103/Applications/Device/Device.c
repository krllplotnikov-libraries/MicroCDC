#include "Device.h"

//-----USB configuration-----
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
//-----USB configuration-----

static const char banner[] = "MicroCDC echo. Type something...\r\n";

static void usbCdcEvent(MicroCDC_st* _microCdc, MicroCDC_Event_et _event);
static void usbCdcError(MicroCDC_st* _microCdc, MicroCDC_Result_et _result);
static void processBanner(Device_st* _device);
static void processEcho(Device_st* _device);

void Device_Init(Device_st* _device, Device_Descriptor_st* _descriptor){
	_device->descriptor = *_descriptor;

	_device->bannerPending = false;
	_device->usbErrorCount = 0;

	MicroCDC_SetEventCallback(_device->descriptor.usbCdc, usbCdcEvent, _device);
	MicroCDC_SetErrorCallback(_device->descriptor.usbCdc, usbCdcError, _device);

	if(MicroCDC_Start(_device->descriptor.usbCdc, &usbCdcConfig) != MICROCDC_RESULT_OK){
		_device->state = DEVICE_STATE_ERROR;
		return;
	}

	_device->state = DEVICE_STATE_WAIT_CONNECTED;
}

void Device_Run(Device_st* _device){
	MicroCDC_Run(_device->descriptor.usbCdc);

	switch(_device->state){
	case DEVICE_STATE_ECHO:{
		processBanner(_device);
		processEcho(_device);
		break;
	}

	default: break;
	}
}

static void usbCdcEvent(MicroCDC_st* _microCdc, MicroCDC_Event_et _event){
	Device_st* device = (Device_st*)_microCdc->descriptor.context;

	switch(_event){
	case MICROCDC_EVENT_CONTROL_LINE_STATE_CHANGED:{
		// Терминал открыл порт (DTR = 1) — приветствие, закрыл — ждём следующего открытия
		if(MicroCDC_IsConnected(_microCdc)){
			if(device->state == DEVICE_STATE_WAIT_CONNECTED){
				device->bannerPending = true;

				device->state = DEVICE_STATE_ECHO;
			}
		}
		else if(device->state == DEVICE_STATE_ECHO){
			device->bannerPending = false;
			MicroCDC_ClearTx(_microCdc);

			device->state = DEVICE_STATE_WAIT_CONNECTED;
		}
		break;
	}

	case MICROCDC_EVENT_UNCONFIGURED:{
		if(device->state == DEVICE_STATE_ECHO){
			device->bannerPending = false;

			device->state = DEVICE_STATE_WAIT_CONNECTED;
		}
		break;
	}

	default: break;
	}
}

static void usbCdcError(MicroCDC_st* _microCdc, MicroCDC_Result_et _result){
	Device_st* device = (Device_st*)_microCdc->descriptor.context;

	(void)_result;

	device->usbErrorCount++;
}

static void processBanner(Device_st* _device){
	MicroCDC_st* usbCdc = _device->descriptor.usbCdc;

	if(!_device->bannerPending || (MicroCDC_GetTxFree(usbCdc) < (sizeof(banner) - 1))){
		return;
	}

	(void)MicroCDC_WriteString(usbCdc, banner, NULL);

	_device->bannerPending = false;
}

static void processEcho(Device_st* _device){
	MicroCDC_st* usbCdc = _device->descriptor.usbCdc;
	uint8_t      chunk[DEVICE_ECHO_CHUNK_SIZE];
	uint16_t     size   = MicroCDC_GetRxCount(usbCdc);
	uint16_t     txFree = MicroCDC_GetTxFree(usbCdc);
	uint16_t     read   = 0;

	if(_device->bannerPending){
		return;
	}

	if(size > txFree){
		size = txFree;
	}
	if(size > DEVICE_ECHO_CHUNK_SIZE){
		size = DEVICE_ECHO_CHUNK_SIZE;
	}
	if(size == 0){
		return;
	}

	(void)MicroCDC_Read(usbCdc, chunk, size, &read);
	(void)MicroCDC_Write(usbCdc, chunk, read, NULL);
}
