// DllExports.cpp
//
// The two entry points a classic single-format 7-Zip plugin DLL must
// export. See sdk/Abi.h for how 7-Zip's loader decides to call these
// (verified against CPP/7zip/UI/Common/LoadCodecs.cpp).

#include "ArchiveHandler.h"

#include <new>

namespace {

// A 1-byte-length-prefixed run of signature strings, as decoded by
// 7-Zip's LoadCodecs.cpp::ParseSignatures(). Every RPA header variant this
// handler understands is listed, so 7-Zip can recognize any of them by
// content even if a file lacks the ".rpa" extension.
constexpr char kMultiSignature[] =
    "\x07RPA-3.0"
    "\x07RPA-3.2"
    "\x07RPA-4.0"
    "\x07RPA-2.0"
    "\x07ALT-1.0";

} // namespace

extern "C" HRESULT WINAPI GetHandlerProperty(PROPID propID, PROPVARIANT *value) {
    if (!value)
        return E_INVALIDARG;
    value->vt = VT_EMPTY;

    switch (propID) {
        case NArchive::NHandlerPropID::kName: {
            BSTR bstr = SysAllocString(L"Rpa7z");
            if (!bstr)
                return E_OUTOFMEMORY;
            value->vt = VT_BSTR;
            value->bstrVal = bstr;
            break;
        }
        case NArchive::NHandlerPropID::kClassID: {
            BSTR bstr = SysAllocStringByteLen(reinterpret_cast<const char *>(&CLSID_Rpa7zHandler), sizeof(GUID));
            if (!bstr)
                return E_OUTOFMEMORY;
            value->vt = VT_BSTR;
            value->bstrVal = bstr;
            break;
        }
        case NArchive::NHandlerPropID::kExtension: {
            BSTR bstr = SysAllocString(L"rpa");
            if (!bstr)
                return E_OUTOFMEMORY;
            value->vt = VT_BSTR;
            value->bstrVal = bstr;
            break;
        }
        case NArchive::NHandlerPropID::kUpdate:
            value->vt = VT_BOOL;
            value->boolVal = VARIANT_FALSE; // extract-only: no archive creation/update support
            break;
        case NArchive::NHandlerPropID::kFlags:
            value->vt = VT_UI4;
            value->ulVal = 0;
            break;
        case NArchive::NHandlerPropID::kSignatureOffset:
            value->vt = VT_UI4;
            value->ulVal = 0; // every supported header starts at the beginning of the file
            break;
        case NArchive::NHandlerPropID::kMultiSignature: {
            BSTR bstr = SysAllocStringByteLen(kMultiSignature, sizeof(kMultiSignature) - 1);
            if (!bstr)
                return E_OUTOFMEMORY;
            value->vt = VT_BSTR;
            value->bstrVal = bstr;
            break;
        }
        default:
            break; // leave VT_EMPTY -- property not defined for this handler
    }
    return S_OK;
}

extern "C" HRESULT WINAPI CreateObject(const GUID *clsID, const GUID *iid, void **outObject) {
    if (!clsID || !iid || !outObject)
        return E_INVALIDARG;
    *outObject = nullptr;

    if (!IsEqualGUID(*clsID, CLSID_Rpa7zHandler))
        return CLASS_E_CLASSNOTAVAILABLE;
    if (!IsEqualGUID(*iid, IID_IInArchive))
        return E_NOINTERFACE;

    try {
        // Starts with refcount 1 (see ComUnknownBase); the caller now owns
        // that one reference, matching CreateObject's documented contract.
        *outObject = static_cast<IInArchive *>(new ArchiveHandler());
        return S_OK;
    } catch (const std::bad_alloc &) {
        return E_OUTOFMEMORY;
    } catch (...) {
        return E_FAIL;
    }
}
