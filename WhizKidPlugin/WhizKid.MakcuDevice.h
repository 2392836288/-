#pragma once

#include <string>

#include <windows.h>

/// MAKCU 串口：115200 起手 → 若非目标波特则魔包切换 → `km.version()`；串口枚举可扫 CH340/CH343。
/// 业务侧仍走 WhizKid.VtxMakcu / Threads（km.buttons、km.move、键盘等）不变。
class WhizMakcuDevice {
public:
    /// `comPortFromCfg <= 0` 且未设置 `OVO_MAKCU_COM` 时：SetupAPI 枚举 CH340/CH343 候选口逐个握手。
    /// 环境变量 `OVO_MAKCU_COM` / `OVO_MAKCU_BAUD` 可覆盖配置中的端口与目标波特。
    bool connect(int comPortFromCfg, DWORD targetBaud, std::string& outError);
    /// 最近一次成功连接上的 COM 序号（如 3 表示 COM3）；自动扫描成功时用于写回配置。
    int lastConnectedComPort() const { return lastConnectedCom_; }
    void disconnect();
    bool isOpen() const { return handle_ != INVALID_HANDLE_VALUE && connected_; }
    const std::string& lastError() const { return lastError_; }

    /// KM 文本：内部统一为 `\\r\\n`（入参可带或不带末尾 `\\n`）。
    bool writeKmLine(const char* line);
    /// 与旧 plb 读侧类似：非阻塞按字节取接收队列。
    int readPoll(char* buf, int bufLen);

    void sendKeyDown(const char* keyNameNullTerminated);
    void sendKeyUp(const char* keyNameNullTerminated);

private:
    HANDLE handle_ = INVALID_HANDLE_VALUE;
    bool connected_ = false;
    int lastConnectedCom_ = 0;
    std::string km_rx_buffer_;
    std::string lastError_;

    void closeHandle();
    void clearSerialBuffers();
    bool readLineKm(std::string& out, DWORD timeoutMs);
    bool sendCommandKmAscii(const std::string& cmd);
    bool probeDeviceKm();
    bool tryTransportHandshake();
    bool configureSerial(DWORD baudRate);
    void configureSerialForRuntimePoll();
    bool tryConnectPort(int portIndex, DWORD targetBaud);
};

WhizMakcuDevice& whizMakcuDevice();
