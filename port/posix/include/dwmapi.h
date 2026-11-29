/* <dwmapi.h> for the POSIX host: hal/pace_lock.cpp asks the Windows compositor
   for the display's refresh timing when it can load dwmapi.dll. It cannot here,
   so the pacer uses its own clock. */
#ifndef SM64DS_POSIX_DWMAPI_H
#define SM64DS_POSIX_DWMAPI_H
#include <windows.h>
typedef struct _UNSIGNED_RATIO { UINT32 uiNumerator, uiDenominator; } UNSIGNED_RATIO;
typedef ULONGLONG QPC_TIME;
typedef struct _DWM_TIMING_INFO {
    UINT32 cbSize;
    UNSIGNED_RATIO rateRefresh;
    QPC_TIME qpcRefreshPeriod;
    UNSIGNED_RATIO rateCompose;
    QPC_TIME qpcVBlank;
    ULONGLONG cRefresh;
    UINT cDXRefresh;
    QPC_TIME qpcCompose;
    ULONGLONG cFrame;
} DWM_TIMING_INFO;
#endif
