// Per-device name and icon overrides for the "My devices" list, stored per user on this PC only.
#include "PanelState.h"
#include "WinFs.h"
#include <cstdlib>
#include <shobjidl.h>
#include <wincodec.h>

namespace panel_ui {
HWND peerEditWindow = nullptr;

namespace {
constexpr UINT kImageSize = 128;
constexpr UINT kImageStride = kImageSize * 4;
constexpr wchar_t kEditClass[] = L"TailRemote.DeviceEditor";
constexpr wchar_t kDevicesKey[] = L"Software\\TailRemote\\Devices\\";

// --- Icon set (same 16x16 shapes as android/assets/launcher.js) ---

struct IconShape {
    bool filled;
    float x, y, w, h, r; // w == 0: use path
    const char *path;
};
struct DeviceIcon {
    const char *key;
    IconShape shapes[3];
};
constexpr DeviceIcon kIcons[] = {
    {"desktop", {{true, 1.75f, 2.5f, 12.5f, 8.5f, 2}, {false, 0, 0, 0, 0, 0, "M5.5 13.75h5M8 11v2.75"}}},
    {"laptop", {{true, 2.75f, 3, 10.5f, 7.5f, 1.75f}, {false, 0, 0, 0, 0, 0, "M1.5 12.75h13"}}},
    {"gaming",
     {{true, 0, 0, 0, 0, 0,
       "M3.5 5.25h9a2.5 2.5 0 0 1 2.4 3.2l-.7 2.6a1.75 1.75 0 0 1-3.1.6l-1-1.3H5.9l-1 1.3a1.75 1.75 0 0 1-3.1-.6"
       "l-.7-2.6a2.5 2.5 0 0 1 2.4-3.2Z"},
      {false, 0, 0, 0, 0, 0, "M5.25 7.75v2M4.25 8.75h2M10.75 8h.01M12 9.25h.01"}}},
    {"server",
     {{true, 2.25f, 2.25f, 11.5f, 4.75f, 1.5f},
      {true, 2.25f, 9, 11.5f, 4.75f, 1.5f},
      {false, 0, 0, 0, 0, 0, "M4.75 4.6h.01M4.75 11.4h.01M8.5 4.6h2.75M8.5 11.4h2.75"}}},
    {"terminal", {{true, 1.75f, 2.5f, 12.5f, 11, 2}, {false, 0, 0, 0, 0, 0, "M4.5 6.25L6.75 8L4.5 9.75M8 10h3.25"}}},
    {"home",
     {{true, 0, 0, 0, 0, 0, "M2.5 7.5L8 2.75L13.5 7.5v5a1.5 1.5 0 0 1-1.5 1.5H4a1.5 1.5 0 0 1-1.5-1.5Z"},
      {false, 0, 0, 0, 0, 0, "M6.5 14v-3.5h3V14"}}},
    {"work",
     {{true, 2, 5, 12, 8.5f, 2},
      {false, 0, 0, 0, 0, 0, "M5.75 5V3.75A1.25 1.25 0 0 1 7 2.5h2a1.25 1.25 0 0 1 1.25 1.25V5M2 9h12"}}},
    {"tv", {{true, 1.5f, 3.25f, 13, 8.75f, 2}, {false, 0, 0, 0, 0, 0, "M5 14h6"}}},
    {"cloud",
     {{true, 0, 0, 0, 0, 0,
       "M4.75 12.75h7a2.5 2.5 0 0 0 .4-4.97a3.75 3.75 0 0 0-7.2-.93A2.75 2.75 0 0 0 4.75 12.75Z"}}},
    {"phone", {{true, 4.25f, 1.75f, 7.5f, 12.5f, 1.8f}, {false, 0, 0, 0, 0, 0, "M7 11.75h2"}}},
    {"studio", {{true, 2, 2.75f, 12, 10.5f, 2}, {false, 0, 0, 0, 0, 0, "M6.75 6.25L10.5 8l-3.75 1.75Z"}}},
};
constexpr int kIconCount = int(std::size(kIcons));
constexpr IconShape kPictureIcon[] = {
    {true, 2.5f, 2.5f, 11, 11, 1.75f},
    {false, 0, 0, 0, 0, 0, "M2.75 11.25L6 8l2.5 2.5l1.75-1.75l3 3M6 5.75h.01"},
};

constexpr IconShape kPowerIcon[] = {{false, 0, 0, 0, 0, 0, "M8 2v5.25M4.9 4.1a5 5 0 1 0 6.2 0"}};
constexpr IconShape kDownloadIcon[] = {
    {false, 0, 0, 0, 0, 0, "M8 2.5v7.5M4.75 7L8 10.25L11.25 7M3 13.25h10"}};
constexpr IconShape kSignInIcon[] = {
    {false, 0, 0, 0, 0, 0,
     "M9.75 2.5h2.25a1.5 1.5 0 0 1 1.5 1.5v8a1.5 1.5 0 0 1-1.5 1.5H9.75M2.5 8h7M6.75 5.25L9.5 8l-2.75 2.75"}};
constexpr IconShape kLinkIcon[] = {
    {false, 0, 0, 0, 0, 0,
     "M6.5 9.5l3-3M7.5 4.75l1-1a2.65 2.65 0 0 1 3.75 3.75l-1 1M8.5 11.25l-1 1a2.65 2.65 0 0 1-3.75-3.75l1-1"}};
constexpr IconShape kEditIcon[] = {
    {true, 0, 0, 0, 0, 0, "M10.1 3.15l2.75 2.75L6.25 12.5H3.5V9.75Z"},
    {false, 0, 0, 0, 0, 0, "M8.6 4.65l2.75 2.75"}};

int iconIndex(std::string_view key) {
    for (int i = 0; i < kIconCount; ++i)
        if (key == kIcons[i].key) return i;
    return -1;
}

// Minimal SVG path reader for the commands used above (M L H V A Z, absolute and relative).
ComPtr<ID2D1PathGeometry> pathGeometry(const char *p) {
    ComPtr<ID2D1PathGeometry> geom;
    ComPtr<ID2D1GeometrySink> sink;
    if (!theme.d2dFactory || FAILED(theme.d2dFactory->CreatePathGeometry(&geom)) || FAILED(geom->Open(&sink)))
        return nullptr;
    D2D1_POINT_2F at{};
    bool open = false;
    auto num = [&] {
        while (*p == ' ' || *p == ',') ++p;
        char *end = nullptr;
        float v = std::strtof(p, &end);
        p = end;
        return v;
    };
    while (*p) {
        const char c = *p++;
        const bool rel = c >= 'a';
        const D2D1_POINT_2F base = rel ? at : D2D1_POINT_2F{};
        switch (rel ? c - 32 : c) {
        case 'M':
            if (open) sink->EndFigure(D2D1_FIGURE_END_OPEN);
            at.x = base.x + num();
            at.y = base.y + num();
            sink->BeginFigure(at, D2D1_FIGURE_BEGIN_FILLED);
            open = true;
            break;
        case 'L':
            at.x = base.x + num();
            at.y = base.y + num();
            sink->AddLine(at);
            break;
        case 'H':
            at.x = base.x + num();
            sink->AddLine(at);
            break;
        case 'V':
            at.y = base.y + num();
            sink->AddLine(at);
            break;
        case 'A': {
            const float rx = num(), ry = num(), rot = num();
            const bool large = num() != 0.0f, sweep = num() != 0.0f;
            at.x = base.x + num();
            at.y = base.y + num();
            sink->AddArc(D2D1::ArcSegment(at, D2D1::SizeF(rx, ry), rot,
                                          sweep ? D2D1_SWEEP_DIRECTION_CLOCKWISE
                                                : D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE,
                                          large ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL));
            break;
        }
        case 'Z':
            if (open) sink->EndFigure(D2D1_FIGURE_END_CLOSED);
            open = false;
            break;
        default:
            break;
        }
    }
    if (open) sink->EndFigure(D2D1_FIGURE_END_OPEN);
    return SUCCEEDED(sink->Close()) ? geom : nullptr;
}

void drawIconShapes(const IconShape *shapes, size_t count, float cx, float cy, float size, COLORREF color) {
    auto *rt = theme.drawingTarget();
    const float s = size / 16.0f;
    D2D1_MATRIX_3X2_F prev;
    rt->GetTransform(&prev);
    rt->SetTransform(D2D1::Matrix3x2F::Scale(s, s) *
                     D2D1::Matrix3x2F::Translation(cx - size * 0.5f, cy - size * 0.5f) * prev);
    auto stroke = makeBrush(color);
    auto fill = makeBrush(color, theme.darkMode ? 0.26f : 0.20f);
    auto style = roundStroke();
    constexpr float sw = 1.35f;
    for (size_t i = 0; i < count; ++i) {
        const auto &shape = shapes[i];
        if (shape.w > 0) {
            auto rr = D2D1::RoundedRect(D2D1::RectF(shape.x, shape.y, shape.x + shape.w, shape.y + shape.h), shape.r,
                                        shape.r);
            rt->FillRoundedRectangle(rr, fill.Get());
            rt->DrawRoundedRectangle(rr, stroke.Get(), sw, style.Get());
        } else if (shape.path) {
            if (auto geom = pathGeometry(shape.path)) {
                if (shape.filled) rt->FillGeometry(geom.Get(), fill.Get());
                rt->DrawGeometry(geom.Get(), stroke.Get(), sw, style.Get());
            }
        }
    }
    rt->SetTransform(prev);
}

// --- Custom images ---

using Pixels = std::vector<BYTE>; // kImageSize square, premultiplied BGRA

ComPtr<IWICImagingFactory> wicFactory() {
    ComPtr<IWICImagingFactory> f;
    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f));
    return f;
}

// Decodes an image file, crops it to a centred square, and scales it to kImageSize.
Pixels loadImage(const std::wstring &path) {
    auto f = wicFactory();
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    UINT w = 0, h = 0;
    if (!f || FAILED(f->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand,
                                                  &decoder)) ||
        FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&w, &h)) || !w || !h)
        return {};
    const UINT side = std::min(w, h);
    const WICRect crop{INT((w - side) / 2), INT((h - side) / 2), INT(side), INT(side)};
    ComPtr<IWICBitmapClipper> clip;
    ComPtr<IWICFormatConverter> conv;
    ComPtr<IWICBitmapScaler> scale;
    Pixels out(kImageStride * kImageSize);
    if (FAILED(f->CreateBitmapClipper(&clip)) || FAILED(clip->Initialize(frame.Get(), &crop)) ||
        FAILED(f->CreateFormatConverter(&conv)) ||
        FAILED(conv->Initialize(clip.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0,
                                WICBitmapPaletteTypeCustom)) ||
        FAILED(f->CreateBitmapScaler(&scale)) ||
        FAILED(scale->Initialize(conv.Get(), kImageSize, kImageSize, WICBitmapInterpolationModeFant)) ||
        FAILED(scale->CopyPixels(nullptr, kImageStride, UINT(out.size()), out.data())))
        return {};
    return out;
}

bool saveImage(const std::wstring &path, Pixels &pixels) {
    auto f = wicFactory();
    ComPtr<IWICBitmap> bmp;
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapEncoder> enc;
    ComPtr<IWICBitmapFrameEncode> frame;
    WICPixelFormatGUID fmt = GUID_WICPixelFormat32bppBGRA;
    return f &&
           SUCCEEDED(f->CreateBitmapFromMemory(kImageSize, kImageSize, GUID_WICPixelFormat32bppPBGRA, kImageStride,
                                               UINT(pixels.size()), pixels.data(), &bmp)) &&
           SUCCEEDED(f->CreateStream(&stream)) &&
           SUCCEEDED(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) &&
           SUCCEEDED(f->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) &&
           SUCCEEDED(enc->Initialize(stream.Get(), WICBitmapEncoderNoCache)) &&
           SUCCEEDED(enc->CreateNewFrame(&frame, nullptr)) && SUCCEEDED(frame->Initialize(nullptr)) &&
           SUCCEEDED(frame->SetSize(kImageSize, kImageSize)) && SUCCEEDED(frame->SetPixelFormat(&fmt)) &&
           SUCCEEDED(frame->WriteSource(bmp.Get(), nullptr)) && SUCCEEDED(frame->Commit()) &&
           SUCCEEDED(enc->Commit());
}

void drawImage(const Pixels &pixels, float x, float y, float size, float radius, float opacity) {
    auto *rt = theme.drawingTarget();
    ComPtr<ID2D1Bitmap> bmp;
    ComPtr<ID2D1BitmapBrush> brush;
    if (FAILED(rt->CreateBitmap(D2D1::SizeU(kImageSize, kImageSize), pixels.data(), kImageStride,
                                D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,
                                                                         D2D1_ALPHA_MODE_PREMULTIPLIED)),
                                &bmp)))
        return;
    const float s = size / float(kImageSize);
    if (FAILED(rt->CreateBitmapBrush(bmp.Get(), D2D1::BitmapBrushProperties(),
                                     D2D1::BrushProperties(opacity, D2D1::Matrix3x2F::Scale(s, s) *
                                                                        D2D1::Matrix3x2F::Translation(x, y)),
                                     &brush)))
        return;
    rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x, y, x + size, y + size), radius, radius), brush.Get());
}

// --- Storage (HKCU, never sent to the host or to other devices) ---

struct DeviceCustom {
    std::wstring name;
    std::string icon;
    std::wstring imagePath;
    Pixels image;
    bool empty() const { return name.empty() && icon.empty() && image.empty(); }
};
std::vector<std::pair<std::wstring, DeviceCustom>> customs;

std::wstring deviceKey(const Peer &peer) {
    std::wstring key = !peer.id.empty() ? wide(peer.id) : peer.dns;
    std::replace(key.begin(), key.end(), L'\\', L'_');
    return key;
}

std::wstring regString(const std::wstring &subkey, const wchar_t *name) {
    wchar_t buf[1024]{};
    DWORD size = sizeof buf;
    return RegGetValueW(HKEY_CURRENT_USER, subkey.c_str(), name, RRF_RT_REG_SZ, nullptr, buf, &size) == ERROR_SUCCESS
               ? std::wstring(buf)
               : std::wstring();
}

DeviceCustom &customFor(const Peer &peer) {
    const auto key = deviceKey(peer);
    for (auto &entry : customs)
        if (entry.first == key) return entry.second;
    DeviceCustom c;
    if (!panel::isIsolated() && !key.empty()) {
        const auto sub = kDevicesKey + key;
        c.name = regString(sub, L"Name");
        c.icon = utf8(regString(sub, L"Icon"));
        c.imagePath = regString(sub, L"Image");
        if (!c.imagePath.empty()) c.image = loadImage(c.imagePath);
    }
    customs.emplace_back(key, std::move(c));
    return customs.back().second;
}

std::wstring newImagePath() {
    wchar_t base[MAX_PATH]{};
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, base))) return {};
    const std::wstring dir = tv::fs::join(tv::fs::join(base, L"TailRemote"), L"device-icons");
    SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
    GUID id{};
    wchar_t name[48]{};
    if (FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id, name, int(std::size(name)))) return {};
    return tv::fs::join(dir, std::wstring(name) + L".png");
}

void storeCustom(const Peer &peer, DeviceCustom next) {
    auto &cur = customFor(peer);
    const auto key = deviceKey(peer);
    if (!panel::isIsolated() && !key.empty()) {
        const bool sameImage = !next.image.empty() && next.image == cur.image && !cur.imagePath.empty();
        if (sameImage) {
            next.imagePath = cur.imagePath;
        } else {
            next.imagePath.clear();
            if (!next.image.empty()) {
                auto path = newImagePath();
                if (!path.empty() && saveImage(path, next.image)) next.imagePath = std::move(path);
            }
            if (!cur.imagePath.empty()) DeleteFileW(cur.imagePath.c_str());
        }
        const auto sub = kDevicesKey + key;
        if (next.empty()) {
            RegDeleteTreeW(HKEY_CURRENT_USER, sub.c_str());
        } else {
            auto put = [&](const wchar_t *name, const std::wstring &v) {
                RegSetKeyValueW(HKEY_CURRENT_USER, sub.c_str(), name, REG_SZ, v.c_str(),
                                DWORD((v.size() + 1) * sizeof(wchar_t)));
            };
            put(L"Name", next.name);
            put(L"Icon", wide(next.icon));
            put(L"Image", next.imagePath);
        }
    }
    cur = std::move(next);
}

// --- Editor window ---

enum EditID { EditSave = IDOK, EditCancel = IDCANCEL, EditReset = 400, EditName = 401, EditIcon0 = 410 };
constexpr int kEditW = 320, kEditH = 244, kPad = 16, kTile = 43, kTileGap = 6, kColumns = 6;

struct Editor {
    Peer peer;
    HWND name = nullptr;
    HFONT font = nullptr;
    int icon = 0; // kIconCount = custom image
    bool iconTouched = false;
    Pixels image;
} editor;

std::wstring iconLabel(int index) {
    const auto all = T(tv::i18n::Key::DeviceIconNames); // "Desktop|Laptop|...|Custom image"
    size_t start = 0;
    for (; index > 0 && start != std::wstring::npos; --index) {
        start = all.find(L'|', start);
        if (start != std::wstring::npos) ++start;
    }
    return start == std::wstring::npos ? std::wstring() : all.substr(start, all.find(L'|', start) - start);
}

template <class Fn> void paintBuffered(HDC dc, const RECT &r, Fn &&draw) {
    ensureD2D();
    if (!theme.d2dRT) return;
    const int w = std::max(1L, r.right - r.left), h = std::max(1L, r.bottom - r.top);
    HDC mem = CreateCompatibleDC(dc);
    HBITMAP bmp = CreateCompatibleBitmap(dc, w, h);
    auto old = SelectObject(mem, bmp);
    RECT local{0, 0, w, h};
    theme.d2dRT->BindDC(mem, &local);
    theme.d2dRT->BeginDraw();
    theme.d2dRT->SetTransform(D2D1::Matrix3x2F::Identity());
    theme.d2dRT->Clear(d2dColor(theme.card));
    draw(float(w), float(h));
    theme.d2dRT->EndDraw();
    BitBlt(dc, r.left, r.top, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
}

void drawEditorButton(const DRAWITEMSTRUCT &d) {
    paintBuffered(d.hDC, d.rcItem, [&](float w, float h) {
        const bool pressed = (d.itemState & ODS_SELECTED) != 0;
        const bool hot = d.hwndItem == hotButton || pressed;
        const float edge = theme.highContrast ? 1.0f : 0.0f;
        const int icon = int(d.CtlID) - EditIcon0;
        if (icon >= 0 && icon <= kIconCount) {
            const bool on = icon == editor.icon;
            fillRoundRect(0, 0, w, h, pxf(10.0f), on ? theme.line : hot ? theme.btnHover : theme.tint, theme.ink, edge,
                          edge);
            const COLORREF fg = on ? theme.accent : theme.ink;
            if (icon < kIconCount) {
                drawIconShapes(kIcons[icon].shapes, 3, w * 0.5f, h * 0.5f, pxf(20.0f), fg);
            } else if (!editor.image.empty()) {
                const float inset = pxf(on ? 5.0f : 7.0f);
                drawImage(editor.image, inset, inset, w - inset * 2.0f, pxf(6.0f), 1.0f);
            } else {
                drawIconShapes(kPictureIcon, std::size(kPictureIcon), w * 0.5f, h * 0.5f, pxf(20.0f), fg);
            }
        } else {
            const COLORREF fill = d.CtlID == EditSave ? theme.line : theme.tint;
            fillRoundRect(0, 0, w, h, pxf(10.0f), hot ? theme.btnHover : fill, theme.ink, edge, edge);
            const COLORREF fg = d.CtlID == EditReset && !theme.highContrast ? RGB(229, 104, 106) : theme.ink;
            drawText(getText(d.hwndItem), theme.fmtSemiBold.Get(), 0, 0, w, h, fg, DWRITE_TEXT_ALIGNMENT_CENTER);
        }
        if ((d.itemState & ODS_FOCUS) && !(d.itemState & ODS_NOFOCUSRECT)) {
            auto ring = makeBrush(theme.accent);
            theme.d2dRT->DrawRoundedRectangle(
                D2D1::RoundedRect(D2D1::RectF(1, 1, w - 1, h - 1), pxf(9.0f), pxf(9.0f)), ring.Get(), pxf(1.5f));
        }
    });
}

void layoutEditor(HWND w) {
    if (auto font = CreateFontW(-px(14), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                CLIP_DEFAULT_PRECIS, CLEARTYPE_NATURAL_QUALITY, DEFAULT_PITCH, L"Segoe UI")) {
        SendMessageW(editor.name, WM_SETFONT, WPARAM(font), TRUE);
        if (editor.font) DeleteObject(editor.font);
        editor.font = font;
    }
    auto place = [&](int id, int x, int y, int cw, int ch) {
        if (HWND h = GetDlgItem(w, id)) MoveWindow(h, px(x), px(y), px(cw), px(ch), TRUE);
    };
    place(EditName, kPad + 10, 51, kEditW - kPad * 2 - 20, 20);
    for (int i = 0; i <= kIconCount; ++i)
        place(EditIcon0 + i, kPad + (i % kColumns) * (kTile + kTileGap), 90 + (i / kColumns) * (kTile + kTileGap), kTile,
              kTile);
    place(EditReset, kPad, 194, 104, 34);
    place(EditCancel, kPad + 110, 194, 86, 34);
    place(EditSave, kPad + 202, 194, 86, 34);
    InvalidateRect(w, nullptr, TRUE);
}

bool pickImage(HWND owner) {
    ComPtr<IFileOpenDialog> dlg;
    ComPtr<IShellItem> item;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg)))) return false;
    const auto label = iconLabel(kIconCount);
    const COMDLG_FILTERSPEC filter{label.c_str(), L"*.png;*.jpg;*.jpeg;*.webp;*.bmp;*.gif;*.ico"};
    dlg->SetFileTypes(1, &filter);
    dlg->SetTitle(label.c_str());
    if (FAILED(dlg->Show(owner)) || FAILED(dlg->GetResult(&item))) return false;
    PWSTR path = nullptr;
    if (FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) || !path) return false;
    auto pixels = loadImage(path);
    CoTaskMemFree(path);
    if (pixels.empty()) {
        MessageBeep(MB_ICONWARNING);
        return false;
    }
    editor.image = std::move(pixels);
    return true;
}

void refreshPeerList() {
    if (mainWindow) InvalidateRect(mainWindow, nullptr, FALSE);
}

void saveEditor(HWND w) {
    DeviceCustom next;
    next.name = getText(editor.name);
    const auto first = next.name.find_first_not_of(L" \t");
    next.name = first == std::wstring::npos
                    ? std::wstring()
                    : next.name.substr(first, next.name.find_last_not_of(L" \t") - first + 1);
    if (next.name == editor.peer.name) next.name.clear();
    if (editor.icon == kIconCount) {
        next.image = editor.image;
    } else {
        // Leave the automatic icon in place unless the user picked one.
        const auto &cur = customFor(editor.peer);
        if (editor.iconTouched || !cur.icon.empty()) next.icon = kIcons[editor.icon].key;
    }
    storeCustom(editor.peer, std::move(next));
    DestroyWindow(w);
    refreshPeerList();
}

LRESULT CALLBACK editorProc(HWND w, UINT msg, WPARAM a, LPARAM b) {
    switch (msg) {
    case WM_CREATE: {
        BOOL dark = theme.darkMode ? TRUE : FALSE;
        DwmSetWindowAttribute(w, 20, &dark, sizeof dark);
        DWORD corner = 2; // DWMWCP_ROUND
        DwmSetWindowAttribute(w, 33, &corner, sizeof corner);
        COLORREF border = theme.highContrast ? theme.line : 0xFFFFFFFE; // DWMWA_COLOR_NONE
        DwmSetWindowAttribute(w, 34, &border, sizeof border);

        const auto &cur = customFor(editor.peer);
        auto child = [&](const wchar_t *cls, const std::wstring &text, DWORD style, int id) {
            HWND h = CreateWindowExW(0, cls, text.c_str(), WS_CHILD | WS_VISIBLE | style, 0, 0, 1, 1, w,
                                     HMENU(INT_PTR(id)), GetModuleHandleW(nullptr), nullptr);
            if (style & BS_OWNERDRAW) SetWindowSubclass(h, hoverProc, 1, 0);
            return h;
        };
        editor.name = CreateWindowExW(0, L"EDIT", (cur.name.empty() ? editor.peer.name : cur.name).c_str(),
                                      WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, 0, 0, 1, 1, w,
                                      HMENU(INT_PTR(EditName)), GetModuleHandleW(nullptr), nullptr);
        SendMessageW(editor.name, EM_SETLIMITTEXT, 64, 0);
        SendMessageW(editor.name, EM_SETCUEBANNER, TRUE, LPARAM(editor.peer.name.c_str()));
        for (int i = 0; i <= kIconCount; ++i)
            child(L"BUTTON", iconLabel(i), BS_OWNERDRAW | (i == 0 ? WS_GROUP | WS_TABSTOP : 0), EditIcon0 + i);
        const HWND reset = child(L"BUTTON", T(tv::i18n::Key::DeviceEditReset), BS_OWNERDRAW | WS_GROUP | WS_TABSTOP,
                                 EditReset);
        if (cur.empty()) ShowWindow(reset, SW_HIDE);
        child(L"BUTTON", T(tv::i18n::Key::VddCancelBtn), BS_OWNERDRAW | WS_GROUP | WS_TABSTOP, EditCancel);
        child(L"BUTTON", T(tv::i18n::Key::DeviceEditSave), BS_OWNERDRAW | WS_GROUP | WS_TABSTOP, EditSave);
        layoutEditor(w);
        SendMessageW(editor.name, EM_SETSEL, 0, -1);
        SetFocus(editor.name);
        return 0;
    }
    case WM_CTLCOLOREDIT:
        SetBkColor(HDC(a), theme.bg);
        SetTextColor(HDC(a), theme.ink);
        return LRESULT(theme.surfaceBrush);
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(w, &ps);
        RECT rc{};
        GetClientRect(w, &rc);
        paintBuffered(dc, rc, [&](float cw, float) {
            const float pad = pxf(float(kPad));
            drawText(T(tv::i18n::Key::DeviceEdit), theme.fmtPeer.Get(), pad, pxf(12.0f), cw - pad * 2.0f, pxf(22.0f),
                     theme.ink);
            fillRoundRect(pad, pxf(44.0f), cw - pad * 2.0f, pxf(34.0f), pxf(10.0f), theme.bg, theme.line,
                          theme.highContrast ? 1.0f : 0.0f, theme.highContrast ? 1.0f : 0.0f);
        });
        EndPaint(w, &ps);
        return 0;
    }
    case WM_DRAWITEM:
        drawEditorButton(*reinterpret_cast<const DRAWITEMSTRUCT *>(b));
        return TRUE;
    case WM_DPICHANGED: {
        auto r = reinterpret_cast<const RECT *>(b);
        SetWindowPos(w, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER);
        layoutEditor(w);
        return 0;
    }
    case WM_NCHITTEST: {
        const LRESULT hit = DefWindowProcW(w, msg, a, b);
        return hit == HTCLIENT ? HTCAPTION : hit; // child controls take their own clicks
    }
    case WM_COMMAND: {
        if (HIWORD(a) != BN_CLICKED) break;
        const int id = LOWORD(a);
        if (id == EditSave) {
            saveEditor(w);
        } else if (id == EditCancel) {
            DestroyWindow(w);
        } else if (id == EditReset) {
            storeCustom(editor.peer, {});
            DestroyWindow(w);
            refreshPeerList();
        } else if (id >= EditIcon0 && id <= EditIcon0 + kIconCount) {
            if (id == EditIcon0 + kIconCount && !pickImage(w)) return 0;
            editor.icon = id - EditIcon0;
            editor.iconTouched = true;
            RedrawWindow(w, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
        }
        return 0;
    }
    case WM_CLOSE:
        DestroyWindow(w);
        return 0;
    case WM_DESTROY:
        if (editor.font) DeleteObject(editor.font);
        editor = {};
        peerEditWindow = nullptr;
        return 0;
    }
    return DefWindowProcW(w, msg, a, b);
}

void openPeerEditor(const Peer &peer) {
    if (peerEditWindow) DestroyWindow(peerEditWindow);
    static const ATOM registered = [] {
        WNDCLASSW wc{};
        wc.lpfnWndProc = editorProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kEditClass;
        return RegisterClassW(&wc);
    }();
    if (!registered) return;
    const auto &cur = customFor(peer);
    editor.peer = peer;
    editor.image = cur.image;
    editor.icon = !cur.image.empty() ? kIconCount : iconIndex(cur.icon.empty() ? peer.deviceType : cur.icon);
    if (editor.icon < 0) editor.icon = 1; // rows without a known type are drawn as laptops

    RECT owner{};
    GetWindowRect(mainWindow, &owner);
    MONITORINFO mi{sizeof mi};
    GetMonitorInfoW(MonitorFromWindow(mainWindow, MONITOR_DEFAULTTONEAREST), &mi);
    const int w = px(kEditW), h = px(kEditH);
    const int x = std::clamp<int>((owner.left + owner.right - w) / 2, mi.rcWork.left, std::max(mi.rcWork.left, mi.rcWork.right - w));
    const int y = std::clamp<int>((owner.top + owner.bottom - h) / 2, mi.rcWork.top, std::max(mi.rcWork.top, mi.rcWork.bottom - h));
    peerEditWindow = CreateWindowExW(WS_EX_TOOLWINDOW, kEditClass, T(tv::i18n::Key::DeviceEdit).c_str(),
                                     WS_POPUP | WS_VISIBLE | WS_CLIPCHILDREN, x, y, w, h, mainWindow, nullptr,
                                     GetModuleHandleW(nullptr), nullptr);
}

int hoveredMore = -1;
} // namespace

void drawMenuIcon(MenuIcon icon, float cx, float cy, float size, COLORREF color) {
    switch (icon) {
    case MenuIcon::Connect: drawIconShapes(kIcons[0].shapes, 2, cx, cy, size, color); break;
    case MenuIcon::Wake:    drawIconShapes(kPowerIcon, std::size(kPowerIcon), cx, cy, size, color); break;
    case MenuIcon::Link:    drawIconShapes(kLinkIcon, std::size(kLinkIcon), cx, cy, size, color); break;
    case MenuIcon::Edit:    drawIconShapes(kEditIcon, std::size(kEditIcon), cx, cy, size, color); break;
    case MenuIcon::Download: drawIconShapes(kDownloadIcon, 1, cx, cy, size, color); break;
    case MenuIcon::SignIn:   drawIconShapes(kSignInIcon, 1, cx, cy, size, color); break;
    case MenuIcon::None:    break;
    }
}

const std::wstring &peerDisplayName(const Peer &peer) {
    const auto &c = customFor(peer);
    return c.name.empty() ? peer.name : c.name;
}

void drawPeerTile(const Peer &peer, float x, float y, float size, bool offline, bool active) {
    const auto &c = customFor(peer);
    if (!c.image.empty()) {
        drawImage(c.image, x, y, size, pxf(10.0f), offline ? 0.45f : 1.0f);
        return;
    }
    const int icon = iconIndex(c.icon);
    if (icon < 0) {
        drawLaptopTile(x, y, size, size, pxf(9.0f), offline, peer.deviceType == "desktop", active);
        return;
    }
    const float edge = theme.highContrast ? 1.0f : 0.0f;
    fillRoundRect(x, y, size, size, pxf(10.0f), theme.tint, theme.ink, edge, edge);
    drawIconShapes(kIcons[icon].shapes, 3, x + size * 0.5f, y + size * 0.5f, size * 0.53f,
                   offline ? theme.muted : active ? theme.accent : theme.ink);
}

float peerMoreWidth() { return pxf(32.0f); }

RECT peerMoreRect(size_t index) {
    if (index >= peers.size() || FirstPeer + index >= controls.size()) return {};
    const auto &c = controls[FirstPeer + index];
    if (!c.visible) return {};
    const int bw = c.rect.right - c.rect.left;
    const bool hasAction = peers[index].available || peers[index].canWake;
    const float right = float(bw) - pxf(16.0f) - (hasAction ? peerActionButtonWidth(bw) + pxf(4.0f) : 0.0f);
    const int size = px(28);
    const int left = c.rect.left + int(right) - size;
    const int top = (c.rect.top + c.rect.bottom - size) / 2;
    return {left, top, left + size, top + size};
}

int hitPeerMore(POINT pt) {
    if (pt.y < px(kHeaderH) || pt.y >= px(height - kFooterH)) return -1;
    for (size_t i = 0; i < peers.size(); ++i) {
        const RECT r = peerMoreRect(i);
        if (PtInRect(&r, pt)) return int(i);
    }
    return -1;
}

void syncPeerMoreHover(int index) {
    if (index == hoveredMore) return;
    hoveredMore = index;
    if (mainWindow) InvalidateRect(mainWindow, nullptr, FALSE);
}

bool peerMoreHovered(size_t index) { return hoveredMore == int(index); }

// Draws the three-dot menu button in row-local coordinates.
void drawPeerMore(size_t index) {
    const RECT r = peerMoreRect(index), row = controls[FirstPeer + index].rect;
    const float x = float(r.left - row.left), y = float(r.top - row.top), size = float(r.right - r.left);
    const bool hot = peerMoreHovered(index);
    if (hot) fillRoundRect(x, y, size, size, pxf(10.0f), theme.btnHover, theme.ink, 0.0f, 0.0f);
    auto br = makeBrush(hot ? theme.ink : theme.muted);
    for (int i = -1; i <= 1; ++i)
        theme.drawingTarget()->FillEllipse(
            D2D1::Ellipse(D2D1::Point2F(x + size * 0.5f, y + size * 0.5f + float(i) * pxf(5.0f)), pxf(1.6f), pxf(1.6f)),
            br.Get());
}

void openPeerMenu(size_t index, int screenX, int screenY) {
    if (index >= peers.size()) return;
    const Peer peer = peers[index]; // the list can refresh while the menu is open
    enum { Action = 1, CopyLink, Edit };
    std::vector<PopupMenuItem> items;
    auto add = [&](UINT id, std::wstring label, MenuIcon icon) {
        PopupMenuItem item;
        item.id = id;
        item.label = std::move(label);
        item.icon = icon;
        items.push_back(std::move(item));
    };
    if (peer.available || peer.canWake)
        add(Action, peerActionLabel(peer), peer.available ? MenuIcon::Connect : MenuIcon::Wake);
    if (!peer.url.empty()) add(CopyLink, T(tv::i18n::Key::BtnCopyLink), MenuIcon::Link);
    add(Edit, T(tv::i18n::Key::DeviceEdit), MenuIcon::Edit);
    const UINT choice = showPopupMenu(mainWindow, screenX, screenY, items);
    if (!mainWindow || !IsWindow(mainWindow)) return;
    syncPeerMoreHover(-1);
    if (choice == Edit) {
        openPeerEditor(peer);
    } else if (choice == CopyLink) {
        copyTextToClipboard(peer.url);
        copiedPeerDns = peer.dns;
        SetTimer(mainWindow, 11, 1500, nullptr);
        InvalidateRect(mainWindow, nullptr, FALSE);
    } else if (choice == Action) {
        for (size_t i = 0; i < peers.size(); ++i)
            if (peers[i].dns == peer.dns && peers[i].id == peer.id) {
                activate(FirstPeer + int(i));
                break;
            }
    }
}

} // namespace panel_ui
