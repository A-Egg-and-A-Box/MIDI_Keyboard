#ifndef INC_FLASH_H_
#define INC_FLASH_H_

#include "main.h"

#define FLASH_PAGE_SIZE_BYTES 1024U            //Stm32f103c8t6的flash每页大小为1024字节

uint8_t Flash_WritePage(uint32_t page_addr, const uint32_t *pData, uint32_t size);

#endif /* INC_FLASH_H_ */
