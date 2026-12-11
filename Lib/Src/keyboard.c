#include "keyboard.h"
#include "delay.h"

typedef struct IO_PORT_PIN{
	GPIO_TypeDef *GPIOx;
	uint16_t GPIO_Pin;
}IO_PORT_PIN;

static IO_PORT_PIN KEY_ROW[KEY_ROWS] = {
		{row1_GPIO_Port, row1_Pin},
		{row2_GPIO_Port, row2_Pin},
		{row3_GPIO_Port, row3_Pin}
};

static IO_PORT_PIN KEY_COL[KEY_COLS] = {
		{col1_GPIO_Port, col1_Pin},
		{col2_GPIO_Port, col2_Pin},
		{col3_GPIO_Port, col3_Pin},
		{col4_GPIO_Port, col4_Pin},
		{col5_GPIO_Port, col5_Pin}
};

//扫描键盘,以更新所有按键的状态
void keyboard3_5_Scan(BtnState keyboard[KEY_ROWS][KEY_COLS]){
	int i,j;

	//逐行拉高、列下拉，读到高即按下;每行等100us稳定;按键硬件串二极管防鬼影，故不做多键仲裁**
	//注:原来等500us,3行共1.5ms。列线挂的是芯片内部下拉(约40kΩ),配几十pF杂散电容,
	//   上升时间不到1us,100us已经留了100倍余量,足以吃掉按键抖动的前沿。
	for (i = 0; i < KEY_ROWS; i++)
	{
		HAL_GPIO_WritePin(KEY_ROW[i].GPIOx, KEY_ROW[i].GPIO_Pin, GPIO_PIN_SET);
		delay_us(100);       //等待IO口电平稳定
		for (j = 0; j < KEY_COLS; j++)
		{
			if ( HAL_GPIO_ReadPin(KEY_COL[j].GPIOx, KEY_COL[j].GPIO_Pin) == 1 )
			{
				keyboard[i][j] = Pressed;
			}
			else
			{
				keyboard[i][j] = Unpressed;
			}
		}
		HAL_GPIO_WritePin(KEY_ROW[i].GPIOx, KEY_ROW[i].GPIO_Pin, GPIO_PIN_RESET);
	}
}

//松手才返回一次键值（单触发）,专供阻塞菜单防长按连发;固定只扫第一行 K1–K5.形参 keyboard 未使用是有意保留统一签名
uint8_t keyboard3_5_State(BtnState keyboard[3][5]){
    static uint8_t last_key = 0;   // 记录上一次的按键状态
    static uint8_t key_lock = 0;    // 消抖锁定
    uint8_t now_key = 0;           // 当前按键
	int i,j;

	// 1. 扫描当前按键（只扫K1-K5，即j=0~4）
	for (i = 0; i < 1; i++)
	{
		HAL_GPIO_WritePin(KEY_ROW[i].GPIOx, KEY_ROW[i].GPIO_Pin, GPIO_PIN_SET);
		delay_us(100);                                                                //等待IO口电平稳定
		for (j = 0; j < KEY_COLS; j++)
		{
			if ( HAL_GPIO_ReadPin(KEY_COL[j].GPIOx, KEY_COL[j].GPIO_Pin) == 1 )
			{
				now_key = (j+1);   //仅获取K1-K5的按键状态
			}
		}
		HAL_GPIO_WritePin(KEY_ROW[i].GPIOx, KEY_ROW[i].GPIO_Pin, GPIO_PIN_RESET);
	}

    // 2. 非阻塞松手检测逻辑
    // 情况1：当前有按键，记录状态
    if(now_key != 0){
        last_key = now_key;
        key_lock = 1;  // 标记按键已按下
    }
    // 情况2：当前无按键，且之前有按下则判定为松开
    else if(now_key == 0 && key_lock == 1){
        uint8_t ret_key = last_key; // 返回按下的键
        last_key = 0;
        key_lock = 0;
        return ret_key; // 松手，返回键值
    }

    // 无动作 / 按下过程中则返回0
	return 0;
}

