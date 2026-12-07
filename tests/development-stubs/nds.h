#pragma once
#include <cstdint>
using u32 = std::uint32_t;
constexpr unsigned KEY_A = 1, KEY_B = 2, KEY_SELECT = 4, KEY_START = 8, KEY_RIGHT = 16, KEY_LEFT = 32;
constexpr unsigned KEY_UP = 64, KEY_DOWN = 128, KEY_R = 256, KEY_L = 512, KEY_TOUCH = 4096;
inline unsigned REG_KEYINPUT = 0xffff;
inline int keyboardGetKey(unsigned, unsigned)
{
	return 'x';
}

inline void swiWaitForVBlank()
{
}
