#include "PanelState.h"
#include <cstdio>

namespace panel_ui {

void drawControl(int id) {
    const auto &control = controls[id];
    if (!control.visible) return;
    const RECT r = control.rect;
    if (control.scrollable && (r.bottom <= px(kHeaderH) || r.top >= px(height - kFooterH))) return;
    auto *rt = theme.hwndRT.Get();
    rt->SetTransform(D2D1::Matrix3x2F::Translation(float(r.left), float(r.top)));
    const int bw = r.right - r.left, bh = r.bottom - r.top;
    bool enabled = control.enabled;
    bool hot = (hovered == id) && enabled;
    bool pressed = (pressedControl == id) && hot;

    if (id == SectionLabel || id == HostLabel || id == HintLabel ||
        id == DirectTitle || id == DirectSubtitle || id == NoInterface ||
        id == PeersTitle || id == EmptyLabel) {
        IDWriteTextFormat *fmt = id == HostLabel || id == DirectTitle         ? fmtHost.Get()
                                 : id == SectionLabel || id == PeersTitle    ? fmtMedium.Get()
                                 : id == DirectSubtitle || id == NoInterface ? fmtSmall.Get()
                                                                                        : fmtRegular.Get();
        bool isErrHint = (id == HintLabel && (tailscaleNeedsAction() ? tailscaleTurnOnFailed()
                                              : model.url.empty() && !model.networkError.empty() &&
                                                    !tailscaleSettling())) ||
                         (id == DirectSubtitle && !model.directError.empty());
        COLORREF col = id == HostLabel || id == DirectTitle ? ink
                       : isErrHint                                                         ? warnOrange
                                                                                           : muted;
        const std::wstring state = id == HostLabel ? tailscaleStateLabel() : std::wstring();
        if (state.empty()) {
            drawText(controls[id].text, fmt, 0.0f, 0.0f, float(bw), float(bh), col);
        } else {
            // Name followed by a quiet "Tailscale on/off" status; a long name is shortened first.
            const float dotR = pxf(3.0f), gap = pxf(12.0f);
            const float stateW = dotR * 2.0f + pxf(5.0f) + measureTextWidth(state, fmtSmall.Get()) + pxf(2.0f);
            const float nameW = std::min(measureTextWidth(controls[id].text, fmt) + pxf(1.0f),
                                         std::max(pxf(40.0f), float(bw) - stateW - gap));
            drawText(controls[id].text, fmt, 0.0f, 0.0f, nameW, float(bh), col);
            const float x = nameW + gap;
            auto dot = makeBrush(tailscaleIsOn() ? ink : muted);
            rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + dotR, float(bh) * 0.5f + pxf(1.0f)), dotR, dotR), dot.Get());
            const float textX = x + dotR * 2.0f + pxf(5.0f);
            drawText(state, fmtSmall.Get(), textX, pxf(1.0f), std::max(1.0f, float(bw) - textX), float(bh), muted);
        }
    } else if (id == TabTailscale || id == TabDirect) {
        bool isTs = (id == TabTailscale);
        bool selected = (isTs && shareTab == ShareTab::Tailscale) || (!isTs && shareTab == ShareTab::Direct);
        if (!selected && hot) {
            fillRoundRect(0.0f, 0.0f, float(bw), float(bh), pxf(6.0f), tint, line, 0.0f, 0.0f);
        }
        std::wstring label = isTs ? L"Tailscale" : L"LAN / VPN";
        auto *tf = selected ? fmtTabSemiBold.Get() : fmtTabMedium.Get();
        drawText(label, tf, 0.0f, 0.0f, float(bw), float(bh), selected ? ink : muted, DWRITE_TEXT_ALIGNMENT_CENTER);
    } else if (id == DirToggle) {
        drawToggleSwitch(0.0f, 0.0f, float(bw), float(bh), toggleAnim, hot, enabled);
    } else if (id == DirPortPill) {
        auto text = controls[DirPortPill].text;
        auto *tf = fmtSmall.Get();
        float tw = measureTextWidth(text, tf);
        float pillW = std::min(float(bw), tw + pxf(14.0f));
        float pillH = float(bh) - pxf(1.0f);
        // Quiet text next to the title; the button surface only appears on hover.
        if (hot || pressed || highContrast) {
            fillRoundRect(0.0f, pxf(0.5f), pillW, pillH, pxf(6.0f), pressed ? segSelected : tint, line,
                          highContrast ? 1.0f : 0.0f, highContrast ? 1.0f : 0.0f);
        }
        drawText(text, tf, 0.0f, 0.0f, pillW, float(bh), hot ? ink : muted, DWRITE_TEXT_ALIGNMENT_CENTER);
    } else if (id == DirAddrCombo) {
        COLORREF fill = !enabled ? bg : pressed ? segSelected : hot ? btnHover : tint;
        fillRoundRect(0.0f, 0.0f, float(bw), float(bh), pxf(10.0f), fill, line, highContrast ? 1.0f : 0.0f,
                      highContrast ? 1.0f : 0.0f);
        drawText(controls[DirAddrCombo].text, fmtRegular.Get(), pxf(10.0f), 0.0f, float(bw) - pxf(28.0f), float(bh),
                 enabled ? ink : muted);
        // Subtle downward chevron on right
        auto br = makeBrush(muted);
        auto st = roundStroke();
        float sw = std::max(1.25f, pxf(1.35f));
        float cx = float(bw) - pxf(14.0f), cy = float(bh) * 0.5f;
        rt->DrawLine(D2D1::Point2F(cx - pxf(3.4f), cy - pxf(1.6f)), D2D1::Point2F(cx, cy + pxf(2.0f)), br.Get(),
                        sw, st.Get());
        rt->DrawLine(D2D1::Point2F(cx, cy + pxf(2.0f)), D2D1::Point2F(cx + pxf(3.4f), cy - pxf(1.6f)), br.Get(),
                        sw, st.Get());
    } else if (id == TsPower) {
        // Accent fill: nothing works over Tailscale until the user presses this.
        const COLORREF fg = enabled ? accentText : muted;
        fillRoundRect(0.0f, 0.0f, float(bw), float(bh), pxf(10.0f),
                      !enabled ? tint : (hot && !pressed) ? theme.accentHover : accent, line, highContrast ? 1.0f : 0.0f, highContrast ? 1.0f : 0.0f);
        const float tw = measureTextWidth(control.text, fmtSemiBold.Get());
        const float iconW = pxf(16.0f), gap = pxf(6.0f);
        const float x = std::max(pxf(8.0f), (float(bw) - iconW - gap - tw) * 0.5f);
        drawMenuIcon(tailscaleButtonIcon(), x + iconW * 0.5f, float(bh) * 0.5f, iconW, fg);
        drawText(control.text, fmtSemiBold.Get(), x + iconW + gap, 0.0f, tw + pxf(2.0f), float(bh), fg);
    } else if (id == TsOpenConsole) {
        COLORREF fill = (hot && !pressed) ? theme.accentHover : accent;
        fillRoundRect(0.0f, 0.0f, float(bw), float(bh), pxf(10.0f), fill, line, highContrast ? 1.0f : 0.0f,
                      highContrast ? 1.0f : 0.0f);
        auto name = controls[TsOpenConsole].text;
        float tw = measureTextWidth(name, fmtSemiBold.Get());
        float gap = pxf(6.0f), arrowW = pxf(10.0f);
        float totalW = tw + gap + arrowW;
        float startX = std::max(pxf(10.0f), (float(bw) - totalW) * 0.5f);
        COLORREF fg = accentText;
        drawText(name, fmtSemiBold.Get(), startX, 0.0f, tw + pxf(2.0f), float(bh), fg);
        drawArrowUpRight(startX + tw + gap + arrowW * 0.5f, float(bh) * 0.5f, fg);
    } else if (id == TsCopyAiBtn || id == DirCopyAiBtn) {
        const bool isCopied = (id == TsCopyAiBtn) ? tsAiCopied : dirAiCopied;
        COLORREF fill = isCopied ? segSelected
                        : pressed ? segSelected
                        : hot     ? btnHover
                                  : tint;
        fillRoundRect(0.0f, 0.0f, float(bw), float(bh), pxf(10.0f), fill, line, highContrast ? 1.0f : 0.0f,
                      highContrast ? 1.0f : 0.0f);
        auto name = controls[id].text;
        float tw = measureTextWidth(name, fmtSemiBold.Get());
        COLORREF fg = ink;
        if (isCopied) {
            float gap = pxf(6.0f), iconW = pxf(10.0f);
            float totalW = iconW + gap + tw;
            float startX = std::max(pxf(10.0f), (float(bw) - totalW) * 0.5f);
            drawCheckIcon(startX + iconW * 0.5f, float(bh) * 0.5f, accent);
            drawText(name, fmtSemiBold.Get(), startX + iconW + gap, 0.0f, tw + pxf(2.0f), float(bh), fg);
        } else {
            drawText(name, fmtSemiBold.Get(), pxf(8.0f), 0.0f, float(bw) - pxf(16.0f), float(bh), fg,
                     DWRITE_TEXT_ALIGNMENT_CENTER);
        }
    } else if (id == DirResetBtn) {
        COLORREF dangerRed = RGB(229, 104, 106);
        COLORREF fill = !enabled ? bg : pressed ? segSelected : hot ? btnHover : tint;
        fillRoundRect(0.0f, 0.0f, float(bw), float(bh), pxf(10.0f), fill, line, highContrast ? 1.0f : 0.0f,
                      highContrast ? 1.0f : 0.0f);
        drawRotateIcon(float(bw) * 0.5f, float(bh) * 0.5f, !enabled ? muted : (hot || pressed) ? dangerRed : ink);
    } else if (id == ViewerAccess) {
        const bool waiting = std::any_of(model.viewers.begin(), model.viewers.end(),
            [](const Viewer &v) { return v.role == "ask"; });
        const auto fill = pressed ? segSelected : hot ? btnHover : tint;
        fillRoundRect(0, 0, float(bw), float(bh), pxf(6), fill, line, highContrast ? 1.0f : 0.0f,
                      highContrast ? 1.0f : 0.0f);
        const float dotR = pxf(3.0f), dotSpace = waiting ? dotR * 2.0f + pxf(6.0f) : 0.0f;
        const float textW = measureTextWidth(control.text, fmtSmall.Get());
        const float x = std::max(pxf(6.0f), (float(bw) - textW - dotSpace) * 0.5f);
        if (waiting) {
            auto dot = makeBrush(accent);
            rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + dotR, float(bh) * 0.5f), dotR, dotR), dot.Get());
        }
        drawText(control.text, fmtSmall.Get(), x + dotSpace, 0, float(bw) - x - dotSpace, float(bh),
                 enabled ? ink : muted);
    } else if (isAccessPageControl(id)) {
        drawAccessControl(id, float(bw), float(bh), hot, pressed);
    } else if (id == StatusLabel) {
        auto text = controls[StatusLabel].text;
        bool ok = (!model.url.empty() || model.directEnabled) && model.displays > 0;
        bool hasConn = ok && model.connections > 0;
        const bool ready = ok && !model.url.empty() && !tailscaleNeedsAction();
        COLORREF dotCol = hasConn ? accent : ready ? ink : muted;
        COLORREF textCol = hasConn ? ink : muted;
        float dotR = pxf(3.2f);
        auto dotBr = makeBrush(dotCol);
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(dotR + pxf(1.0f), float(bh) * 0.5f), dotR, dotR), dotBr.Get());
        drawText(text, fmtSmall.Get(), dotR * 2.0f + pxf(8.0f), 0.0f,
                 std::max(1.0f, float(bw) - (dotR * 2.0f + pxf(8.0f))), float(bh), textCol);
    } else if (id == WinMinBtn || id == WinCloseBtn) {
        bool isClose = (id == WinCloseBtn);
        if (hot || pressed) {
            COLORREF fill = isClose ? RGB(229, 104, 106)
                                    : (pressed ? segSelected : tint);
            fillRoundRect(pxf(1.0f), pxf(1.0f), float(bw) - pxf(2.0f), float(bh) - pxf(2.0f), pxf(6.0f), fill, fill,
                          0.0f, 0.0f);
        }
        COLORREF glyphCol = (isClose && (hot || pressed)) ? RGB(16, 17, 19) : (hot ? ink : muted);
        auto br = makeBrush(glyphCol);
        auto st = roundStroke();
        float sw = std::max(1.2f, pxf(1.25f));
        float cx = float(bw) * 0.5f, cy = float(bh) * 0.5f;
        if (isClose) {
            float r = pxf(4.4f);
            rt->DrawLine(D2D1::Point2F(cx - r, cy - r), D2D1::Point2F(cx + r, cy + r), br.Get(), sw, st.Get());
            rt->DrawLine(D2D1::Point2F(cx + r, cy - r), D2D1::Point2F(cx - r, cy + r), br.Get(), sw, st.Get());
        } else {
            float r = pxf(4.8f);
            rt->DrawLine(D2D1::Point2F(cx - r, cy), D2D1::Point2F(cx + r, cy), br.Get(), sw, st.Get());
        }
    } else if (id == FooterVersion) {
        const bool isInFlight = dialogs.updateApplyBusy || model.updateState == "downloading" ||
                                model.updateState == "verifying" || model.updateState == "installing";
        const bool hasAvailable = !isInFlight && (model.updateState == "available" || model.updateState == "error");
        if (isInFlight) {
            bool det = (model.updateState == "downloading");
            drawUpdateProgressRing(float(bw) * 0.5f, float(bh) * 0.5f, pxf(7.0f), det,
                                   static_cast<float>(model.updateProgress), dialogs.updateSpinAngle,
                                   muted, accent);
        } else if (hasAvailable) {
            if (hot || pressed) {
                auto hbr = makeBrush(accent, pressed ? 0.20f : 0.12f);
                rt->FillRoundedRectangle(
                    D2D1::RoundedRect(D2D1::RectF(0.0f, pxf(1.0f), float(bw), float(bh) - pxf(1.0f)), pxf(6.0f), pxf(6.0f)),
                    hbr.Get());
            }
            COLORREF circleCol = (model.updateState == "error") ? warnOrange : accent;
            drawUpdateArrowCircle(float(bw) * 0.5f, float(bh) * 0.5f, pxf(8.0f), circleCol, accentText);
        } else {
            if (hot || pressed) {
                fillRoundRect(0.0f, pxf(1.0f), float(bw), float(bh) - pxf(2.0f), pxf(6.0f), pressed ? tint : btnHover,
                              line, 0.0f, 0.0f);
            }
            auto *tf = fmtMono ? fmtMono.Get() : fmtSmall.Get();
            drawText(controls[FooterVersion].text, tf, pxf(6.0f), 0.0f, float(bw) - pxf(12.0f), float(bh), hot ? ink : muted);
        }
    } else if (id == Login || id == RemoteUnlock) {
        bool checked = id == Login ? model.login : model.remoteUnlock;
        float cbSize = pxf(15.0f);
        float cbY = (float(bh) - cbSize) * 0.5f;
        drawCheckbox(pxf(2.0f), cbY, cbSize, checked, hot, enabled);
        drawText(controls[id].text, fmtRegular.Get(), cbSize + pxf(8.0f), 0.0f,
                 float(bw) - cbSize - pxf(8.0f), float(bh), enabled ? muted : line);
    } else if (id >= FirstPeer) {
        size_t index = id - FirstPeer;
        if (hot || pressed)
            fillRoundRect(pxf(6.0f), pxf(float(kRowInset)), float(bw) - pxf(12.0f), float(bh) - pxf(float(kRowInset * 2)), pxf(10.0f),
                          pressed ? segSelected : rowHover, line, 0.0f, 0.0f);
        const auto &peer = peers[index];
        const bool isOffline = !peer.available;
        const bool isControlling = !isOffline && !stalePeers && peerIsControlling(peer);
        const bool isViewing = !isOffline && !stalePeers && peer.viewing && !isControlling;
        const bool isCopied = !copiedPeerDns.empty() && copiedPeerDns == peer.dns;
        const std::wstring fbKey = peerFeedbackKey(peer);
        const auto fbIt = peerWakeFeedback.find(fbKey);
        const bool hasWakeFeedback = isOffline && fbIt != peerWakeFeedback.end() && GetTickCount64() < fbIt->second.expiresAt;
        const bool hasAction = !isOffline || peer.canWake;
        auto connectLabel = hasAction ? peerActionLabel(peer) : std::wstring();
        float labelW = hasAction ? measureTextWidth(connectLabel, fmtSemiBold.Get()) : 0.0f;
        float btnW = peerActionButtonWidth(bw);
        float btnH = pxf(34.0f);
        float btnX = float(bw) - pxf(16.0f) - btnW, btnY = (float(bh) - btnH) * 0.5f;
        const float textRight = (hasAction ? btnX : (float(bw) - pxf(16.0f))) - peerMoreWidth();

        float iconSize = pxf(34.0f);
        float iconY = (float(bh) - iconSize) * 0.5f;
        drawPeerTile(peer, pxf(16.0f), iconY, iconSize, isOffline, isControlling);
        drawPeerMore(index);
        float nameW = std::max(pxf(62.0f), textRight - pxf(74.0f));
        drawText(peerDisplayName(peer), fmtPeer.Get(), pxf(62.0f), pxf(10.0f), nameW, pxf(22.0f), ink);
        if (isCopied) {
            drawText(T(tv::i18n::Key::BtnCopied), fmtSmall.Get(),
                     pxf(62.0f), pxf(31.0f), std::max(pxf(50.0f), textRight - pxf(74.0f)), pxf(18.0f), good);
        } else if (hasWakeFeedback) {
            float dotR = pxf(3.0f);
            COLORREF fbColor = fbIt->second.isError ? warnOrange : good;
            auto dotBr = makeBrush(fbColor);
            rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(pxf(65.0f), pxf(40.0f)), dotR, dotR), dotBr.Get());
            drawText(fbIt->second.text, fmtSmall.Get(),
                     pxf(73.0f), pxf(31.0f), std::max(pxf(50.0f), textRight - pxf(85.0f)), pxf(18.0f), fbColor);
        } else if (isOffline) {
            float dotR = pxf(3.0f);
            auto dotBr = makeBrush(muted);
            rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(pxf(65.0f), pxf(40.0f)), dotR, dotR), dotBr.Get());
            drawText(formatOfflineSubtitle(peer), fmtSmall.Get(),
                     pxf(73.0f), pxf(31.0f), std::max(pxf(50.0f), textRight - pxf(85.0f)), pxf(18.0f), muted);
        } else if (stalePeers) {
            float dotR = pxf(3.0f);
            auto dotBr = makeBrush(muted);
            rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(pxf(65.0f), pxf(40.0f)), dotR, dotR), dotBr.Get());
            drawText(T(tv::i18n::Key::DeviceLastSeenOnline), fmtSmall.Get(),
                     pxf(73.0f), pxf(31.0f), std::max(pxf(50.0f), textRight - pxf(85.0f)), pxf(18.0f), muted);
        } else if (isControlling) {
            float dotR = pxf(3.0f);
            auto dotBr = makeBrush(accent);
            rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(pxf(65.0f), pxf(40.0f)), dotR, dotR), dotBr.Get());
            drawText(T(tv::i18n::Key::DeviceControlling), fmtSmall.Get(),
                     pxf(73.0f), pxf(31.0f), std::max(pxf(50.0f), textRight - pxf(85.0f)), pxf(18.0f), muted);
        } else {
            std::string relayRegion;
            const bool isRelayed = peerRelayInfo(peer, relayRegion);
            const int activeBars = peer.latencyMs
                ? (*peer.latencyMs < 60 ? 3 : (*peer.latencyMs < 150 ? 2 : 1))
                : (isRelayed ? 2 : 3);
            auto activeBr = makeBrush(isRelayed ? warnOrange : good, 1.0f);
            auto inactiveBr = makeBrush(ink, 0.18f);
            const float barW = pxf(2.5f);
            const float barGap = pxf(1.5f);
            const float barR = pxf(1.0f);
            const float baseX = pxf(62.0f);
            const float baseBottom = pxf(45.0f);
            for (int b = 0; b < 3; ++b) {
                float barH = pxf(4.0f + float(b) * 3.0f);
                float bx = baseX + float(b) * (barW + barGap);
                D2D1_ROUNDED_RECT rr{D2D1::RectF(bx, baseBottom - barH, bx + barW, baseBottom), barR, barR};
                rt->FillRoundedRectangle(rr, b < activeBars ? activeBr.Get() : inactiveBr.Get());
            }
            std::string relayTag;
            std::wstring sub = peerRelaySubtitle(peer, relayTag);
            const float subX = baseX + 3.0f * barW + 2.0f * barGap + pxf(5.0f);
            if (isRelayed) {
                const float iconR = pxf(5.5f);
                const float iconGap = pxf(4.5f);
                const float maxSubW = std::max(pxf(40.0f), textRight - subX - iconGap - iconR * 2.0f - pxf(10.0f));
                const float textW = std::min(measureTextWidth(sub, fmtSmall.Get()), maxSubW);
                drawText(sub, fmtSmall.Get(), subX, pxf(31.0f), maxSubW, pxf(18.0f), warnOrange);
                const float cx = subX + textW + iconGap + iconR;
                const float cy = pxf(40.0f);
                auto ringBr = makeBrush(warnOrange, 0.85f);
                auto qBr = makeBrush(warnOrange, 0.95f);
                rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), iconR, iconR), ringBr.Get(), pxf(1.0f));
                ComPtr<ID2D1PathGeometry> qGeom;
                if (theme.d2dFactory && SUCCEEDED(theme.d2dFactory->CreatePathGeometry(&qGeom))) {
                    ComPtr<ID2D1GeometrySink> sink;
                    if (SUCCEEDED(qGeom->Open(&sink))) {
                        sink->BeginFigure(D2D1::Point2F(cx - pxf(1.45f), cy - pxf(1.75f)), D2D1_FIGURE_BEGIN_HOLLOW);
                        sink->AddBezier(D2D1::BezierSegment(
                            D2D1::Point2F(cx - pxf(1.45f), cy - pxf(3.2f)),
                            D2D1::Point2F(cx + pxf(1.55f), cy - pxf(3.2f)),
                            D2D1::Point2F(cx + pxf(1.55f), cy - pxf(1.65f))));
                        sink->AddBezier(D2D1::BezierSegment(
                            D2D1::Point2F(cx + pxf(1.55f), cy - pxf(0.6f)),
                            D2D1::Point2F(cx, cy - pxf(0.55f)),
                            D2D1::Point2F(cx, cy + pxf(0.45f))));
                        sink->EndFigure(D2D1_FIGURE_END_OPEN);
                        sink->Close();
                        auto st = roundStroke();
                        rt->DrawGeometry(qGeom.Get(), qBr.Get(), pxf(1.1f), st.Get());
                    }
                }
                rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy + pxf(2.55f)), pxf(0.68f), pxf(0.68f)), qBr.Get());
            } else {
                drawText(sub, fmtSmall.Get(), subX, pxf(31.0f),
                         std::max(pxf(50.0f), textRight - subX - pxf(12.0f)), pxf(18.0f), isViewing ? good : muted);
            }
        }

        if (hasAction) {
            const bool isConnecting = isOffline ? (wakingPeers.count(fbKey) != 0) : isPeerConnecting(peers[index].dns);
            COLORREF btnFg = ink;
            COLORREF btnBg = ((hot && !peerMoreHovered(index)) || pressed || isConnecting) ? btnHover : tint;
            fillRoundRect(btnX, btnY, btnW, btnH, pxf(10.0f), btnBg, line, highContrast ? 1.0f : 0.0f,
                          highContrast ? 1.0f : 0.0f);
            if (isConnecting) {
                const std::wstring dots = L"\u00B7\u00B7\u00B7";
                float dotsW = measureTextWidth(dots, fmtSemiBold.Get());
                drawText(dots, fmtSemiBold.Get(), btnX + (btnW - dotsW) * 0.5f, btnY, dotsW + pxf(2.0f), btnH, btnFg);
            } else {
                float startX = btnX + (btnW - labelW) * 0.5f;
                drawText(connectLabel, fmtSemiBold.Get(), startX, btnY, labelW + pxf(2.0f), btnH, btnFg);
            }
        }
    } else {
        bool primary = (id == Copy || id == DirCopyBtn);
        const QrCode *qrToDraw =
            (id == QR && qr && !compact()) ? &*qr
            : (id == DirQrBtn && directQr)         ? &*directQr
                                                           : nullptr;
        if (qrToDraw) {
            int n = qrToDraw->getSize();
            if (n > 0) {
                if (darkMode) {
                    fillRoundRect(0.0f, 0.0f, float(bw), float(bh), pxf(10.0f), RGB(241, 241, 242),
                                  RGB(241, 241, 242), 0.0f, 0.0f);
                }
                const float inset = darkMode ? pxf(4.0f) : 0.0f;
                const float avail = std::max(1.0f, float(std::min<int>(bw, bh)) - inset * 2.0f);
                const float mod = avail / float(n);
                const float qx = (float(bw) - avail) * 0.5f;
                const float qy = (float(bh) - avail) * 0.5f;
                auto blk = makeBrush(RGB(18, 20, 24));
                const bool customFinders = (n >= 21);
                auto isFinder = [n](int x, int y) {
                    return (x < 7 && y < 7) || (x >= n - 7 && y < 7) || (x < 7 && y >= n - 7);
                };
                ComPtr<ID2D1RoundedRectangleGeometry> clipGeom;
                ComPtr<ID2D1Layer> clipLayer;
                bool pushedClip = false;
                if (theme.d2dFactory &&
                    SUCCEEDED(theme.d2dFactory->CreateRoundedRectangleGeometry(
                        D2D1::RoundedRect(D2D1::RectF(qx, qy, qx + avail, qy + avail), 2.5f * mod, 2.5f * mod),
                        &clipGeom)) &&
                    SUCCEEDED(rt->CreateLayer(nullptr, &clipLayer))) {
                    rt->PushLayer(D2D1::LayerParameters(D2D1::RectF(qx, qy, qx + avail, qy + avail), clipGeom.Get()),
                                  clipLayer.Get());
                    pushedClip = true;
                }
                rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
                const float pad = 0.2f;
                for (int j = 0; j < n; ++j)
                    for (int i = 0; i < n; ++i) {
                        if (customFinders && isFinder(i, j))
                            continue;
                        if (qrToDraw->getModule(i, j)) {
                            rt->FillRectangle(
                                D2D1::RectF(qx + float(i) * mod - pad, qy + float(j) * mod - pad,
                                            qx + float(i + 1) * mod + pad, qy + float(j + 1) * mod + pad),
                                blk.Get());
                        }
                    }
                if (customFinders && theme.d2dFactory) {
                    enum class OuterCorner { TopLeft, TopRight, BottomLeft };
                    auto makeOneCornerPath = [&](float l, float t, float r, float b, OuterCorner corner,
                                                 float rad) -> ComPtr<ID2D1PathGeometry> {
                        ComPtr<ID2D1PathGeometry> geom;
                        if (FAILED(theme.d2dFactory->CreatePathGeometry(&geom)))
                            return nullptr;
                        ComPtr<ID2D1GeometrySink> sink;
                        if (FAILED(geom->Open(&sink)))
                            return nullptr;
                        D2D1_SIZE_F arcSize = D2D1::SizeF(rad, rad);
                        if (corner == OuterCorner::TopLeft) {
                            sink->BeginFigure(D2D1::Point2F(l + rad, t), D2D1_FIGURE_BEGIN_FILLED);
                            sink->AddLine(D2D1::Point2F(r, t));
                            sink->AddLine(D2D1::Point2F(r, b));
                            sink->AddLine(D2D1::Point2F(l, b));
                            sink->AddLine(D2D1::Point2F(l, t + rad));
                            sink->AddArc(D2D1::ArcSegment(D2D1::Point2F(l + rad, t), arcSize, 0.0f,
                                                          D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_SMALL));
                        } else if (corner == OuterCorner::TopRight) {
                            sink->BeginFigure(D2D1::Point2F(l, t), D2D1_FIGURE_BEGIN_FILLED);
                            sink->AddLine(D2D1::Point2F(r - rad, t));
                            sink->AddArc(D2D1::ArcSegment(D2D1::Point2F(r, t + rad), arcSize, 0.0f,
                                                          D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_SMALL));
                            sink->AddLine(D2D1::Point2F(r, b));
                            sink->AddLine(D2D1::Point2F(l, b));
                        } else {
                            sink->BeginFigure(D2D1::Point2F(l, t), D2D1_FIGURE_BEGIN_FILLED);
                            sink->AddLine(D2D1::Point2F(r, t));
                            sink->AddLine(D2D1::Point2F(r, b));
                            sink->AddLine(D2D1::Point2F(l + rad, b));
                            sink->AddArc(D2D1::ArcSegment(D2D1::Point2F(l, b - rad), arcSize, 0.0f,
                                                          D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_SMALL));
                        }
                        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                        sink->Close();
                        return geom;
                    };
                    ComPtr<ID2D1StrokeStyle> miterStyle;
                    theme.d2dFactory->CreateStrokeStyle(
                        D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT,
                                                    D2D1_LINE_JOIN_MITER, 10.0f),
                        nullptr, 0, &miterStyle);
                    struct FinderSpec {
                        int fx, fy;
                        OuterCorner corner;
                    };
                    const FinderSpec finders[3] = {
                        {0, 0, OuterCorner::TopLeft},
                        {n - 7, 0, OuterCorner::TopRight},
                        {0, n - 7, OuterCorner::BottomLeft},
                    };
                    for (const auto &f : finders) {
                        const float bx = qx + float(f.fx) * mod;
                        const float by = qy + float(f.fy) * mod;
                        if (auto ring = makeOneCornerPath(bx + 0.5f * mod, by + 0.5f * mod, bx + 6.5f * mod,
                                                          by + 6.5f * mod, f.corner, 2.0f * mod)) {
                            rt->DrawGeometry(ring.Get(), blk.Get(), mod, miterStyle.Get());
                        }
                        if (auto core = makeOneCornerPath(bx + 2.0f * mod, by + 2.0f * mod, bx + 5.0f * mod,
                                                          by + 5.0f * mod, f.corner, 1.0f * mod)) {
                            rt->FillGeometry(core.Get(), blk.Get());
                        }
                    }
                }
                if (pushedClip) {
                    rt->PopLayer();
                }
            }
        } else {
            auto name = controls[id].text;
            bool copied = (id == Copy && tsCopied) || (id == DirCopyBtn && directCopied);
            COLORREF fg = enabled ? ink : muted;
            COLORREF fill = !enabled ? bg : pressed ? segSelected : (hot || copied) ? btnHover : tint;
            fillRoundRect(0.0f, 0.0f, float(bw), float(bh), pxf(10.0f), fill, line, highContrast ? 1.0f : 0.0f,
                          highContrast ? 1.0f : 0.0f);
            if (primary) {
                float tw = measureTextWidth(name, fmtSemiBold.Get());
                float iconW = pxf(14.0f), gap = pxf(6.0f);
                float totalW = iconW + gap + tw;
                float startX = std::max(pxf(10.0f), (float(bw) - totalW) * 0.5f);
                if (copied)
                    drawCheckIcon(startX + iconW * 0.5f, float(bh) * 0.5f, accent);
                else
                    drawLinkIcon(startX + iconW * 0.5f, float(bh) * 0.5f, fg);
                drawText(name, fmtSemiBold.Get(), startX + iconW + gap, 0.0f, float(bw) - (startX + iconW + gap) - pxf(6.0f),
                         float(bh), fg);
            } else {
                drawText(name, fmtSemiBold.Get(), 0.0f, 0.0f, float(bw), float(bh), fg,
                         DWRITE_TEXT_ALIGNMENT_CENTER);
            }
        }
    }
}

void discardPanelTarget() {
    cardShadowBmp.Reset();
    btnGlowBmp.Reset();
    greenGlowBmp.Reset();
    compactGlowBmp.Reset();
    theme.hwndRT.Reset();
}

static void logPanelRenderFallback(const char *reason, HRESULT hr) {
    char msg[128]{};
    std::snprintf(msg, sizeof(msg), "TailRemote panel: %s (0x%08lX)\n", reason, static_cast<unsigned long>(hr));
    OutputDebugStringA(msg);
}

static bool createPanelRenderTarget(const RECT &client) {
    if (!theme.d2dFactory || client.right <= 0 || client.bottom <= 0)
        return false;
    auto createForMode = [&](PanelRenderMode mode) -> HRESULT {
        theme.hwndRT.Reset();
        const D2D1_RENDER_TARGET_TYPE targetType =
            mode == PanelRenderMode::Software ? D2D1_RENDER_TARGET_TYPE_SOFTWARE : D2D1_RENDER_TARGET_TYPE_DEFAULT;
        auto props = D2D1::RenderTargetProperties(
            targetType, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), 96, 96);
        auto hwndProps = D2D1::HwndRenderTargetProperties(window, D2D1::SizeU(client.right, client.bottom));
        return theme.d2dFactory->CreateHwndRenderTarget(props, hwndProps, &theme.hwndRT);
    };

    const PanelRenderMode mode = theme.renderTargetPolicy.preferredMode();
    HRESULT hr = createForMode(mode);
    if (FAILED(hr) || !theme.hwndRT) {
        if (theme.renderTargetPolicy.onCreateFailure(mode)) {
            logPanelRenderFallback("CreateHwndRenderTarget failed, using software renderer", hr);
            hr = createForMode(PanelRenderMode::Software);
            if (FAILED(hr) || !theme.hwndRT) {
                theme.hwndRT.Reset();
                logPanelRenderFallback("software CreateHwndRenderTarget failed", hr);
                return false;
            }
        } else {
            theme.hwndRT.Reset();
            logPanelRenderFallback("software CreateHwndRenderTarget failed", hr);
            return false;
        }
    }
    theme.drawingPanel = true;
    applyTextRenderingParams();
    return true;
}

void paint() {
    PAINTSTRUCT ps{};
    BeginPaint(window, &ps);
    RECT client{};
    GetClientRect(window, &client);
    if (!theme.hwndRT)
        createPanelRenderTarget(client);
    if (auto *rt = theme.hwndRT.Get()) {
        theme.drawingPanel = true;
        rt->BeginDraw();
        rt->SetTransform(D2D1::Matrix3x2F::Identity());
        rt->Clear(d2dColor(bg));
        float topY = float(px(kHeaderH)), botY = float(px(height - kFooterH));
        rt->PushAxisAlignedClip(D2D1::RectF(0, topY, float(client.right), botY), D2D1_ANTIALIAS_MODE_ALIASED);
        rt->SetTransform(D2D1::Matrix3x2F::Translation(0, float(-scrollY)));
        ensureShadows();

        if (accessOpen) {
            drawAccessPage();
        } else {
            // Share section segmented tab track (right-aligned on "Share this PC" header row)
            {
                float segX = float(width - 20 - kShareSegW);
                fillRoundRect(pxf(segX), pxf(float(kShareSegY)), pxf(float(kShareSegW)), pxf(float(kShareSegH)),
                              pxf(10.0f), segTrack, line, highContrast ? 1.0f : 0.0f, highContrast ? 1.0f : 0.0f);
                fillRoundRect(pxf(segX + 3.0f + 86.0f * tabAnim), pxf(float(kShareSegY + 3)), pxf(86.0f),
                              pxf(float(kShareSegH - 6)), pxf(6.0f), segSelected, line, highContrast ? 1.0f : 0.0f,
                              highContrast ? 1.0f : 0.0f);
            }

            // Share This PC card (flat Variant C surface, 16px radius, no shadow or outline)
            float cardTopF = float(kShareCardTop);
            float cardH = currentCardH;
            float borderAlpha = highContrast ? 1.0f : 0.0f;
            fillRoundRect(pxf(20.0f), pxf(cardTopF), pxf(float(width - 40)), pxf(cardH), pxf(16.0f), card, line,
                          borderAlpha, highContrast ? 1.0f : 0.0f);
            if (shareTab == ShareTab::Tailscale) {
                drawLaptopTile(pxf(36.0f), pxf(cardTopF + 15.0f), pxf(40.0f), pxf(40.0f), pxf(10.0f), tailscaleNeedsAction(),
                               model.deviceType == "desktop");
            } else {
                drawNetworkTile(pxf(36.0f), pxf(cardTopF + 15.0f), pxf(40.0f), pxf(40.0f), model.directEnabled);
            }

            // My Devices grouped card (flat Variant C surface, 16px radius, no shadow or outline)
            fillRoundRect(pxf(20.0f), pxf(float(deviceTop())), pxf(float(width - 40)),
                          pxf(float(devicesCardHeight())), pxf(16.0f), card, line, borderAlpha,
                          highContrast ? 1.0f : 0.0f);

            drawControl(SectionLabel);
            drawControl(TabTailscale);
            drawControl(TabDirect);
            rt->SetTransform(D2D1::Matrix3x2F::Identity());
            rt->PushAxisAlignedClip(D2D1::RectF(0, float(px(kShareCardTop) - scrollY), float(client.right),
                                                pxf(float(kShareCardTop) + cardH) - scrollY), D2D1_ANTIALIAS_MODE_ALIASED);
            for (int id : {HostLabel, HintLabel, Copy, QR, TsPower, TsOpenConsole, TsCopyAiBtn, DirectTitle, DirToggle,
                           DirectSubtitle, DirCopyAiBtn, DirPortPill, DirAddrCombo, NoInterface, DirCopyBtn, DirResetBtn,
                           DirQrBtn})
                drawControl(id);
            rt->PopAxisAlignedClip();
            drawControl(PeersTitle);
            drawControl(EmptyLabel);
            for (int id = FirstPeer; id < int(controls.size()); ++id) drawControl(id);
        }
        rt->SetTransform(D2D1::Matrix3x2F::Identity());
        if (pageAnim < 1.0f) {
            auto veil = makeBrush(bg, 1.0f - pageAnim);
            rt->FillRectangle(D2D1::RectF(0, topY, float(client.right), botY), veil.Get());
        }
        // Thin Direct2D overlay pill scrollbar on right edge when middle content overflows
        int maxSc = maxContentScroll();
        if (maxSc > 0) {
            float viewH = botY - topY;
            float totalH = pxf(float(totalContentHeight()));
            float trackPad = pxf(6.0f);
            float trackH = std::max(pxf(18.0f), viewH - trackPad * 2.0f);
            float thumbH = std::max(pxf(26.0f), trackH * (viewH / totalH));
            float thumbTop = topY + trackPad + (float(scrollY) / float(maxSc)) * (trackH - thumbH);
            float barW = pxf(4.5f);
            float barX = pxf(float(width)) - pxf(9.0f);
            auto sbr = makeBrush(muted, 0.36f);
            rt->FillRoundedRectangle(
                D2D1::RoundedRect(D2D1::RectF(barX, thumbTop, barX + barW, thumbTop + thumbH), barW * 0.5f, barW * 0.5f),
                sbr.Get());
        }
        rt->PopAxisAlignedClip();

        // Fixed custom titlebar: brand mark + TailRemote + quiet status on left, min/close on right
        drawBrandIcon(pxf(20.0f), pxf(13.0f), pxf(22.0f), pxf(22.0f));
        drawText(L"TailRemote", fmtPeer.Get(), pxf(50.0f), pxf(12.0f), pxf(120.0f), pxf(24.0f), ink);
        for (int id : {StatusLabel, ViewerAccess, WinMinBtn, WinCloseBtn, FooterVersion, RemoteUnlock, Login})
            drawControl(id);
        const HRESULT endHr = rt->EndDraw();
        if (SUCCEEDED(endHr)) {
            theme.renderTargetPolicy.onDrawSuccess();
        } else {
            bool switchedToSoftware = false;
            const bool shouldRepaint =
                theme.renderTargetPolicy.onDrawFailure(endHr == D2DERR_RECREATE_TARGET, &switchedToSoftware);
            if (switchedToSoftware)
                logPanelRenderFallback("EndDraw failed, switching to software renderer", endHr);
            discardPanelTarget();
            if (shouldRepaint)
                InvalidateRect(window, nullptr, FALSE);
        }
    }
    theme.drawingPanel = false;
    EndPaint(window, &ps);
}

} // namespace panel_ui
