/**
 * ============================================================================
 *  ble_bridge.h  ——  ESP32-S3 蓝牙（BLE）透明管道
 * ============================================================================
 *
 *  给网页的 Web Bluetooth 用，和 WebSocket 那条路完全是"并列的两条水管"：
 *
 *    上行：STM32 帧 → uplinkFlush() 里顺手塞进 BLE 上行环 → bleLoop() 按
 *          MTU-3 切片 notify 给网页（特征 6e400003）
 *    下行：网页 writeValue 到 6e400002 → onWrite 回调 → dlqPush() → 和
 *          WebSocket 收到的帧走同一个下行队列 → STM32
 *
 *  GATT 布局用的是 Nordic UART Service（NUS）的标准 UUID：
 *    6e400001-b5a3-f393-e0a9-e50e24dcca9e   服务
 *    6e400002-b5a3-f393-e0a9-e50e24dcca9e   RX：可写（网页 → 板子）
 *    6e400003-b5a3-f393-e0a9-e50e24dcca9e   TX：notify（板子 → 网页）
 *  网页端 ESP32\web\index.html 里写死的 BLE_SVC/BLE_RX/BLE_TX 就是这三个。
 *
 *  为什么用 NimBLE 不用 Arduino 自带的 BLEDevice：
 *    分区 app0 只有 0x290000（2,686,976 B），现在固件已经 2,023,263 B，
 *    只剩 648 KB；Bluedroid 协议栈要吃 600~700 KB，正好卡死在临界线。
 *    NimBLE 只要 150~200 KB，能稳稳塞进去。
 *
 *  注意：本头文件依赖 MIDI_Bridge.ino 里先定义好的 Log / dlqPush()，
 *  所以 #include 的位置必须放在 dlqPush() 之后（见 .ino 里那一行）。
 * ============================================================================ */

#include <NimBLEDevice.h>

/* ---- 对外可调 ---- */
#define BLE_DEV_NAME   "MIDI-Keyboard"        /* 网页按 namePrefix:'MIDI' 过滤 */
#define BLE_UUID_SVC   "6e400001-b5a3-f393-e0a9-e50e24dcca9e"
#define BLE_UUID_RX    "6e400002-b5a3-f393-e0a9-e50e24dcca9e"
#define BLE_UUID_TX    "6e400003-b5a3-f393-e0a9-e50e24dcca9e"

/* 上行环：notify 是异步入队的，mbuf 用光时 notify() 会直接返回 false。
   所以 uplinkFlush 不直接发，而是先丢进这个环，bleLoop() 慢慢吐。 */
#define BLE_UP_SIZE    4096
static uint8_t  bleUpRing[BLE_UP_SIZE];
static uint16_t bleUpH = 0, bleUpT = 0;

static NimBLEServer*         bleServer  = nullptr;
static NimBLECharacteristic* bleTxChr   = nullptr;
static NimBLECharacteristic* bleRxChr   = nullptr;
static volatile bool         bleSub     = false;   /* 网页已订阅 TX 通知 */
static volatile uint16_t     bleMtu     = 23;      /* 协商后的 ATT MTU */
static volatile uint16_t     bleConn    = 0xFFFF;  /* 连接句柄 */

/* 上行入环（由 uplinkFlush 调用）。放不下就整段丢——uplinkFlush 的粒度是
   一整帧（或几帧），丢也是整帧丢，网页端解析器不会半帧错位。 */
static void bleUpPush(const uint8_t *p, size_t n)
{
    if (!bleSub) return;
    uint16_t used = (bleUpT >= bleUpH) ? (uint16_t)(bleUpT - bleUpH)
                                       : (uint16_t)(BLE_UP_SIZE - bleUpH + bleUpT);
    if (used + n > BLE_UP_SIZE - 1) return;
    for (size_t i = 0; i < n; i++) {
        bleUpRing[bleUpT] = p[i];
        bleUpT = (uint16_t)((bleUpT + 1) % BLE_UP_SIZE);
    }
}

/* 供 uplinkFlush 判断：没订阅就千万别往环里塞，否则没人取会把环填满 */
static inline bool bleSubscribed(void) { return bleSub; }

/* ---- 服务端回调 ---- */
class BleSrvCb : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer* s, NimBLEConnInfo& ci) override {
        bleConn = ci.getConnHandle();
        bleMtu  = ci.getMTU();
        Log.printf("[BLE] 网页已连接 handle=%u MTU=%u\n", bleConn, bleMtu);
        /* 请求更快的连接间隔：7.5~15ms（单位 1.25ms），延迟 0，超时 6s。
           BLE 的按键往返延迟主要就由这个间隔决定，默认 30~50ms 太肉。
           超时之前给 4s，但板子 WiFi 热点和 BLE 共用一根射频，手机那边还有
           5G/省电调度，偶尔连着丢几个包就会误判断线——放宽到 6s 少掉很多。 */
        s->updateConnParams(bleConn, 6, 12, 0, 600);
        led(0, 0, 40);
    }
    void onDisconnect(NimBLEServer* s, NimBLEConnInfo& ci, int reason) override {
        (void)s; (void)ci;
        bleSub = false;
        bleUpH = bleUpT = 0;
        bleConn = 0xFFFF;
        bleMtu = 23;
        Log.printf("[BLE] 网页断开 reason=%d，重新广播\n", reason);
        led(20, 0, 0);
        NimBLEDevice::startAdvertising();
    }
    void onMTUChange(uint16_t mtu, NimBLEConnInfo& ci) override {
        bleMtu = mtu;
        Log.printf("[BLE] MTU 协商为 %u（每次通知可带 %u 字节）\n",
                      mtu, (unsigned)(mtu > 3 ? mtu - 3 : 20));
    }
} bleSrvCb;

/* RX（网页写的那个）回调：收到就丢进下行队列 */
class BleRxCb : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* c, NimBLEConnInfo& ci) override {
        (void)ci;
        NimBLEAttValue v = c->getValue();
        if (v.size() > 0) {
            Log.printf("[BLE] 收到网页 %u 字节\n", (unsigned)v.size());
            /* 和 WebSocket 的 WStype_BIN 走同一条下行队列，不解释一个字节 */
            dlqPush(v.data(), (uint16_t)v.size());
        }
    }
} bleRxCb;

/* TX（板子 notify 的那个）回调：订阅/取消订阅挂在它身上——
   CCCD（2902）写在谁身上，onSubscribe 就回调谁。之前只给 RX 挂回调，
   结果网页订阅了 TX 却没人知道，bleSub 一直是 false，一条通知都不发。 */
class BleTxCb : public NimBLECharacteristicCallbacks {
    void onSubscribe(NimBLECharacteristic* c, NimBLEConnInfo& ci, uint16_t sub) override {
        (void)c; (void)ci;
        bleSub = (sub != 0);
        Log.printf("[BLE] 网页%s上行通知\n", bleSub ? "已订阅" : "取消了");
        /* 不用这里补发 HELLO：网页 bleAttach() 订阅完会自己发一帧 HELLO，
           和 WebSocket 连上时走的是同一条路，板子只当透明管道。 */
    }
} bleTxCb;

/* ---- 初始化：在 setup() 里调用一次 ---- */
static bool bleBegin(void)
{
    NimBLEDevice::init(BLE_DEV_NAME);
    NimBLEDevice::setMTU(247);            /* 本地愿意接受的最大 MTU（手机端多半给 247/517） */

    bleServer = NimBLEDevice::createServer();
    bleServer->setCallbacks(&bleSrvCb, false);

    NimBLEService* svc = bleServer->createService(BLE_UUID_SVC);

    bleRxChr = svc->createCharacteristic(
        BLE_UUID_RX, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
    bleRxChr->setCallbacks(&bleRxCb);        /* 特征回调只有一个参数版 */

    bleTxChr = svc->createCharacteristic(BLE_UUID_TX, NIMBLE_PROPERTY::NOTIFY);
    bleTxChr->setCallbacks(&bleTxCb);        /* 订阅事件挂在 TX 上，见 BleTxCb 注释 */

    svc->start();

    NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
    adv->setName(BLE_DEV_NAME);
    adv->addServiceUUID(BLE_UUID_SVC);
    adv->enableScanResponse(true);        /* 128 位服务 UUID + 名字塞不进 31 字节，靠扫描响应带 */
    adv->setMinInterval(0x20);            /* 20ms 广播间隔，手机扫到得快一点 */
    adv->setMaxInterval(0x40);
    adv->start();

    Log.printf("[BLE] 广播 %s  NUS=%s\n", BLE_DEV_NAME, BLE_UUID_SVC);
    return true;
}

/* ---- 主循环调用：把上行环按 MTU 切片 notify 出去 ---- */
static void bleLoop(void)
{
    if (!bleSub || !bleTxChr) return;

    uint16_t chunk = (bleMtu > 3) ? (uint16_t)(bleMtu - 3) : 20;
    if (chunk > 244) chunk = 244;         /* NimBLE 单次 notify 上限保守取 244 */

    static uint8_t tmp[244];
    while (bleUpH != bleUpT) {
        uint16_t n = (bleUpT > bleUpH) ? (uint16_t)(bleUpT - bleUpH)
                                       : (uint16_t)(BLE_UP_SIZE - bleUpH);
        if (n > chunk) n = chunk;
        memcpy(tmp, bleUpRing + bleUpH, n);
        /* 通知失败（mbuf 暂时不够）就把这段留到下一圈，不丢字节 */
        if (!bleTxChr->notify(tmp, n)) break;
        bleUpH = (uint16_t)((bleUpH + n) % BLE_UP_SIZE);
    }
}