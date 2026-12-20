/**
 * @file    flash.h
 * @brief   STM32F103 内部 Flash 页写入接口（保留的通用存储工具）
 */

#ifndef INC_FLASH_H_
#define INC_FLASH_H_

#include "main.h"

#define FLASH_PAGE_SIZE_BYTES 1024U            /* STM32F103C8T6 每页 1KB */

/**
 * @brief 擦除目标页并写入数据
 * @param page_addr 页起始地址（必须页对齐）
 * @param pData     待写入缓冲区
 * @param size      写入字节数（不超过一页）
 * @return 0 成功，非 0 失败
 */
uint8_t Flash_WritePage(uint32_t page_addr, const uint32_t *pData, uint32_t size);

#endif /* INC_FLASH_H_ */
