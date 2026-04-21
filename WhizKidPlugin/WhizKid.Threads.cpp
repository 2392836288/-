#include "WhizKid.h"

#include <cstdio>
#include <string>
#include <vector>
#include <array>
#include <cstring>
#include <cstdlib>
#include <cctype>
#include <algorithm>
#include <random>
#include <opencv2/imgcodecs.hpp>
#include "third_party/plb/api_mouse.h"
#include "third_party/plb/api_keyboard.h"
#include "third_party/plb/DHZ.h"
#include "WhizKid.VtxMakcu.h"
#include "WhizKid.MakcuDevice.h"

// kmboxNet 1:1 导入函数（实现由 WhizKidPlugin.cpp 中直接 include 原始源码提供）。
extern int kmNet_init(char* ip, char* port, char* mac);
extern int kmNet_monitor(short port);
extern int kmNet_mouse_move(short x, short y);
extern int kmNet_mouse_left(int isdown);
extern int kmNet_mouse_right(int isdown);
extern int kmNet_mouse_middle(int isdown);
extern int kmNet_mouse_side1(int isdown);
extern int kmNet_mouse_side2(int isdown);
extern int kmNet_keydown(int vkey);
extern int kmNet_keyup(int vkey);
extern int kmNet_shutdown_disconnect(void);
extern int kmNet_monitor_is_ready(void);
extern int kmNet_monitor_mouse_left();
extern int kmNet_monitor_mouse_right();
extern int kmNet_monitor_mouse_middle();
extern int kmNet_monitor_mouse_side1();
extern int kmNet_monitor_mouse_side2();
extern int kmNet_mask_mouse_x(int enable);
extern int kmNet_mask_mouse_y(int enable);

#pragma comment(lib, "Ws2_32.lib")

namespace {

/// kmbox Net 的 kmNet_keydown/keyup（与 Lua kmnet:keydown/keyup 同源）按 HidTable.h 用法码收键码。
/// Windows 字母 VK（如 'W'=0x57）需映射为 HID（KEY_W=0x1A）；已是 HID 范围（非 A–Z）的值原样传递。
static int kmNetHidFromWinVkByte(int vk) {
    int k = vk & 0xFF;
    if (k >= 'a' && k <= 'z') k -= 32;
    if (k >= 'A' && k <= 'Z') return 0x04 + (k - 'A');
    return k;
}

/// MAKCU `km.key(n,0/1)` 数值参数按固件 HID usage（与 km.press / km.down 名称表一致）；F1–F12 的 Win VK 需单独映射。
static int makcuNumericKeyIdFromVk(int vk) {
    const int k = vk & 0xFF;
    if (k >= VK_F1 && k <= VK_F12) return 58 + (k - VK_F1);
    return kmNetHidFromWinVkByte(vk);
}

/// DHZBOX `keydown(key_str)` / `keyup(key_str)` 使用键名字符串（与 Lua dhzkm:KeyDown 一致），不是十进制 VK 数字。
static std::string dhzKeyStrFromVk(int vk) {
    const int k = vk & 0xFF;
    if (k >= 'A' && k <= 'Z') return std::string(1, static_cast<char>(k));
    if (k >= 'a' && k <= 'z') return std::string(1, static_cast<char>(k - 'a' + 'A'));
    if (k >= '0' && k <= '9') return std::string(1, static_cast<char>(k));
    switch (k) {
    case VK_SPACE: return "space";
    case VK_RETURN: return "enter";
    case VK_ESCAPE: return "esc";
    case VK_TAB: return "tab";
    case VK_BACK: return "backspace";
    case VK_SHIFT:
    case VK_LSHIFT:
    case VK_RSHIFT: return "shift";
    case VK_CONTROL:
    case VK_LCONTROL:
    case VK_RCONTROL: return "ctrl";
    case VK_MENU:
    case VK_LMENU:
    case VK_RMENU: return "alt";
    case VK_LWIN:
    case VK_RWIN: return "win";
    case VK_LEFT: return "left";
    case VK_RIGHT: return "right";
    case VK_UP: return "up";
    case VK_DOWN: return "down";
    case VK_PRIOR: return "pageup";
    case VK_NEXT: return "pagedown";
    case VK_HOME: return "home";
    case VK_END: return "end";
    case VK_INSERT: return "insert";
    case VK_DELETE: return "delete";
    case VK_CAPITAL: return "capslock";
    case VK_SNAPSHOT: return "printscreen";
    case VK_PAUSE: return "pause";
    case VK_NUMLOCK: return "numlock";
    case VK_SCROLL: return "scrolllock";
    case VK_F1: return "f1";
    case VK_F2: return "f2";
    case VK_F3: return "f3";
    case VK_F4: return "f4";
    case VK_F5: return "f5";
    case VK_F6: return "f6";
    case VK_F7: return "f7";
    case VK_F8: return "f8";
    case VK_F9: return "f9";
    case VK_F10: return "f10";
    case VK_F11: return "f11";
    case VK_F12: return "f12";
    case VK_F13: return "f13";
    case VK_F14: return "f14";
    case VK_F15: return "f15";
    case VK_F16: return "f16";
    case VK_F17: return "f17";
    case VK_F18: return "f18";
    case VK_F19: return "f19";
    case VK_F20: return "f20";
    case VK_F21: return "f21";
    case VK_F22: return "f22";
    case VK_F23: return "f23";
    case VK_F24: return "f24";
    case VK_NUMPAD0: return "kp0";
    case VK_NUMPAD1: return "kp1";
    case VK_NUMPAD2: return "kp2";
    case VK_NUMPAD3: return "kp3";
    case VK_NUMPAD4: return "kp4";
    case VK_NUMPAD5: return "kp5";
    case VK_NUMPAD6: return "kp6";
    case VK_NUMPAD7: return "kp7";
    case VK_NUMPAD8: return "kp8";
    case VK_NUMPAD9: return "kp9";
    case VK_MULTIPLY: return "kpmultiply";
    case VK_ADD: return "kpplus";
    case VK_SUBTRACT: return "kpminus";
    case VK_DECIMAL: return "kpperiod";
    case VK_DIVIDE: return "kpdivide";
    case VK_OEM_1: return "semicolon";
    case VK_OEM_PLUS: return "equals";
    case VK_OEM_COMMA: return "comma";
    case VK_OEM_MINUS: return "minus";
    case VK_OEM_PERIOD: return "period";
    case VK_OEM_2: return "slash";
    case VK_OEM_3: return "grave";
    case VK_OEM_4: return "leftbracket";
    case VK_OEM_5: return "backslash";
    case VK_OEM_6: return "rightbracket";
    case VK_OEM_7: return "quote";
    default: return std::to_string(k);
    }
}

constexpr unsigned int KMB_CMD_CONNECT = 0xaf3c2828u;
constexpr unsigned int KMB_CMD_MOUSE_MOVE = 0xaede7345u;
constexpr unsigned int KMB_CMD_MOUSE_LEFT = 0x9823AE8Du;
constexpr unsigned int KMB_CMD_MOUSE_RIGHT = 0x238d8212u;
constexpr unsigned int KMB_CMD_MOUSE_MIDDLE = 0x97a3ae8du;
constexpr unsigned int KMB_CMD_REBOOT = 0xaa8855aau;
constexpr unsigned int KMB_CMD_MONITOR = 0x27388020u;
constexpr unsigned int KMB_CMD_KEYBOARD_ALL = 0x123c2c2fu;

static unsigned int hexToMac(const std::string& src) {
    unsigned int r = 0;
    for (int i = 0; i < 4 && i * 2 + 1 < static_cast<int>(src.size()); ++i) {
        std::string bs = src.substr(i * 2, 2);
        unsigned int b = static_cast<unsigned int>(std::strtoul(bs.c_str(), nullptr, 16));
        r |= (b << (24 - i * 8));
    }
    return r;
}

static std::array<unsigned char, 16> buildHead(unsigned int mac, unsigned int rnd, unsigned int idx, unsigned int cmd) {
    std::array<unsigned char, 16> p{};
    memcpy(p.data() + 0, &mac, 4);
    memcpy(p.data() + 4, &rnd, 4);
    memcpy(p.data() + 8, &idx, 4);
    memcpy(p.data() + 12, &cmd, 4);
    return p;
}

static std::string dhzEncrypt(const std::string& s, int rnd) {
    std::string o = s;
    for (char& ch : o) {
        if (ch >= 'a' && ch <= 'z') ch = static_cast<char>((ch - 'a' + rnd) % 26 + 'a');
        else if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>((ch - 'A' + rnd) % 26 + 'A');
    }
    return o;
}

struct KmbSoftMouse {
    int button = 0;
    int x = 0;
    int y = 0;
    int wheel = 0;
    int point[10] = {0};
};

struct KmbSoftKeyboard {
    unsigned char ctrl = 0;
    unsigned char reserve = 0;
    unsigned char button[10] = {0};
};

static KmbSoftKeyboard g_netSoftKeyboard{};

// Dhz/MAKCU：使用 bundled 设备层实现（全量替换旧兼容分支）
static DHZBOX g_plbDhz;
// MAKCU：VTX 式 km.buttons(1)（VtxMakcu）；串口层 WhizMakcuDevice（握手、魔包、CRLF）。

static std::array<unsigned char, 56> buildMouseData(const KmbSoftMouse& m) {
    std::array<unsigned char, 56> d{};
    memcpy(d.data() + 0, &m.button, 4);
    memcpy(d.data() + 4, &m.x, 4);
    memcpy(d.data() + 8, &m.y, 4);
    memcpy(d.data() + 12, &m.wheel, 4);
    for (int i = 0; i < 10; ++i) memcpy(d.data() + 16 + i * 4, &m.point[i], 4);
    return d;
}

static std::array<unsigned char, 12> buildKeyboardData(const KmbSoftKeyboard& k) {
    std::array<unsigned char, 12> d{};
    d[0] = k.ctrl;
    d[1] = k.reserve;
    memcpy(d.data() + 2, k.button, 10);
    return d;
}

static void netKeyboardSetModifier(KmbSoftKeyboard& kb, int vk, bool down) {
    auto setBit = [&](unsigned char bit) {
        if (down) kb.ctrl = static_cast<unsigned char>(kb.ctrl | (1u << bit));
        else kb.ctrl = static_cast<unsigned char>(kb.ctrl & ~(1u << bit));
    };
    switch (vk) {
    case VK_LCONTROL: setBit(0); break;
    case VK_LSHIFT: setBit(1); break;
    case VK_LMENU: setBit(2); break;
    case VK_LWIN: setBit(3); break;
    case VK_RCONTROL: setBit(4); break;
    case VK_RSHIFT: setBit(5); break;
    case VK_RMENU: setBit(6); break;
    case VK_RWIN: setBit(7); break;
    default: break;
    }
}

static bool netKeyboardIsModifier(int vk) {
    switch (vk) {
    case VK_LCONTROL:
    case VK_LSHIFT:
    case VK_LMENU:
    case VK_LWIN:
    case VK_RCONTROL:
    case VK_RSHIFT:
    case VK_RMENU:
    case VK_RWIN:
        return true;
    default:
        return false;
    }
}

static void netKeyboardSetNormalKey(KmbSoftKeyboard& kb, int vk, bool down) {
    const unsigned char code = static_cast<unsigned char>(vk & 0xFF);
    if (down) {
        for (int i = 0; i < 10; ++i) {
            if (kb.button[i] == code) return;
        }
        for (int i = 0; i < 10; ++i) {
            if (kb.button[i] == 0) {
                kb.button[i] = code;
                return;
            }
        }
    } else {
        for (int i = 0; i < 10; ++i) {
            if (kb.button[i] == code) {
                for (int j = i; j < 9; ++j) kb.button[j] = kb.button[j + 1];
                kb.button[9] = 0;
                return;
            }
        }
    }
}

static int kmbSendAndRecv(SOCKET s, const sockaddr_in& addr, const unsigned char* packet, int packetLen, int timeoutMs) {
    int sret = sendto(s, reinterpret_cast<const char*>(packet), packetLen, 0, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr));
    if (sret <= 0) return -1;
    std::array<unsigned char, 1024> buffer{};
    sockaddr_in from{};
    int flen = sizeof(from);
    DWORD timeout = static_cast<DWORD>(timeoutMs);
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
    int rret = recvfrom(s, reinterpret_cast<char*>(buffer.data()), static_cast<int>(buffer.size()), 0, reinterpret_cast<sockaddr*>(&from), &flen);
    if (rret < 16) return -2;
    unsigned int rxCmd = 0, rxPts = 0, txCmd = 0, txPts = 0;
    memcpy(&rxCmd, buffer.data() + 12, 4);
    memcpy(&rxPts, buffer.data() + 8, 4);
    memcpy(&txCmd, packet + 12, 4);
    memcpy(&txPts, packet + 8, 4);
    if (rxCmd != txCmd) return -3;
    if (rxPts != txPts) return -4;
    return 0;
}

static bool dhzSendAndRecv(SOCKET s, const sockaddr_in& addr, const std::string& message, int timeoutMs) {
    int sret = sendto(s, message.c_str(), static_cast<int>(message.size()), 0, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr));
    if (sret <= 0) return false;
    std::array<char, 1024> buffer{};
    sockaddr_in from{};
    int flen = sizeof(from);
    DWORD timeout = static_cast<DWORD>(timeoutMs);
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
    int rret = recvfrom(s, buffer.data(), static_cast<int>(buffer.size()), 0, reinterpret_cast<sockaddr*>(&from), &flen);
    return rret > 0;
}

} // namespace

namespace {

template <typename F>
bool kmNetUdpCmdRetry(F&& f) {
    for (int attempt = 0; attempt < 3; ++attempt) {
        if (f() == 0) return true;
        if (attempt < 2) ::Sleep(4);
    }
    return false;
}

} // namespace

bool WhizKidPlugin::serialOpen() {
    if (m_serialHandle != INVALID_HANDLE_VALUE) return true;
    WhizConfig cfg;
    {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        cfg = m_cfg;
    }
    std::string path = "\\\\.\\" + cfg.serialPort;
    HANDLE h = CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;

    DCB dcb{};
    dcb.DCBlength = sizeof(DCB);
    if (!GetCommState(h, &dcb)) {
        CloseHandle(h);
        return false;
    }
    dcb.BaudRate = static_cast<DWORD>(cfg.baudRate);
    dcb.ByteSize = 8;
    dcb.StopBits = ONESTOPBIT;
    dcb.Parity = NOPARITY;
    if (!SetCommState(h, &dcb)) {
        CloseHandle(h);
        return false;
    }
    COMMTIMEOUTS timeouts{};
    timeouts.ReadIntervalTimeout = 10;
    timeouts.ReadTotalTimeoutConstant = 10;
    timeouts.ReadTotalTimeoutMultiplier = 0;
    timeouts.WriteTotalTimeoutConstant = 10;
    timeouts.WriteTotalTimeoutMultiplier = 0;
    SetCommTimeouts(h, &timeouts);
    PurgeComm(h, PURGE_RXCLEAR | PURGE_TXCLEAR);
    m_serialHandle = h;
    return true;
}

void WhizKidPlugin::serialClose() {
    if (m_serialHandle != INVALID_HANDLE_VALUE) {
        CloseHandle(m_serialHandle);
        m_serialHandle = INVALID_HANDLE_VALUE;
    }
}

int WhizKidPlugin::serialRead(unsigned char* buffer, int size, int timeoutMs) {
    if (m_serialHandle == INVALID_HANDLE_VALUE) return 0;
    COMMTIMEOUTS t{};
    t.ReadIntervalTimeout = static_cast<DWORD>(timeoutMs);
    t.ReadTotalTimeoutConstant = static_cast<DWORD>(timeoutMs);
    SetCommTimeouts(m_serialHandle, &t);
    DWORD read = 0;
    if (!ReadFile(m_serialHandle, buffer, static_cast<DWORD>(size), &read, nullptr)) return 0;
    return static_cast<int>(read);
}

bool WhizKidPlugin::deviceWriteLine(const std::string& line) {
    WhizConfig cfg;
    {
        std::lock_guard<std::mutex> ckl(m_cfgMutex);
        cfg = m_cfg;
    }
    if (cfg.deviceType == WhizDeviceType::MAKCU) {
        whizVtxMakcuWriteLocked(line.c_str());
        return true;
    }
    return true;
}

void WhizKidPlugin::applyAxisMask(bool maskX, bool maskY) {
    const bool allOff = !maskX && !maskY;
    // 开启屏蔽：状态未变则跳过。解除屏蔽：始终下发，避免 UDP/串口丢包后「缓存已关、硬件仍锁轴」。
    if (!allOff && maskX == m_axisMaskHwX && maskY == m_axisMaskHwY) return;
    WhizConfig cfg;
    {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        cfg = m_cfg;
    }
    if (m_isConnected && deviceSupportsAxisMask(cfg.deviceType))
        (void)deviceSetAxisMask(cfg.deviceType, maskX, maskY);
    m_axisMaskHwX = maskX;
    m_axisMaskHwY = maskY;
}

bool WhizKidPlugin::deviceSupportsAxisMask(WhizDeviceType t) const {
    return t == WhizDeviceType::Net || t == WhizDeviceType::MAKCU || t == WhizDeviceType::DhzBox;
}

bool WhizKidPlugin::deviceSetAxisMask(WhizDeviceType t, bool maskX, bool maskY) {
    const int enX = maskX ? 1 : 0;
    const int enY = maskY ? 1 : 0;
    if (t == WhizDeviceType::Net) {
        const bool okX = kmNetUdpCmdRetry([&] { return kmNet_mask_mouse_x(enX); });
        const bool okY = kmNetUdpCmdRetry([&] { return kmNet_mask_mouse_y(enY); });
        return okX && okY;
    }
    if (t == WhizDeviceType::MAKCU) {
        char b1[64]{};
        char b2[64]{};
        std::snprintf(b1, sizeof(b1), "km.lock_mx(%d)\n", enX);
        std::snprintf(b2, sizeof(b2), "km.lock_my(%d)\n", enY);
        whizVtxMakcuWriteLocked(b1);
        whizVtxMakcuWriteLocked(b2);
        return true;
    }
    if (t == WhizDeviceType::DhzBox) {
        g_plbDhz.mask_x(enX);
        g_plbDhz.mask_y(enY);
        return true;
    }
    return false;
}

namespace {

int parseComNumberFromPortString(const std::string& s) {
    size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
    if (i + 3 > s.size()) return 0;
    const unsigned char a = static_cast<unsigned char>(s[i]);
    const unsigned char b = static_cast<unsigned char>(s[i + 1]);
    const unsigned char c = static_cast<unsigned char>(s[i + 2]);
    if (std::tolower(a) != 'c' || std::tolower(b) != 'o' || std::tolower(c) != 'm') return 0;
    const int n = std::atoi(s.c_str() + static_cast<int>(i) + 3);
    return n > 0 ? n : 0;
}

int parseComNumberFromCfgString(const std::string& s) {
    const int fromCom = parseComNumberFromPortString(s);
    if (fromCom > 0) return fromCom;
    const int v = std::atoi(s.c_str());
    return v > 0 ? v : 0;
}

static int parseOvoMakcuComOrZero() {
    char buf[64] = {};
    if (GetEnvironmentVariableA("OVO_MAKCU_COM", buf, sizeof(buf)) == 0)
        return 0;
    const int v = std::atoi(buf);
    return v > 0 ? v : 0;
}

/// MAKCU：115200 → 魔包切目标波特 → km.version()；未指定 COM 时扫 CH340/CH343；4M 开关与 OVO_MAKCU_* 见 WhizMakcuDevice。
bool tryConnectMakcuConfiguredOnly(const WhizConfig& cfg, std::string& outPort, bool* upgradedTo4M, std::string* outErrorDetail) {
    if (upgradedTo4M)
        *upgradedTo4M = false;
    const int com = parseComNumberFromCfgString(cfg.serialPort);

    DWORD targetBaud = 115200;
    if (cfg.makcuUpgrade4MBaud)
        targetBaud = 4000000;
    else
        targetBaud = static_cast<DWORD>(std::clamp(cfg.baudRate, 9600, 4000000));

    std::string err;
    if (!whizMakcuDevice().connect(com, targetBaud, err)) {
        if (outErrorDetail)
            *outErrorDetail = err;
        whizMakcuDevice().disconnect();
        return false;
    }
    if (upgradedTo4M && cfg.makcuUpgrade4MBaud)
        *upgradedTo4M = true;

    int displayCom = com > 0 ? com : whizMakcuDevice().lastConnectedComPort();
    const int ovoCom = parseOvoMakcuComOrZero();
    if (ovoCom > 0)
        displayCom = ovoCom;
    if (displayCom <= 0)
        displayCom = whizMakcuDevice().lastConnectedComPort();

    char portBuf[32];
    std::snprintf(portBuf, sizeof(portBuf), "COM%d", displayCom);
    outPort.assign(portBuf);
    return true;
}

} // namespace

bool WhizKidPlugin::initDevice() {
    if (!requireAuthorizedAction("device.init", false)) {
        m_connectionStatus = "未授权(请先激活会员)";
        return false;
    }
    closeDevice();
    WhizConfig cfg;
    {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        cfg = m_cfg;
    }
    if (cfg.deviceType == WhizDeviceType::MAKCU) {
        std::string usedPort;
        bool upgradedTo4M = false;
        std::string makcuErr;
        if (!tryConnectMakcuConfiguredOnly(cfg, usedPort, &upgradedTo4M, &makcuErr)) {
            m_connectionStatus = "连接失败(MAKCU：" + makcuErr + ")";
            whizMakcuDevice().disconnect();
            return false;
        }
        {
            std::lock_guard<std::mutex> lk(m_cfgMutex);
            m_cfg.serialPort = usedPort;
            // 切 4M 成功后线路上为 4M，与旧逻辑一致写回配置，避免重连仍用探测波特发切换包失败。
            if (upgradedTo4M)
                m_cfg.baudRate = 4000000;
        }
        // VTX 式：km.buttons(1) + 后台解析掩码（读侧 try_lock，避免拖慢 km.move）。
        whizVtxMakcuStartListener();
        std::string makcuStatus = "已连接 (MAKCU)";
        m_isConnected = true;
        m_isListening = true;
        m_connectionStatus = std::move(makcuStatus);
        return true;
    }
    if (cfg.deviceType == WhizDeviceType::DhzBox) {
        if (!g_plbDhz.init(cfg.dhzHost, cfg.dhzPort, cfg.dhzRandom)) {
            m_connectionStatus = "连接失败(DhzBox握手失败)";
            return false;
        }
        constexpr int kDhzMonitorListenPort = 10000;
        g_plbDhz.monitor(kDhzMonitorListenPort);
        ::Sleep(200);
        std::string dhzStatus = "已连接 (DhzBox)";
        const int dhzRecv = g_plbDhz.getMonitorReceiverBindStatus();
        if (dhzRecv < 0) {
            dhzStatus += "；键鼠回传监听失败(放行本机 UDP 入站 ";
            dhzStatus += std::to_string(kDhzMonitorListenPort);
            dhzStatus += " 或释放该端口占用)";
        } else if (dhzRecv == 0) {
            dhzStatus += "；键鼠回传监听未确认(若按键状态不更新请稍后重连或检查防火墙 UDP ";
            dhzStatus += std::to_string(kDhzMonitorListenPort);
            dhzStatus += ")";
        }
        m_isConnected = true;
        m_isListening = true;
        m_connectionStatus = std::move(dhzStatus);
        return true;
    }
    if (cfg.deviceType == WhizDeviceType::Net) {
        if (!m_wsaInited) {
            WSADATA wsa{};
            if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
                m_connectionStatus = "连接失败(WSAStartup失败)";
                return false;
            }
            m_wsaInited = true;
        }
        m_udpSocket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (m_udpSocket == INVALID_SOCKET) {
            m_connectionStatus = "连接失败(UDP socket创建失败)";
            return false;
        }
        memset(&m_udpAddr, 0, sizeof(m_udpAddr));
        m_udpAddr.sin_family = AF_INET;
        const std::string ip = cfg.netHost;
        const int port = cfg.netPort;
        m_udpAddr.sin_port = htons(static_cast<u_short>(port));
        if (inet_pton(AF_INET, ip.c_str(), &m_udpAddr.sin_addr) != 1) {
            m_connectionStatus = "连接失败(IP格式错误)";
            closesocket(m_udpSocket);
            m_udpSocket = INVALID_SOCKET;
            return false;
        }
        std::string portStr = std::to_string(port);
        if (kmNet_init(const_cast<char*>(ip.c_str()), const_cast<char*>(portStr.c_str()), const_cast<char*>(cfg.netUuid.c_str())) != 0) {
            m_connectionStatus = "连接失败(Net握手失败或超时，请核对 IP/端口/UUID 与网络)";
            closesocket(m_udpSocket);
            m_udpSocket = INVALID_SOCKET;
            return false;
        }
        // kmNet_monitor(1)：PC 侧固定监听 UDP 1 收键鼠回传（常见 kmbox Net 示例，非主端口+1）。
        if (kmNet_monitor(1) != 0) {
            m_connectionStatus = "连接失败(Net监听开启失败)";
            (void)kmNet_shutdown_disconnect();
            closesocket(m_udpSocket);
            m_udpSocket = INVALID_SOCKET;
            return false;
        }
        ::Sleep(200);
        if (kmNet_monitor_is_ready() == 0) {
            m_connectionStatus =
                "连接失败(Net监控回传未就绪，请放行本机 UDP 入站 1、检查防火墙或端口占用)";
            (void)kmNet_shutdown_disconnect();
            closesocket(m_udpSocket);
            m_udpSocket = INVALID_SOCKET;
            return false;
        }
        if (!kmNetUdpCmdRetry([&] { return kmNet_mouse_move(0, 0); })) {
            m_connectionStatus = "连接失败(Net鼠标指令无应答，请核对 IP/主端口/UUID 与盒子及网络)";
            (void)kmNet_shutdown_disconnect();
            closesocket(m_udpSocket);
            m_udpSocket = INVALID_SOCKET;
            return false;
        }
        m_isConnected = true;
        m_isListening = true;
        m_connectionStatus = "已连接 (Net)";
        return true;
    }
    m_isConnected = true;
    m_isListening = false;
    m_connectionStatus = "已连接 (SendInput，本机鼠标键盘注入)";
    return true;
}

void WhizKidPlugin::closeDevice() {
    WhizConfig cfg;
    {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        cfg = m_cfg;
    }
    // 须在 Net 仍连接时下发解除屏蔽，避免 kmNet_shutdown 后无法送达
    if (m_isConnected) applyAxisMask(false, false);
    if (cfg.deviceType == WhizDeviceType::Net) {
        // 勿调用 kmNet_reboot：会向盒子发重启且库内曾 WSACleanup，导致二次连接卡死/崩溃。
        (void)kmNet_shutdown_disconnect();
    } else if (cfg.deviceType == WhizDeviceType::DhzBox) {
        g_plbDhz.monitor(0);
    }
    if (cfg.deviceType == WhizDeviceType::MAKCU) {
        whizVtxMakcuStopListener();
        m_makcuHaltSerialPoll.store(true, std::memory_order_release);
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        whizMakcuDevice().disconnect();
        m_makcuHaltSerialPoll.store(false, std::memory_order_release);
    }
    serialClose();
    if (m_udpSocket != INVALID_SOCKET) {
        closesocket(m_udpSocket);
        m_udpSocket = INVALID_SOCKET;
    }
    if (m_monitorSocket != INVALID_SOCKET) {
        closesocket(m_monitorSocket);
        m_monitorSocket = INVALID_SOCKET;
    }
    // 不在此 WSACleanup：kmboxNet 与监听线程仍会引用 Winsock；断开后重连需保持 WSA 有效。
    // 进程卸载时由系统回收即可。
    m_axisMaskHwX = false;
    m_axisMaskHwY = false;
    m_isConnected = false;
    m_isListening = false;
    m_connectionStatus = "已断开";
    m_leftState.store(0, std::memory_order_relaxed);
    m_rightState.store(0, std::memory_order_relaxed);
    m_middleState.store(0, std::memory_order_relaxed);
    m_side1State.store(0, std::memory_order_relaxed);
    m_side2State.store(0, std::memory_order_relaxed);
}

bool WhizKidPlugin::deviceMove(int dx, int dy) {
    WhizConfig cfg;
    {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        cfg = m_cfg;
    }
    return deviceMoveByType(cfg.deviceType, dx, dy);
}

void WhizKidPlugin::testMoveDeviceImmediate(int dx, int dy) {
    WhizConfig cfg;
    {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        cfg = m_cfg;
    }
    if (cfg.deviceType == WhizDeviceType::MAKCU) {
        if (!m_isConnected || !whizMakcuDevice().isOpen())
            return;
        char buf[64]{};
        std::snprintf(buf, sizeof(buf), "km.move(%d,%d)\n", dx, dy);
        whizVtxMakcuWriteLocked(buf);
        return;
    }
    (void)deviceMove(dx, dy);
}

bool WhizKidPlugin::deviceMoveByType(WhizDeviceType t, int dx, int dy) {
    const auto perfStart = std::chrono::steady_clock::now();
    if (!canRunCoreFeatures()) return false;
    WhizConfig cfg;
    {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        cfg = m_cfg;
    }
    if (!m_isConnected) return false;
    if (t == WhizDeviceType::SendInput) {
        API_MoveR(dx, dy);
        return true;
    }
    if (t == WhizDeviceType::MAKCU) {
        if (!whizMakcuDevice().isOpen())
            return false;
        char buf[64]{};
        std::snprintf(buf, sizeof(buf), "km.move(%d,%d)\n", dx, dy);
        whizVtxMakcuWriteLocked(buf);
        return true;
    }
    if (t == WhizDeviceType::Net) {
        return kmNetUdpCmdRetry([&] {
            return kmNet_mouse_move(static_cast<short>(dx), static_cast<short>(dy));
        });
    }
    if (t == WhizDeviceType::DhzBox) {
        g_plbDhz.move(dx, dy);
        return true;
    }
    return true;
}

bool WhizKidPlugin::deviceMouseButtonVk(int vk, bool down) {
    WhizConfig cfg;
    {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        cfg = m_cfg;
    }
    return deviceMouseButtonByType(cfg.deviceType, vk, down);
}

bool WhizKidPlugin::deviceMouseButtonByType(WhizDeviceType t, int vk, bool down) {
    if (!canRunCoreFeatures()) return false;
    WhizConfig cfg;
    {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        cfg = m_cfg;
    }
    if (t != WhizDeviceType::SendInput && !m_isConnected) return false;

    if (t == WhizDeviceType::SendInput) {
        if (vk == VK_LBUTTON) { down ? API_leftdown() : API_leftup(); return true; }
        if (vk == VK_RBUTTON) { down ? API_rightdown() : API_rightup(); return true; }
        if (vk == VK_MBUTTON) { down ? API_middledown() : API_middleup(); return true; }
        if (vk == VK_XBUTTON1) { down ? API_x1down() : API_x1up(); return true; }
        if (vk == VK_XBUTTON2) { down ? API_x2down() : API_x2up(); return true; }
        return false;
    }

    if (t == WhizDeviceType::MAKCU) {
        char buff[64] = {};
        if (vk == VK_LBUTTON) {
            std::snprintf(buff, sizeof(buff), "km.left(%d)\n", down ? 1 : 0);
            whizVtxMakcuWriteLocked(buff);
            return true;
        }
        if (vk == VK_RBUTTON) {
            std::snprintf(buff, sizeof(buff), "km.right(%d)\n", down ? 1 : 0);
            whizVtxMakcuWriteLocked(buff);
            return true;
        }
        if (vk == VK_MBUTTON) {
            std::snprintf(buff, sizeof(buff), "km.middle(%d)\n", down ? 1 : 0);
            whizVtxMakcuWriteLocked(buff);
            return true;
        }
        if (vk == VK_XBUTTON1) {
            std::snprintf(buff, sizeof(buff), "km.ms1(%d)\n", down ? 1 : 0);
            whizVtxMakcuWriteLocked(buff);
            return true;
        }
        if (vk == VK_XBUTTON2) {
            std::snprintf(buff, sizeof(buff), "km.ms2(%d)\n", down ? 1 : 0);
            whizVtxMakcuWriteLocked(buff);
            return true;
        }
        return false;
    }

    if (t == WhizDeviceType::Net) {
        const int d = down ? 1 : 0;
        if (vk == VK_LBUTTON) return kmNetUdpCmdRetry([&] { return kmNet_mouse_left(d); });
        if (vk == VK_RBUTTON) return kmNetUdpCmdRetry([&] { return kmNet_mouse_right(d); });
        if (vk == VK_MBUTTON) return kmNetUdpCmdRetry([&] { return kmNet_mouse_middle(d); });
        if (vk == VK_XBUTTON1) return kmNetUdpCmdRetry([&] { return kmNet_mouse_side1(d); });
        if (vk == VK_XBUTTON2) return kmNetUdpCmdRetry([&] { return kmNet_mouse_side2(d); });
        return false;
    }

    if (t == WhizDeviceType::DhzBox) {
        if (vk == VK_LBUTTON) g_plbDhz.left(down ? 1 : 0);
        else if (vk == VK_RBUTTON) g_plbDhz.right(down ? 1 : 0);
        else if (vk == VK_MBUTTON) g_plbDhz.middle(down ? 1 : 0);
        else if (vk == VK_XBUTTON1) g_plbDhz.mouse(4, down ? 1 : 0, 0, 0);
        else if (vk == VK_XBUTTON2) g_plbDhz.mouse(5, down ? 1 : 0, 0, 0);
        else return false;
        return true;
    }

    return false;
}

bool WhizKidPlugin::deviceKeyboardVk(int vk, bool down) {
    WhizConfig cfg;
    {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        cfg = m_cfg;
    }
    return deviceKeyboardByType(cfg.deviceType, vk, down);
}

bool WhizKidPlugin::deviceKeyboardByType(WhizDeviceType t, int vk, bool down) {
    if (!canRunCoreFeatures()) return false;
    WhizConfig cfg;
    {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        cfg = m_cfg;
    }
    if (t != WhizDeviceType::SendInput && !m_isConnected) return false;

    if (t == WhizDeviceType::SendInput) {
        return down ? API_keydown(vk & 0xFFFF) : API_keyup(vk & 0xFFFF);
    }

    if (t == WhizDeviceType::MAKCU) {
        const unsigned char b = static_cast<unsigned char>(vk & 0xFF);
        char one[2] = { '\0', '\0' };
        if (b >= 'A' && b <= 'Z') {
            one[0] = static_cast<char>(b - 'A' + 'a');
            if (down) whizVtxMakcuMakcuKeyDownLocked(one);
            else whizVtxMakcuMakcuKeyUpLocked(one);
            return true;
        }
        if (b >= 'a' && b <= 'z') {
            one[0] = static_cast<char>(b);
            if (down) whizVtxMakcuMakcuKeyDownLocked(one);
            else whizVtxMakcuMakcuKeyUpLocked(one);
            return true;
        }
        if (b >= '0' && b <= '9') {
            one[0] = static_cast<char>(b);
            if (down) whizVtxMakcuMakcuKeyDownLocked(one);
            else whizVtxMakcuMakcuKeyUpLocked(one);
            return true;
        }
        char cmd[64] = {};
        std::snprintf(cmd, sizeof(cmd), "km.key(%d,%d)\n", makcuNumericKeyIdFromVk(vk), down ? 1 : 0);
        whizVtxMakcuWriteLocked(cmd);
        return true;
    }

    if (t == WhizDeviceType::DhzBox) {
        const std::string keyStr = dhzKeyStrFromVk(vk);
        if (down) g_plbDhz.KeyDown(keyStr);
        else g_plbDhz.KeyUp(keyStr);
        return true;
    }

    if (t == WhizDeviceType::Net) {
        const int k = kmNetHidFromWinVkByte(vk);
        if (down) return kmNetUdpCmdRetry([&] { return kmNet_keydown(k); });
        return kmNetUdpCmdRetry([&] { return kmNet_keyup(k); });
    }

    return false;
}

bool WhizKidPlugin::deviceHeartbeat() {
    WhizConfig cfg;
    {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        cfg = m_cfg;
    }
    return deviceHeartbeatByType(cfg.deviceType);
}

bool WhizKidPlugin::deviceHeartbeatByType(WhizDeviceType t) {
    if (!m_isConnected) return false;
    if (t == WhizDeviceType::MAKCU) {
        // VTX 不向 MAKCU 发周期 km.version；避免多余串口写。
        return true;
    }
    if (t == WhizDeviceType::Net && m_udpSocket != INVALID_SOCKET) {
        return true;
    }
    if (t == WhizDeviceType::DhzBox) {
        return true;
    }
    return true;
}

void WhizKidPlugin::startThreads() {
    stopThreads();
    m_threadsRunning.store(true);
    m_controlThread = std::thread(&WhizKidPlugin::controlThreadMain, this);
    m_heartbeatThread = std::thread(&WhizKidPlugin::heartbeatThreadMain, this);
    m_serialRxThread = std::thread(&WhizKidPlugin::serialRxThreadMain, this);
    m_crosshairWorkerThread = std::thread(&WhizKidPlugin::crosshairWorkerMain, this);
    m_macroThread = std::thread(&WhizKidPlugin::macroThreadMain, this);
}

void WhizKidPlugin::stopThreads() {
    m_threadsRunning.store(false);
    m_autoFlashWanted.store(false, std::memory_order_relaxed);
    m_moveCv.notify_all();
    m_crosshairCv.notify_all();
    if (m_controlThread.joinable()) m_controlThread.join();
    if (m_heartbeatThread.joinable()) m_heartbeatThread.join();
    if (m_serialRxThread.joinable()) m_serialRxThread.join();
    if (m_crosshairWorkerThread.joinable()) m_crosshairWorkerThread.join();
    if (m_macroThread.joinable()) m_macroThread.join();
}

void WhizKidPlugin::pushMoveCmd(const WhizMoveCmd& cmd) {
    if (!canRunCoreFeatures()) return;
    std::lock_guard<std::mutex> lk(m_moveMutex);
    if (m_moveQueue.size() >= m_moveQueueMax) {
        m_moveQueue.pop_front();
        m_stats.droppedCmdCount.fetch_add(1, std::memory_order_relaxed);
    }
    // 允许“延迟发送”：cmd.tsMs 视为到期时间（GetTickCount64 毫秒）。
    // 保持队列按 tsMs 非递减排列，避免阻塞后续即时移动。
    if (m_moveQueue.empty() || cmd.tsMs >= m_moveQueue.back().tsMs) {
        m_moveQueue.push_back(cmd);
    } else {
        auto it = std::upper_bound(m_moveQueue.begin(), m_moveQueue.end(), cmd.tsMs,
            [](unsigned long long ts, const WhizMoveCmd& c) { return ts < c.tsMs; });
        m_moveQueue.insert(it, cmd);
    }
    if (static_cast<int>(m_moveQueue.size()) > m_perfQueuePeak) m_perfQueuePeak = static_cast<int>(m_moveQueue.size());
    m_stats.moveCmdCount.fetch_add(1, std::memory_order_relaxed);
    m_moveCv.notify_one();
}

bool WhizKidPlugin::popMoveCmd(WhizMoveCmd& cmd) {
    std::unique_lock<std::mutex> lk(m_moveMutex);
    for (;;) {
        // 队列空时仅短暂等待，避免每条移动指令平白多等 10ms（跟枪延迟）。
        m_moveCv.wait_for(lk, std::chrono::milliseconds(1), [&] {
            return !m_threadsRunning.load() || !m_moveQueue.empty();
            });
        if (!m_threadsRunning.load()) return false;
        if (m_moveQueue.empty()) return false;

        const unsigned long long nowMs = static_cast<unsigned long long>(GetTickCount64());
        const unsigned long long dueMs = m_moveQueue.front().tsMs;
        if (dueMs <= nowMs) {
            cmd = m_moveQueue.front();
            m_moveQueue.pop_front();
            return true;
        }

        // 头部尚未到期：等待到期或有更早任务插入/停止信号
        const unsigned long long waitMs = std::min<unsigned long long>(dueMs - nowMs, 10ULL);
        m_moveCv.wait_for(lk, std::chrono::milliseconds(waitMs), [&] {
            return !m_threadsRunning.load();
            });
        if (!m_threadsRunning.load()) return false;
        // 继续循环重新判断
    }
}

void WhizKidPlugin::controlThreadMain() {
    while (m_threadsRunning.load()) {
        if (!canRunCoreFeatures()) {
            {
                std::lock_guard<std::mutex> lk(m_moveMutex);
                m_moveQueue.clear();
            }
            applyAxisMask(false, false);
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }

        WhizConfig cfg;
        {
            std::lock_guard<std::mutex> lk(m_cfgMutex);
            cfg = m_cfg;
        }

        WhizMoveCmd cmd{};
        if (!popMoveCmd(cmd)) continue;

        // MAKCU 等串口设备在高频 km.move 下容易产生固件侧排队，
        // 长时间运行后表现为“移动一顿一顿/越来越慢”。
        // 这里做一次轻量合并：在同一发送周期内，把已到期的连续移动指令累加为一条发送。
        int sumDx = cmd.dx;
        int sumDy = cmd.dy;
        unsigned long long lastTs = cmd.tsMs;
        for (int i = 0; i < 32; ++i) { // 上限：避免一次合并卡太久
            WhizMoveCmd next{};
            {
                std::lock_guard<std::mutex> lk(m_moveMutex);
                if (m_moveQueue.empty()) break;
                const unsigned long long nowMs = static_cast<unsigned long long>(GetTickCount64());
                if (m_moveQueue.front().tsMs > nowMs) break;
                next = m_moveQueue.front();
                m_moveQueue.pop_front();
            }
            sumDx += next.dx;
            sumDy += next.dy;
            lastTs = next.tsMs;
        }

        cmd.dx = sumDx;
        cmd.dy = sumDy;
        cmd.tsMs = lastTs;

        const auto sendStart = std::chrono::steady_clock::now();
        const bool sendOk = deviceMove(cmd.dx, cmd.dy);
        const auto sendUs = std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now() - sendStart).count();
        m_perfDeviceMoveTotalUs += sendUs;
        m_perfDeviceMoveSamples++;
        if (sendUs > 2000) m_perfDeviceMoveSlowCount++;

        if (sendOk) {
            m_stats.sentCmdCount.fetch_add(1, std::memory_order_relaxed);
            m_sendOkCount.fetch_add(1, std::memory_order_relaxed);
        } else {
            m_stats.errorCount.fetch_add(1, std::memory_order_relaxed);
            m_sendFailCount.fetch_add(1, std::memory_order_relaxed);
        }
    }
}

void WhizKidPlugin::macroThreadMain() {
    constexpr int kAutoFlashIntervalMs = 10;
    auto lastPulseAt = std::chrono::steady_clock::time_point{};
    while (m_threadsRunning.load()) {
        if (!canRunCoreFeatures()) {
            m_autoFlashWanted.store(false, std::memory_order_relaxed);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            continue;
        }

        const bool wanted = m_autoFlashWanted.load(std::memory_order_relaxed);
        const int vk = std::clamp(m_autoFlashVk.load(std::memory_order_relaxed), 1, 255);
        if (wanted) {
            const auto now = std::chrono::steady_clock::now();
            const bool intervalOk = (lastPulseAt.time_since_epoch().count() == 0) ||
                (std::chrono::duration_cast<std::chrono::milliseconds>(now - lastPulseAt).count() >= kAutoFlashIntervalMs);
            if (intervalOk) {
                bool okDown = false;
                const bool mouseVk = (vk == VK_LBUTTON || vk == VK_RBUTTON || vk == VK_MBUTTON || vk == VK_XBUTTON1 || vk == VK_XBUTTON2);
                if (mouseVk) okDown = deviceMouseButtonVk(vk, true);
                if (!okDown) okDown = deviceKeyboardVk(vk, true);
                bool okUp = false;
                if (mouseVk) okUp = deviceMouseButtonVk(vk, false);
                if (!okUp) okUp = deviceKeyboardVk(vk, false);
                (void)okDown;
                (void)okUp;
                lastPulseAt = now;
                m_macroFlashDownTime = now;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

void WhizKidPlugin::heartbeatThreadMain() {
    auto heartbeatJitterMs = [](int minMs, int maxMs) -> int {
        static thread_local std::mt19937 rng{
            static_cast<unsigned int>(GetTickCount64() & 0xFFFFFFFFULL)
        };
        std::uniform_int_distribution<int> dist(minMs, maxMs);
        return dist(rng);
    };
    auto isRateLimitedReason = [](const std::string& reason) -> bool {
        return reason.find("429") != std::string::npos ||
               reason.find("TOO_MANY_REQUESTS") != std::string::npos ||
               reason.find("too many requests") != std::string::npos ||
               reason.find("频繁") != std::string::npos;
    };

    constexpr int kBaseHeartbeatMs = 25000;      // 正常态：约 25-32 秒一次
    constexpr int kBaseJitterMinMs = 0;
    constexpr int kBaseJitterMaxMs = 7000;
    constexpr int kInitialRetryMs = 5000;        // 失败首次重试
    constexpr int kBackoffCapMs = 300000;        // 上限 5 分钟
    constexpr int kRateLimitFloorMs = 60000;     // 429 最少等待 60 秒

    int softFailCount = 0;
    auto now = std::chrono::steady_clock::now();
    auto nextLicenseHeartbeatAt = now + std::chrono::milliseconds(heartbeatJitterMs(2000, 4000));

    while (m_threadsRunning.load()) {
        now = std::chrono::steady_clock::now();

        if (m_isConnected) {
            if (!deviceHeartbeat()) {
                m_stats.errorCount.fetch_add(1, std::memory_order_relaxed);
            } else {
                m_stats.heartbeatCount.fetch_add(1, std::memory_order_relaxed);
            }
        }

        // 会员心跳回收：仅在明确失效（封禁/过期/无效）时立即回收。
        // 网络抖动采用容错计数，避免短时异常把用户踢回会员页。
        if (isLicenseAuthorized() && now >= nextLicenseHeartbeatAt) {
            std::string reason;
            if (!heartbeatLicense(&reason)) {
                bool definitiveInvalid =
                    (reason.find("封禁") != std::string::npos) ||
                    (reason.find("过期") != std::string::npos) ||
                    (reason.find("invalid") != std::string::npos) ||
                    (reason.find("INVALID") != std::string::npos) ||
                    (reason.find("not found") != std::string::npos);

                if (definitiveInvalid) {
                    forceLicenseLock(reason.c_str());
                    softFailCount = 0;
                    nextLicenseHeartbeatAt = std::chrono::steady_clock::now() +
                        std::chrono::milliseconds(kBaseHeartbeatMs + heartbeatJitterMs(kBaseJitterMinMs, kBaseJitterMaxMs));
                } else {
                    m_licenseHeartbeatFailCount++;
                    softFailCount = std::min(softFailCount + 1, 8);

                    int backoffMs = kInitialRetryMs * (1 << std::min(softFailCount - 1, 6));
                    backoffMs = std::min(backoffMs, kBackoffCapMs);
                    backoffMs += heartbeatJitterMs(0, 3000);
                    if (isRateLimitedReason(reason)) {
                        backoffMs = std::max(backoffMs, kRateLimitFloorMs + heartbeatJitterMs(0, 5000));
                    }
                    nextLicenseHeartbeatAt = std::chrono::steady_clock::now() + std::chrono::milliseconds(backoffMs);
                }
                m_stats.errorCount.fetch_add(1, std::memory_order_relaxed);
            } else {
                m_licenseHeartbeatFailCount = 0;
                softFailCount = 0;
                nextLicenseHeartbeatAt = std::chrono::steady_clock::now() +
                    std::chrono::milliseconds(kBaseHeartbeatMs + heartbeatJitterMs(kBaseJitterMinMs, kBaseJitterMaxMs));
            }
        } else if (!isLicenseAuthorized()) {
            softFailCount = 0;
            m_licenseHeartbeatFailCount = 0;
            nextLicenseHeartbeatAt = now + std::chrono::milliseconds(heartbeatJitterMs(2000, 4000));
        }

        for (int i = 0; i < 10 && m_threadsRunning.load(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }
}

void WhizKidPlugin::serialRxThreadMain() {
    while (m_threadsRunning.load()) {
        WhizConfig cfg;
        {
            std::lock_guard<std::mutex> lk(m_cfgMutex);
            cfg = m_cfg;
        }
        if (cfg.deviceType == WhizDeviceType::MAKCU) {
            // 键位由 WhizKid.VtxMakcu 监听线程更新；本线程不轮询 MakcuMouseState。
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            continue;
        }

        if (cfg.deviceType == WhizDeviceType::DhzBox) {
            m_leftState.store(g_plbDhz.isdown_left() ? 1 : 0, std::memory_order_relaxed);
            m_rightState.store(g_plbDhz.isdown_right() ? 1 : 0, std::memory_order_relaxed);
            m_middleState.store(g_plbDhz.isdown_middle() ? 1 : 0, std::memory_order_relaxed);
            m_side1State.store(g_plbDhz.isdown_side1() ? 1 : 0, std::memory_order_relaxed);
            m_side2State.store(g_plbDhz.isdown_side2() ? 1 : 0, std::memory_order_relaxed);
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }

        // Net / SendInput：无串口式轮询；物理键在 monitorMouse* 内直接查询（Net 由库接口查询）。
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
}

int WhizKidPlugin::monitorMouseLeft() const {
    WhizConfig cfg;
    {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        cfg = m_cfg;
    }
    // 未连接时不读键（SendInput 亦同），避免设备页「按键状态」在未点连接时随本机鼠标闪烁。
    if (!m_isConnected) return 0;
    int v = 0;
    if (cfg.deviceType == WhizDeviceType::MAKCU) {
        const unsigned m = static_cast<unsigned>(whizVtxMakcuButtonMask());
        v = (m & 0x01) ? 1 : 0;
    }
    else if (cfg.deviceType == WhizDeviceType::SendInput) v = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) ? 1 : 0;
    // Net：库可返回 -1（未就绪）；全项目用 monitorMouse*()!=0 作「按下」，与非零即真约定一致。
    else if (cfg.deviceType == WhizDeviceType::Net) v = kmNet_monitor_mouse_left();
    else if (cfg.deviceType == WhizDeviceType::DhzBox) v = m_leftState.load(std::memory_order_relaxed);

    return v;
}

int WhizKidPlugin::monitorMouseRight() const {
    WhizConfig cfg;
    {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        cfg = m_cfg;
    }
    if (!m_isConnected) return 0;
    int v = 0;
    if (cfg.deviceType == WhizDeviceType::MAKCU) {
        const unsigned m = static_cast<unsigned>(whizVtxMakcuButtonMask());
        v = (m & 0x02) ? 1 : 0;
    }
    else if (cfg.deviceType == WhizDeviceType::SendInput) v = (GetAsyncKeyState(VK_RBUTTON) & 0x8000) ? 1 : 0;
    else if (cfg.deviceType == WhizDeviceType::Net) v = kmNet_monitor_mouse_right();
    else if (cfg.deviceType == WhizDeviceType::DhzBox) v = m_rightState.load(std::memory_order_relaxed);

    return v;
}

int WhizKidPlugin::monitorMouseMiddle() const {
    WhizConfig cfg;
    {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        cfg = m_cfg;
    }
    if (!m_isConnected) return 0;
    int v = 0;
    if (cfg.deviceType == WhizDeviceType::MAKCU) {
        const unsigned m = static_cast<unsigned>(whizVtxMakcuButtonMask());
        v = (m & 0x04) ? 1 : 0;
    }
    else if (cfg.deviceType == WhizDeviceType::SendInput) v = (GetAsyncKeyState(VK_MBUTTON) & 0x8000) ? 1 : 0;
    else if (cfg.deviceType == WhizDeviceType::Net) v = kmNet_monitor_mouse_middle();
    else if (cfg.deviceType == WhizDeviceType::DhzBox) v = m_middleState.load(std::memory_order_relaxed);

    return v;
}

int WhizKidPlugin::monitorMouseSide1() const {
    WhizConfig cfg;
    {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        cfg = m_cfg;
    }
    if (!m_isConnected) return 0;
    int v = 0;
    if (cfg.deviceType == WhizDeviceType::MAKCU) {
        const unsigned m = static_cast<unsigned>(whizVtxMakcuButtonMask());
        v = (m & 0x08) ? 1 : 0;
    }
    else if (cfg.deviceType == WhizDeviceType::SendInput) v = (GetAsyncKeyState(VK_XBUTTON1) & 0x8000) ? 1 : 0;
    else if (cfg.deviceType == WhizDeviceType::Net) v = kmNet_monitor_mouse_side1();
    else if (cfg.deviceType == WhizDeviceType::DhzBox) v = m_side1State.load(std::memory_order_relaxed);

    return v;
}

int WhizKidPlugin::monitorMouseSide2() const {
    WhizConfig cfg;
    {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        cfg = m_cfg;
    }
    if (!m_isConnected) return 0;
    int v = 0;
    if (cfg.deviceType == WhizDeviceType::MAKCU) {
        const unsigned m = static_cast<unsigned>(whizVtxMakcuButtonMask());
        v = (m & 0x10) ? 1 : 0;
    }
    else if (cfg.deviceType == WhizDeviceType::SendInput) v = (GetAsyncKeyState(VK_XBUTTON2) & 0x8000) ? 1 : 0;
    else if (cfg.deviceType == WhizDeviceType::Net) v = kmNet_monitor_mouse_side2();
    else if (cfg.deviceType == WhizDeviceType::DhzBox) v = m_side2State.load(std::memory_order_relaxed);

    return v;
}

