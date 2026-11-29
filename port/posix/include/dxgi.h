/* <dxgi.h> for the POSIX host: hal/perf_log.cpp names the graphics adapter
   through DXGI when it can load it. It cannot here (GetProcAddress answers
   NULL), so the log reports no adapter name. */
#ifndef SM64DS_POSIX_DXGI_H
#define SM64DS_POSIX_DXGI_H
#include <unknwn.h>
typedef struct DXGI_ADAPTER_DESC1 {
    WCHAR Description[128];
    UINT VendorId, DeviceId, SubSysId, Revision;
    SIZE_T DedicatedVideoMemory, DedicatedSystemMemory, SharedSystemMemory;
    LARGE_INTEGER AdapterLuid;
    UINT Flags;
} DXGI_ADAPTER_DESC1;
static const GUID IID_IDXGIFactory1 = {0}, IID_IDXGIDevice = {0};
#ifdef __cplusplus
struct __declspec(uuid("29038f61-3839-4626-91fd-086879011a05")) IDXGIAdapter1 : IUnknown {
    virtual HRESULT GetDesc1(DXGI_ADAPTER_DESC1 *) = 0;
    virtual HRESULT CheckInterfaceSupport(REFGUID, LARGE_INTEGER *) = 0;
};
struct __declspec(uuid("770aae78-f26f-4dba-a829-253c83d1b387")) IDXGIFactory1 : IUnknown {
    virtual HRESULT EnumAdapters1(UINT, IDXGIAdapter1 **) = 0;
};
struct __declspec(uuid("54ec77fa-1377-44e6-8c32-88fd5f44c84c")) IDXGIDevice : IUnknown {};
#endif
#endif
