#include "file.hpp"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <ole2.h>
#include <shlobj.h>

#include <algorithm>
#include <cstring>
#include <filesystem>
#endif

namespace cx::gui {

#ifdef _WIN32

namespace {

std::wstring widen(const std::string& text) {
    if (text.empty()) return {};
    int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring out(static_cast<std::size_t>(std::max(0, size)), L'\0');
    if (size > 0) MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), size);
    return out;
}

HGLOBAL dropList(const std::vector<std::string>& paths) {
    std::wstring names;
    for (const std::string& path : paths) {
        std::wstring wide = widen(path);
        std::error_code failed;
        std::filesystem::path full = std::filesystem::absolute(std::filesystem::path(wide), failed);
        if (!failed) wide = full.make_preferred().wstring();
        if (wide.empty()) continue;
        names += wide;
        names += L'\0';
    }
    if (names.empty()) return nullptr;
    names += L'\0';
    std::size_t bytes = sizeof(DROPFILES) + names.size() * sizeof(wchar_t);
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, bytes);
    if (!memory) return nullptr;
    auto* head = static_cast<DROPFILES*>(GlobalLock(memory));
    if (!head) {
        GlobalFree(memory);
        return nullptr;
    }
    head->pFiles = sizeof(DROPFILES);
    head->fWide = TRUE;
    std::memcpy(reinterpret_cast<char*>(head) + sizeof(DROPFILES), names.data(), names.size() * sizeof(wchar_t));
    GlobalUnlock(memory);
    return memory;
}

HGLOBAL copyGlobal(HGLOBAL from) {
    SIZE_T bytes = GlobalSize(from);
    HGLOBAL to = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!to) return nullptr;
    void* source = GlobalLock(from);
    void* target = GlobalLock(to);
    if (source && target) std::memcpy(target, source, bytes);
    if (target) GlobalUnlock(to);
    if (source) GlobalUnlock(from);
    if (!source || !target) {
        GlobalFree(to);
        return nullptr;
    }
    return to;
}

class DropSource final : public IDropSource {
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** out) override {
        if (riid == IID_IUnknown || riid == IID_IDropSource) {
            *out = static_cast<IDropSource*>(this);
            AddRef();
            return S_OK;
        }
        *out = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }

    ULONG STDMETHODCALLTYPE Release() override {
        ULONG left = --refs_;
        if (left == 0) delete this;
        return left;
    }

    HRESULT STDMETHODCALLTYPE QueryContinueDrag(BOOL escape, DWORD keys) override {
        if (escape) return DRAGDROP_S_CANCEL;
        if (!(keys & MK_LBUTTON)) return DRAGDROP_S_DROP;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GiveFeedback(DWORD) override { return DRAGDROP_S_USEDEFAULTCURSORS; }

private:
    ULONG refs_ = 1;
};

class FileData final : public IDataObject {
public:
    explicit FileData(HGLOBAL files) : files_(files) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** out) override {
        if (riid == IID_IUnknown || riid == IID_IDataObject) {
            *out = static_cast<IDataObject*>(this);
            AddRef();
            return S_OK;
        }
        *out = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }

    ULONG STDMETHODCALLTYPE Release() override {
        ULONG left = --refs_;
        if (left == 0) delete this;
        return left;
    }

    HRESULT STDMETHODCALLTYPE GetData(FORMATETC* format, STGMEDIUM* medium) override {
        if (!format || !medium) return E_INVALIDARG;
        if (QueryGetData(format) != S_OK) return DV_E_FORMATETC;
        HGLOBAL copy = copyGlobal(files_);
        if (!copy) return E_OUTOFMEMORY;
        medium->tymed = TYMED_HGLOBAL;
        medium->hGlobal = copy;
        medium->pUnkForRelease = nullptr;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GetDataHere(FORMATETC*, STGMEDIUM*) override { return E_NOTIMPL; }

    HRESULT STDMETHODCALLTYPE QueryGetData(FORMATETC* format) override {
        if (!format) return E_INVALIDARG;
        return format->cfFormat == CF_HDROP && (format->tymed & TYMED_HGLOBAL) && format->dwAspect == DVASPECT_CONTENT ? S_OK : DV_E_FORMATETC;
    }

    HRESULT STDMETHODCALLTYPE GetCanonicalFormatEtc(FORMATETC*, FORMATETC* out) override {
        if (out) out->ptd = nullptr;
        return E_NOTIMPL;
    }

    HRESULT STDMETHODCALLTYPE SetData(FORMATETC*, STGMEDIUM*, BOOL) override { return E_NOTIMPL; }

    HRESULT STDMETHODCALLTYPE EnumFormatEtc(DWORD direction, IEnumFORMATETC** out) override {
        if (direction != DATADIR_GET) return E_NOTIMPL;
        FORMATETC format{CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
        return SHCreateStdEnumFmtEtc(1, &format, out);
    }

    HRESULT STDMETHODCALLTYPE DAdvise(FORMATETC*, DWORD, IAdviseSink*, DWORD*) override { return OLE_E_ADVISENOTSUPPORTED; }

    HRESULT STDMETHODCALLTYPE DUnadvise(DWORD) override { return OLE_E_ADVISENOTSUPPORTED; }

    HRESULT STDMETHODCALLTYPE EnumDAdvise(IEnumSTATDATA**) override { return OLE_E_ADVISENOTSUPPORTED; }

private:
    ~FileData() { GlobalFree(files_); }

    HGLOBAL files_;
    ULONG refs_ = 1;
};

}  // namespace

bool dragFilesOut(const std::vector<std::string>& paths) {
    HGLOBAL files = dropList(paths);
    if (!files) return false;
    HRESULT ole = OleInitialize(nullptr);
    if (FAILED(ole)) {
        GlobalFree(files);
        return false;
    }
    auto* data = new FileData(files);
    auto* source = new DropSource();
    DWORD effect = DROPEFFECT_NONE;
    HRESULT result = DoDragDrop(data, source, DROPEFFECT_COPY, &effect);
    source->Release();
    data->Release();
    OleUninitialize();
    return result == DRAGDROP_S_DROP && effect != DROPEFFECT_NONE;
}

#else

bool dragFilesOut(const std::vector<std::string>&) { return false; }

#endif

}  // namespace cx::gui
