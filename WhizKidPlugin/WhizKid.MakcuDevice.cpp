/**
 * MAKCU 串口：KM 文本协议（115200 起手、魔包切目标波特、km.version 握手、CRLF 下发）。
 */

#include "WhizKid.MakcuDevice.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

#include <devguid.h>
#include <setupapi.h>

#pragma comment(lib, "setupapi.lib")

namespace {

std::wstring makeComPort(int portIndex) {
    std::wostringstream oss;
    oss << L"\\\\.\\COM" << portIndex;
    return oss.str();
}

bool parseEnvInt(const char* name, int& outValue) {
    if (!name || !*name)
        return false;
    char buf[64] = {};
    if (GetEnvironmentVariableA(name, buf, static_cast<DWORD>(sizeof(buf))) == 0)
        return false;
    try {
        outValue = std::stoi(buf);
        return true;
    } catch (...) {
        return false;
    }
}

std::string trimAscii(const std::string& s) {
    const size_t begin = s.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos)
        return {};
    const size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(begin, end - begin + 1);
}

bool looksLikeKmVersionLine(const std::string& t) {
    if (t.empty())
        return false;
    if (t == "km.version()" || t == "km.version()>>>")
        return false;
    return (t.find("KMBOX") != std::string::npos) || (t.find("Makcu") != std::string::npos) ||
           (t.find("MAKCU") != std::string::npos) || (t.find("MakCu") != std::string::npos) ||
           (t[0] == 'v' || t[0] == 'V') || (t[0] >= '0' && t[0] <= '9');
}

std::string stripTrailingCrlf(const char* line) {
    std::string s(line ? line : "");
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r'))
        s.pop_back();
    return s;
}

bool parsePortIndexFromComString(const std::string& com, int& outValue) {
    if (com.empty())
        return false;
    int v = 0;
    bool hasDigit = false;
    for (char c : com) {
        if (c >= '0' && c <= '9') {
            hasDigit = true;
            v = v * 10 + (c - '0');
        }
    }
    if (!hasDigit)
        return false;
    outValue = v;
    return outValue > 0;
}

std::vector<int> findMakcuPortsBySetupDi() {
    std::vector<int> ports;

    HDEVINFO deviceInfoSet = SetupDiGetClassDevs(&GUID_DEVCLASS_PORTS, nullptr, nullptr, DIGCF_PRESENT);
    if (deviceInfoSet == INVALID_HANDLE_VALUE)
        return ports;

    SP_DEVINFO_DATA deviceInfoData = {};
    deviceInfoData.cbSize = sizeof(SP_DEVINFO_DATA);

    for (DWORD i = 0; SetupDiEnumDeviceInfo(deviceInfoSet, i, &deviceInfoData); ++i) {
        char description[256] = {};
        const BOOL ok = SetupDiGetDeviceRegistryPropertyA(deviceInfoSet, &deviceInfoData, SPDRP_DEVICEDESC, nullptr,
                                                            reinterpret_cast<PBYTE>(description), sizeof(description),
                                                            nullptr);
        if (!ok)
            continue;

        const std::string desc(description);
        const bool isCh343 = (desc.find("USB-Enhanced-SERIAL CH343") != std::string::npos);
        const bool isCh340 = (desc.find("USB-SERIAL CH340") != std::string::npos);
        if (!isCh343 && !isCh340)
            continue;

        HKEY hDeviceKey =
            SetupDiOpenDevRegKey(deviceInfoSet, &deviceInfoData, DICS_FLAG_GLOBAL, 0, DIREG_DEV, KEY_READ);
        if (hDeviceKey == INVALID_HANDLE_VALUE)
            continue;

        char portName[256] = {};
        DWORD portNameSize = sizeof(portName);
        const LONG rc =
            RegQueryValueExA(hDeviceKey, "PortName", nullptr, nullptr, reinterpret_cast<LPBYTE>(portName), &portNameSize);
        RegCloseKey(hDeviceKey);
        if (rc != ERROR_SUCCESS)
            continue;

        int portIndex = 0;
        if (parsePortIndexFromComString(portName, portIndex))
            ports.push_back(portIndex);
    }

    SetupDiDestroyDeviceInfoList(deviceInfoSet);
    std::sort(ports.begin(), ports.end());
    ports.erase(std::unique(ports.begin(), ports.end()), ports.end());
    return ports;
}

} // namespace

WhizMakcuDevice& whizMakcuDevice() {
    static WhizMakcuDevice g;
    return g;
}

void WhizMakcuDevice::closeHandle() {
    if (handle_ != INVALID_HANDLE_VALUE) {
        CloseHandle(handle_);
        handle_ = INVALID_HANDLE_VALUE;
    }
}

void WhizMakcuDevice::clearSerialBuffers() {
    km_rx_buffer_.clear();
    if (handle_ != INVALID_HANDLE_VALUE)
        PurgeComm(handle_, PURGE_RXCLEAR | PURGE_TXCLEAR);
}

bool WhizMakcuDevice::readLineKm(std::string& out, DWORD timeoutMs) {
    if (handle_ == INVALID_HANDLE_VALUE) {
        lastError_ = "设备未打开";
        return false;
    }

    out.clear();
    const DWORD startMs = GetTickCount();
    constexpr size_t kMaxBytes = 8192;
    char buf[256];

    while (true) {
        const size_t pos = km_rx_buffer_.find('\n');
        if (pos != std::string::npos) {
            std::string line = km_rx_buffer_.substr(0, pos);
            km_rx_buffer_.erase(0, pos + 1);
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            out = std::move(line);
            return true;
        }

        const DWORD elapsed = GetTickCount() - startMs;
        if (elapsed > timeoutMs) {
            lastError_ = "读取响应超时（未找到行结束符）";
            return false;
        }

        DWORD bytesRead = 0;
        const BOOL ok = ReadFile(handle_, buf, sizeof(buf), &bytesRead, nullptr);
        if (!ok) {
            Sleep(1);
            continue;
        }
        if (bytesRead == 0) {
            Sleep(1);
            continue;
        }
        if (km_rx_buffer_.size() + bytesRead > kMaxBytes) {
            lastError_ = "读取响应过大（疑似通信异常）";
            return false;
        }
        km_rx_buffer_.append(buf, bytesRead);
    }
}

bool WhizMakcuDevice::sendCommandKmAscii(const std::string& cmd) {
    if (handle_ == INVALID_HANDLE_VALUE) {
        lastError_ = "设备未打开";
        return false;
    }

    const std::string payload = cmd + "\r\n";
    DWORD bytesWritten = 0;
    if (!WriteFile(handle_, payload.data(), static_cast<DWORD>(payload.size()), &bytesWritten, nullptr)) {
        DWORD err = GetLastError();
        std::ostringstream oss;
        oss << "WriteFile 发送 KM 命令失败 (GetLastError=0x" << std::hex << err << ")";
        lastError_ = oss.str();
        return false;
    }
    if (bytesWritten != payload.size()) {
        lastError_ = "WriteFile 实际写入字节数不匹配";
        return false;
    }
    (void)FlushFileBuffers(handle_);
    return true;
}

bool WhizMakcuDevice::probeDeviceKm() {
    if (handle_ == INVALID_HANDLE_VALUE) {
        lastError_ = "设备未打开";
        return false;
    }

    km_rx_buffer_.clear();
    const std::string versionCmd = "km.version()\r\n";
    DWORD bytesWritten = 0;
    if (!WriteFile(handle_, versionCmd.data(), static_cast<DWORD>(versionCmd.size()), &bytesWritten, nullptr) ||
        bytesWritten != versionCmd.size()) {
        lastError_ = "KM 握手：发送 km.version() 失败";
        return false;
    }

    const DWORD startMs = GetTickCount();
    const DWORD timeoutMs = 1500;

    for (int attempt = 0; attempt < 5; ++attempt) {
        const DWORD elapsed = GetTickCount() - startMs;
        if (elapsed >= timeoutMs)
            break;
        const DWORD remaining = timeoutMs - elapsed;
        std::string line;
        if (!readLineKm(line, remaining)) {
            lastError_ = "KM 握手：读取响应超时（未找到行结束符）";
            return false;
        }
        const std::string t = trimAscii(line);
        if (t.empty())
            continue;
        if (looksLikeKmVersionLine(t))
            return true;
    }

    lastError_ = "KM 握手：未收到有效版本字符串";
    return false;
}

bool WhizMakcuDevice::tryTransportHandshake() {
    clearSerialBuffers();
    const bool ok = probeDeviceKm();
    if (ok)
        lastError_.clear();
    return ok;
}

bool WhizMakcuDevice::configureSerial(DWORD baudRate) {
    DCB dcb = {};
    dcb.DCBlength = sizeof(DCB);

    if (!GetCommState(handle_, &dcb)) {
        lastError_ = "获取串口配置失败";
        return false;
    }

    dcb.BaudRate = baudRate;
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fBinary = TRUE;

    if (!SetCommState(handle_, &dcb)) {
        lastError_ = "设置串口配置失败";
        return false;
    }

    (void)SetupComm(handle_, 8192, 8192);

    COMMTIMEOUTS timeouts = {};
    timeouts.ReadIntervalTimeout = 50;
    timeouts.ReadTotalTimeoutMultiplier = 10;
    timeouts.ReadTotalTimeoutConstant = 50;
    timeouts.WriteTotalTimeoutMultiplier = 50;
    timeouts.WriteTotalTimeoutConstant = 50;

    if (!SetCommTimeouts(handle_, &timeouts)) {
        lastError_ = "设置串口超时失败";
        return false;
    }

    return true;
}

void WhizMakcuDevice::configureSerialForRuntimePoll() {
    if (handle_ == INVALID_HANDLE_VALUE)
        return;
    COMMTIMEOUTS timeouts{};
    timeouts.ReadIntervalTimeout = MAXDWORD;
    timeouts.ReadTotalTimeoutMultiplier = 0;
    timeouts.ReadTotalTimeoutConstant = 0;
    timeouts.WriteTotalTimeoutMultiplier = 0;
    timeouts.WriteTotalTimeoutConstant = 2000;
    (void)SetCommTimeouts(handle_, &timeouts);
}

bool WhizMakcuDevice::tryConnectPort(int portIndex, DWORD targetBaud) {
    clearSerialBuffers();

    const std::wstring path = makeComPort(portIndex);
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                             OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        lastError_ = "打开串口失败（端口占用或不存在）";
        return false;
    }

    handle_ = h;
    connected_ = false;

    constexpr DWORD kInitialBaudRate = 115200;

    if (!configureSerial(kInitialBaudRate)) {
        closeHandle();
        return false;
    }

    if (targetBaud != kInitialBaudRate) {
        const uint8_t baudU32[] = {
            static_cast<uint8_t>(targetBaud & 0xFF),
            static_cast<uint8_t>((targetBaud >> 8) & 0xFF),
            static_cast<uint8_t>((targetBaud >> 16) & 0xFF),
            static_cast<uint8_t>((targetBaud >> 24) & 0xFF),
        };
        const uint8_t baudChangeCmd[9] = {0xDE, 0xAD, 0x05, 0x00, 0xA5, baudU32[0], baudU32[1], baudU32[2], baudU32[3]};

        constexpr DWORD kCmdSize = 9;
        DWORD wr = 0;
        if (!WriteFile(handle_, baudChangeCmd, kCmdSize, &wr, nullptr) || wr != kCmdSize) {
            lastError_ = "波特切换魔包发送失败";
            closeHandle();
            return false;
        }
        (void)FlushFileBuffers(handle_);

        closeHandle();
        Sleep(50);

        HANDLE h2 = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                 OPEN_EXISTING, 0, nullptr);
        if (h2 == INVALID_HANDLE_VALUE) {
            lastError_ = "波特切换后重新打开串口失败";
            return false;
        }
        handle_ = h2;

        if (!configureSerial(targetBaud)) {
            closeHandle();
            return false;
        }
    }

    if (!tryTransportHandshake()) {
        closeHandle();
        return false;
    }

    km_rx_buffer_.clear();
    if (handle_ != INVALID_HANDLE_VALUE)
        PurgeComm(handle_, PURGE_RXCLEAR);
    configureSerialForRuntimePoll();
    connected_ = true;
    lastConnectedCom_ = portIndex;
    lastError_.clear();
    return true;
}

bool WhizMakcuDevice::connect(int comPortFromCfg, DWORD targetBaudFromCfg, std::string& outError) {
    disconnect();
    lastError_.clear();
    lastConnectedCom_ = 0;

    int port = comPortFromCfg;
    int envPort = 0;
    if (parseEnvInt("OVO_MAKCU_COM", envPort) && envPort > 0)
        port = envPort;

    DWORD targetBaud = targetBaudFromCfg;
    if (targetBaud == 0)
        targetBaud = 115200;
    int envBaud = 0;
    if (parseEnvInt("OVO_MAKCU_BAUD", envBaud) && envBaud > 0)
        targetBaud = static_cast<DWORD>(envBaud);

    if (port > 0) {
        if (!tryConnectPort(port, targetBaud)) {
            outError = lastError_;
            return false;
        }
        outError.clear();
        return true;
    }

    const std::vector<int> ports = findMakcuPortsBySetupDi();
    if (ports.empty()) {
        outError = "未找到 CH340/CH343 串口（请插设备、装驱动，或在配置中指定 COM）";
        return false;
    }

    std::string lastDetail;
    for (int portIndex : ports) {
        if (tryConnectPort(portIndex, targetBaud)) {
            outError.clear();
            return true;
        }
        lastDetail = lastError_;
    }

    outError = "自动扫描均握手失败。最后错误: " + lastDetail;
    return false;
}

void WhizMakcuDevice::disconnect() {
    if (!connected_ && handle_ == INVALID_HANDLE_VALUE)
        return;

    if (handle_ != INVALID_HANDLE_VALUE)
        (void)sendCommandKmAscii("km.move(0,0)");

    closeHandle();
    connected_ = false;
    lastConnectedCom_ = 0;
    lastError_.clear();
    km_rx_buffer_.clear();
}

bool WhizMakcuDevice::writeKmLine(const char* line) {
    if (handle_ == INVALID_HANDLE_VALUE || !connected_)
        return false;
    const std::string cmd = stripTrailingCrlf(line);
    if (cmd.empty())
        return false;
    return sendCommandKmAscii(cmd);
}

int WhizMakcuDevice::readPoll(char* buf, int bufLen) {
    if (handle_ == INVALID_HANDLE_VALUE || bufLen <= 0)
        return 0;
    COMSTAT st{};
    DWORD err = 0;
    if (!ClearCommError(handle_, &err, &st))
        return 0;
    if (st.cbInQue == 0)
        return 0;
    const DWORD toRead = (DWORD)std::min<size_t>(static_cast<size_t>(bufLen), static_cast<size_t>(st.cbInQue));
    DWORD r = 0;
    if (!ReadFile(handle_, buf, toRead, &r, nullptr))
        return 0;
    return static_cast<int>(r);
}

void WhizMakcuDevice::sendKeyDown(const char* keyNameNullTerminated) {
    if (!keyNameNullTerminated || handle_ == INVALID_HANDLE_VALUE || !connected_)
        return;
    const std::string cmd = "km.down(" + std::string(keyNameNullTerminated) + ")";
    (void)sendCommandKmAscii(cmd);
}

void WhizMakcuDevice::sendKeyUp(const char* keyNameNullTerminated) {
    if (!keyNameNullTerminated || handle_ == INVALID_HANDLE_VALUE || !connected_)
        return;
    const std::string cmd = "km.up(" + std::string(keyNameNullTerminated) + ")";
    (void)sendCommandKmAscii(cmd);
}
