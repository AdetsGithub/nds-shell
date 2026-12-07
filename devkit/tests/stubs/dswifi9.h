#ifndef DDEV_WIFI_STUB
#define DDEV_WIFI_STUB
#include <stdint.h>
uint32_t Wifi_GetIP(void);
void Wifi_AutoConnect(void);
int Wifi_AssocStatus(void);
uint32_t Wifi_Random(void);
#endif
