// ArchiveHandler.h
//
// The IInArchive implementation. Adapts the COM IInStream 7-Zip hands us
// to RpaArchive's abstract ISeekableInput, and adapts RpaArchive's parsed
// index to the property/extract calls 7-Zip makes.

#ifndef RPA7Z_ARCHIVEHANDLER_H
#define RPA7Z_ARCHIVEHANDLER_H

#include "RpaArchive.h"
#include "sdk/Abi.h"
#include "sdk/ComBase.h"

class ArchiveHandler : public ComUnknownBase<IInArchive> {
public:
    // IInArchive
    HRESULT STDMETHODCALLTYPE Open(IInStream *stream, const UInt64 *maxCheckStartPosition,
                                    IArchiveOpenCallback *openCallback) override;
    HRESULT STDMETHODCALLTYPE Close() override;
    HRESULT STDMETHODCALLTYPE GetNumberOfItems(UInt32 *numItems) override;
    HRESULT STDMETHODCALLTYPE GetProperty(UInt32 index, PROPID propID, PROPVARIANT *value) override;
    HRESULT STDMETHODCALLTYPE Extract(const UInt32 *indices, UInt32 numItems, Int32 testMode,
                                       IArchiveExtractCallback *extractCallback) override;
    HRESULT STDMETHODCALLTYPE GetArchiveProperty(PROPID propID, PROPVARIANT *value) override;
    HRESULT STDMETHODCALLTYPE GetNumberOfProperties(UInt32 *numProps) override;
    HRESULT STDMETHODCALLTYPE GetPropertyInfo(UInt32 index, BSTR *name, PROPID *propID, VARTYPE *varType) override;
    HRESULT STDMETHODCALLTYPE GetNumberOfArchiveProperties(UInt32 *numProps) override;
    HRESULT STDMETHODCALLTYPE GetArchivePropertyInfo(UInt32 index, BSTR *name, PROPID *propID, VARTYPE *varType) override;

protected:
    bool SupportsInterface(REFIID iid, void **outObject) override;

private:
    ComPtr<IInStream> m_stream;
    rpa::Archive m_archive;
    bool m_opened = false;
};

#endif // RPA7Z_ARCHIVEHANDLER_H
