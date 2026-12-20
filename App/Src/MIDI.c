/**
 * @file    MIDI.c
 * @brief   MIDI 弹奏核心：参数管理、旋钮调节、键盘扫描与发声
 *
 * 模块职责：
 *   1. 维护通道 0 的音色/八度/大调/音量等参数真值；
 *   2. 把两个旋钮和网页下发的参数变更同步到 VS1053 与协议上报；
 *   3. 扫描 3x5 键盘并完成消抖、发音、松音；
 *   4. 初始化 OLED、编码器、VS1053 与外部事件回调。
 *
 * 依赖关系：
 *   - 硬件驱动：VS1053（含实时 MIDI 补丁）、OLED、键盘、编码器、DWT 延时；
 *   - 上行协议：link.h（参数回传、按键事件、应用状态）；
 *   - 显示层：MODE.c 只读取本模块维护的参数结构。
 */

#include "MIDI.h"
#include "link.h"

/* ============================================================================
 * 一、全局参数与状态
 * ========================================================================== */

MIDI_Parameters *MIDI_Param;                    /* 当前生效的参数对象 */

/* 自然大调音程：全全半全全全半，15 个键覆盖两个八度多一个音 */
const char Major_scale[15] = {
    0, 2, 4, 5, 7, 9, 11,
    12, 14, 16, 17, 19, 21, 23,
    24
};

uint8_t active_page = 1;                         /* 当前旋钮参数页：1 或 2 */
volatile uint8_t MIDI_LastNote = 0xFF;           /* 最近发声的音高，0xFF=无 */

/* 通道 0 默认参数：中央 C 八度、C 大调、钢琴音色、音量 125 */
MIDI_Parameters Channel0_MIDI_param = {
    .Channel = 0,
    .Instrument_Index = 0,
    .Octave_Index = 5,
    .Major_Index = 0,
    .DamperPedal_state = Closed,
    .Modulation = 0,
    .Reverb = 0,
    .Chorus = 0,
    .Expression = 100,
    .Volume = 125,
    .EarSpeaker = 3,
};

BtnState keyboard[3][5] = {
    {Unpressed, Unpressed, Unpressed, Unpressed, Unpressed},
    {Unpressed, Unpressed, Unpressed, Unpressed, Unpressed},
    {Unpressed, Unpressed, Unpressed, Unpressed, Unpressed}
};

BtnState lastkeyboard[3][5] = {
    {Unpressed, Unpressed, Unpressed, Unpressed, Unpressed},
    {Unpressed, Unpressed, Unpressed, Unpressed, Unpressed},
    {Unpressed, Unpressed, Unpressed, Unpressed, Unpressed}
};

Knob1_SettingState Knob1_settingstate = Instrument_setting;  /* 旋钮 1 当前档位 */
Knob2_SettingState Knob2_settingstate = DamperPedal_setting; /* 旋钮 2 当前档位 */

/* ============================================================================
 * 二、音名与参数写入
 * ========================================================================== */

static const char *Note_Name[12] = {
    "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
};

const char *MIDI_NoteName(uint8_t note)
{
    static char buf[8];
    uint8_t oct;

    if (note > 127) {
        return "";
    }
    oct = (uint8_t)(note / 12);
    oct = (oct == 0) ? 0 : (uint8_t)(oct - 1);  /* MIDI 60 = C4 */
    sprintf(buf, "%s%d", Note_Name[note % 12], oct);
    return buf;
}

/**
 * @brief 修改总音量（SCI_VOL 全局衰减），并同步参数与网页
 * @note  旋钮、网页滑块都走这一个入口，保证参数/芯片/上报只有一份真值。
 */
void MIDI_SetVolume(uint8_t vol)
{
    if (vol > 127) {
        vol = 127;
    }
    if (MIDI_Param != 0) {
        MIDI_Param->Volume = vol;
    }
    VS1053_SetOutputVolume(&hvs1053, vol);
    Link_SendParamReport();
}

/**
 * @brief 修改混响房间大小（0=关，1~15=房间大小）
 */
void MIDI_SetReverb(uint8_t room)
{
    if (room > 15) {
        room = 15;
    }
    if (MIDI_Param != 0) {
        MIDI_Param->Reverb = room;
    }
    VS1053_SetReverb(&hvs1053, room);
    Link_SendParamReport();
}

/**
 * @brief 修改 EarSpeaker 空间效果（0 关 / 1 最少 / 2 正常 / 3 强悍）
 */
void MIDI_SetEarSpeaker(uint8_t mode)
{
    if (mode > 3) {
        mode = 3;
    }
    if (MIDI_Param != 0) {
        MIDI_Param->EarSpeaker = mode;
    }
    VS1053_SetEarSpeaker(&hvs1053, mode);
    Link_SendParamReport();
}

/* ============================================================================
 * 三、旋钮参数调节（顺时针/逆时针共用同一套步进逻辑）
 * ========================================================================== */

/**
 * @brief 在 [min, max] 区间内循环步进
 */
static void MIDI_StepWrap(int16_t *value, int16_t delta, int16_t min, int16_t max)
{
    int16_t v = (int16_t)(*value + delta);
    if (v > max) {
        v = min;
    } else if (v < min) {
        v = max;
    }
    *value = v;
}

/**
 * @brief 在 [min, max] 区间内限幅步进
 */
static void MIDI_StepClamp(int16_t *value, int16_t delta, int16_t min, int16_t max)
{
    int16_t v = (int16_t)(*value + delta);
    if (v > max) {
        v = max;
    } else if (v < min) {
        v = min;
    }
    *value = v;
}

static void MIDI_AdjustInstrument(int16_t delta)
{
    if (MIDI_Param == 0) {
        return;
    }
    MIDI_StepWrap(&MIDI_Param->Instrument_Index, delta, 0, 127);
    VS1053_MIDI_SetInstrument(&hvs1053, MIDI_Param->Channel, MIDI_Param->Instrument_Index);
}

static void MIDI_AdjustOctave(int16_t delta)
{
    if (MIDI_Param == 0) {
        return;
    }
    MIDI_StepWrap(&MIDI_Param->Octave_Index, delta, 1, 7);
}

static void MIDI_AdjustMajor(int16_t delta)
{
    if (MIDI_Param == 0) {
        return;
    }
    MIDI_StepWrap(&MIDI_Param->Major_Index, delta, 0, 11);
}

static void MIDI_AdjustVolume(int16_t delta)
{
    int16_t vol;
    if (MIDI_Param == 0) {
        return;
    }
    vol = MIDI_Param->Volume;
    MIDI_StepClamp(&vol, delta, 0, 127);
    MIDI_SetVolume((uint8_t)vol);
}

static void MIDI_AdjustDamper(void)
{
    if (MIDI_Param == 0) {
        return;
    }
    MIDI_Param->DamperPedal_state =
        (MIDI_Param->DamperPedal_state == Open) ? Closed : Open;
    VS1053_MIDI_SetDamperPedal(&hvs1053, MIDI_Param->Channel,
                               MIDI_Param->DamperPedal_state);
}

static void MIDI_AdjustExpression(int16_t delta)
{
    if (MIDI_Param == 0) {
        return;
    }
    MIDI_StepWrap(&MIDI_Param->Expression, delta, 0, 127);
}

static void MIDI_AdjustReverb(int16_t delta)
{
    int16_t room;
    if (MIDI_Param == 0) {
        return;
    }
    room = MIDI_Param->Reverb;
    MIDI_StepWrap(&room, delta, 0, 15);
    MIDI_SetReverb((uint8_t)room);
}

static void MIDI_AdjustEarSpeaker(int16_t delta)
{
    int16_t mode;
    if (MIDI_Param == 0) {
        return;
    }
    mode = MIDI_Param->EarSpeaker;
    MIDI_StepWrap(&mode, delta, 0, 3);
    MIDI_SetEarSpeaker((uint8_t)mode);
}

/* 旋钮 1：音色 / 八度 / 大调 / 音量 */
void onKnob1Forward(void)
{
    active_page = 1;
    switch (Knob1_settingstate) {
    case Instrument_setting: MIDI_AdjustInstrument(1);  break;
    case Octave_setting:     MIDI_AdjustOctave(1);      break;
    case Major_setting:      MIDI_AdjustMajor(1);       break;
    case Volume_setting:     MIDI_AdjustVolume(6);      break;
    default: break;
    }
}

void onKnob1Backward(void)
{
    active_page = 1;
    switch (Knob1_settingstate) {
    case Instrument_setting: MIDI_AdjustInstrument(-1); break;
    case Octave_setting:     MIDI_AdjustOctave(-1);     break;
    case Major_setting:      MIDI_AdjustMajor(-1);      break;
    case Volume_setting:     MIDI_AdjustVolume(-6);     break;
    default: break;
    }
}

/* 旋钮 2：延音 / 力度 / 混响 / EarSpeaker */
void onKnob2Forward(void)
{
    active_page = 2;
    switch (Knob2_settingstate) {
    case DamperPedal_setting: MIDI_AdjustDamper();           break;
    case Expression_setting:  MIDI_AdjustExpression(6);      break;
    case Reverb_setting:      MIDI_AdjustReverb(1);          break;
    case EarSpeaker_setting:  MIDI_AdjustEarSpeaker(1);      break;
    default: break;
    }
}

void onKnob2Backward(void)
{
    active_page = 2;
    switch (Knob2_settingstate) {
    case DamperPedal_setting: MIDI_AdjustDamper();           break;
    case Expression_setting:  MIDI_AdjustExpression(-6);     break;
    case Reverb_setting:      MIDI_AdjustReverb(-1);         break;
    case EarSpeaker_setting:  MIDI_AdjustEarSpeaker(-1);     break;
    default: break;
    }
}

/* 编码器按键：在另一页时先切回本页，否则切换档位 */
void onKnob1Pressed(void)
{
    if (active_page == 2) {
        active_page = 1;
        return;
    }
    Knob1_settingstate = (Knob1_SettingState)((Knob1_settingstate + 1) % 4);
}

void onKnob2Pressed(void)
{
    if (active_page == 1) {
        active_page = 2;
        return;
    }
    Knob2_settingstate = (Knob2_SettingState)((Knob2_settingstate + 1) % 4);
}

/* ============================================================================
 * 四、初始化
 * ========================================================================== */

/**
 * @brief 把当前参数结构完整铺设到 VS1053
 */
void MIDI_Set_all(MIDI_Parameters *midi_param)
{
    uint8_t ch;

    if (midi_param == 0) {
        return;
    }

    /* 总音量走 SCI_VOL，同时把 16 个通道 CC7 拉满，避免实时 MIDI 补丁下
       单通道 CC7 音量不明显的问题。 */
    VS1053_SetOutputVolume(&hvs1053, (uint8_t)midi_param->Volume);
    for (ch = 0; ch < 16; ch++) {
        VS1053_MIDI_SetVolume(&hvs1053, ch, 127);
    }
    VS1053_MIDI_SetInstrument(&hvs1053, midi_param->Channel, midi_param->Instrument_Index);
    VS1053_MIDI_SetDamperPedal(&hvs1053, midi_param->Channel, midi_param->DamperPedal_state);
    VS1053_SetReverb(&hvs1053, (uint8_t)midi_param->Reverb);
    VS1053_SetEarSpeaker(&hvs1053, (uint8_t)midi_param->EarSpeaker);
}

/**
 * @brief 整机应用层初始化：OLED、VS1053、编码器及回调绑定
 */
void APP_Init(void)
{
    /* SSD1306 上电稳定需约 100ms，留 200ms 余量 */
    delay_ms(200);
    OLED_Init();

    OLED_NewFrame();
    OLED_PrintASCIIString(0, 0, "OLED_INIT OK", &afont12x6, OLED_COLOR_NORMAL);
    VS1053_Config();
    OLED_PrintASCIIString(0, 20, "VS1053_Config OK", &afont12x6, OLED_COLOR_NORMAL);
    OLED_ShowFrame();
    delay_ms(100);

    Knob_Init();
    VS1053_MIDI_Init(&hvs1053);
    VS1053_SetOutputVolume(&hvs1053, 125);

    Knob_BindRotate(&knob1, onKnob1Forward, onKnob1Backward);
    Knob_BindRotate(&knob2, onKnob2Forward, onKnob2Backward);
    Knob_BindPressed(&knob1, onKnob1Pressed);
    Knob_BindPressed(&knob2, onKnob2Pressed);
}

/* ============================================================================
 * 五、键盘扫描与弹奏主任务
 * ========================================================================== */

int16_t MIDI_NoteByIndex(uint8_t idx, const MIDI_Parameters *p)
{
    int16_t note;

    if (p == 0 || idx > 14) {
        return -1;
    }
    note = (int16_t)(12 * p->Octave_Index + p->Major_Index) + Major_scale[idx];
    if (note < 0 || note > 127) {
        return -1;                              /* 越界不发声，避免脏数据 */
    }
    return note;
}

static void MIDI_HandleKeyChange(uint8_t idx, BtnState raw, MIDI_Parameters *param)
{
    uint8_t row = (uint8_t)(idx / 5);
    uint8_t col = (uint8_t)(idx % 5);
    int16_t note;

    if (raw == Pressed && lastkeyboard[row][col] != Pressed) {
        note = MIDI_NoteByIndex(idx, param);
        if (note >= 0) {
            VS1053_MIDI_NoteOn(&hvs1053, 0, (uint8_t)note, param->Expression);
            MIDI_LastNote = (uint8_t)note;
            Link_NoteKeyActivity();
        }
        /* 网页游戏按格号判定，与音高是否越界无关 */
        Link_SendKeyNote(idx, 100, 1);
    } else if (raw == Unpressed && lastkeyboard[row][col] == Pressed) {
        note = MIDI_NoteByIndex(idx, param);
        if (note >= 0) {
            VS1053_MIDI_NoteOff(&hvs1053, 0, (uint8_t)note, 0);
            if (MIDI_LastNote == (uint8_t)note) {
                MIDI_LastNote = 0xFF;
            }
        }
        Link_SendKeyNote(idx, 0, 0);
    }
    lastkeyboard[row][col] = raw;
}

/**
 * @brief 扫描 3x5 键盘并发送 NoteOn/NoteOff
 * @note  每个按键连续 DEBOUNCE_TICKS 次采样一致才翻转，滤除机械抖动。
 */
#define DEBOUNCE_TICKS 2

void Play_ScanKeys(VS1053_HandleTypeDef *hvs,
                   MIDI_Parameters *param,
                   BtnState keys[3][5])
{
    static uint8_t deb_cnt[3][5];
    uint8_t i, j;

    (void)hvs;
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 5; j++) {
            BtnState raw = keys[i][j];
            uint8_t idx = (uint8_t)(i * 5 + j);

            if (raw != lastkeyboard[i][j]) {
                if (deb_cnt[i][j] < DEBOUNCE_TICKS) {
                    deb_cnt[i][j]++;
                }
            } else {
                deb_cnt[i][j] = 0;
            }

            if (deb_cnt[i][j] >= DEBOUNCE_TICKS) {
                MIDI_HandleKeyChange(idx, raw, param);
                deb_cnt[i][j] = 0;
            }
        }
    }
}

/**
 * @brief 弹奏主任务：旋钮处理 + 键盘扫描 + 发声
 * @note  屏幕绘制由 MODE.c 的 Mode_Play_Loop 分批完成。
 */
void MIDI_Play(void)
{
    Knob_Btn();
    Knob_Loop(&knob1);
    Knob_Loop(&knob2);

    keyboard3_5_Scan(keyboard);
    Play_ScanKeys(&hvs1053, MIDI_Param, keyboard);
}