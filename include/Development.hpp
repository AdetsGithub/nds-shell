#pragma once
#ifdef NDSH_DEV_AGENT
	#include "ddev_nds.h"
void DevelopmentInit();
int DevelopmentKeyboard();
class CliPrompt;
void DevelopmentPrompt(CliPrompt *prompt);
struct DevelopmentCommandGuard
{
	DevelopmentCommandGuard();
	~DevelopmentCommandGuard();
};
void DevelopmentTick();
void DevelopmentInput(unsigned &held, unsigned &pressed, unsigned &x, unsigned &y);
#else
inline void DevelopmentTick()
{
}
#endif
