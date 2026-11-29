/* <dinput.h> for the POSIX host: the DirectInput 8 surface hal/pad_backend.cpp
   uses. DirectInput8Create is reached through GetProcAddress, which answers
   NULL here, so this backend never runs; gamepads come from SDL3 instead. */
#ifndef SM64DS_POSIX_DINPUT_H
#define SM64DS_POSIX_DINPUT_H
#include <unknwn.h>

#define DI_OK S_OK
#define DIERR_INPUTLOST ((HRESULT)0x8007001EL)
#define DIERR_NOTACQUIRED ((HRESULT)0x8007000CL)
#define DIENUM_STOP 0
#define DIENUM_CONTINUE 1
#define DI8DEVCLASS_GAMECTRL 4
#define DIEDFL_ATTACHEDONLY 0x1u
#define DISCL_EXCLUSIVE 0x1u
#define DISCL_NONEXCLUSIVE 0x2u
#define DISCL_FOREGROUND 0x4u
#define DISCL_BACKGROUND 0x8u
#define DIDF_ABSAXIS 0x1u
#define DIDFT_AXIS 0x3u
#define DIDFT_BUTTON 0xCu
#define DIDFT_POV 0x10u
#define DIDFT_ANYINSTANCE 0x00FFFF00u
#define DIDOI_ASPECTPOSITION 0x100u
#define DIPH_DEVICE 0u
#define DIPH_BYOFFSET 1u
#define DIPROP_RANGE (*(const GUID *)(uintptr_t)4)
#define DIPROP_GUIDANDPATH (*(const GUID *)(uintptr_t)12)

static const GUID GUID_XAxis = {0}, GUID_YAxis = {0}, GUID_ZAxis = {0}, GUID_RxAxis = {0},
                  GUID_RyAxis = {0}, GUID_RzAxis = {0}, GUID_Slider = {0}, GUID_POV = {0},
                  IID_IDirectInput8A = {0};

typedef struct DIJOYSTATE2 {
    LONG lX, lY, lZ, lRx, lRy, lRz, rglSlider[2];
    DWORD rgdwPOV[4];
    BYTE rgbButtons[128];
    LONG lVX, lVY, lVZ, lVRx, lVRy, lVRz, rglVSlider[2];
    LONG lAX, lAY, lAZ, lARx, lARy, lARz, rglASlider[2];
    LONG lFX, lFY, lFZ, lFRx, lFRy, lFRz, rglFSlider[2];
} DIJOYSTATE2;
typedef struct _DIOBJECTDATAFORMAT {
    const GUID *pguid;
    DWORD dwOfs, dwType, dwFlags;
} DIOBJECTDATAFORMAT;
typedef struct _DIDATAFORMAT {
    DWORD dwSize, dwObjSize, dwFlags, dwDataSize, dwNumObjs;
    DIOBJECTDATAFORMAT *rgodf;
} DIDATAFORMAT;
typedef struct DIPROPHEADER { DWORD dwSize, dwHeaderSize, dwObj, dwHow; } DIPROPHEADER;
typedef struct DIPROPRANGE { DIPROPHEADER diph; LONG lMin, lMax; } DIPROPRANGE;
typedef struct DIPROPGUIDANDPATH { DIPROPHEADER diph; GUID guidClass; WCHAR wszPath[MAX_PATH]; } DIPROPGUIDANDPATH;
typedef struct DIDEVICEINSTANCEA {
    DWORD dwSize;
    GUID guidInstance, guidProduct;
    DWORD dwDevType;
    CHAR tszInstanceName[MAX_PATH], tszProductName[MAX_PATH];
    GUID guidFFDriver;
    WORD wUsagePage, wUsage;
} DIDEVICEINSTANCEA;
typedef struct DIDEVICEOBJECTINSTANCEA {
    DWORD dwSize;
    GUID guidType;
    DWORD dwOfs, dwType, dwFlags;
    CHAR tszName[MAX_PATH];
} DIDEVICEOBJECTINSTANCEA;
typedef BOOL(CALLBACK *LPDIENUMDEVICESCALLBACKA)(const DIDEVICEINSTANCEA *, LPVOID);
typedef BOOL(CALLBACK *LPDIENUMDEVICEOBJECTSCALLBACKA)(const DIDEVICEOBJECTINSTANCEA *, LPVOID);

#ifdef __cplusplus
struct IDirectInputDevice8A : IUnknown {
    virtual HRESULT EnumObjects(LPDIENUMDEVICEOBJECTSCALLBACKA, LPVOID, DWORD) = 0;
    virtual HRESULT GetProperty(REFGUID, DIPROPHEADER *) = 0;
    virtual HRESULT SetProperty(REFGUID, const DIPROPHEADER *) = 0;
    virtual HRESULT Acquire() = 0;
    virtual HRESULT Unacquire() = 0;
    virtual HRESULT GetDeviceState(DWORD, LPVOID) = 0;
    virtual HRESULT SetDataFormat(const DIDATAFORMAT *) = 0;
    virtual HRESULT SetCooperativeLevel(HWND, DWORD) = 0;
    virtual HRESULT Poll() = 0;
};
struct IDirectInput8A : IUnknown {
    virtual HRESULT CreateDevice(REFGUID, IDirectInputDevice8A **, IUnknown *) = 0;
    virtual HRESULT EnumDevices(DWORD, LPDIENUMDEVICESCALLBACKA, LPVOID, DWORD) = 0;
};
typedef IDirectInput8A *LPDIRECTINPUT8A;
typedef IDirectInputDevice8A *LPDIRECTINPUTDEVICE8A;
#endif
#endif
