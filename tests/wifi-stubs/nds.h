#pragma once
#include <cstdint>
using u8 = std::uint8_t;
using u32 = std::uint32_t;
using s16 = std::int16_t;
constexpr int IRQ_VBLANK = 1;
constexpr int KEY_START = 1;
void cothread_yield_irq(int);
void scanKeys();
unsigned keysDown();
