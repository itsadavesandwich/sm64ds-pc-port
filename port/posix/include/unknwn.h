/* COM's IUnknown, for the POSIX host's stand-in SDK headers. No COM object is
   ever created on this host (every factory is reached through GetProcAddress,
   which answers NULL here); these declarations only let the code compile. */
#ifndef SM64DS_POSIX_UNKNWN_H
#define SM64DS_POSIX_UNKNWN_H
#include <windows.h>
#ifdef __cplusplus
struct __declspec(uuid("00000000-0000-0000-C000-000000000046")) IUnknown {
    virtual HRESULT QueryInterface(REFIID, void **) = 0;
    virtual ULONG AddRef() = 0;
    virtual ULONG Release() = 0;
};
typedef IUnknown *LPUNKNOWN;
#endif
#endif
