// ArchiveHandler.cpp -- see ArchiveHandler.h.
//
// The Open()/Extract() control flow (SetTotal/SetCompleted placement,
// exactly when GetStream/PrepareOperation/SetOperationResult are called
// relative to testMode and a null output stream) mirrors the sequence
// used by 7-Zip's own archive handlers -- verified against
// CPP/7zip/Archive/ArHandler.cpp's Extract() in the ip7z/7zip source tree,
// not reconstructed from memory, since getting this wrong tends to fail
// silently (7-Zip just reports a generic extraction error) rather than
// loudly.

#include "ArchiveHandler.h"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <new>
#include <stdexcept>
#include <string>

namespace {

// Adapts a COM IInStream to RpaArchive's ISeekableInput. Does not own the
// stream (the ArchiveHandler's ComPtr<IInStream> does).
class InStreamAdapter : public rpa::ISeekableInput {
public:
    explicit InStreamAdapter(IInStream *stream) : m_stream(stream) {
        UInt64 cur = 0;
        if (m_stream->Seek(0, STREAM_SEEK_END, &cur) != S_OK)
            throw std::runtime_error("IInStream::Seek(END) failed");
        m_size = cur;
        if (m_stream->Seek(0, STREAM_SEEK_SET, nullptr) != S_OK)
            throw std::runtime_error("IInStream::Seek(SET) failed");
    }

    void Seek(uint64_t offset) override {
        if (m_stream->Seek(static_cast<Int64>(offset), STREAM_SEEK_SET, nullptr) != S_OK)
            throw std::runtime_error("IInStream::Seek failed");
    }

    void ReadExact(void *buf, size_t size) override {
        auto *p = static_cast<uint8_t *>(buf);
        size_t done = 0;
        while (done < size) {
            UInt32 toRead = static_cast<UInt32>(std::min<size_t>(size - done, 0x00100000u));
            UInt32 processed = 0;
            HRESULT hr = m_stream->Read(p + done, toRead, &processed);
            if (hr != S_OK)
                throw std::runtime_error("IInStream::Read failed");
            if (processed == 0)
                throw std::runtime_error("IInStream::Read: unexpected end of stream");
            done += processed;
        }
    }

    uint64_t Size() override { return m_size; }

private:
    IInStream *m_stream;
    uint64_t m_size = 0;
};

// UTF-8 (as stored in rpa::Entry::path) -> UTF-16, for BSTR properties.
std::wstring Utf8ToWide(const std::string &utf8) {
    if (utf8.empty())
        return std::wstring();
    int need = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (need <= 0)
        return std::wstring();
    std::wstring out(static_cast<size_t>(need), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), need);
    return out;
}

struct PropDesc {
    PROPID id;
    VARTYPE vt;
};

const PropDesc kProps[] = {
    {kpidPath, VT_BSTR},
    {kpidIsDir, VT_BOOL},
    {kpidSize, VT_UI8},
};

} // namespace

bool ArchiveHandler::SupportsInterface(REFIID iid, void **outObject) {
    if (IsEqualGUID(iid, IID_IInArchive)) {
        *outObject = static_cast<IInArchive *>(this);
        return true;
    }
    return false;
}

HRESULT STDMETHODCALLTYPE ArchiveHandler::Open(IInStream *stream, const UInt64 * /*maxCheckStartPosition*/,
                                                IArchiveOpenCallback * /*openCallback*/) {
    try {
        Close();

        InStreamAdapter adapter(stream);
        rpa::Archive parsed = rpa::Open(adapter);

        stream->AddRef();
        m_stream.Attach(stream);
        m_archive = std::move(parsed);
        m_opened = true;
        return S_OK;
    } catch (const rpa::FormatError &) {
        // Not an RPA archive (or an unsupported variant) -- let 7-Zip try
        // other handlers rather than reporting a hard error.
        return S_FALSE;
    } catch (const std::bad_alloc &) {
        return E_OUTOFMEMORY;
    } catch (...) {
        return E_FAIL;
    }
}

HRESULT STDMETHODCALLTYPE ArchiveHandler::Close() {
    m_opened = false;
    m_archive = rpa::Archive();
    m_stream.Reset();
    return S_OK;
}

HRESULT STDMETHODCALLTYPE ArchiveHandler::GetNumberOfItems(UInt32 *numItems) {
    if (!numItems)
        return E_INVALIDARG;
    *numItems = static_cast<UInt32>(m_archive.entries.size());
    return S_OK;
}

HRESULT STDMETHODCALLTYPE ArchiveHandler::GetProperty(UInt32 index, PROPID propID, PROPVARIANT *value) {
    if (!value)
        return E_INVALIDARG;
    if (index >= m_archive.entries.size())
        return E_INVALIDARG;
    const rpa::Entry &entry = m_archive.entries[index];

    try {
        switch (propID) {
            case kpidPath: {
                std::wstring wide = Utf8ToWide(entry.path);
                BSTR bstr = SysAllocStringLen(wide.c_str(), static_cast<UINT>(wide.size()));
                if (!bstr)
                    return E_OUTOFMEMORY;
                value->vt = VT_BSTR;
                value->bstrVal = bstr;
                break;
            }
            case kpidIsDir:
                value->vt = VT_BOOL;
                value->boolVal = VARIANT_FALSE;
                break;
            case kpidSize:
                value->vt = VT_UI8;
                value->uhVal.QuadPart = entry.length;
                break;
            default:
                break; // leave vt == VT_EMPTY, per contract
        }
        return S_OK;
    } catch (...) {
        return E_FAIL;
    }
}

HRESULT STDMETHODCALLTYPE ArchiveHandler::Extract(const UInt32 *indices, UInt32 numItems, Int32 testMode,
                                                   IArchiveExtractCallback *extractCallback) {
    if (!extractCallback)
        return E_INVALIDARG;
    try {
        const bool allFilesMode = (numItems == static_cast<UInt32>(-1));
        if (allFilesMode)
            numItems = static_cast<UInt32>(m_archive.entries.size());
        if (numItems == 0)
            return S_OK;

        for (UInt32 i = 0; i < numItems; i++) {
            UInt32 index = allFilesMode ? i : indices[i];
            if (index >= m_archive.entries.size())
                return E_INVALIDARG;
        }

        uint64_t totalSize = 0;
        for (UInt32 i = 0; i < numItems; i++)
            totalSize += m_archive.entries[allFilesMode ? i : indices[i]].length;

        HRESULT hr = extractCallback->SetTotal(totalSize);
        if (hr != S_OK)
            return hr;

        InStreamAdapter adapter(m_stream.Get());
        uint64_t currentTotalSize = 0;

        for (UInt32 i = 0; i < numItems; i++) {
            hr = extractCallback->SetCompleted(&currentTotalSize);
            if (hr != S_OK)
                return hr;

            UInt32 index = allFilesMode ? i : indices[i];
            const rpa::Entry &entry = m_archive.entries[index];
            const Int32 askMode = testMode ? NArchive::NExtract::NAskMode::kTest
                                            : NArchive::NExtract::NAskMode::kExtract;

            ComPtr<ISequentialOutStream> outStream;
            {
                ISequentialOutStream *raw = nullptr;
                hr = extractCallback->GetStream(index, &raw, askMode);
                if (hr != S_OK)
                    return hr;
                outStream.Attach(raw);
            }
            currentTotalSize += entry.length;

            if (!testMode && !outStream)
                continue;

            hr = extractCallback->PrepareOperation(askMode);
            if (hr != S_OK)
                return hr;

            if (testMode) {
                hr = extractCallback->SetOperationResult(NArchive::NExtract::NOperationResult::kOK);
                if (hr != S_OK)
                    return hr;
                continue;
            }

            Int32 opRes = NArchive::NExtract::NOperationResult::kOK;
            try {
                std::string data = rpa::ReadEntry(adapter, entry);
                if (outStream) {
                    size_t done = 0;
                    while (done < data.size()) {
                        UInt32 toWrite = static_cast<UInt32>(std::min<size_t>(data.size() - done, 0x00100000u));
                        UInt32 processed = 0;
                        HRESULT whr = outStream->Write(data.data() + done, toWrite, &processed);
                        if (whr != S_OK || processed == 0) {
                            opRes = NArchive::NExtract::NOperationResult::kDataError;
                            break;
                        }
                        done += processed;
                    }
                }
            } catch (...) {
                opRes = NArchive::NExtract::NOperationResult::kDataError;
            }

            hr = extractCallback->SetOperationResult(opRes);
            if (hr != S_OK)
                return hr;
        }

        return extractCallback->SetCompleted(&currentTotalSize);
    } catch (const std::bad_alloc &) {
        return E_OUTOFMEMORY;
    } catch (...) {
        return E_FAIL;
    }
}

HRESULT STDMETHODCALLTYPE ArchiveHandler::GetArchiveProperty(PROPID /*propID*/, PROPVARIANT *value) {
    if (!value)
        return E_INVALIDARG;
    value->vt = VT_EMPTY;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE ArchiveHandler::GetNumberOfProperties(UInt32 *numProps) {
    if (!numProps)
        return E_INVALIDARG;
    *numProps = static_cast<UInt32>(std::size(kProps));
    return S_OK;
}

HRESULT STDMETHODCALLTYPE ArchiveHandler::GetPropertyInfo(UInt32 index, BSTR *name, PROPID *propID, VARTYPE *varType) {
    if (!name || !propID || !varType)
        return E_INVALIDARG;
    if (index >= std::size(kProps))
        return E_INVALIDARG;
    *name = nullptr; // 7-Zip supplies the default display name for well-known propIDs
    *propID = kProps[index].id;
    *varType = kProps[index].vt;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE ArchiveHandler::GetNumberOfArchiveProperties(UInt32 *numProps) {
    if (!numProps)
        return E_INVALIDARG;
    *numProps = 0;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE ArchiveHandler::GetArchivePropertyInfo(UInt32 /*index*/, BSTR * /*name*/,
                                                                  PROPID * /*propID*/, VARTYPE * /*varType*/) {
    return E_NOTIMPL;
}
