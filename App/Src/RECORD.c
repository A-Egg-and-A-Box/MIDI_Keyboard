#include "RECORD.h"
#include "MODE.h"

volatile int time = 0;                   //录制和回放运行计时,单位tick(1tick=20ms),显示秒数时/50
volatile int record_tick = 0;            //专用于录制模式的时间差,记录两个MIDI事件之间的时间差
volatile uint16_t ch1_tick = 1;               //通道1的时间差
volatile uint16_t ch2_tick = 1;               //通道2的时间差
volatile uint16_t ch3_tick = 1;               //通道3的时间差
volatile uint16_t ch4_tick = 1;               //通道4的时间差
uint16_t write_idx = 0;               // 当前已写入 Data 的字节数


//在录制功能中,作为一个缓存MIDI参数的结构体数据
MIDI_Parameters ChannelX_MIDI_param = {
		.Channel = 0,
		.Instrument_Index = 0,
		.Octave_Index = 5,
		.Major_Index = 0,
		.DamperPedal_state = Closed,
		.Modulation = 0,
		.Reverb = 0,
		.Chorus = 0,
		.Expression = 120,
};

//一个录制缓冲区文件：保存选定通道的录制参数与MIDI事件数据，供后续保存.
MyMIDIFile_Record ChannelX_MIDI_RecordFile;

// 各通道的回放控制文件：记录当前通道的回放状态、参数指针和数据流位置
MyMIDIFile_Replay Channel1_MIDI_ReplayFile = {.state = 0};
MyMIDIFile_Replay Channel2_MIDI_ReplayFile = {.state = 0};
MyMIDIFile_Replay Channel3_MIDI_ReplayFile = {.state = 0};
MyMIDIFile_Replay Channel4_MIDI_ReplayFile = {.state = 0};

//定时器中断函数,每20ms进入一次,用于录制和回放功能.
//每20ms：record_tick/time 自增;每个选中通道的 chX_tick 自减,减到 0 才走一步 Replay_Step,并用其返回值重装间隔.
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim){
    if (htim->Instance == TIM1)
    {
    	record_tick++;
    	time++;
    	if (CH1_Chosen){
        	if (--ch1_tick == 0)
        	{
        	ch1_tick = Replay_Step(&Channel1_MIDI_ReplayFile);
        	}
    	}
    	if (CH2_Chosen){
        	if (--ch2_tick == 0)
        	{
        	ch2_tick = Replay_Step(&Channel2_MIDI_ReplayFile);
        	}
    	}
    	if (CH3_Chosen){
        	if (--ch3_tick == 0)
        	{
        	ch3_tick = Replay_Step(&Channel3_MIDI_ReplayFile);
        	}
    	}
    	if (CH4_Chosen){
        	if (--ch4_tick == 0)
        	{
        	ch4_tick = Replay_Step(&Channel4_MIDI_ReplayFile);
        	}
    	}
    }
}

//MIDI弹奏+录制功能的函数
void Record_ScanKeys(VS1053_HandleTypeDef *hvs,  MIDI_Parameters* param, BtnState keyboard[3][5]){
	uint16_t tick;
	uint8_t i, j, note;
	uint8_t buffer[2]; // 最多2字节（14位）
	for (i = 0; i < 3; i++)
	{
		for (j = 0; j < 5; j++)
		{
			if (keyboard[i][j] == Pressed && lastkeyboard[i][j] != Pressed)
			{
				//输出音符
				note = (12 * param->Octave_Index + param->Major_Index) + Major_scale[(i * 5) + j];   //计算音符值
				VS1053_MIDI_NoteOn(hvs, param->Channel , note, 100);

				//取出距上一事件的时间差并重新计时,以下同理
				tick = record_tick;
				record_tick = 0;

				//如果tick大于127
				if (tick > 0x7F)
				{
				    buffer[0] = ((tick >> 7) & 0x7F) | 0x80;       // 取出时间差的高7位数据,最高位置1
				    buffer[1] = (tick & 0x7F);                     // 取出时间差的低7位数据,最高位置0
				    //将处理过的tick值和音符数据赋值给"Data"
					ChannelX_MIDI_RecordFile.Data[write_idx++] = buffer[0];
				    ChannelX_MIDI_RecordFile.Data[write_idx++] = buffer[1];
					ChannelX_MIDI_RecordFile.Data[write_idx++] = (note & 0x7F);
				}
				else
				{
				    ChannelX_MIDI_RecordFile.Data[write_idx++] = (tick & 0x7F);
					ChannelX_MIDI_RecordFile.Data[write_idx++] = (note & 0x7F);
				}
			}
			else if (keyboard[i][j] == Unpressed && lastkeyboard[i][j] == Pressed)
			{
				//关闭音符
				note = (12 * param->Octave_Index + param->Major_Index) + Major_scale[(i * 5) + j];   //计算音符值
				VS1053_MIDI_NoteOff(hvs, param->Channel, note, 0);

				tick = record_tick;
				record_tick = 0;

				//如果tick大于127
				if (tick > 0x7F)
				{
				    buffer[0] = ((tick >> 7) & 0x7F) | 0x80;     // 取出时间差的高7位数据,最高位置1
				    buffer[1] = tick & 0x7F;                     // 取出时间差的低7位数据,最高位置0
				    //将处理过的tick值和音符数据赋值给"Data"
					ChannelX_MIDI_RecordFile.Data[write_idx++] = buffer[0];
				    ChannelX_MIDI_RecordFile.Data[write_idx++] = buffer[1];
					ChannelX_MIDI_RecordFile.Data[write_idx++] = (note | 0x80);
				}
				else
				{
				    ChannelX_MIDI_RecordFile.Data[write_idx++] = tick & 0x7F;
					ChannelX_MIDI_RecordFile.Data[write_idx++] = (note | 0x80);
				}
			}
			lastkeyboard[i][j] = keyboard[i][j];
		}
	}
}

//对选择的通道进行回放功能的初始化设置
void Replay_Init(){
	if (CH1_Chosen){
		//将指针指向正确的位置
		Channel1_MIDI_ReplayFile.param = (MIDI_Parameters*)PAGE36;
		Channel1_MIDI_ReplayFile.Data = (uint8_t*)(PAGE36 + sizeof(MIDI_Parameters));
		Channel1_MIDI_ReplayFile.state = 0;
		ch1_tick = 1;
		//将得到的参数对对应的通道进行设置
		MIDI_Set_all(Channel1_MIDI_ReplayFile.param);
	}
	if (CH2_Chosen){
		Channel2_MIDI_ReplayFile.param = (MIDI_Parameters*)PAGE42;
		Channel2_MIDI_ReplayFile.Data = (uint8_t*)(PAGE42 + sizeof(MIDI_Parameters));
		Channel2_MIDI_ReplayFile.state = 0;
		ch2_tick = 1;
		MIDI_Set_all(Channel2_MIDI_ReplayFile.param);
	}
	if (CH3_Chosen){
		Channel3_MIDI_ReplayFile.param = (MIDI_Parameters*)PAGE48;
		Channel3_MIDI_ReplayFile.Data = (uint8_t*)(PAGE48 + sizeof(MIDI_Parameters));
		Channel3_MIDI_ReplayFile.state = 0;
		ch3_tick = 1;
		MIDI_Set_all(Channel3_MIDI_ReplayFile.param);
	}
	if (CH4_Chosen){
		Channel4_MIDI_ReplayFile.param = (MIDI_Parameters*)PAGE54;
		Channel4_MIDI_ReplayFile.Data = (uint8_t*)(PAGE54 + sizeof(MIDI_Parameters));
		Channel4_MIDI_ReplayFile.state = 0;
		ch4_tick = 1;
		MIDI_Set_all(Channel4_MIDI_ReplayFile.param);
	}
	time = 0;
}

//用于回放MIDI音频的函数
uint16_t Replay_Step(MyMIDIFile_Replay* MyMIDIFile){
	uint8_t buffer[2], note;
	uint16_t tick = 0;
//	当state为2时,意味着最后一个音符数据也解析完毕,音频回放结束.
	if ((MyMIDIFile -> state) == 2)
	{
		tick = 100;
		return tick;
	}
	//如果state为0,则为时间片状态
	if ((MyMIDIFile -> state) == 0)
	{
		buffer[0] = *(MyMIDIFile ->Data++); //取出第一个时间片数据
		if ((buffer[0] & 0x80) == 0x80)     //判断最高位是否为1
		{
			//最高位为1,则下一个字节仍是时间片数据
			buffer[1] = *(MyMIDIFile ->Data++);
			tick = ( (buffer[0] & 0x7f) * 128 ) + (buffer[1] & 0x7f);
		}
		else
		{
			tick = buffer[0];
		}

		(MyMIDIFile -> state) = 1;

		//如果tick != 0,直接return返回.
		if (tick != 0)
		{
			return tick;
		}
//		tick = 0,则应该直接解析下个字节的音频数据.
	}

	//如果state为1,则为音符状态
	if ((MyMIDIFile -> state) == 1)
	{
		//开始解析音符数据,解析完第一个音符数据后,如果没有读到结束标志,那么立即读出下一个时间片
        //如果下一个时间片为0,直接顺着解析下一个音符数据,不为0的就退出函数等tick归零再次进入.
		do{
			buffer[0] = *(MyMIDIFile ->Data++);
			//如果最高位为1,则关闭音符输出
			if ((buffer[0] & 0x80) == 0x80)
			{
				note = buffer[0] & 0x7f;
				VS1053_MIDI_NoteOff(&hvs1053, MyMIDIFile->param->Channel, note, 0);
			}
			//否则开启音符输出
			else
			{
				note = buffer[0];
				VS1053_MIDI_NoteOn(&hvs1053, MyMIDIFile->param->Channel, note, 100);
			}
			//检查结束标志,如果读到结束标志,结束解析数据.
			if ( (*(MyMIDIFile ->Data) == 0xAA ) &&  ( *(MyMIDIFile ->Data + 1) == 0xBB) )
			{
				(MyMIDIFile -> state) = 2;
				tick = 100;
				return tick;
			}
			//解析完音符数据后,立刻读出下一个时间片
			buffer[0] = *(MyMIDIFile ->Data++); //取出第一个时间片字节
			if ((buffer[0] & 0x80) == 0x80)     //判断最高位是否为1
			{
				//最高位为1,则下一个字节仍是时间片数据
				buffer[1] = *(MyMIDIFile ->Data++);
				tick = (buffer[0] & 0x7f) * 128 + (buffer[1] & 0x7f);
			}
			else
			{
				tick = buffer[0];
			}

		}while(tick == 0);

		return tick;
	}
	return 1;
}

// 将MIDI音频数据写入 Flash 的函数
void Record_SaveToFlash(MyMIDIFile_Record* MyMIDIFile)
{
	//获取"写入哪个通道"的信息
	uint8_t channel = MyMIDIFile->param.Channel;
    uint32_t flash_addr = PAGE36;
	  switch(channel)
	  {
	  case 1: flash_addr = PAGE36; break;
	  case 2: flash_addr = PAGE42; break;
	  case 3: flash_addr = PAGE48; break;
	  case 4: flash_addr = PAGE54; break;
	  }
    uint32_t *src = (uint32_t*)MyMIDIFile;                           // 源数据指针（按4字节对齐）
    uint32_t remaining = sizeof(MIDI_Parameters) + write_idx;    // 剩余要写入flash的字节数

    while (remaining > 0)
    {
        uint32_t write_size = (remaining >= FLASH_PAGE_SIZE_BYTES) ? FLASH_PAGE_SIZE_BYTES : remaining;
        Flash_WritePage(flash_addr, src, write_size);

        flash_addr += FLASH_PAGE_SIZE_BYTES;
        src += FLASH_PAGE_SIZE_BYTES / 4;
        remaining -= write_size;
    }
}

//返回 1 = 缓冲区将满（剩不足 5B），ModeXX_Loop 据此退出录制；0 = 继续
uint8_t MIDI_Record(){
	keyboard3_5_Scan(keyboard);                                      //键盘扫描
	Record_ScanKeys(&hvs1053, MIDI_Param, keyboard);
	if(write_idx > (Recordable_bytes) - 5){
		return 1;       //可写入字节不足
	}
	return 0;           //正常运行中
}
