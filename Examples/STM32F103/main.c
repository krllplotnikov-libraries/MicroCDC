// Фрагменты main.c, сгенерированного STM32CubeMX (STM32F103, USB Device без Middleware).
// В CubeMX: Connectivity -> USB -> Device (FS), Middleware USB_DEVICE не включать,
// NVIC: USB low priority or CAN RX0 interrupts — включить,
// Project Manager -> Code Generator -> "Generate peripheral initialization as a pair of .c/.h files per peripheral".

/* USER CODE BEGIN Includes */
#include "Board.h"
#include "Device.h"
/* USER CODE END Includes */

/* USER CODE BEGIN 0 */
//-----Variables-----
Board_st  board  = {0};
Device_st device = {0};
//-----Variables-----



//-----Descriptors-----
Device_Descriptor_st deviceDescriptor = {
	.usbCdc = &board.usbCdc,
};
//-----Descriptors-----
/* USER CODE END 0 */

int main(void){
	HAL_Init();
	SystemClock_Config();
	MX_GPIO_Init();
	MX_USB_PCD_Init();

	/* USER CODE BEGIN 2 */
	Board_Init(&board);
	Device_Init(&device, &deviceDescriptor);
	/* USER CODE END 2 */

	while(1){
		/* USER CODE BEGIN 3 */
		Device_Run(&device);
		/* USER CODE END 3 */
	}
}
