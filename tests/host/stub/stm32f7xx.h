/* host stand-ins for the Cortex-M7 DSP instructions the FX code uses */
#pragma once
#include <stdint.h>

static inline int32_t __SSAT(int32_t v, uint32_t bits)
{
	const int32_t hi = (int32_t)((1u << (bits - 1)) - 1), lo = -hi - 1;
	return v > hi ? hi : (v < lo ? lo : v);
}
static inline int32_t lane16(int32_t v) { return v > 32767 ? 32767 : (v < -32768 ? -32768 : v); }
/* two 16-bit halves, each added with saturation */
static inline uint32_t __QADD16(uint32_t a, uint32_t b)
{
	const int32_t lo = lane16((int16_t)(a & 0xFFFF) + (int16_t)(b & 0xFFFF));
	const int32_t hi = lane16((int16_t)(a >> 16) + (int16_t)(b >> 16));
	return ((uint32_t)hi << 16) | ((uint32_t)lo & 0xFFFF);
}
static inline uint32_t __PKHBT(uint32_t a, uint32_t b, uint32_t shift)
{
	return (a & 0xFFFF) | ((b << shift) & 0xFFFF0000u);
}
/* interrupts: nothing to hold off on a PC */
static inline uint32_t __get_PRIMASK(void) { return 0; }
static inline void __set_PRIMASK(uint32_t m) { (void)m; }
static inline void __disable_irq(void) {}
