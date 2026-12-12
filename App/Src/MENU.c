#include "MENU.h"
#include "MODE.h"    //CurrMode、WorkMode 模式枚举(OLED_Param_Update 判定回放附加页)
#include "RECORD.h"  //time/write_idx/Recordable_bytes(录制页显示)
#include "link.h"    //UI_SetScreen：把"现在显示哪一屏"告诉网页

// 显示 "选择什么模式？”界面
void Menu_Mode_Chosen(){
    UI_SetScreen(LINK_SCR_MODE);          //网页据此把 K1~K4 的四个模式按钮亮出来
    OLED_NewFrame();
    OLED_PrintString(0, 0, "请选择: ", &font12x12, OLED_COLOR_NORMAL);
    OLED_PrintString(0, 12, "K1:仅录制模式", &font12x12, OLED_COLOR_NORMAL);
    OLED_PrintString(0, 24, "K2:录制-回放模式", &font12x12, OLED_COLOR_NORMAL);
    OLED_PrintString(0, 36, "K3:仅弹奏模式", &font12x12, OLED_COLOR_NORMAL);
    OLED_PrintString(0, 48, "K4:弹奏-回放模式", &font12x12, OLED_COLOR_NORMAL);
    OLED_ShowFrame();
}

//显示 “选择什么通道进行录制”界面
void Menu_Record_Chosen(){
	UI_SetScreen(LINK_SCR_REC_CH);        //这一屏 K1~K4 选通道、K5 返回选模式
	OLED_NewFrame();
    OLED_PrintString(0, 0, "请选择1个录制通道", &font12x12, OLED_COLOR_NORMAL);
    OLED_PrintString(0, 12, "通道1(K1)", &font12x12, OLED_COLOR_NORMAL);
    OLED_PrintString(0, 24, "通道2(K2)", &font12x12, OLED_COLOR_NORMAL);
    OLED_PrintString(0, 36, "通道3(K3)", &font12x12, OLED_COLOR_NORMAL);
    OLED_PrintString(0, 48, "通道4(K4)", &font12x12, OLED_COLOR_NORMAL);
	OLED_ShowFrame();
}

//显示 “再次确认是否选择该通道进行录制”界面
void Menu_Record_Reconfirm(uint8_t Channel){
	char str[50];
	UI_SetScreen(LINK_SCR_REC_CONFIRM);   //这一屏 K1=重选、K5=确定
	OLED_NewFrame();
	OLED_PrintString(0, 0, "确定选择通道",&font12x12, OLED_COLOR_NORMAL);
	sprintf(str, "通道 %d",Channel);
	OLED_PrintString(0, 12, str, &font12x12, OLED_COLOR_NORMAL);
	OLED_PrintString(0, 24, "作为录制通道？", &font12x12, OLED_COLOR_NORMAL);
	OLED_PrintString(0, 48, "<-K1:NO", &font12x12, OLED_COLOR_NORMAL);
	OLED_PrintString(68, 48, "YES:k5->", &font12x12, OLED_COLOR_NORMAL);
	OLED_ShowFrame();
}

//显示 "MIDI参数和提示按下K5按键进入下一步"界面
void Menu_RecordSetting_Show(){
	UI_SetScreen(LINK_SCR_REC_SETTING);   //先标界面，再让 OLED_Param_Update 画参数
	OLED_NewFrame();
	OLED_Param_Update();                                                     //屏幕更新和显示
	OLED_PrintASCIIString(100, 52, "k5->", &afont12x6, OLED_COLOR_NORMAL);
	OLED_ShowFrame();
}

//显示 “通道选择状况” 界面
void Menu_Replay_Chosen(uint8_t CH1_Chosen, uint8_t CH2_Chosen, uint8_t CH3_Chosen, uint8_t CH4_Chosen){
	UI_SetScreen(LINK_SCR_REPLAY_CH);     //这一屏 K1~K4 勾选、K5 下一步
	OLED_NewFrame();

	OLED_PrintString(0, 0, "请选择回放通道", &font12x12, OLED_COLOR_NORMAL);
	if (CH1_Chosen)
	{
		OLED_PrintASCIIString(0, 12, ">>CH1(K1)<<", &afont12x6, OLED_COLOR_NORMAL);
	}
	else
	{
		OLED_PrintASCIIString(0, 12, "  CH1(K1)  ", &afont12x6, OLED_COLOR_NORMAL);
	}
	if (CH2_Chosen)
	{
		OLED_PrintASCIIString(0, 24, ">>CH2(K2)<<", &afont12x6, OLED_COLOR_NORMAL);
	}
	else
	{
		OLED_PrintASCIIString(0, 24, "  CH2(K2)  ", &afont12x6, OLED_COLOR_NORMAL);
	}
	if (CH3_Chosen)
	{
		OLED_PrintASCIIString(0, 36, ">>CH3(K3)<<", &afont12x6, OLED_COLOR_NORMAL);
	}
	else
	{
		OLED_PrintASCIIString(0, 36, "  CH3(K3)  ", &afont12x6, OLED_COLOR_NORMAL);
	}
	if (CH4_Chosen)
	{
		OLED_PrintASCIIString(0, 48, ">>CH4(K4)<<", &afont12x6, OLED_COLOR_NORMAL);
	}
	else
	{
		OLED_PrintASCIIString(0, 48, "  CH4(K4)  ", &afont12x6, OLED_COLOR_NORMAL);
	}
	OLED_PrintASCIIString(100, 48, "K5->", &afont12x6, OLED_COLOR_NORMAL);
	OLED_ShowFrame();
}


//////////////////////////////////////////参数页 UI（只绘制显存）/////////////////////////////////////////////////////////

#define CURSOR_FLASH_INTERVAL 500           //1s周期、后半段画横线,形成亮/灭各500ms闪烁

//12种自然大调名称集合，用于在OLED屏幕上显示
static const char *Major_Name_Collection[12] = {"C_Major", "Db_Major", "D_Major", "Eb_Major", "E_Major", "F_Major",
		                                 "Gb_Major", "G_Major", "Ab_Major", "A_Major", "Bb_Major", "B_major"};

//128种乐器名称集合，用于在OLED屏幕上显示
static const char *Instrument_Collection[] = {
    "1大钢琴", "2明亮大钢琴", "3电钢琴", "4酒吧钢琴", "5罗德电钢琴", "6合唱电钢琴", "7羽管键琴", "8击弦古钢琴",                //钢琴类
    "9钢片琴", "10钟琴", "11音乐盒", "12颤音琴", "13马林巴", "14木琴", "15管钟", "16扬琴",                           //半音打击乐器
    "17拉杆风琴", "18打击风琴", "19摇滚风琴", "20教堂管风琴", "21簧风琴", "22手风琴", "23口琴", "24探戈手风琴",             //风琴类
    "25尼龙弦吉他", "26钢弦吉他", "27爵士电吉他", "28清音电吉他", "29闷音电吉他", "30过载电吉他", "31失真电吉他", "32吉他泛音",  //吉他类
    "33原声贝斯", "34指弹电贝斯", "35拨片电贝斯", "36无品贝斯", "37击勾贝斯", "38双重击勾贝斯", "39合成贝斯1", "40合成贝斯2",   //贝斯类
    "41小提琴", "42中提琴", "43大提琴", "44低音提琴", "45震音弦乐", "46拨奏弦乐", "47管弦竖琴", "48定音鼓",               //弦乐类
    "49弦乐合奏1", "50弦乐合奏2", "51合成弦乐1", "52合成弦乐2", "53合唱啊音", "54人声哦音", "55合成人声", "56管弦乐齐奏",    //合奏类
    "57小号", "58长号", "59大号", "60.弱音小号", "61法国号", "62铜管组", "63合成铜管1", "64合成铜管2",                  //铜管类
    "65高音萨克斯", "66中音萨克斯", "67次中音萨克斯", "68上低音萨克斯", "69双簧管", "70英国管", "71巴松管", "72单簧管",       //簧管类
    "73短笛", "74长笛", "75竖笛", "76排箫", "77瓶笛", "78尺八", "79口哨", "80陶笛",                               //笛类
    "81方波主音", "82锯齿波主音", "83吹管主音", "84.合唱主音", "85Charang主音", "86独奏主音", "87五度主音", "88贝斯加主音",   //合成主音类
    "89新时代pad", "90温暖pad", "91多重合音pad", "92合唱pad", "93弓弦pad", "94金属pad", "95光环pad", "96扫掠pad",   //合成pad类
    "97雨声效果", "98音轨效果", "99水晶效果", "100大气效果", "101明亮效果", "102妖精效果", "103回声效果", "104科幻效果",    //合成效果类
    "105西塔尔琴", "106班卓琴",  "107三味线", "108古筝", "109卡林巴琴", "110风笛", "111提琴", "112沙纳伊",            //民族乐器类
    "113铃鼓", "114阿果果", "115钢鼓", "116木鱼", "117太鼓", "118旋律通鼓", "119合成鼓", "120反向钹",                //打击乐器类
	"121吉他滑弦噪声", "122呼吸噪声", "123海岸声", "124鸟鸣", "125电话铃声", "126直升机声", "127鼓掌声", "128枪声"       //音效类
};

//八度值, 0 = C-1, 1 = C0, 2 = C1, 3 = C2, 4 = C3, 5 = C4（中央C）, 6 = C5, 7 = C6, 8 = C7
static const char* Octave_Name[] = {
		"C-1", "C0", "C1", "C2", "C3", "C4", "C5", "C6", "C7"
};

//显示闪烁光标
static void showCursor(){
	static uint32_t startTime = 0;
	uint32_t difftime = HAL_GetTick() - startTime;

	uint8_t settingstate = 0;
    if (active_page == 1){
        settingstate = (uint8_t)Knob1_settingstate;
    }
    else if (active_page == 2){
        settingstate = (uint8_t)Knob2_settingstate;
    }

	if (difftime > 2 * CURSOR_FLASH_INTERVAL){
		startTime = HAL_GetTick();
	}
	else if (difftime > CURSOR_FLASH_INTERVAL)
	{
		if (settingstate == 0){
			OLED_DrawLine(0, 12, 110, 12, OLED_COLOR_NORMAL);
		}
		else if (settingstate == 1){
			OLED_DrawLine(0, 24, 110, 24, OLED_COLOR_NORMAL);
		}
		else if (settingstate == 2){
			OLED_DrawLine(0, 36, 110, 36, OLED_COLOR_NORMAL);
		}
		else if (settingstate == 3){
			OLED_DrawLine(0, 48, 110, 48, OLED_COLOR_NORMAL);
		}
		else if (settingstate == 4){
			OLED_DrawLine(0, 60, 110, 60, OLED_COLOR_NORMAL);
		}
	}
}

//操作编码器1的时候显示的数据
static void OLED_Page1(){
	char str[50];

	OLED_PrintString(0, 0, "乐器:", &font12x12, OLED_COLOR_NORMAL);
	const char *instrument = Instrument_Collection[(uint8_t)MIDI_Param->Instrument_Index];
	OLED_PrintString(36, 0, instrument, &font12x12, OLED_COLOR_NORMAL);

	sprintf(str, "八度:%d(%s)", MIDI_Param->Octave_Index, Octave_Name[MIDI_Param->Octave_Index]);
	OLED_PrintString(0, 12, str, &font12x12, OLED_COLOR_NORMAL);

	const char *major = Major_Name_Collection[(uint8_t)MIDI_Param->Major_Index];
	OLED_PrintString(0, 24, "大调:", &font12x12, OLED_COLOR_NORMAL);
	OLED_PrintString(36, 24, major, &font12x12, OLED_COLOR_NORMAL);
}

//在开启回放功能时额外显示的数据
static void OLED_Page1Ex(){
	char str[50];

	sprintf(str, "Time:%02d:%02d", (time / 50), (time % 50) * 2);
	OLED_PrintASCIIString(0, 36, str, &afont12x6, OLED_COLOR_NORMAL);

	OLED_PrintString(0, 48, "重置回放/录制进度", &font12x12, OLED_COLOR_NORMAL);
}

//操作编码器2的时候显示的数据
static void OLED_Page2(){
	char str[50];

	sprintf(str, "延音踏板:%d", MIDI_Param->DamperPedal_state);
	OLED_PrintString(0, 0, str, &font12x12, OLED_COLOR_NORMAL);

	sprintf(str, "表情:%d", MIDI_Param->Expression);
	OLED_PrintString(0, 12, str, &font12x12, OLED_COLOR_NORMAL);

	sprintf(str, "混响:%d", MIDI_Param->Reverb);
	OLED_PrintString(0, 24, str, &font12x12, OLED_COLOR_NORMAL);

	sprintf(str, "合唱:%d", MIDI_Param->Chorus);
	OLED_PrintString(0, 36, str, &font12x12, OLED_COLOR_NORMAL);

	sprintf(str, "调制轮:%d", MIDI_Param->Modulation);
	OLED_PrintString(0, 48, str, &font12x12, OLED_COLOR_NORMAL);
}

//在显存上更新MIDI参数显示(只写显存,由调用方负责 NewFrame/ShowFrame)
void OLED_Param_Update(){
	if (active_page == 1){
		OLED_Page1();
		if (CurrMode == MODE_RECORD_ONLY || CurrMode == MODE_RECORD_REPLAY || CurrMode == MODE_PLAY_REPLAY)
		{
			OLED_Page1Ex();
		}
	}else if (active_page == 2){
		OLED_Page2();
	}
	showCursor();
}

//////////////////////////////////////////录制页 UI（只绘制显存）////////////////////////////////////////////////////

//在显存上绘制录制状态页:已录制/剩余字节数、计时与操作提示(只写显存,由调用方负责 NewFrame/ShowFrame)
void OLED_Record_Show(){
	char str[50];
	uint16_t Recorded_bytes = write_idx;                                   //已录制的字节数
	uint16_t remain_bytes = Recordable_bytes - Recorded_bytes;             //剩余可录制的字节数

	sprintf(str, "已录制的字节数:%d", Recorded_bytes);
	OLED_PrintString(0, 0, str, &font12x12, OLED_COLOR_NORMAL);

	sprintf(str, "剩余字节数:%d", remain_bytes);
	OLED_PrintString(0, 12, str, &font12x12, OLED_COLOR_NORMAL);

	sprintf(str, "Time:%02d:%02d", (time / 50), (time % 50) * 2);
	OLED_PrintASCIIString(0, 24, str, &afont12x6, OLED_COLOR_NORMAL);

	OLED_PrintString(0, 36, "按编码器1退出录制", &font12x12, OLED_COLOR_NORMAL);

	OLED_PrintString(0, 48, "按编码器2开始|暂停", &font12x12, OLED_COLOR_NORMAL);
}
