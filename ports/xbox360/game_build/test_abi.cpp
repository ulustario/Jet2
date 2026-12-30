#include "xtl_abi.hpp"
struct TestUnknown final : IUnknown {
    ULONG references=1;
    HRESULT QueryInterface(const IID& id, void** object) override {
        if (!object) return E_INVALIDARG;
        *object=nullptr;
        if (!IsEqualGUID(id,IID_IUnknown)) return E_NOINTERFACE;
        *object=static_cast<IUnknown*>(this); AddRef();
        return S_OK;
    }
    ULONG AddRef() override { return ++references; }
    ULONG Release() override { return --references; }
};
int test_abi() {
    LARGE_INTEGER i{};
    volatile std::uint64_t pattern=0x8123456789abcdefULL;
    i.QuadPart=static_cast<LONGLONG>(pattern);
    if (i.LowPart!=0x89abcdef || i.u.HighPart>=0 || static_cast<DWORD>(i.u.HighPart)!=0x81234567) return 1;
    i.u.HighPart=-2; i.u.LowPart=3;
    if (i.QuadPart!=-8589934589LL) return 2;
    ULARGE_INTEGER u{};
    u.QuadPart=pattern;
    if (u.u.HighPart!=0x81234567 || u.u.LowPart!=0x89abcdef) return 3;
    u.u.HighPart=0x12345678; u.u.LowPart=0xdeadbeef;
    if (u.QuadPart!=0x12345678deadbeefULL) return 4;
    if (IsEqualGUID(IID_IUnknown,GUID_NULL) || !IsEqualGUID(IID_IUnknown,IID{0,0,0,{0xc0,0,0,0,0,0,0,0x46}})) return 5;
    TestUnknown impl;
    IUnknown* iface=&impl;
    void* out=nullptr;
    if (iface->QueryInterface(IID_IUnknown,&out)!=S_OK || out!=iface || impl.references!=2) return 6;
    if (iface->QueryInterface(GUID_NULL,&out)!=E_NOINTERFACE || out!=nullptr || iface->Release()!=1) return 7;
    return 0;
}
