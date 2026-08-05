// Abi.h
//
// Minimal, independently-authored declarations of the subset of 7-Zip's
// plugin ABI (interface layouts, GUIDs, property IDs, exported entry point
// signatures) needed to implement a read-only archive format handler.
//
// This is NOT a copy of any 7-Zip SDK source file. It is a clean-room
// reproduction of ABI facts (GUID values, vtable/method order, calling
// convention, well-known property-ID numbering) that are required for
// binary interoperability with 7-Zip's plugin loader and are documented
// as part of that public, stable interface. See THIRD_PARTY_NOTICES.md
// for background on why this file exists instead of vendoring 7-Zip's
// (LGPL-licensed) IArchive.h/PropID.h/etc. directly.
//
// Facts were verified against 7-Zip's own public source (github.com/ip7z/7zip)
// rather than assumed from memory; see comments below for the derivation of
// each GUID.

#ifndef RPA7Z_ABI_H
#define RPA7Z_ABI_H

#include <windows.h>
#include <objbase.h>
#include <objidl.h>
#include <propidl.h>
#include <guiddef.h>
#include <cstdint>

using Byte = uint8_t;
using Int32 = int32_t;
using UInt32 = uint32_t;
using Int64 = int64_t;
using UInt64 = uint64_t;

// ---------------------------------------------------------------------------
// GUIDs
//
// 7-Zip's own plugin interfaces all share the prefix 23170F69-40C1-278A and
// encode an interface "group" and "sub-id" in bytes 6 and 8 of Data4:
//   23170F69-40C1-278A-0000-00{group:02x}00{subId:02x}0000
// Group 3 = streams, group 6 = archive, group 0 = misc/progress.
// (Verified against CPP/7zip/IDecl.h and CPP/7zip/Archive/IArchive.h /
// CPP/7zip/IStream.h / CPP/7zip/IProgress.h in the ip7z/7zip source tree.)
//
// Our own handler CLASS ID is unrelated to that scheme -- it's an opaque
// value 7-Zip round-trips between GetHandlerProperty(kClassID) and
// CreateObject(), so any fresh random GUID works. We use one generated
// specifically for this project.
// ---------------------------------------------------------------------------

DEFINE_GUID(IID_IProgress,
    0x23170F69, 0x40C1, 0x278A, 0x00,0x00,0x00,0x00,0x00,0x05,0x00,0x00); // group 0, sub 0x05

DEFINE_GUID(IID_IArchiveOpenCallback,
    0x23170F69, 0x40C1, 0x278A, 0x00,0x00,0x00,0x06,0x00,0x10,0x00,0x00); // group 6, sub 0x10

DEFINE_GUID(IID_IArchiveExtractCallback,
    0x23170F69, 0x40C1, 0x278A, 0x00,0x00,0x00,0x06,0x00,0x20,0x00,0x00); // group 6, sub 0x20

DEFINE_GUID(IID_ISequentialInStream,
    0x23170F69, 0x40C1, 0x278A, 0x00,0x00,0x00,0x03,0x00,0x01,0x00,0x00); // group 3, sub 0x01

DEFINE_GUID(IID_ISequentialOutStream,
    0x23170F69, 0x40C1, 0x278A, 0x00,0x00,0x00,0x03,0x00,0x02,0x00,0x00); // group 3, sub 0x02

DEFINE_GUID(IID_IInStream,
    0x23170F69, 0x40C1, 0x278A, 0x00,0x00,0x00,0x03,0x00,0x03,0x00,0x00); // group 3, sub 0x03

DEFINE_GUID(IID_IInArchive,
    0x23170F69, 0x40C1, 0x278A, 0x00,0x00,0x00,0x06,0x00,0x60,0x00,0x00); // group 6, sub 0x60

// Rpa7z's own handler CLSID -- opaque, freshly generated for this project.
DEFINE_GUID(CLSID_Rpa7zHandler,
    0x6C579176, 0x195E, 0x49DA, 0x97,0x18,0xBA,0xC2,0x9A,0x07,0x23,0x90);

// ---------------------------------------------------------------------------
// Streams (CPP/7zip/IStream.h equivalent)
// ---------------------------------------------------------------------------

struct ISequentialInStream : public IUnknown
{
    virtual HRESULT STDMETHODCALLTYPE Read(void *data, UInt32 size, UInt32 *processedSize) = 0;
};

struct ISequentialOutStream : public IUnknown
{
    virtual HRESULT STDMETHODCALLTYPE Write(const void *data, UInt32 size, UInt32 *processedSize) = 0;
};

struct IInStream : public ISequentialInStream
{
    virtual HRESULT STDMETHODCALLTYPE Seek(Int64 offset, UInt32 seekOrigin, UInt64 *newPosition) = 0;
};

// ---------------------------------------------------------------------------
// Progress / open / extract callbacks (CPP/7zip/IProgress.h + IArchive.h)
// ---------------------------------------------------------------------------

struct IProgress : public IUnknown
{
    virtual HRESULT STDMETHODCALLTYPE SetTotal(UInt64 total) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetCompleted(const UInt64 *completeValue) = 0;
};

struct IArchiveOpenCallback : public IUnknown
{
    virtual HRESULT STDMETHODCALLTYPE SetTotal(const UInt64 *files, const UInt64 *bytes) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetCompleted(const UInt64 *files, const UInt64 *bytes) = 0;
};

struct IArchiveExtractCallback : public IProgress
{
    virtual HRESULT STDMETHODCALLTYPE GetStream(UInt32 index, ISequentialOutStream **outStream, Int32 askExtractMode) = 0;
    virtual HRESULT STDMETHODCALLTYPE PrepareOperation(Int32 askExtractMode) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetOperationResult(Int32 opRes) = 0;
};

// ---------------------------------------------------------------------------
// IInArchive (CPP/7zip/Archive/IArchive.h equivalent)
// ---------------------------------------------------------------------------

struct IInArchive : public IUnknown
{
    virtual HRESULT STDMETHODCALLTYPE Open(IInStream *stream, const UInt64 *maxCheckStartPosition, IArchiveOpenCallback *openCallback) = 0;
    virtual HRESULT STDMETHODCALLTYPE Close() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetNumberOfItems(UInt32 *numItems) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetProperty(UInt32 index, PROPID propID, PROPVARIANT *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE Extract(const UInt32 *indices, UInt32 numItems, Int32 testMode, IArchiveExtractCallback *extractCallback) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetArchiveProperty(PROPID propID, PROPVARIANT *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetNumberOfProperties(UInt32 *numProps) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPropertyInfo(UInt32 index, BSTR *name, PROPID *propID, VARTYPE *varType) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetNumberOfArchiveProperties(UInt32 *numProps) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetArchivePropertyInfo(UInt32 index, BSTR *name, PROPID *propID, VARTYPE *varType) = 0;
};

// ---------------------------------------------------------------------------
// Property IDs (CPP/7zip/PropID.h equivalent) -- only the ones this handler
// actually uses; numbering matches the full published enum so values line up
// with what 7-Zip's UI expects (kpidPath == 3, kpidIsDir == 6, etc.)
// ---------------------------------------------------------------------------

enum
{
    kpidNoProperty = 0,
    kpidMainSubfile,
    kpidHandlerItemIndex,
    kpidPath,
    kpidName,
    kpidExtension,
    kpidIsDir,
    kpidSize,
    kpidPackSize,
    kpidAttrib,
    kpidCTime,
    kpidATime,
    kpidMTime,
};

namespace NArchive
{
    namespace NHandlerPropID
    {
        enum
        {
            kName = 0,
            kClassID,
            kExtension,
            kAddExtension,
            kUpdate,
            kKeepName,
            kSignature,
            kMultiSignature,
            kSignatureOffset,
            kAltStreams,
            kNtSecure,
            kFlags,
            kTimeFlags
        };
    }

    namespace NExtract
    {
        namespace NAskMode
        {
            enum
            {
                kExtract = 0,
                kTest,
                kSkip,
                kReadExternal
            };
        }

        namespace NOperationResult
        {
            enum
            {
                kOK = 0,
                kUnsupportedMethod,
                kDataError,
                kCRCError,
                kUnavailable,
                kUnexpectedEnd,
                kDataAfterEnd,
                kIsNotArc,
                kHeadersError,
                kWrongPassword
            };
        }
    }
}

// ---------------------------------------------------------------------------
// Exported entry points a single-format 7-Zip plugin DLL must provide.
// (Verified against CPP/7zip/UI/Common/LoadCodecs.cpp: when a DLL has no
// GetHandlerProperty2/GetNumberOfFormats exports, 7-Zip treats it as a
// single-format plugin and calls GetHandlerProperty(propID) directly, then
// CreateObject(&classId, &IID_IInArchive, ...) using the CLSID it read back
// from kClassID.)
// ---------------------------------------------------------------------------

extern "C"
{
    typedef HRESULT (WINAPI *Func_CreateObject)(const GUID *clsID, const GUID *iid, void **outObject);
    typedef HRESULT (WINAPI *Func_GetHandlerProperty)(PROPID propID, PROPVARIANT *value);
}

#endif // RPA7Z_ABI_H
