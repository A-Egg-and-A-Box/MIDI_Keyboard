#include "MODE.h"
#include "link.h"

/* ============================================================================
 * MODE.c —— 唯一的弹奏模式循环 + 参数页绘制
 *
 * 原来这里是四个模式（仅录制 / 录制回放 / 仅弹奏 / 弹奏回放）加一整套阻塞式
 * 菜单，按键从 K1~K5 里选通道、确认、调参数、录制、存 Flash、再选回放通道。
 * 那套东西随 Flash 录音区一起删了，现在只剩"弹奏"一条路：上电即响，
 * 不用按键选模式，也就没有"进错了要拔电"这种事了。
 *
 * 曲库播放由 ESP32 负责，STM32 收到的就是一条条 NOTE 帧，
 * 走的还是 Play_ScanKeys 用的那几个 VS1053 接口，两边音色/通道完全独立：
 *   通道 0      = 手上这 15 个键
 *   通道 1~15   = ESP32 放曲子（MIDI 文件里的原通道 +1，避开 0）
 * ========================================================================== */

uint8_t CurrMode = MODE_PLAY_ONLY;
volatile uint8_t player_state = 0;
volatile uint8_t player_progress = 0;

/* ------------------------------------------------------------------
 * 分页刷屏调度
 * 整屏 8 页一次性推完，I2C 400kHz 下要堵 26ms，这段时间键盘扫不到，
 * 按下去要等一会儿才出声。拆成 8 次、每次一页（约 3.3ms），
 * 最坏响应从 26ms 降到 3.3ms。
 * ------------------------------------------------------------------ */
static uint8_t oled_page = 0;

static uint8_t UI_NextPage(void)
{
	uint8_t page = oled_page;
	oled_page = (uint8_t)((oled_page + 1) & 0x07);
	return page;
}

void Mode_Play_Init(void)
{
	MIDI_Param = &Channel0_MIDI_param;
	MIDI_Set_all(MIDI_Param);
	oled_page = 0;
}

void Mode_Play_Loop(void)
{
	/* 帧首重绘显存：保证 8 次推页推的都是同一帧内容，画面不撕裂 */
	if (oled_page == 0)
	{
		UI_SetScreen(LINK_SCR_PLAY);
		OLED_NewFrame();
		OLED_Param_Update();
	}

	MIDI_Play();                      /* 扫键 + 发声，约 1~2ms */
	OLED_ShowPage(UI_NextPage());     /* 单页上屏，约 3.3ms */
}

/* ============================================================================
 * 参数页（原来在 MENU.c 里，连同菜单一起搬过来了）
 * ========================================================================== */

#define CURSOR_FLASH_INTERVAL 500           /* 亮 500ms / 灭 500ms */

/* 12 种自然大调。和网页的 MAJOR_NAMES 用的是同一份短名，
   屏上拼成 "大调:C大调"，网页上是 "C 大调"，两边指的是同一个东西。 */
static const char *Major_Name_Collection[12] = {
	"C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"
};

/* 128 种 GM1 乐器名称 */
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

/* 八度值：0 = C-1, 1 = C0, 2 = C1, 3 = C2, 4 = C3, 5 = C4（中央C）, 6 = C5, 7 = C6 */
static const char *Octave_Name[] = {
		"C-1", "C0", "C1", "C2", "C3", "C4", "C5", "C6", "C7"
};

/* 当前在调哪一行，就在那一行文字底下画一条闪烁的横线。
   两页的档位数不一样（第1页4档、第2页5档），所以各用一张表。 */
static void showCursor(void)
{
	static uint32_t startTime = 0;
	uint32_t difftime = HAL_GetTick() - startTime;
	uint8_t settingstate = 0;
	uint8_t y = 0xFF;

	/* 第 1 页：乐器(0)/八度(12)/大调(24)/音量(36)，底线在下一行位置。
	   第 4 档音量下面紧跟着状态行，光标让到 47，别压在字上。 */
	static const uint8_t cur_y1[4] = {12, 24, 36, 47};
	/* 第 2 页：延音/表情/混响/合唱/调制，五行依次往下，最后一行到底线 60。 */
	static const uint8_t cur_y2[5] = {12, 24, 36, 48, 60};

	if (active_page == 1)
	{
		settingstate = (uint8_t)Knob1_settingstate;
		if (settingstate < 4) y = cur_y1[settingstate];
	}
	else if (active_page == 2)
	{
		settingstate = (uint8_t)Knob2_settingstate;
		if (settingstate < 5) y = cur_y2[settingstate];
	}

	if (difftime > 2 * CURSOR_FLASH_INTERVAL)
	{
		startTime = HAL_GetTick();
	}
	else if (difftime > CURSOR_FLASH_INTERVAL && y != 0xFF)
	{
		OLED_DrawLine(0, y, 110, y, OLED_COLOR_NORMAL);
	}
}

/* 第 1 页最后一行，留给"正在发生的事"：
   放曲子时是进度，弹琴时是刚按下的音名。
   网页那边对应的是屏幕卡的进度条和琴键的亮灯 —— 同一份信息，两种显示。 */
static void OLED_StatusLine(uint8_t y)
{
	char str[24];

	if (player_state == 1)
	{
		sprintf(str, "PLAY  %02d%%", player_progress);
		OLED_PrintASCIIString(0, y, str, &afont12x6, OLED_COLOR_NORMAL);
	}
	else if (player_state == 2)
	{
		sprintf(str, "PAUSE %02d%%", player_progress);
		OLED_PrintASCIIString(0, y, str, &afont12x6, OLED_COLOR_NORMAL);
	}
	else if (MIDI_LastNote != 0xFF)
	{
		sprintf(str, "音:%s", MIDI_NoteName(MIDI_LastNote));
		OLED_PrintString(0, y, str, &font12x12, OLED_COLOR_NORMAL);
	}
}

/* 编码器 1 的四行（乐器 / 八度 / 大调 / 音量）+ 状态行
   音量是第 4 档，旋钮能转、网页也能拖，两边都落到 MIDI_SetVolume，
   所以这一行显示的和网页滑块是同一个数。 */
static void OLED_Page1(void)
{
	char str[50];

	OLED_PrintString(0, 0, "乐器:", &font12x12, OLED_COLOR_NORMAL);
	OLED_PrintString(36, 0, Instrument_Collection[(uint8_t)MIDI_Param->Instrument_Index], &font12x12, OLED_COLOR_NORMAL);

	sprintf(str, "八度:%d(%s)", MIDI_Param->Octave_Index, Octave_Name[MIDI_Param->Octave_Index]);
	OLED_PrintString(0, 12, str, &font12x12, OLED_COLOR_NORMAL);

	sprintf(str, "大调:%s大调", Major_Name_Collection[(uint8_t)MIDI_Param->Major_Index]);
	OLED_PrintString(0, 24, str, &font12x12, OLED_COLOR_NORMAL);

	sprintf(str, "音量:%d", MIDI_Param->Volume);
	OLED_PrintString(0, 36, str, &font12x12, OLED_COLOR_NORMAL);

	OLED_StatusLine(48);
}

/* 编码器 2 的五行：延音 / 表情 / 混响 / 合唱 / 调制 */
static void OLED_Page2(void)
{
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

void OLED_Param_Update(void)
{
	if (MIDI_Param == 0)
	{
		return;
	}

	if (active_page == 1)
	{
		OLED_Page1();
	}
	else if (active_page == 2)
	{
		OLED_Page2();
	}
	showCursor();
}
