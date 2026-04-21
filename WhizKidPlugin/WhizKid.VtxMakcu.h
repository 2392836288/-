#pragma once

#include <cstdint>

/// VTX 同款 MAKCU：`km.buttons(1)` 后台解析掩码；串口写与读互斥，读侧优先 try_lock 避免拖慢跟枪 km.move。
/// 底层串口为 `WhizMakcuDevice`（握手与 CRLF 文本）。
void whizVtxMakcuStartListener();
void whizVtxMakcuStopListener();
void whizVtxMakcuWriteLocked(const char* asciiNullTerminated);
std::uint8_t whizVtxMakcuButtonMask();

void whizVtxMakcuMakcuKeyDownLocked(const char* keyNameNullTerminated);
void whizVtxMakcuMakcuKeyUpLocked(const char* keyNameNullTerminated);
