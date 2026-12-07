#pragma once
#include <cstdint>
#ifdef __BLOCKSDS__
	#include <nds.h>
#else
	#include <chrono>
#endif

inline uint32_t MonotonicMilliseconds()
{
#ifdef __BLOCKSDS__
	return systemCounterGetTicks() * 1000 / (BUS_CLOCK / 64);
#else
	return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
		.count();
#endif
}
