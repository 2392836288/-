#include "api_keyboard.h"

bool API_keydown(int vk)
{
	INPUT Input = { 0 };
	Input.type = INPUT_KEYBOARD;
	Input.ki.wVk = (WORD)(vk & 0xFFFF);
	return SendInput(1, &Input, sizeof(INPUT)) == 1;
}

bool API_keyup(int vk)
{
	INPUT Input = { 0 };
	Input.type = INPUT_KEYBOARD;
	Input.ki.wVk = (WORD)(vk & 0xFFFF);
	Input.ki.dwFlags = KEYEVENTF_KEYUP;
	return SendInput(1, &Input, sizeof(INPUT)) == 1;
}
