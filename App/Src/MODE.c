#include "MODE.h"
#include "link.h"       //Mode_Chosen() 里也要跑一次 Link_Poll()，见下方说明

//在回放功能中使用,用于标志什么通道用于回放
volatile uint8_t CH1_Chosen = 0, CH2_Chosen = 0, CH3_Chosen = 0, CH4_Chosen = 0;

static uint8_t KeyNum = 0;
uint8_t CurrMode = 0x00, NextMode = 0x00;   //当前模式和下一个模式，用于多模式切换

/* ------------------------------------------------------------------
 * 分页刷屏调度
 * 原来各模式 Loop 里一上来就 OLED_ShowFrame()，整屏 8 页一次性推完，
 * I2C 400kHz 下要堵 26ms。这段时间主循环什么都干不了，键盘扫不到，
 * 表现出来就是"按下去要等一下才出声"。
 * 现在把一帧拆成 8 次、每次只推一页(约 3.3ms)，并在推页之前先跑一次业务，
 * 于是按键响应最坏从 26ms 降到 3.3ms 左右。
 * ------------------------------------------------------------------ */
static uint8_t oled_page = 0;               //0~7：下一次要推给 OLED 的页号

//取下一页页号并自增，8 页循环
static uint8_t UI_NextPage(void)
{
	uint8_t page = oled_page;
	oled_page = (oled_page + 1) & 0x07;
	return page;
}

//进入新模式时把游标归零，避免第一帧从半截开始画
static void UI_ResetPageCursor(void)
{
	oled_page = 0;
}

//选择什么模式？
void Mode_Chosen(){
	KeyNum = 0;
	CurrMode = 0x00;
	NextMode = 0x00;

	/* 选模式之前先把参数指针挂到默认通道上（通道 0、乐器 0、八度 5、延音关）。
	 * 否则 MIDI_Param 一直是空指针，Link_SendParamReport() 会在开头直接 return，
	 * 于是"上电但还没按键选模式"这段时间，串口/网页只能收到 STATE，收不到那 9 字节参数。
	 * 选完模式后各 ModeXX_Init() 会把它改指向对应通道，不影响原有逻辑。 */
	if (MIDI_Param == 0)
	{
		MIDI_Param = &Channel0_MIDI_param;
	}

	Menu_Mode_Chosen();
    do{
	    KeyNum = UI_Key();
	    if (KeyNum == 1) NextMode = MODE_RECORD_ONLY;
	    if (KeyNum == 2) NextMode = MODE_RECORD_REPLAY;
	    if (KeyNum == 3) NextMode = MODE_PLAY_ONLY;
	    if (KeyNum == 4) NextMode = MODE_PLAY_REPLAY;

	    /* 这一步不能省。
	     * 本函数是阻塞的：不按 1~4 键就永远不返回，而 Link_Poll() 原本只在
	     * main 的 while(1) 里调用。结果就是"上电 → 按键选模式"这一整段
	     * 时间串口一个字节都不发，串口助手和 ESP32 都会以为板子没启动。
	     * 在这里补一次轮询，选模式期间链路照样每 500ms 上报 STATE+PARAM_RPT。
	     * 顺带也是网页 KEY_EVENT 能进来的唯一通道。 */
	    Link_Poll();
    }while(NextMode == 0x00);
}

//录制功能依赖定时器中断函数,所以定时器启动才会开始/继续录制,flag为1时意味定时器启动,录制进行中,为0时意味录制暂停
static uint8_t rec_pause_flag = 0;

//在录制模式下,按下两个编码器按钮各调用的回调函数
void onKnob1Pressed_Record(void){
	Mode11_Exit();
}

// 启停 TIM1 = 录制暂停 / 继续
void onKnob2Pressed_Record(void){
    if (rec_pause_flag == 0){
    	//录制功能依赖定时器中断函数,所以定时器启动才会开始/继续录制,flag为1时意味录制进行中,0时意味录制暂停
    	HAL_TIM_Base_Start_IT(&htim1);
    	rec_pause_flag = 1;
    }
    else {
    	//定时器暂停时意味着停止录制.
    	HAL_TIM_Base_Stop_IT(&htim1);
    	rec_pause_flag = 0;
    }
}

//Mode0x11:录制功能初始化;
uint8_t Mode11_Init(){
	uint8_t KeyNum = 0;
	uint8_t The_Selected_Channel;

	// 1.选择哪个通道进行录制+确认或重选
    do{
		Menu_Record_Chosen();                                         //显示选择通道界面
		The_Selected_Channel = 0;
		do{
			//按下K1-K4键继续；按 K5 退回选模式界面（原来这里是个死循环，按 K5 没反应）
			KeyNum = UI_Key();
			Link_Poll();
			if (KeyNum == 5){
				/* 取消录制向导：就地重开选模式界面（阻塞到用户选好为止），
				   然后告诉调用方"已经处理过了，别再往下走"。
				   Mode_Chosen 返回时 CurrMode=0、NextMode=新模式，
				   main 下一圈就会自动切过去。 */
				Mode_Chosen();
				return 1;
			}
			The_Selected_Channel = KeyNum;
		}while(The_Selected_Channel <1 || The_Selected_Channel > 4);

		//显示"确认是否选择该通道"界面
		Menu_Record_Reconfirm(The_Selected_Channel);
		KeyNum = 0;                                                  //重置按键状态;
		delay_ms(500);

		//按下K1或K5继续
		do{
			KeyNum = UI_Key();
			Link_Poll();
		}while(KeyNum != 1 && KeyNum != 5);

    }while(KeyNum == 1);                                             //若按下K1则重新选择通道界面，按下K5进入下一阶段
    //////////////////////////////////////////

    // 将用户选择的通道绑定到缓存数据里.
    ChannelX_MIDI_param.Channel = The_Selected_Channel;
    MIDI_Param = &ChannelX_MIDI_param;
	KeyNum = 0;                                                     //重置按键状态;

    // 2.对选择的录制通道用编码器进行乐器、大调、八度和音效等参数选择,按下K5录制开始后不能再更改参数.
    do{
    	Knob_Btn();                                                      //检测两个编码器按钮是否按下并进行处理
    	Knob_Loop(&knob1);                                               //检测编码器是否有旋转并进行处理
    	Knob_Loop(&knob2);

    	Menu_RecordSetting_Show();                                       //屏幕更新和显示
    	KeyNum = UI_Key();                                               //检查K5按键是否按下
    	Link_Poll();                                                     //让网页的按键和参数也能进来
    }while (KeyNum != 5);
    ////////////////////////////////////////////

    // 将用户选定的参数绑定到缓存数据里.
    ChannelX_MIDI_RecordFile.param = ChannelX_MIDI_param;

    // 录制模式下,绑定两个编码器按钮各调用的回调函数,以适应录制模式需求
    Knob_BindPressed(&knob1, onKnob1Pressed_Record);
    Knob_BindPressed(&knob2, onKnob2Pressed_Record);

    rec_pause_flag = 0;
	time = 0;
	write_idx = 0;
    record_tick = 0;
    UI_ResetPageCursor();
    return 0;
}

//Mode11(录制)模式循环
void Mode11_Loop(){
	uint8_t record_full;
	// 帧首重绘显存：保证 8 页推给 OLED 的都是同一帧内容，画面不会撕裂
	if (oled_page == 0){
		UI_SetScreen(LINK_SCR_RECORDING);
		OLED_NewFrame();
		OLED_Record_Show();            //将记录页面绘制到帧缓冲区
	}
	Knob_Btn();
	record_full = MIDI_Record();   //扫描键盘并捕获，当缓冲区即将满时返回1
	OLED_ShowPage(UI_NextPage());  //只推一页，约 3.3ms，不阻塞录制节拍

	if (record_full){
		Mode11_Exit();
	}
}

//进行录制的收尾工作,并再次选择模式
void Mode11_Exit(){
    HAL_TIM_Base_Stop_IT(&htim1);
    rec_pause_flag = 0;

    //对录制文件加上结束标志
    ChannelX_MIDI_RecordFile.Data[write_idx++] = 0xAA;
    ChannelX_MIDI_RecordFile.Data[write_idx++] = 0xBB;

    //界面显示,通过按下K1或K5进入下一步
	UI_SetScreen(LINK_SCR_SAVE);          //网页同步弹"是否保存"这一屏
	OLED_NewFrame();
	OLED_PrintASCIIString(0, 0, "save this Recording?", &afont12x6, OLED_COLOR_NORMAL);
	OLED_PrintASCIIString(0, 48, "<-K1:NO", &afont12x6, OLED_COLOR_NORMAL);
	OLED_PrintASCIIString(80, 48, "YES:k5->", &afont12x6, OLED_COLOR_NORMAL);
	OLED_ShowFrame();
	do{
		KeyNum = UI_Key();
		Link_Poll();
	}while(KeyNum != 1 && KeyNum != 5);

	if (KeyNum == 5){
		//将数据写入flash中
		Record_SaveToFlash(&ChannelX_MIDI_RecordFile);
		OLED_NewFrame();
		OLED_PrintASCIIString(0, 0, "write to flash!", &afont12x6, OLED_COLOR_NORMAL);
		OLED_ShowFrame();
		//
	}

	delay_ms(500);
	// 重新绑定回非录制模式下,两个编码器按钮各调用的回调函数,以适应可能的弹奏模式需求
	Knob_BindPressed(&knob1, onKnob1Pressed);
	Knob_BindPressed(&knob2, onKnob2Pressed);
	Mode_Chosen();
}

//阻塞：选择回放什么通道,按K5下一步
static void Wizard_SelectReplayChannels(void){
	uint8_t KeyNum = 0;
	do{
	    KeyNum = UI_Key();
	    Link_Poll();                                    //网页也能勾选通道
	    if (KeyNum == 1) CH1_Chosen = !CH1_Chosen;
	    if (KeyNum == 2) CH2_Chosen = !CH2_Chosen;
	    if (KeyNum == 3) CH3_Chosen = !CH3_Chosen;
	    if (KeyNum == 4) CH4_Chosen = !CH4_Chosen;
		Menu_Replay_Chosen(CH1_Chosen, CH2_Chosen, CH3_Chosen, CH4_Chosen);
	}while(KeyNum != 5);
}

//Mode0x12:录制-回放模式初始化:复用Mode11_Init录制向导，再追加选回放通道"
void Mode12_Init(){
	/* 录制向导里按 K5 取消时，Mode11_Init 内部已经重开选模式界面了，这里直接收手，
	   别再往下走选回放通道——否则会拿着一个没确认的通道去 Replay_Init。 */
	if (Mode11_Init() != 0){
		return;
	}

	//选择回放什么通道,按K5下一步
	Wizard_SelectReplayChannels();

	//对选择的回放通道进行初始化设置
	Replay_Init();
}

//录制模式循环,回放功能在定时中断函数实现.
void Mode12_Loop(){
	uint8_t record_full;
	if (oled_page == 0){
		UI_SetScreen(LINK_SCR_RECORDING);
		OLED_NewFrame();
		OLED_Record_Show();
	}
	Knob_Btn();
	record_full = MIDI_Record();
	OLED_ShowPage(UI_NextPage());
	if (record_full){
		Mode11_Exit();
	}
}

//进行录制的收尾工作,并再次选择模式
void Mode12_Exit(){
	Mode11_Exit();
}

//模式0x21:仅弹奏模式;
void Mode21_Init(){
	  MIDI_Param = &Channel0_MIDI_param;
	  MIDI_Set_all(MIDI_Param);
	  UI_ResetPageCursor();
}

//弹奏模式循环
void Mode21_Loop(){
	// 帧首重绘显存(参数页)，之后 8 次推页期间不再重绘，画面不会撕裂
	if (oled_page == 0){
		UI_SetScreen(LINK_SCR_PLAY);
		OLED_NewFrame();
		OLED_Param_Update();   //把参数页绘制到显存
	}
	MIDI_Play();                      // 扫键+发声，约 1~2ms，每 3.3ms 就跑一次
	OLED_ShowPage(UI_NextPage());     // 单页上屏，约 3.3ms
}

//模式0x22:弹奏-回放模式;
void Mode22_Init(){
	//选择回放什么通道,按K5下一步
	Wizard_SelectReplayChannels();
	//对选择的通道进行初始化设置
	Replay_Init();

	MIDI_Param = &Channel0_MIDI_param;
	UI_ResetPageCursor();
}

//弹奏模式循环,回放功能在定时中断函数里实现
void Mode22_Loop(){
	if (oled_page == 0){
		UI_SetScreen(LINK_SCR_PLAY);
		OLED_NewFrame();
		OLED_Param_Update();   //把参数页绘制到显存
	}
	MIDI_Play();                      // 扫键+发声
	OLED_ShowPage(UI_NextPage());     // 单页上屏，防止堵住按键扫描
}



