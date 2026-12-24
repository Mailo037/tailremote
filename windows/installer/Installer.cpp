#include "I18n.h"
#include "InstallerInternal.h"
#include "SetupError.h"
#include "updater/Updater.h"
#include "WinFs.h"
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <objbase.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cwchar>
#include <memory>
#include <optional>
#include <thread>

namespace {
using Microsoft::WRL::ComPtr;
namespace i18n = tv::i18n;
using namespace installer;

constexpr wchar_t kClassName[] = L"TailRemote.SetupWindow";
constexpr UINT kInstallDoneMsg = WM_APP + 1;
constexpr UINT_PTR kAnimTimerId = 1;

enum ControlId {
    IdClose = 10,
    IdRemoteUnlock = 11,
    IdDesktopShortcut = 12,
    IdChangeDir = 13,
    IdPrivacy = 14,
    IdCancel = 15,
    IdAction = 16
};

enum class Mode { Install, Uninstall };
enum class State { Ready, Working, Done, Error };

Mode gMode = Mode::Install;
State gState = State::Ready;
bool gOptRemoteUnlock = true;
bool gOptDesktopShortcut = false;
bool gWasUserHostRunning = false;
bool gAutoRelaunched = false;
float gAnimPhase = 0.0f;
std::wstring gInstallDir;
std::wstring gErrorMsg;
std::string gLang;
HWND gWnd = nullptr, gHot = nullptr;
HWND gCloseBtn = nullptr, gRemoteBtn = nullptr, gDesktopBtn = nullptr, gChangeBtn = nullptr,
     gPrivacyBtn = nullptr, gCancelBtn = nullptr, gActionBtn = nullptr;
int gDpi = 96, gTextScale = 100;
bool gDark = true, gHighContrast = false;
COLORREF cBg, cCard, cSurface2, cSurface3, cLine, cInk, cInk2, cMuted, cAccent, cAccentText, cAccentTint, cDanger, cDangerTint;
ComPtr<ID2D1Factory> gD2D;
ComPtr<ID2D1DCRenderTarget> gRT;
ComPtr<IDWriteFactory> gDW;
ComPtr<IDWriteTextFormat> gFmtBrand, gFmtTitle, gFmtSub, gFmtRegular, gFmtSemi, gFmtSmall, gFmtMono;

int px(int n) { return MulDiv(n, gDpi * gTextScale, 9600); }
float pxf(float n) { return n * float(gDpi * gTextScale) / 9600.0f; }
std::wstring T(i18n::Key k) { return i18n::tr(gLang, k); }

D2D1_COLOR_F d2dColor(COLORREF c, float a = 1.0f) {
    return D2D1::ColorF(GetRValue(c) / 255.0f, GetGValue(c) / 255.0f, GetBValue(c) / 255.0f, a);
}

ComPtr<ID2D1SolidColorBrush> makeBrush(COLORREF c, float a = 1.0f) {
    ComPtr<ID2D1SolidColorBrush> br;
    gRT->CreateSolidColorBrush(d2dColor(c, a), &br);
    return br;
}

ComPtr<ID2D1StrokeStyle> roundStroke() {
    ComPtr<ID2D1StrokeStyle> st;
    D2D1_STROKE_STYLE_PROPERTIES props = D2D1::StrokeStyleProperties(
        D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND);
    gD2D->CreateStrokeStyle(props, nullptr, 0, &st);
    return st;
}

void discardResources() {
    gRT.Reset();
}

void ensureD2D() {
    if (!gD2D) D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, gD2D.GetAddressOf());
    if (!gDW) DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                  reinterpret_cast<IUnknown **>(gDW.GetAddressOf()));
    if (!gRT && gD2D) {
        auto props = D2D1::RenderTargetProperties(
            D2D1_RENDER_TARGET_TYPE_DEFAULT,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), 96.0f, 96.0f);
        gD2D->CreateDCRenderTarget(&props, &gRT);
        if (gRT) {
            gRT->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            gRT->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
            if (gDW) {
                ComPtr<IDWriteRenderingParams> baseParams, customParams;
                if (SUCCEEDED(gDW->CreateRenderingParams(&baseParams)) && baseParams) {
                    if (SUCCEEDED(gDW->CreateCustomRenderingParams(
                            baseParams->GetGamma(),
                            0.0f,
                            baseParams->GetClearTypeLevel(),
                            baseParams->GetPixelGeometry(),
                            gDpi >= 144 ? DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC : DWRITE_RENDERING_MODE_NATURAL,
                            &customParams)) && customParams) {
                        gRT->SetTextRenderingParams(customParams.Get());
                    }
                }
            }
        }
    }
}

void initColors() {
    HIGHCONTRASTW hc{sizeof hc};
    SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof hc, &hc, 0);
    gHighContrast = (hc.dwFlags & HCF_HIGHCONTRASTON) != 0;
    gDark = !gHighContrast;
    auto pick = [&](int role, COLORREF token) { return gHighContrast ? GetSysColor(role) : token; };
    cBg         = pick(COLOR_WINDOW,        RGB(14, 14, 15));    // --bg #0e0e0f
    cCard       = pick(COLOR_WINDOW,        RGB(26, 26, 28));    // --s1 #1a1a1c
    cSurface2   = pick(COLOR_BTNFACE,       RGB(39, 39, 42));    // --s2 #27272a
    cSurface3   = pick(COLOR_BTNFACE,       RGB(52, 52, 56));    // --s3 #343438
    cLine       = pick(COLOR_WINDOWTEXT,    RGB(52, 52, 56));    // --s3 #343438
    cInk        = pick(COLOR_WINDOWTEXT,    RGB(241, 241, 242)); // --t1 #f1f1f2
    cInk2       = pick(COLOR_WINDOWTEXT,    RGB(178, 178, 182)); // --t2 ~72% ink
    cMuted      = pick(COLOR_GRAYTEXT,      RGB(150, 150, 154)); // --t3 ~60% ink
    cAccent     = pick(COLOR_HIGHLIGHT,     RGB(143, 180, 232)); // --accent #8fb4e8
    cAccentText = pick(COLOR_HIGHLIGHTTEXT, RGB(16, 17, 19));    // --accent-ink #101113
    cAccentTint = pick(COLOR_BTNFACE,       RGB(35, 42, 51));    // --accent-tint over --s1
    cDanger     = pick(COLOR_WINDOWTEXT,    RGB(229, 104, 106)); // --danger #e5686a
    cDangerTint = pick(COLOR_BTNFACE,       RGB(54, 29, 31));    // --danger-tint over --bg
}

void initFonts() {
    ensureD2D();
    DWORD sc = 100, sz = sizeof(sc);
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Accessibility", L"TextScaleFactor", RRF_RT_REG_DWORD,
                 nullptr, &sc, &sz);
    gTextScale = std::clamp<int>(sc, 100, 225);
    wchar_t locale[LOCALE_NAME_MAX_LENGTH]{};
    if (GetUserDefaultLocaleName(locale, ARRAYSIZE(locale)) == 0) {
        wcscpy_s(locale, L"en-US");
    }
    auto mk = [&](const wchar_t *fam, float pt, DWRITE_FONT_WEIGHT wt) {
        ComPtr<IDWriteTextFormat> f;
        gDW->CreateTextFormat(fam, nullptr, wt, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                              std::round(pxf(pt)), locale, &f);
        return f;
    };
    const wchar_t *uiFam = L"Segoe UI Variable Text";
    gFmtBrand = mk(uiFam, 14.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    if (!gFmtBrand) {
        uiFam = L"Segoe UI";
        gFmtBrand = mk(uiFam, 14.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    }
    gFmtTitle   = mk(uiFam, 18.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    gFmtSub     = mk(uiFam, 13.0f, DWRITE_FONT_WEIGHT_NORMAL);
    gFmtRegular = mk(uiFam, 13.5f, DWRITE_FONT_WEIGHT_NORMAL);
    gFmtSemi    = mk(uiFam, 13.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    gFmtSmall   = mk(uiFam, 12.0f, DWRITE_FONT_WEIGHT_MEDIUM);
    gFmtMono    = mk(L"Consolas", 12.0f, DWRITE_FONT_WEIGHT_NORMAL);
}

void fillRoundRect(float x, float y, float w, float h, float r, COLORREF fill, COLORREF edge,
                   float edgeAlpha = 0.0f, float stroke = 0.0f) {
    if (w <= 0 || h <= 0) return;
    D2D1_ROUNDED_RECT rr{D2D1::RectF(x, y, x + w, y + h), r, r};
    auto fbr = makeBrush(fill);
    gRT->FillRoundedRectangle(rr, fbr.Get());
    if (stroke > 0.0f && edgeAlpha > 0.0f) {
        D2D1_ROUNDED_RECT er{D2D1::RectF(x + 0.5f, y + 0.5f, x + w - 0.5f, y + h - 0.5f), r, r};
        auto ebr = makeBrush(edge, edgeAlpha);
        gRT->DrawRoundedRectangle(er, ebr.Get(), stroke);
    }
}

void drawText(const std::wstring &txt, IDWriteTextFormat *fmt, float x, float y, float w, float h,
              COLORREF col, DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING, bool wrap = false,
              DWRITE_PARAGRAPH_ALIGNMENT valign = DWRITE_PARAGRAPH_ALIGNMENT_CENTER) {
    if (!fmt || txt.empty() || w <= 0 || h <= 0) return;
    ComPtr<IDWriteTextLayout> lo;
    if (FAILED(gDW->CreateTextLayout(txt.c_str(), UINT32(txt.size()), fmt, w, h, &lo))) return;
    lo->SetTextAlignment(align);
    lo->SetParagraphAlignment(valign);
    lo->SetWordWrapping(wrap ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);
    if (!wrap) {
        DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
        ComPtr<IDWriteInlineObject> ell;
        gDW->CreateEllipsisTrimmingSign(fmt, &ell);
        lo->SetTrimming(&trim, ell.Get());
    }
    auto br = makeBrush(col);
    gRT->DrawTextLayout(D2D1::Point2F(x, y), lo.Get(), br.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
}

float measureWidth(const std::wstring &txt, IDWriteTextFormat *fmt) {
    if (!fmt || txt.empty()) return 0.0f;
    ComPtr<IDWriteTextLayout> lo;
    if (FAILED(gDW->CreateTextLayout(txt.c_str(), UINT32(txt.size()), fmt, 1200.0f, 80.0f, &lo))) return 0.0f;
    lo->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    DWRITE_TEXT_METRICS m{};
    lo->GetMetrics(&m);
    return m.widthIncludingTrailingWhitespace;
}

// Neutral Variant C monitor logo tile matching the Tauri Hub titlebar
void drawBrandTile(float x, float y, float size, float radius) {
    fillRoundRect(x, y, size, size, radius, cSurface2, cLine,
                  gHighContrast ? 1.0f : 0.0f, gHighContrast ? 1.0f : 0.0f);
    const float s = size / 24.0f;
    const float cx = x + size * 0.5f;
    const float cy = y + size * 0.5f;
    auto fillBr = makeBrush(cInk, 0.2f);
    auto strokeBr = makeBrush(cInk);
    auto st = roundStroke();
    const float sw = std::max(1.35f, 1.55f * s);
    D2D1_ROUNDED_RECT screen{
        D2D1::RectF(cx - 5.6f * s, cy - 4.6f * s, cx + 5.6f * s, cy + 2.8f * s),
        1.7f * s, 1.7f * s
    };
    gRT->FillRoundedRectangle(screen, fillBr.Get());
    gRT->DrawRoundedRectangle(screen, strokeBr.Get(), sw, st.Get());
    gRT->DrawLine(D2D1::Point2F(cx, cy + 2.9f * s), D2D1::Point2F(cx, cy + 5.1f * s), strokeBr.Get(), sw, st.Get());
    gRT->DrawLine(D2D1::Point2F(cx - 2.4f * s, cy + 5.1f * s), D2D1::Point2F(cx + 2.4f * s, cy + 5.1f * s),
                  strokeBr.Get(), sw, st.Get());
}

// Signature DESIGN.md toggle switch (--t1 track with dark knob when on)
void drawSwitch(float x, float y, bool on) {
    const float w = pxf(38.0f), h = pxf(22.0f), r = h * 0.5f;
    const float knob = pxf(16.0f), pad = pxf(3.0f);
    fillRoundRect(x, y, w, h, r, on ? cInk : cSurface3, cLine,
                  gHighContrast ? 1.0f : 0.0f, gHighContrast ? 1.0f : 0.0f);
    const float kx = on ? (x + w - pad - knob) : (x + pad);
    const float ky = y + pad;
    D2D1_ELLIPSE el{D2D1::Point2F(kx + knob * 0.5f, ky + knob * 0.5f), knob * 0.5f, knob * 0.5f};
    auto kbr = makeBrush(on ? cBg : cInk2);
    gRT->FillEllipse(el, kbr.Get());
}

void drawDoneBadge(float cx, float cy, bool destructive) {
    const float sz = pxf(40.0f);
    fillRoundRect(cx - sz * 0.5f, cy - sz * 0.5f, sz, sz, pxf(10.0f),
                  destructive ? cSurface2 : cAccentTint, cLine,
                  gHighContrast ? 1.0f : 0.0f, gHighContrast ? 1.0f : 0.0f);
    auto br = makeBrush(destructive ? cInk : cAccent);
    auto st = roundStroke();
    const float sw = std::max(1.8f, pxf(2.0f));
    gRT->DrawLine(D2D1::Point2F(cx - pxf(6.5f), cy + pxf(0.5f)),
                  D2D1::Point2F(cx - pxf(1.8f), cy + pxf(5.2f)), br.Get(), sw, st.Get());
    gRT->DrawLine(D2D1::Point2F(cx - pxf(1.8f), cy + pxf(5.2f)),
                  D2D1::Point2F(cx + pxf(7.0f), cy - pxf(4.8f)), br.Get(), sw, st.Get());
}

LRESULT CALLBACK hoverSubclass(HWND w, UINT msg, WPARAM a, LPARAM b, UINT_PTR, DWORD_PTR) {
    if (msg == WM_MOUSEMOVE && gHot != w) {
        HWND old = gHot;
        gHot = w;
        if (old) InvalidateRect(old, nullptr, FALSE);
        TRACKMOUSEEVENT tme{sizeof tme, TME_LEAVE, w, 0};
        TrackMouseEvent(&tme);
        InvalidateRect(w, nullptr, FALSE);
    }
    if ((msg == WM_MOUSELEAVE || msg == WM_NCDESTROY) && gHot == w) {
        gHot = nullptr;
        if (msg == WM_MOUSELEAVE) InvalidateRect(w, nullptr, FALSE);
    }
    return DefSubclassProc(w, msg, a, b);
}

HWND makeBtn(int id, const std::wstring &text) {
    HWND h = CreateWindowExW(0, L"BUTTON", text.c_str(), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                             0, 0, 1, 1, gWnd, (HMENU)(INT_PTR)id, GetModuleHandleW(nullptr), nullptr);
    SetWindowSubclass(h, hoverSubclass, 1, 0);
    return h;
}

void layoutControls() {
    RECT cr{};
    GetClientRect(gWnd, &cr);
    int cw = cr.right, ch = cr.bottom;
    MoveWindow(gCloseBtn, cw - px(44), px(9), px(34), px(30), TRUE);
    EnableWindow(gCloseBtn, gState != State::Working);

    const bool showOpts = (gMode == Mode::Install && gState == State::Ready);
    ShowWindow(gRemoteBtn, showOpts ? SW_SHOWNA : SW_HIDE);
    ShowWindow(gDesktopBtn, showOpts ? SW_SHOWNA : SW_HIDE);
    ShowWindow(gChangeBtn, showOpts ? SW_SHOWNA : SW_HIDE);
    if (showOpts) {
        const int rowX = px(26);
        const int rowW = cw - px(52);
        MoveWindow(gRemoteBtn, rowX, px(124), rowW, px(44), TRUE);
        MoveWindow(gDesktopBtn, rowX, px(170), rowW, px(44), TRUE);
        const int chgW = px(88);
        MoveWindow(gChangeBtn, cw - px(34) - chgW, px(226), chgW, px(36), TRUE);
    }

    const int actW = px(152), actH = px(38);
    const int footerY = ch - px(58);
    MoveWindow(gActionBtn, cw - px(20) - actW, footerY, actW, actH, TRUE);

    const bool showPrivacy = (gMode == Mode::Install);
    const bool showCancel = (gMode == Mode::Uninstall && gState == State::Ready);
    ShowWindow(gPrivacyBtn, showPrivacy ? SW_SHOWNA : SW_HIDE);
    ShowWindow(gCancelBtn, showCancel ? SW_SHOWNA : SW_HIDE);
    if (showPrivacy) {
        MoveWindow(gPrivacyBtn, px(20), footerY + px(4), std::max(px(120), cw - px(56) - actW), px(30), TRUE);
    }
    if (showCancel) {
        MoveWindow(gCancelBtn, px(20), footerY, px(112), actH, TRUE);
    }

    std::wstring actTxt =
        gState == State::Done    ? (gMode == Mode::Install ? T(i18n::Key::InstOpenBtn) : T(i18n::Key::InstCloseBtn))
        : gState == State::Error ? T(i18n::Key::InstCloseBtn)
        : gMode == Mode::Install ? T(i18n::Key::InstInstallBtn)
                                 : T(i18n::Key::InstUninstallBtn);
    SetWindowTextW(gActionBtn, actTxt.c_str());
    EnableWindow(gActionBtn, gState != State::Working);
    InvalidateRect(gWnd, nullptr, TRUE);
}

void pickInstallFolder() {
    ComPtr<IFileOpenDialog> dlg;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg)))) return;
    DWORD opts = 0;
    dlg->GetOptions(&opts);
    dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
    if (SUCCEEDED(dlg->Show(gWnd))) {
        ComPtr<IShellItem> item;
        if (SUCCEEDED(dlg->GetResult(&item))) {
            PWSTR path = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) && path) {
                std::wstring chosen(path);
                CoTaskMemFree(path);
                if (_wcsicmp(tv::fs::filename(chosen).c_str(), L"TailRemote") != 0)
                    chosen = tv::fs::join(chosen, L"TailRemote");
                std::wstring err;
                if (!isSafeInstallDir(chosen, err)) {
                    MessageBoxW(gWnd, err.c_str(), L"TailRemote Setup", MB_OK | MB_ICONWARNING);
                    return;
                }
                gInstallDir = chosen;
                InvalidateRect(gWnd, nullptr, FALSE);
            }
        }
    }
}

bool isUserHostRunning() {
    auto checkMutex = [](const wchar_t *name) {
        HANDLE m = OpenMutexW(SYNCHRONIZE, FALSE, name);
        if (m) {
            CloseHandle(m);
            return true;
        }
        return GetLastError() == ERROR_ACCESS_DENIED;
    };
    if (checkMutex(L"Local\\TailRemote.Host") || checkMutex(L"Local\\TailRemote.Tray"))
        return true;
    return FindWindowW(L"TailRemoteHost", nullptr) != nullptr;
}

void startWork() {
    if (gState == State::Working) return;
    gState = State::Working;
    gErrorMsg.clear();
    gAnimPhase = 0.0f;
    gWasUserHostRunning = (gMode == Mode::Install) && isUserHostRunning();
    gAutoRelaunched = false;
    SetTimer(gWnd, kAnimTimerId, 16, nullptr);
    layoutControls();

    HWND owner = gWnd;
    bool uninstall = (gMode == Mode::Uninstall);
    std::wstring dir = gInstallDir;
    bool svc = gOptRemoteUnlock;
    bool desk = gOptDesktopShortcut;

    std::thread([owner, uninstall, dir, svc, desk] {
        struct ComGuard {
            HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
            ~ComGuard() {
                if (SUCCEEDED(hr)) CoUninitialize();
            }
        } comGuard;
        bool ok = false;
        std::wstring err;
        if (isElevated()) {
            uint32_t code = 0;
            ok = uninstall ? performUninstall(err, &code) : performInstall(dir, svc, desk, err, &code);
            if (!ok && err.empty() && code != 0) err = tv::formatSetupError(code, uninstall);
        } else {
            ok = runElevatedSetupWorker(owner, uninstall, dir, svc, desk, err);
        }
        auto *errPtr = err.empty() ? nullptr : new std::wstring(err);
        if (!PostMessageW(owner, kInstallDoneMsg, ok ? 1 : 0, reinterpret_cast<LPARAM>(errPtr)))
            delete errPtr;
    }).detach();
}

void paintWindow() {
    ensureD2D();
    PAINTSTRUCT ps{};
    HDC dc = BeginPaint(gWnd, &ps);
    RECT cr{};
    GetClientRect(gWnd, &cr);
    int cw = std::max(1L, cr.right), ch = std::max(1L, cr.bottom);
    HDC mem = CreateCompatibleDC(dc);
    HBITMAP bmp = CreateCompatibleBitmap(dc, cw, ch);
    auto oldBmp = SelectObject(mem, bmp);

    if (gRT) {
        RECT lr{0, 0, cw, ch};
        gRT->BindDC(mem, &lr);
        gRT->BeginDraw();
        gRT->SetTransform(D2D1::Matrix3x2F::Identity());
        gRT->Clear(d2dColor(cBg));

        if (gHighContrast) {
            auto borderBr = makeBrush(cLine, 1.0f);
            gRT->DrawRectangle(D2D1::RectF(0.5f, 0.5f, float(cw) - 0.5f, float(ch) - 0.5f), borderBr.Get(), 1.0f);
        }

        // Titlebar matching Tauri Hub: neutral 24x24 brand tile + "TailRemote" + vX.Y.Z badge
        drawBrandTile(pxf(18.0f), pxf(12.0f), pxf(24.0f), pxf(6.0f));
        const std::wstring brandStr = L"TailRemote";
        drawText(brandStr, gFmtBrand.Get(), pxf(52.0f), pxf(12.0f), pxf(120.0f), pxf(24.0f), cInk);
        const float brandW = measureWidth(brandStr, gFmtBrand.Get());
        const std::wstring verBadge = L"v" + gVersion;
        const float verW = measureWidth(verBadge, gFmtSmall.Get()) + pxf(16.0f);
        const float verX = pxf(52.0f) + brandW + pxf(10.0f);
        fillRoundRect(verX, pxf(12.0f), verW, pxf(24.0f), pxf(6.0f), cCard, cLine,
                      gHighContrast ? 1.0f : 0.0f, gHighContrast ? 1.0f : 0.0f);
        drawText(verBadge, gFmtSmall.Get(), verX, pxf(12.0f), verW, pxf(24.0f), cMuted,
                 DWRITE_TEXT_ALIGNMENT_CENTER);

        // Page title & subtitle
        const std::wstring heading =
            gMode == Mode::Install ? L"TailRemote" : T(i18n::Key::InstUninstallTitle);
        drawText(heading, gFmtTitle.Get(), pxf(20.0f), pxf(56.0f), float(cw) - pxf(40.0f), pxf(26.0f), cInk);
        if (gMode == Mode::Install) {
            drawText(T(i18n::Key::InstSubtitle), gFmtSub.Get(), pxf(20.0f), pxf(84.0f),
                     float(cw) - pxf(40.0f), pxf(20.0f), cMuted);
        }

        // Main flat --s1 card (--radius: 16px, zero borders, zero dividers)
        const float cardX = pxf(20.0f);
        const float cardY = gMode == Mode::Install ? pxf(116.0f) : pxf(96.0f);
        const float cardW = float(cw) - pxf(40.0f);
        const float cardH = gMode == Mode::Install ? pxf(160.0f) : pxf(144.0f);
        fillRoundRect(cardX, cardY, cardW, cardH, pxf(16.0f), cCard, cLine,
                      gHighContrast ? 1.0f : 0.0f, gHighContrast ? 1.0f : 0.0f);

        if (gState == State::Ready) {
            if (gMode == Mode::Install) {
                // Recessed folder field sitting cleanly to the left of the "Ändern..." button
                const float fieldX = pxf(34.0f);
                const float fieldY = pxf(226.0f);
                const float fieldW = float(cw) - pxf(34.0f) - pxf(88.0f) - pxf(8.0f) - fieldX;
                const float fieldH = pxf(36.0f);
                fillRoundRect(fieldX, fieldY, fieldW, fieldH, pxf(10.0f), cBg, cLine,
                              gHighContrast ? 1.0f : 0.0f, gHighContrast ? 1.0f : 0.0f);
                drawText(gInstallDir, gFmtMono.Get(), fieldX + pxf(12.0f), fieldY,
                         fieldW - pxf(24.0f), fieldH, cMuted);
            } else {
                // Uninstall ready view: cleanly wrapped body text + recessed install path box
                drawText(T(i18n::Key::InstUninstallBody), gFmtRegular.Get(),
                         cardX + pxf(18.0f), cardY + pxf(18.0f),
                         cardW - pxf(36.0f), pxf(64.0f), cInk2,
                         DWRITE_TEXT_ALIGNMENT_LEADING, true, DWRITE_PARAGRAPH_ALIGNMENT_NEAR);

                const float fieldX = cardX + pxf(18.0f);
                const float fieldY = cardY + cardH - pxf(52.0f);
                const float fieldW = cardW - pxf(36.0f);
                const float fieldH = pxf(36.0f);
                fillRoundRect(fieldX, fieldY, fieldW, fieldH, pxf(10.0f), cBg, cLine,
                              gHighContrast ? 1.0f : 0.0f, gHighContrast ? 1.0f : 0.0f);
                drawText(gInstallDir, gFmtMono.Get(), fieldX + pxf(12.0f), fieldY,
                         fieldW - pxf(24.0f), fieldH, cMuted);
            }
        } else if (gState == State::Working) {
            const float centerY = cardY + cardH * 0.5f;
            const std::wstring msg =
                gMode == Mode::Install ? T(i18n::Key::InstInstalling) : T(i18n::Key::InstUninstalling);
            drawText(msg, gFmtSemi.Get(), cardX + pxf(24.0f), centerY - pxf(28.0f),
                     cardW - pxf(48.0f), pxf(24.0f), cInk, DWRITE_TEXT_ALIGNMENT_CENTER);
            const float trackX = cardX + pxf(48.0f);
            const float trackW = cardW - pxf(96.0f);
            const float trackH = pxf(6.0f);
            const float trackY = centerY + pxf(10.0f);
            fillRoundRect(trackX, trackY, trackW, trackH, pxf(3.0f), cBg, cLine, 0.0f, 0.0f);
            const float barW = trackW * 0.34f;
            const float t = 0.5f - 0.5f * std::cos(gAnimPhase);
            const float barX = trackX + (trackW - barW) * t;
            const COLORREF barCol = gMode == Mode::Uninstall ? cDanger : cAccent;
            fillRoundRect(barX, trackY, barW, trackH, pxf(3.0f), barCol, barCol, 0.0f, 0.0f);
        } else if (gState == State::Done) {
            const float centerY = cardY + cardH * 0.5f;
            drawDoneBadge(cardX + cardW * 0.5f, centerY - pxf(18.0f), gMode == Mode::Uninstall);
            const std::wstring msg =
                gMode == Mode::Install ? T(i18n::Key::InstDoneTitle) : T(i18n::Key::InstUninstallDone);
            drawText(msg, gFmtSemi.Get(), cardX + pxf(24.0f), centerY + pxf(12.0f),
                     cardW - pxf(48.0f), pxf(26.0f), cInk, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else if (gState == State::Error) {
            drawText(gErrorMsg, gFmtRegular.Get(), cardX + pxf(20.0f), cardY + pxf(18.0f),
                     cardW - pxf(40.0f), cardH - pxf(36.0f), cDanger, DWRITE_TEXT_ALIGNMENT_CENTER, true);
        }

        if (gRT->EndDraw() == D2DERR_RECREATE_TARGET) discardResources();
    }

    BitBlt(dc, 0, 0, cw, ch, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(mem);
    EndPaint(gWnd, &ps);
}

void drawButtonItem(const DRAWITEMSTRUCT &d) {
    ensureD2D();
    if (!gRT) return;
    RECT r = d.rcItem;
    int bw = std::max(1L, r.right - r.left), bh = std::max(1L, r.bottom - r.top);
    HDC mem = CreateCompatibleDC(d.hDC);
    HBITMAP bmp = CreateCompatibleBitmap(d.hDC, bw, bh);
    auto oldBmp = SelectObject(mem, bmp);
    RECT lr{0, 0, bw, bh};

    gRT->BindDC(mem, &lr);
    gRT->BeginDraw();
    gRT->SetTransform(D2D1::Matrix3x2F::Identity());

    const bool hot = (d.hwndItem == gHot);
    const bool pressed = (d.itemState & ODS_SELECTED) != 0;
    const bool enabled = !(d.itemState & ODS_DISABLED);

    wchar_t txtBuf[256]{};
    GetWindowTextW(d.hwndItem, txtBuf, ARRAYSIZE(txtBuf));
    std::wstring txt(txtBuf);

    if (d.CtlID == IdClose) {
        gRT->Clear(d2dColor(cBg));
        if (enabled && (hot || pressed)) {
            fillRoundRect(0.0f, 0.0f, float(bw), float(bh), pxf(6.0f), cDangerTint, cLine, 0.0f, 0.0f);
        }
        auto br = makeBrush(!enabled ? cSurface3 : (hot || pressed) ? cDanger : cInk2);
        auto st = roundStroke();
        const float cx = float(bw) * 0.5f, cy = float(bh) * 0.5f, rad = pxf(4.2f);
        gRT->DrawLine(D2D1::Point2F(cx - rad, cy - rad), D2D1::Point2F(cx + rad, cy + rad), br.Get(), pxf(1.45f), st.Get());
        gRT->DrawLine(D2D1::Point2F(cx + rad, cy - rad), D2D1::Point2F(cx - rad, cy + rad), br.Get(), pxf(1.45f), st.Get());
    } else if (d.CtlID == IdRemoteUnlock || d.CtlID == IdDesktopShortcut) {
        gRT->Clear(d2dColor(cCard));
        const bool checked = (d.CtlID == IdRemoteUnlock) ? gOptRemoteUnlock : gOptDesktopShortcut;
        if (hot || pressed) {
            fillRoundRect(0.0f, 0.0f, float(bw), float(bh), pxf(10.0f), cSurface2, cLine, 0.0f, 0.0f);
        }
        const float swW = pxf(38.0f), swH = pxf(22.0f);
        const float swX = float(bw) - pxf(8.0f) - swW;
        const float swY = (float(bh) - swH) * 0.5f;
        drawText(txt, gFmtRegular.Get(), pxf(8.0f), 0.0f, swX - pxf(16.0f), float(bh), cInk);
        drawSwitch(swX, swY, checked);
    } else if (d.CtlID == IdChangeDir) {
        gRT->Clear(d2dColor(cCard));
        fillRoundRect(0.0f, 0.0f, float(bw), float(bh), pxf(10.0f), (hot || pressed) ? cSurface3 : cSurface2,
                      cLine, gHighContrast ? 1.0f : 0.0f, gHighContrast ? 1.0f : 0.0f);
        drawText(txt, gFmtSemi.Get(), 0.0f, 0.0f, float(bw), float(bh), cInk, DWRITE_TEXT_ALIGNMENT_CENTER);
    } else if (d.CtlID == IdPrivacy) {
        gRT->Clear(d2dColor(cBg));
        drawText(txt, gFmtSmall.Get(), 0.0f, 0.0f, float(bw), float(bh), hot ? cInk : cMuted);
    } else if (d.CtlID == IdCancel) {
        gRT->Clear(d2dColor(cBg));
        fillRoundRect(0.0f, 0.0f, float(bw), float(bh), pxf(10.0f), (hot || pressed) ? cSurface3 : cSurface2,
                      cLine, gHighContrast ? 1.0f : 0.0f, gHighContrast ? 1.0f : 0.0f);
        drawText(txt, gFmtSemi.Get(), 0.0f, 0.0f, float(bw), float(bh), cInk, DWRITE_TEXT_ALIGNMENT_CENTER);
    } else if (d.CtlID == IdAction) {
        gRT->Clear(d2dColor(cBg));
        const bool destructive = (gMode == Mode::Uninstall && gState == State::Ready);
        if (!enabled) {
            fillRoundRect(0.0f, 0.0f, float(bw), float(bh), pxf(10.0f), cSurface2, cLine, 0.0f, 0.0f);
            drawText(txt, gFmtSemi.Get(), 0.0f, 0.0f, float(bw), float(bh), cMuted, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else if (destructive) {
            fillRoundRect(0.0f, 0.0f, float(bw), float(bh), pxf(10.0f), (hot || pressed) ? cDangerTint : cSurface2,
                          cLine, gHighContrast ? 1.0f : 0.0f, gHighContrast ? 1.0f : 0.0f);
            drawText(txt, gFmtSemi.Get(), 0.0f, 0.0f, float(bw), float(bh), cDanger, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            COLORREF fill = (hot || pressed) ? RGB(156, 190, 238) : cAccent;
            if (gHighContrast) fill = cAccent;
            fillRoundRect(0.0f, 0.0f, float(bw), float(bh), pxf(10.0f), fill, cLine, 0.0f, 0.0f);
            drawText(txt, gFmtSemi.Get(), 0.0f, 0.0f, float(bw), float(bh), cAccentText, DWRITE_TEXT_ALIGNMENT_CENTER);
        }
    }

    if (gRT->EndDraw() == D2DERR_RECREATE_TARGET) discardResources();
    BitBlt(d.hDC, r.left, r.top, bw, bh, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(mem);
}

LRESULT CALLBACK wndProc(HWND w, UINT msg, WPARAM a, LPARAM b) {
    switch (msg) {
    case WM_CREATE: {
        gWnd = w;
        gDpi = GetDpiForWindow(w);
        initColors();
        initFonts();
        BOOL dark = gDark ? TRUE : FALSE;
        DwmSetWindowAttribute(w, 20, &dark, sizeof dark);
        DWORD corner = 2;
        DwmSetWindowAttribute(w, 33, &corner, sizeof corner);
        COLORREF border = gHighContrast ? cLine : 0xFFFFFFFE; // DWMWA_COLOR_NONE
        DwmSetWindowAttribute(w, 34, &border, sizeof border);

        gCloseBtn   = makeBtn(IdClose, L"");
        gRemoteBtn  = makeBtn(IdRemoteUnlock, T(i18n::Key::InstRemoteUnlockOpt));
        gDesktopBtn = makeBtn(IdDesktopShortcut, T(i18n::Key::InstDesktopShortcutOpt));
        gChangeBtn  = makeBtn(IdChangeDir, T(i18n::Key::InstChangeFolder));
        gPrivacyBtn = makeBtn(IdPrivacy, T(i18n::Key::InstPrivacyLink));
        gCancelBtn  = makeBtn(IdCancel, T(i18n::Key::VddCancelBtn));
        gActionBtn  = makeBtn(IdAction, T(i18n::Key::InstInstallBtn));
        layoutControls();
        return 0;
    }
    case WM_NCHITTEST: {
        LRESULT hit = DefWindowProcW(w, msg, a, b);
        return hit == HTCLIENT ? HTCAPTION : hit;
    }
    case WM_TIMER:
        if (a == kAnimTimerId && gState == State::Working) {
            gAnimPhase += 0.06f;
            if (gAnimPhase > 6.2831853f) gAnimPhase -= 6.2831853f;
            InvalidateRect(w, nullptr, FALSE);
            return 0;
        }
        break;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        paintWindow();
        return 0;
    case WM_DRAWITEM:
        drawButtonItem(*(DRAWITEMSTRUCT *)b);
        return TRUE;
    case WM_DPICHANGED: {
        gDpi = HIWORD(a);
        initFonts();
        auto r = reinterpret_cast<const RECT *>(b);
        SetWindowPos(w, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER);
        layoutControls();
        return 0;
    }
    case kInstallDoneMsg: {
        KillTimer(w, kAnimTimerId);
        bool ok = a != 0;
        std::unique_ptr<std::wstring> err(reinterpret_cast<std::wstring *>(b));
        if (ok) {
            gState = State::Done;
            if (gMode == Mode::Install && gWasUserHostRunning && !gAutoRelaunched) {
                auto app = tv::fs::join(gInstallDir, L"TailRemote.exe");
                if (tv::fs::exists(app)) {
                    gAutoRelaunched = true;
                    ShellExecuteW(nullptr, L"open", app.c_str(), L"--tray", gInstallDir.c_str(), SW_SHOWNORMAL);
                }
            }
        } else if (err && *err == L"CANCELLED") {
            gState = State::Ready;
        } else {
            gState = State::Error;
            gErrorMsg = err ? *err : (gMode == Mode::Uninstall ? L"Uninstall could not be completed." : L"Installation could not be completed.");
        }
        layoutControls();
        return 0;
    }
    case WM_COMMAND: {
        if (HIWORD(a) != BN_CLICKED) break;
        int id = LOWORD(a);
        if ((id == IdClose || id == IdCancel) && gState != State::Working) {
            DestroyWindow(w);
            return 0;
        }
        if (id == IdRemoteUnlock && gState == State::Ready) {
            gOptRemoteUnlock = !gOptRemoteUnlock;
            InvalidateRect(gRemoteBtn, nullptr, FALSE);
            return 0;
        }
        if (id == IdDesktopShortcut && gState == State::Ready) {
            gOptDesktopShortcut = !gOptDesktopShortcut;
            InvalidateRect(gDesktopBtn, nullptr, FALSE);
            return 0;
        }
        if (id == IdChangeDir && gState == State::Ready) {
            pickInstallFolder();
            return 0;
        }
        if (id == IdPrivacy) {
            ShellExecuteW(w, L"open", L"https://github.com/Mailo037/tailremote/blob/main/SECURITY.md#release-integrity--privacy", nullptr, nullptr, SW_SHOWNORMAL);
            return 0;
        }
        if (id == IdAction) {
            if (gState == State::Done) {
                if (gMode == Mode::Install) {
                    auto app = tv::fs::join(gInstallDir, L"TailRemote.exe");
                    if (tv::fs::exists(app))
                        ShellExecuteW(nullptr, L"open", app.c_str(), nullptr, gInstallDir.c_str(), SW_SHOWNORMAL);
                }
                DestroyWindow(w);
            } else if (gState == State::Error) {
                DestroyWindow(w);
            } else if (gState == State::Ready) {
                startWork();
            }
            return 0;
        }
        break;
    }
    case WM_DESTROY:
        KillTimer(w, kAnimTimerId);
        discardResources();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(w, msg, a, b);
}

} // namespace

int installer::runInstaller(HINSTANCE instance, int show) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    gLang = i18n::detectSystemLanguage();
    gVersion = i18n::toWide(tv::updater::currentVersion());
    gInstallDir = defaultInstallDir();

    InstallerLaunchArgs args = parseInstallerCommandLine(gInstallDir, gLang);
    if (args.uninstall) gMode = Mode::Uninstall;
    if (auto rc = runInstallerWorkerOrSilent(args, gInstallDir)) {
        CoUninitialize();
        return *rc;
    }

    WNDCLASSW wc{};
    wc.lpfnWndProc = wndProc;
    wc.hInstance = instance;
    wc.lpszClassName = kClassName;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(101));
    RegisterClassW(&wc);

    gDpi = GetDpiForSystem();
    DWORD sc = 100, sz = sizeof(sc);
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Accessibility", L"TextScaleFactor", RRF_RT_REG_DWORD,
                 nullptr, &sc, &sz);
    gTextScale = std::clamp<int>(sc, 100, 225);

    int w = px(500), h = px(gMode == Mode::Uninstall ? 316 : 352);
    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    int x = work.left + (work.right - work.left - w) / 2;
    int y = work.top + (work.bottom - work.top - h) / 2;

    HWND hwnd = CreateWindowExW(0, kClassName, L"TailRemote Setup", WS_POPUP | WS_VISIBLE | WS_CLIPCHILDREN,
                                x, y, w, h, nullptr, nullptr, instance, nullptr);
    if (!hwnd) { CoUninitialize(); return 1; }
    ShowWindow(hwnd, show);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE && gState != State::Working) {
            DestroyWindow(hwnd);
            continue;
        }
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    discardResources();
    gFmtBrand.Reset(); gFmtTitle.Reset(); gFmtSub.Reset(); gFmtRegular.Reset(); gFmtSemi.Reset(); gFmtSmall.Reset(); gFmtMono.Reset();
    gDW.Reset(); gD2D.Reset();
    CoUninitialize();
    return 0;
}
