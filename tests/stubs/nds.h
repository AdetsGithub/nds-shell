#pragma once
#include <cstdint>
using u8 = std::uint8_t;
using u32 = std::uint32_t;
inline void systemShutDown()
{
}
inline bool isDSiMode()
{
	return true;
}

constexpr unsigned KEY_B = 2;
inline void scanKeys()
{
}
inline unsigned keysDown()
{
	return 0;
}
inline void swiWaitForVBlank()
{
}
inline bool pmMainLoop()
{
	return true;
}
