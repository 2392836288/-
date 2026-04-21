#include "WhizKid.VtxMakcu.h"

#include "WhizKid.MakcuDevice.h"

#include <atomic>
#include <chrono>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>

namespace {

std::mutex g_serialMutex;
std::atomic<bool> g_listenRun{false};
std::atomic<std::uint8_t> g_buttonMask{0};
std::thread g_listenThread;

static void parseKmAsciiBuffer(std::string& dataBuffer)
{
    constexpr const char kPrefix[] = "km.";
    constexpr size_t kPrefixLen = 3;
    while (true) {
        const size_t pos = dataBuffer.find(kPrefix);
        if (pos == std::string::npos)
            break;
        const size_t start = pos + kPrefixLen;
        if (start >= dataBuffer.size())
            break;
        const unsigned char c = static_cast<unsigned char>(dataBuffer[start]);
        if (c >= 'a' && c <= 'z') {
            const size_t end = dataBuffer.find(">>>", start);
            if (end != std::string::npos)
                dataBuffer.erase(0, end + 3);
            else
                break;
            continue;
        }
        g_buttonMask.store(static_cast<std::uint8_t>(c), std::memory_order_relaxed);
        const size_t endPos = dataBuffer.find(">>>", start);
        if (endPos != std::string::npos)
            dataBuffer.erase(0, endPos + 3);
        else
            dataBuffer.erase(0, start + 1);
    }
    if (dataBuffer.size() > 512 && dataBuffer.find(kPrefix) == std::string::npos)
        dataBuffer.clear();
}

void listenThreadMain()
{
    std::string dataBuffer;

    while (g_listenRun.load(std::memory_order_acquire)) {
        char raw[256];
        int n = 0;
        {
            // 跟枪高频写串口时，读侧 try_lock 让出锁，避免 km.move 长时间排队。
            std::unique_lock<std::mutex> lk(g_serialMutex, std::try_to_lock);
            if (lk.owns_lock()) {
                WhizMakcuDevice& D = whizMakcuDevice();
                if (D.isOpen())
                    // 读侧必须“快进快出”，否则会把写侧 km.move/按键卡在同一把锁上，表现为“移动慢/按键无效”。
                    n = D.readPoll(raw, static_cast<int>(sizeof raw));
            }
        }
        if (n > 0)
            dataBuffer.append(raw, static_cast<size_t>(n));
        if (!dataBuffer.empty())
            parseKmAsciiBuffer(dataBuffer);
        // 稍降频，减轻与写侧争锁；按键掩码刷新仍足够及时。
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
}

} // namespace

void whizVtxMakcuWriteLocked(const char* asciiNullTerminated)
{
    if (!asciiNullTerminated)
        return;
    std::lock_guard<std::mutex> lk(g_serialMutex);
    WhizMakcuDevice& D = whizMakcuDevice();
    if (!D.isOpen())
        return;
    (void)D.writeKmLine(asciiNullTerminated);
}

std::uint8_t whizVtxMakcuButtonMask()
{
    return g_buttonMask.load(std::memory_order_relaxed);
}

void whizVtxMakcuMakcuKeyDownLocked(const char* keyNameNullTerminated)
{
    if (!keyNameNullTerminated)
        return;
    std::lock_guard<std::mutex> lk(g_serialMutex);
    if (!whizMakcuDevice().isOpen())
        return;
    whizMakcuDevice().sendKeyDown(keyNameNullTerminated);
}

void whizVtxMakcuMakcuKeyUpLocked(const char* keyNameNullTerminated)
{
    if (!keyNameNullTerminated)
        return;
    std::lock_guard<std::mutex> lk(g_serialMutex);
    if (!whizMakcuDevice().isOpen())
        return;
    whizMakcuDevice().sendKeyUp(keyNameNullTerminated);
}

void whizVtxMakcuStopListener()
{
    if (g_listenThread.joinable()) {
        whizVtxMakcuWriteLocked("km.buttons(0)\n");
        g_listenRun.store(false, std::memory_order_release);
        g_listenThread.join();
    } else {
        g_listenRun.store(false, std::memory_order_release);
    }
    g_buttonMask.store(0, std::memory_order_relaxed);
}

void whizVtxMakcuStartListener()
{
    whizVtxMakcuStopListener();
    g_listenRun.store(true, std::memory_order_release);
    g_listenThread = std::thread(listenThreadMain);
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    whizVtxMakcuWriteLocked("km.buttons(1)\n");
}
