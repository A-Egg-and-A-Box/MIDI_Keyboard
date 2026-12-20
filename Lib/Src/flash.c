/**
 * @file    flash.c
 * @brief   STM32F103 内部 Flash 擦除与页写入实现
 */

#include "flash.h"

/**
 * @brief 擦除Flash中的指定页
 * @param address 目标地址(必须页对齐)
 * @retval 0 表示成功，否则返回非0
 */
static uint8_t Flash_ErasePage(uint32_t address){
	uint8_t status;
	uint32_t pageError = 0;
	FLASH_EraseInitTypeDef eraseInit = {0};

    // 配置擦除参数：页擦除模式，擦除1页，起始页地址
    eraseInit.TypeErase   = FLASH_TYPEERASE_PAGES;
    eraseInit.PageAddress = address;
    eraseInit.NbPages     = 1;

    //执行擦除
    status = HAL_FLASHEx_Erase(&eraseInit, &pageError);

    return status;
}

/**
 * @brief 向指定Flash页写入数据（长度不超过1KB）
 * @param page_addr 页起始地址（必须为页对齐，如0x0800FC00）
 * @param pData     指向待写入数据的指针（建议4字节对齐）
 * @param size      要写入的字节数（<= 1024）
 * @return 0 成功，否则返回错误码非0
 */
uint8_t Flash_WritePage(uint32_t page_addr, const uint32_t *pData, uint32_t size)
{
	if (size > 1024){
		return 1;
	}
    uint8_t status = HAL_OK;
    uint32_t offset;
    uint32_t words = (size + 3) / 4;   // size 向上取整到字，调用方需保证缓冲区尾部有最多3字节余量;

    // 1. 解锁Flash
    HAL_FLASH_Unlock();

    // 2. 擦除目标页（页擦除）
    status = Flash_ErasePage(page_addr);

    if (status != 0)    //擦除失败
    {
        HAL_FLASH_Lock();
        return status;
    }

    // 3. 写入数据（256个字，每个字4字节）
    for (offset = 0; offset < words; offset++)
    {
        status = HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD,
                                   page_addr + offset * 4,
                                   pData[offset]);
        if (status != HAL_OK)
        {
            break;  // 写入失败，退出循环
        }
    }

    // 4. 锁定Flash
    HAL_FLASH_Lock();
    return status;
}
