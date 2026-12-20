/**
 * @file    keyboard.h
 * @brief   3x5 矩阵键盘驱动接口
 */

#ifndef INC_KEYBOARD_H_
#define INC_KEYBOARD_H_

#include "main.h"

#define KEY_ROWS 3
#define KEY_COLS 5

/* 按键状态 */
typedef enum {
    Unpressed = 0,
    Pressed
} BtnState;

/**
 * @brief 扫描 3x5 键盘并刷新状态数组
 * @param keyboard 3 行 x 5 列状态数组（行优先）
 */
void keyboard3_5_Scan(BtnState keyboard[KEY_ROWS][KEY_COLS]);

#endif /* INC_KEYBOARD_H_ */
