#pragma once
// 3DD player screenshots. Included by proxy.cpp after mod_menu.h. Only the render thread
// touches D3D, the frame and the log. PNG compression and file I/O use one short-lived worker.
// The diagnostic TGA path (captureFrame) is independent.
#include <atomic>
#include <memory>

namespace re3shot {
namespace detail {
template<class T> struct Ptr {
    T* p = nullptr;
    Ptr() = default;
    Ptr(const Ptr&) = delete;
    Ptr& operator=(const Ptr&) = delete;
    ~Ptr() { if (p) p->Release(); }
    T* operator->() const { return p; }
};

constexpr UINT kRows = 64;   // bounded allocations even in a fragmented 32-bit process
struct Shot {
    SYSTEMTIME stamp{};
    char scene[16]{};
    bool hd = false;
    UINT width = 0, height = 0;
    std::vector<std::unique_ptr<BYTE[]>> strips;
    HMODULE module = nullptr;
};
enum Result : int { Idle, Writing, InGameFolder, InUserFolder, Failed };
struct Report {
    HRESULT hr = S_OK;
    wchar_t name[110]{};
};
inline std::atomic<bool> requested{false};
inline std::atomic<int> state{Idle};
inline Report report;  // written by the single worker, read after acquire of state

inline void SetScene(Shot& shot, const std::string& scene) {
    bool ok = scene.size() == 6 && scene[0] == 'R';
    for (size_t i = 1; ok && i < scene.size(); ++i)
        ok = (scene[i] >= '0' && scene[i] <= '9') || (scene[i] >= 'A' && scene[i] <= 'F');
    strcpy_s(shot.scene, ok ? scene.c_str() : "UI");
}

// Read the native game render target before any screenshot notification. No desktop pixels,
// no third party overlay and no D3D references or locks survive this function.
inline HRESULT ReadFrame(IDirect3DDevice9* d, Shot& shot, float top, float bottom) {
    if (!d) return D3DERR_DEVICELOST;
    Ptr<IDirect3DSurface9> source, resolved, copy;
    HRESULT hr = d->GetRenderTarget(0, &source.p);
    if (FAILED(hr)) return hr;
    D3DSURFACE_DESC desc{};
    if (FAILED(hr = source->GetDesc(&desc))) return hr;
    if (!desc.Width || !desc.Height || desc.Width > 8192 || desc.Height > 8192 ||
        desc.Width * desc.Height > 16777216 || (desc.Format != D3DFMT_X8R8G8B8 && desc.Format != D3DFMT_A8R8G8B8))
        return D3DERR_NOTAVAILABLE;
    if (!(top >= 0.f && bottom <= 1.f && bottom > top)) { top = 0.f; bottom = 1.f; }
    UINT first = UINT(desc.Height * top + .5f), last = UINT(desc.Height * bottom + .5f);
    if (last <= first) { first = 0; last = desc.Height; }
    IDirect3DSurface9* src = source.p;
    if (desc.MultiSampleType != D3DMULTISAMPLE_NONE) {
        hr = d->CreateRenderTarget(desc.Width, desc.Height, desc.Format, D3DMULTISAMPLE_NONE, 0, FALSE, &resolved.p, nullptr);
        if (FAILED(hr)) return hr;
        if (FAILED(hr = d->StretchRect(src, nullptr, resolved.p, nullptr, D3DTEXF_NONE))) return hr;
        src = resolved.p;
    }
    hr = d->CreateOffscreenPlainSurface(desc.Width, desc.Height, desc.Format, D3DPOOL_SYSTEMMEM, &copy.p, nullptr);
    if (FAILED(hr)) return hr;
    if (FAILED(hr = d->GetRenderTargetData(src, copy.p))) return hr;
    shot.width = desc.Width; shot.height = last - first;
    const UINT stride = desc.Width * 4;
    for (UINT y = 0; y < shot.height; y += kRows)
        shot.strips.emplace_back(std::unique_ptr<BYTE[]>(new BYTE[stride * (std::min)(kRows, shot.height - y)]));
    D3DLOCKED_RECT lock{};
    if (FAILED(hr = copy->LockRect(&lock, nullptr, D3DLOCK_READONLY))) return hr;
    if (lock.pBits && lock.Pitch >= int(stride)) {
        for (UINT y = 0; y < shot.height; ++y)
            std::memcpy(shot.strips[y / kRows].get() + (y % kRows) * stride,
                        static_cast<const BYTE*>(lock.pBits) + (first + y) * UINT(lock.Pitch), stride);
    } else hr = E_FAIL;
    const HRESULT unlock = copy->UnlockRect();
    return FAILED(hr) ? hr : unlock;
}

inline HRESULT WritePng(const Shot& shot, const wchar_t* path) {
    Ptr<IWICImagingFactory> factory;
    Ptr<IWICStream> stream;
    Ptr<IWICBitmapEncoder> encoder;
    Ptr<IWICBitmapFrameEncode> image;
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory.p));
    if (FAILED(hr) || FAILED(hr = factory->CreateStream(&stream.p)) ||
        FAILED(hr = stream->InitializeFromFilename(path, GENERIC_WRITE)) ||
        FAILED(hr = factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder.p)) ||
        FAILED(hr = encoder->Initialize(stream.p, WICBitmapEncoderNoCache)) ||
        FAILED(hr = encoder->CreateNewFrame(&image.p, nullptr)) || FAILED(hr = image->Initialize(nullptr)) ||
        FAILED(hr = image->SetSize(shot.width, shot.height))) return hr;
    WICPixelFormatGUID format = GUID_WICPixelFormat24bppBGR;
    if (FAILED(hr = image->SetPixelFormat(&format))) return hr;
    if (!IsEqualGUID(format, GUID_WICPixelFormat24bppBGR)) return WINCODEC_ERR_UNSUPPORTEDPIXELFORMAT;
    const UINT stride = shot.width * 3;
    std::vector<BYTE> bgr(stride * kRows);   // render target alpha may be zero, always save opaque RGB
    for (UINT y = 0; y < shot.height; y += kRows) {
        const UINT rows = (std::min)(kRows, shot.height - y);
        const BYTE* src = shot.strips[y / kRows].get();
        BYTE* dst = bgr.data();
        for (UINT n = 0; n < rows * shot.width; ++n, src += 4, dst += 3) {
            dst[0] = src[0]; dst[1] = src[1]; dst[2] = src[2];
        }
        if (FAILED(hr = image->WritePixels(rows, stride, rows * stride, bgr.data()))) return hr;
    }
    if (FAILED(hr = image->Commit())) return hr;
    return encoder->Commit();
}

struct TempFile {
    wchar_t path[MAX_PATH]{};
    ~TempFile() { if (path[0]) DeleteFileW(path); }
};
inline HRESULT Save(const Shot& shot, const std::wstring& folder, Report& status) {
    if (folder.empty() || folder.size() + 86 >= MAX_PATH) return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
    if (!CreateDirectoryW(folder.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
        return HRESULT_FROM_WIN32(GetLastError());
    TempFile tmp;
    if (!GetTempFileNameW(folder.c_str(), L"3DD", 0, tmp.path)) {
        tmp.path[0] = 0;
        return HRESULT_FROM_WIN32(GetLastError());
    }
    const HRESULT hr = WritePng(shot, tmp.path);
    if (FAILED(hr)) return hr;
    const auto& t = shot.stamp;
    // Rename only after WIC has closed a complete PNG. MoveFileW never replaces an existing file.
    for (unsigned n = 0; n < 1000; ++n) {
        wchar_t suffix[10]{};
        if (n) swprintf_s(suffix, L"-%03u", n);
        swprintf_s(status.name, L"3DD-1.60-%04u%02u%02u-%02u%02u%02u-%03u-%hs-%ls%ls.png",
            unsigned(t.wYear), unsigned(t.wMonth), unsigned(t.wDay), unsigned(t.wHour), unsigned(t.wMinute),
            unsigned(t.wSecond), unsigned(t.wMilliseconds), shot.scene, shot.hd ? L"HD" : L"original", suffix);
        const std::wstring target = folder + L"\\" + status.name;
        if (MoveFileW(tmp.path, target.c_str())) { tmp.path[0] = 0; return S_OK; }
        const DWORD e = GetLastError();
        if (e != ERROR_ALREADY_EXISTS && e != ERROR_FILE_EXISTS) return HRESULT_FROM_WIN32(e);
    }
    return HRESULT_FROM_WIN32(ERROR_FILE_EXISTS);
}
inline std::wstring GameFolder() {
    wchar_t path[MAX_PATH]{};
    DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (!n || n >= MAX_PATH) return {};
    wchar_t* end = wcsrchr(path, L'\\'); if (!end) return {};
    *end = 0;
    return std::wstring(path) + L"\\Screenshots";
}
inline std::wstring UserFolder() {
    wchar_t path[MAX_PATH]{};
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", path, MAX_PATH);
    if (!n || n >= MAX_PATH) return {};
    return std::wstring(path) + L"\\3DD-Screenshots";
}
inline Result WriteFileToFolder(const Shot& shot, const std::wstring& game, const std::wstring& user, Report& status) {
    status.hr = Save(shot, game, status);
    if (SUCCEEDED(status.hr)) return InGameFolder;
    if (user.empty()) return Failed;
    status.hr = Save(shot, user, status);
    return SUCCEEDED(status.hr) ? InUserFolder : Failed;
}

inline DWORD WINAPI Encode(void* ptr) {
    auto* shot = static_cast<Shot*>(ptr);
    HMODULE module = shot->module;
    Result result = Failed;
    const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    report.hr = com;
    if (SUCCEEDED(com)) {
        try { result = WriteFileToFolder(*shot, GameFolder(), UserFolder(), report); }
        catch (...) { report.hr = E_OUTOFMEMORY; }
        CoUninitialize();
    }
    delete shot;
    state.store(result, std::memory_order_release);
    // A game shutdown never waits for the worker under DllMain's loader lock.
    FreeLibraryAndExitThread(module, 0);
}
inline HRESULT Start(std::unique_ptr<Shot> shot) {
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
          reinterpret_cast<LPCWSTR>(&Encode), &shot->module)) return HRESULT_FROM_WIN32(GetLastError());
    const HMODULE module = shot->module;
    state.store(Writing, std::memory_order_release);
    auto* data = shot.release();
    const HANDLE worker = CreateThread(nullptr, 0, Encode, data, 0, nullptr);
    if (!worker) {
        const DWORD err = GetLastError();
        delete data;
        state.store(Idle, std::memory_order_release);
        FreeLibrary(module);
        return HRESULT_FROM_WIN32(err);
    }
    CloseHandle(worker);
    return S_OK;
}

// This code runs in the same locked phase as the F7 overlay, before the game flips.
// Draw the notification after readback, so even successive PNGs stay clean.
inline re3menu::Gfx glyphs;
inline DWORD until = 0;
inline Result last = Idle;

inline void FlushWrapper() {
    if (!gogWrapper) return;
    auto* cs = reinterpret_cast<CRITICAL_SECTION*>(gogWrapper + 0x181fb0);
    EnterCriticalSection(cs);
    reinterpret_cast<void(__cdecl*)()>(gogWrapper + 0x45b30)();
    LeaveCriticalSection(cs);
}
inline void Notify(Result status, HRESULT hr, const wchar_t* name) {
    last = status;
    until = GetTickCount() + (status == InGameFolder ? 1600 : 3100);
    if (status == Failed) log("SCREENSHOT_FAILED hr=%08lx", hr);
    else log("SCREENSHOT_OK folder=%s file=%ls", status == InGameFolder ? "Screenshots" : "LocalAppData/3DD-Screenshots", name);
}
inline void Notice(float top, float bottom) {
    const bool ru = re3menu::MenuRussian(re3menu::detail::cfg.language);
    const wchar_t* text = last == InGameFolder
        ? (ru ? L"\u0421\u043d\u0438\u043c\u043e\u043a \u0441\u043e\u0445\u0440\u0430\u043d\u0451\u043d \u0432 Screenshots" : L"Screenshot saved in Screenshots")
        : last == InUserFolder
        ? (ru ? L"\u0421\u043d\u0438\u043c\u043e\u043a \u0432 %LOCALAPPDATA%\\3DD-Screenshots" : L"Saved in %LOCALAPPDATA%\\3DD-Screenshots")
        : (ru ? L"\u041d\u0435 \u0443\u0434\u0430\u043b\u043e\u0441\u044c \u0441\u043e\u0445\u0440\u0430\u043d\u0438\u0442\u044c \u0441\u043d\u0438\u043c\u043e\u043a" : L"Couldn't save screenshot");
    auto d = gameDevice;
    D3DVIEWPORT9 vp{};
    if (!d || FAILED(d->GetViewport(&vp))) return;
    const bool own = !gogWrapper || !*reinterpret_cast<uint32_t*>(gogWrapper + 0x181fe4);
    if (own && FAILED(d->BeginScene())) return;
    QuadState saved;
    if (SUCCEEDED(saved.capture(d))) {
        try {
            glyphs.Begin(d, float(vp.Width), float(vp.Height));
            const float h = vp.Height * (bottom - top);
            const float px = (std::max)(12.f, std::floor(h * 0.028f));
            const float x = float(vp.X) + px, y = vp.Y + vp.Height * top + px;
            const float w = (std::min)(glyphs.Measure(text, px, true), vp.Width * .78f);
            if (w > 0) {
                glyphs.Rect(x, y, x + w + 1.6f * px, y + 2.f * px, 0xdf081416u);
                glyphs.Rect(x, y, x + .12f * px, y + 2.f * px, last == Failed ? 0xffe09481u : 0xff79cbb9u);
                glyphs.Text(text, x + .8f * px, y + .36f * px, px, 0xfff3f6f5u, 0, w, true);
            }
        } catch (...) {}   // the confirmation is optional even in a memory-constrained session
        saved.restore(d);
    }
    if (own) d->EndScene();
}
}  // namespace detail

inline void Request() {
    if (!moviePlaying) detail::requested.store(true, std::memory_order_release);
}
inline void ReleaseDevice() {
    detail::glyphs.ReleaseTextures();
    detail::until = 0;
    detail::requested.store(false, std::memory_order_relaxed);
}
inline void Flip() {
    using namespace detail;
    const int r = state.load(std::memory_order_acquire);
    if (r <= Writing && !until && !requested.load(std::memory_order_relaxed)) return;
    if (!gameDevice || moviePlaying || re3menu::IsOpen()) return;
    if (r > Writing) {
        Notify(Result(r), report.hr, report.name);
        state.store(Idle, std::memory_order_release);
    }
    if (until && int(GetTickCount() - until) >= 0) { until = 0; glyphs.ReleaseTextures(); }
    const bool capture = r != Writing && !fps60Pass && requested.exchange(false, std::memory_order_acquire);
    if (!capture && !until) return;
    FlushWrapper();
    float top = 0.f, bottom = 1.f;
    re3widescreen::CropWindow(top, bottom);
    if (capture) {
        HRESULT hr = E_OUTOFMEMORY;
        try {
            auto shot = std::make_unique<Shot>();
            GetLocalTime(&shot->stamp);
            shot->hd = enabled;
            SetScene(*shot, currentScene);
            hr = ReadFrame(gameDevice, *shot, top, bottom);
            if (SUCCEEDED(hr)) hr = Start(std::move(shot));
        } catch (...) { hr = E_OUTOFMEMORY; }
        if (FAILED(hr)) Notify(Failed, hr, nullptr);
    }
    if (until) Notice(top, bottom);
}
}  // namespace re3shot
