/**
 * @file    keyboard.c
 * @brief   3x5 矩阵键盘扫描驱动
 *
 * 扫描方式：逐行拉高、读取列线电平；硬件串联二极管防鬼影，
 * 因此无需软件多键仲裁。每行电平稳定等待 100us，3 行合计约 0.3ms。
 */

#include "keyboard.h"
#include "delay.h"

typedef struct {
    GPIO_TypeDef *GPIOx;
    uint16_t GPIO_Pin;
} IO_PORT_PIN;

static const IO_PORT_PIN KEY_ROW[KEY_ROWS] = {
    {row1_GPIO_Port, row1_Pin},
    {row2_GPIO_Port, row2_Pin},
    {row3_GPIO_Port, row3_Pin}
};

static const IO_PORT_PIN KEY_COL[KEY_COLS] = {
    {col1_GPIO_Port, col1_Pin},
    {col2_GPIO_Port, col2_Pin},
    {col3_GPIO_Port, col3_Pin},
    {col4_GPIO_Port, col4_Pin},
    {col5_GPIO_Port, col5_Pin}
};

/**
 * @brief 扫描整个 3x5 键盘，刷新每个按键的即时状态
 * @param keyboard 输出：3 行 x 5 列按键状态数组
 */
void keyboard3_5_Scan(BtnState keyboard[KEY_ROWS][KEY_COLS])
{
    uint8_t i, j;

    for (i = 0; i < KEY_ROWS; i++) {
        HAL_GPIO_WritePin(KEY_ROW[i].GPIOx, KEY_ROW[i].GPIO_Pin, GPIO_PIN_SET);
        delay_us(100);
        for (j = 0; j < KEY_COLS; j++) {
            keyboard[i][j] =
                (HAL_GPIO_ReadPin(KEY_COL[j].GPIOx, KEY_COL[j].GPIO_Pin) == GPIO_PIN_SET)
                    ? Pressed
                    : Unpressed;
        }
        HAL_GPIO_WritePin(KEY_ROW[i].GPIOx, KEY_ROW[i].GPIO_Pin, GPIO_PIN_RESET);
    }
}