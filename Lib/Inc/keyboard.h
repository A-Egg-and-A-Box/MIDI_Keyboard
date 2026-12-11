#ifndef INC_KEYBOARD_H_
#define INC_KEYBOARD_H_

#include "main.h"

#define KEY_ROWS 3
#define KEY_COLS 5

//按键状态
typedef enum{
	Unpressed,
    Pressed
}BtnState;

//扫描读取整个键盘的按键状态
void keyboard3_5_Scan(BtnState keyboard[KEY_ROWS][KEY_COLS]);

//仅获取K1-K5的按键状态 (keyboard[0][0]为K1)
uint8_t keyboard3_5_State(BtnState keyboard[3][5]);

#endif /* INC_KEYBOARD_H_ */
