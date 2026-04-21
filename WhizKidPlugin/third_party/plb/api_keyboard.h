#pragma once
#include <Windows.h>

/// 与 api_mouse.h / api_mouse.cpp 同风格的 SendInput 键盘输出（按同文件惯例补齐）。
/// 返回值：SendInput 是否成功注入 1 个事件（与旧 WhizKid 行为一致）。
bool API_keydown(int vk);
bool API_keyup(int vk);
