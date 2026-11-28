#include "Board.h"
#include "main.h"
#include "usb.h"

// Раскладка PMA STM32F103 (512 байт): таблица BTABLE на 8 конечных точек,
// далее по 64 байта на каждое направление каждой конечной точки.
// MicroCDC использует EP0 (OUT/IN), 0x81 (уведомления), 0x02/0x82 (данные): занято 64 + 6 * 64 = 448 байт
#define BOARD_USB_PMA_SIZE            512
#define BOARD_USB_PMA_BTABLE_SIZE     64
#define BOARD_USB_PMA_ENDPOINT_SIZE   64
#define BOARD_USB_ENDPOINT_NUMBER     0x0F
#define BOARD_USB_ENDPOINT_IN         0x80

static Board_st* boardInstance = NULL;

static PCD_HandleTypeDef* getUsbHandle(MicroCDC_st* _microCdc);
static MicroCDC_Result_et usbSetConnection(MicroCDC_st* _microCdc, bool _connected);
static void               usbSetAddress(MicroCDC_st* _microCdc, uint8_t _address);
static MicroCDC_Result_et usbOpenEndpoint(MicroCDC_st* _microCdc, uint8_t _endpointAddress, MicroCDC_EndpointType_et _type, uint16_t _maxPacketSize);
static void               usbCloseEndpoint(MicroCDC_st* _microCdc, uint8_t _endpointAddress);
static MicroCDC_Result_et usbTransmit(MicroCDC_st* _microCdc, uint8_t _endpointAddress, const uint8_t* _data, uint16_t _size);
static MicroCDC_Result_et usbReceive(MicroCDC_st* _microCdc, uint8_t _endpointAddress, uint8_t* _buffer, uint16_t _size);
static uint16_t           usbGetReceivedSize(MicroCDC_st* _microCdc, uint8_t _endpointAddress);
static void               usbSetStall(MicroCDC_st* _microCdc, uint8_t _endpointAddress, bool _stall);
static uint8_t            convertEndpointType(MicroCDC_EndpointType_et _type);
static MicroCDC_Result_et convertResult(HAL_StatusTypeDef _status);

void Board_Init(Board_st* _board){
	boardInstance = _board;

	MicroCDC_Descriptor_st usbCdcDescriptor = {
		.setConnection   = usbSetConnection,
		.setAddress      = usbSetAddress,
		.openEndpoint    = usbOpenEndpoint,
		.closeEndpoint   = usbCloseEndpoint,
		.transmit        = usbTransmit,
		.receive         = usbReceive,
		.getReceivedSize = usbGetReceivedSize,
		.setStall        = usbSetStall,
		.eventCallback   = NULL,
		.errorCallback   = NULL,
		.context         = NULL,
	};
	MicroCDC_Init(&_board->usbCdc, &usbCdcDescriptor);
}

//-----HAL callbacks-----
void HAL_PCD_ResetCallback(PCD_HandleTypeDef* hpcd){
	if((boardInstance != NULL) && (hpcd == &hpcd_USB_FS)){
		MicroCDC_ResetFromISR(&boardInstance->usbCdc);
	}
}

void HAL_PCD_SetupStageCallback(PCD_HandleTypeDef* hpcd){
	if((boardInstance != NULL) && (hpcd == &hpcd_USB_FS)){
		MicroCDC_SetupFromISR(&boardInstance->usbCdc, (const uint8_t*)hpcd->Setup);
	}
}

void HAL_PCD_DataInStageCallback(PCD_HandleTypeDef* hpcd, uint8_t epnum){
	if((boardInstance != NULL) && (hpcd == &hpcd_USB_FS)){
		MicroCDC_DataInFromISR(&boardInstance->usbCdc, epnum);
	}
}

void HAL_PCD_DataOutStageCallback(PCD_HandleTypeDef* hpcd, uint8_t epnum){
	if((boardInstance != NULL) && (hpcd == &hpcd_USB_FS)){
		MicroCDC_DataOutFromISR(&boardInstance->usbCdc, epnum);
	}
}

void HAL_PCD_SuspendCallback(PCD_HandleTypeDef* hpcd){
	if((boardInstance != NULL) && (hpcd == &hpcd_USB_FS)){
		MicroCDC_SuspendFromISR(&boardInstance->usbCdc);
	}
}

void HAL_PCD_ResumeCallback(PCD_HandleTypeDef* hpcd){
	if((boardInstance != NULL) && (hpcd == &hpcd_USB_FS)){
		MicroCDC_ResumeFromISR(&boardInstance->usbCdc);
	}
}
//-----HAL callbacks-----

static PCD_HandleTypeDef* getUsbHandle(MicroCDC_st* _microCdc){
	if(_microCdc == &boardInstance->usbCdc){
		return &hpcd_USB_FS;
	}

	return NULL;
}

static MicroCDC_Result_et usbSetConnection(MicroCDC_st* _microCdc, bool _connected){
	PCD_HandleTypeDef* pcd = getUsbHandle(_microCdc);

	if(pcd == NULL){
		return MICROCDC_RESULT_ERROR_INVALID_ARGUMENT;
	}

	if(_connected){
		return convertResult(HAL_PCD_Start(pcd));
	}

	return convertResult(HAL_PCD_Stop(pcd));
}

static void usbSetAddress(MicroCDC_st* _microCdc, uint8_t _address){
	PCD_HandleTypeDef* pcd = getUsbHandle(_microCdc);

	if(pcd != NULL){
		(void)HAL_PCD_SetAddress(pcd, _address);
	}
}

static MicroCDC_Result_et usbOpenEndpoint(MicroCDC_st* _microCdc, uint8_t _endpointAddress, MicroCDC_EndpointType_et _type, uint16_t _maxPacketSize){
	PCD_HandleTypeDef* pcd = getUsbHandle(_microCdc);

	if((pcd == NULL) || (_maxPacketSize > BOARD_USB_PMA_ENDPOINT_SIZE)){
		return MICROCDC_RESULT_ERROR_INVALID_ARGUMENT;
	}

	uint8_t  endpointIndex = (uint8_t)(((_endpointAddress & BOARD_USB_ENDPOINT_NUMBER) * 2) + (((_endpointAddress & BOARD_USB_ENDPOINT_IN) != 0) ? 1 : 0));
	uint16_t pmaAddress    = (uint16_t)(BOARD_USB_PMA_BTABLE_SIZE + (endpointIndex * BOARD_USB_PMA_ENDPOINT_SIZE));

	if((pmaAddress + BOARD_USB_PMA_ENDPOINT_SIZE) > BOARD_USB_PMA_SIZE){
		return MICROCDC_RESULT_ERROR_INVALID_ARGUMENT;
	}

	if(HAL_PCDEx_PMAConfig(pcd, _endpointAddress, PCD_SNG_BUF, pmaAddress) != HAL_OK){
		return MICROCDC_RESULT_ERROR_HARDWARE;
	}

	return convertResult(HAL_PCD_EP_Open(pcd, _endpointAddress, _maxPacketSize, convertEndpointType(_type)));
}

static void usbCloseEndpoint(MicroCDC_st* _microCdc, uint8_t _endpointAddress){
	PCD_HandleTypeDef* pcd = getUsbHandle(_microCdc);

	if(pcd != NULL){
		(void)HAL_PCD_EP_Close(pcd, _endpointAddress);
	}
}

static MicroCDC_Result_et usbTransmit(MicroCDC_st* _microCdc, uint8_t _endpointAddress, const uint8_t* _data, uint16_t _size){
	PCD_HandleTypeDef* pcd = getUsbHandle(_microCdc);

	if(pcd == NULL){
		return MICROCDC_RESULT_ERROR_INVALID_ARGUMENT;
	}

	return convertResult(HAL_PCD_EP_Transmit(pcd, _endpointAddress, (uint8_t*)_data, _size));
}

static MicroCDC_Result_et usbReceive(MicroCDC_st* _microCdc, uint8_t _endpointAddress, uint8_t* _buffer, uint16_t _size){
	PCD_HandleTypeDef* pcd = getUsbHandle(_microCdc);

	if(pcd == NULL){
		return MICROCDC_RESULT_ERROR_INVALID_ARGUMENT;
	}

	return convertResult(HAL_PCD_EP_Receive(pcd, _endpointAddress, _buffer, _size));
}

static uint16_t usbGetReceivedSize(MicroCDC_st* _microCdc, uint8_t _endpointAddress){
	PCD_HandleTypeDef* pcd = getUsbHandle(_microCdc);

	if(pcd == NULL){
		return 0;
	}

	return (uint16_t)HAL_PCD_EP_GetRxCount(pcd, _endpointAddress);
}

static void usbSetStall(MicroCDC_st* _microCdc, uint8_t _endpointAddress, bool _stall){
	PCD_HandleTypeDef* pcd = getUsbHandle(_microCdc);

	if(pcd == NULL){
		return;
	}

	if(_stall){
		(void)HAL_PCD_EP_SetStall(pcd, _endpointAddress);
	}
	else{
		(void)HAL_PCD_EP_ClrStall(pcd, _endpointAddress);
	}
}

static uint8_t convertEndpointType(MicroCDC_EndpointType_et _type){
	switch(_type){
	case MICROCDC_ENDPOINT_TYPE_CONTROL:{
		return EP_TYPE_CTRL;
	}

	case MICROCDC_ENDPOINT_TYPE_BULK:{
		return EP_TYPE_BULK;
	}

	default: break;
	}

	return EP_TYPE_INTR;
}

static MicroCDC_Result_et convertResult(HAL_StatusTypeDef _status){
	switch(_status){
	case HAL_OK:{
		return MICROCDC_RESULT_OK;
	}

	case HAL_BUSY:{
		return MICROCDC_RESULT_BUSY;
	}

	default: break;
	}

	return MICROCDC_RESULT_ERROR_HARDWARE;
}
