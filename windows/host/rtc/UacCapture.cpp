#include "UacPrompt.h"
#include "media/DesktopSync.h"

#include <dwmapi.h>
#include <objbase.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <thread>

using Microsoft::WRL::ComPtr;

namespace tv {
namespace {

constexpr UINT kMaxWidth = 720;
constexpr LONG kMinWidth = 200;
constexpr LONG kMinHeight = 100;

struct Search {
    DWORD pid = 0;
    HWND window = nullptr;
    LONGLONG area = 0;
};

// consent.exe also covers the whole screen with a dimmed window, so the smallest one is the prompt.
BOOL CALLBACK findPromptWindow(HWND window, LPARAM param) {
    auto& search = *reinterpret_cast<Search*>(param);
    DWORD pid = 0;
    RECT rect{};
    GetWindowThreadProcessId(window, &pid);
    if (pid != search.pid || !IsWindowVisible(window) || !GetWindowRect(window, &rect)) return TRUE;
    const LONG width = rect.right - rect.left, height = rect.bottom - rect.top;
    const LONGLONG area = static_cast<LONGLONG>(width) * height;
    if (width < kMinWidth || height < kMinHeight || (search.window && area >= search.area)) return TRUE;
    search.window = window;
    search.area = area;
    return TRUE;
}

std::string encodeJpeg(HBITMAP bitmap, UINT width, UINT height) {
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICBitmap> source;
    ComPtr<IWICBitmapScaler> scaler;
    ComPtr<IWICFormatConverter> pixels;
    ComPtr<IStream> stream;
    ComPtr<IWICBitmapEncoder> encoder;
    ComPtr<IWICBitmapFrameEncode> frame;
    const UINT outWidth = width > kMaxWidth ? kMaxWidth : width;
    const UINT outHeight = MulDiv(static_cast<int>(height), static_cast<int>(outWidth), static_cast<int>(width));
    WICPixelFormatGUID format = GUID_WICPixelFormat24bppBGR;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) ||
        FAILED(factory->CreateBitmapFromHBITMAP(bitmap, nullptr, WICBitmapIgnoreAlpha, &source)) ||
        FAILED(factory->CreateBitmapScaler(&scaler)) ||
        FAILED(scaler->Initialize(source.Get(), outWidth, outHeight, WICBitmapInterpolationModeFant)) ||
        FAILED(factory->CreateFormatConverter(&pixels)) ||
        FAILED(pixels->Initialize(scaler.Get(), format, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) ||
        FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) ||
        FAILED(factory->CreateEncoder(GUID_ContainerFormatJpeg, nullptr, &encoder)) ||
        FAILED(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache)) ||
        FAILED(encoder->CreateNewFrame(&frame, nullptr)) || FAILED(frame->Initialize(nullptr)) ||
        FAILED(frame->SetSize(outWidth, outHeight)) || FAILED(frame->SetPixelFormat(&format)) ||
        FAILED(frame->WriteSource(pixels.Get(), nullptr)) || FAILED(frame->Commit()) || FAILED(encoder->Commit()))
        return {};
    STATSTG info{};
    if (FAILED(stream->Stat(&info, STATFLAG_NONAME)) || info.cbSize.HighPart) return {};
    std::string out(info.cbSize.LowPart, '\0');
    ULONG read = 0;
    if (FAILED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) ||
        FAILED(stream->Read(out.data(), info.cbSize.LowPart, &read)) || read != info.cbSize.LowPart)
        return {};
    return out;
}

} // namespace

std::string captureWindowJpeg(HWND window) {
    RECT rect{};
    if (FAILED(DwmGetWindowAttribute(window, DWMWA_EXTENDED_FRAME_BOUNDS, &rect, sizeof(rect))) &&
        !GetWindowRect(window, &rect)) return {};
    const int width = rect.right - rect.left, height = rect.bottom - rect.top;
    if (width <= 0 || height <= 0) return {};
    std::string out;
    HDC screen = GetDC(nullptr);
    HDC memory = screen ? CreateCompatibleDC(screen) : nullptr;
    HBITMAP bitmap = memory ? CreateCompatibleBitmap(screen, width, height) : nullptr;
    if (bitmap) {
        HGDIOBJ previous = SelectObject(memory, bitmap);
        const BOOL copied = BitBlt(memory, 0, 0, width, height, screen, rect.left, rect.top, SRCCOPY);
        SelectObject(memory, previous);
        if (copied) out = encodeJpeg(bitmap, static_cast<UINT>(width), static_cast<UINT>(height));
        DeleteObject(bitmap);
    }
    if (memory) DeleteDC(memory);
    if (screen) ReleaseDC(nullptr, screen);
    return out;
}

std::string captureUacPrompt(DWORD pid) {
    std::string out;
    // A thread of its own, because it has to join the desktop the prompt is on.
    std::thread([&out, pid] {
        const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        syncThreadInputDesktop();
        Search search{pid};
        EnumWindows(findPromptWindow, reinterpret_cast<LPARAM>(&search));
        if (search.window) out = captureWindowJpeg(search.window);
        if (SUCCEEDED(com)) CoUninitialize();
    }).join();
    return out;
}

} // namespace tv
