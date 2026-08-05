// ComBase.h
//
// Minimal COM IUnknown implementation helper (atomic-refcount AddRef/Release
// plus a QueryInterface hook for the one extra interface a subclass cares
// about). This is a completely standard, hand-written COM ref-counting
// pattern -- not derived from 7-Zip's MyCom.h or any other SDK source.

#ifndef RPA7Z_COMBASE_H
#define RPA7Z_COMBASE_H

#include "Abi.h"

// Minimal non-atomic-copy COM smart pointer. Two ways to fill it, matching
// the two shapes a COM out-parameter comes in as:
//   Attach(p)   -- p is already AddRef'd (e.g. a fresh GetStream() result,
//                   or QueryInterface's out pointer); we take ownership of
//                   that one reference.
//   AddRefAndAttach(p) -- p is a "borrowed" pointer (e.g. an argument this
//                   object wants to hold onto past the current call); we
//                   add our own reference first.
template <class T>
class ComPtr {
public:
    ComPtr() = default;
    ~ComPtr() { Reset(); }
    ComPtr(const ComPtr &) = delete;
    ComPtr &operator=(const ComPtr &) = delete;

    T *Get() const { return m_ptr; }
    T *operator->() const { return m_ptr; }
    explicit operator bool() const { return m_ptr != nullptr; }

    void Attach(T *p) {
        Reset();
        m_ptr = p;
    }

    void AddRefAndAttach(T *p) {
        if (p)
            p->AddRef();
        Attach(p);
    }

    void Reset() {
        if (m_ptr) {
            m_ptr->Release();
            m_ptr = nullptr;
        }
    }

private:
    T *m_ptr = nullptr;
};

template <class TopInterface>
class ComUnknownBase : public TopInterface
{
public:
    ComUnknownBase() : m_refCount(1) {}
    virtual ~ComUnknownBase() {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **outObject) override
    {
        if (outObject == nullptr)
            return E_INVALIDARG;

        if (IsEqualGUID(iid, IID_IUnknown))
        {
            *outObject = static_cast<IUnknown *>(static_cast<TopInterface *>(this));
        }
        else if (!SupportsInterface(iid, outObject))
        {
            *outObject = nullptr;
            return E_NOINTERFACE;
        }

        AddRef();
        return S_OK;
    }

    ULONG STDMETHODCALLTYPE AddRef() override
    {
        return static_cast<ULONG>(InterlockedIncrement(&m_refCount));
    }

    ULONG STDMETHODCALLTYPE Release() override
    {
        const LONG res = InterlockedDecrement(&m_refCount);
        if (res == 0)
            delete this;
        return static_cast<ULONG>(res);
    }

protected:
    // Answers QueryInterface for whatever this object supports beyond
    // IUnknown itself. On a match, must set *outObject and return true;
    // AddRef() is applied by the caller (QueryInterface above).
    virtual bool SupportsInterface(REFIID iid, void **outObject) = 0;

private:
    LONG m_refCount;
};

#endif // RPA7Z_COMBASE_H
