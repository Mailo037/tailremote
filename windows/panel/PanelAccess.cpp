// Viewer access page: replaces the main content with the default for new connections and one row per viewer.
#include "PanelState.h"
#include <thread>

namespace panel_ui {

using Key = tv::i18n::Key;

bool accessOpen = false;
float pageAnim = 1.0f, modeAnim = 0.0f;

namespace {
constexpr int kBackY = 55, kModeLabelY = 104, kModeY = 130, kModeH = 40, kViewersTop = 214;
constexpr const char *kModes[] = {"control", "view", "ask"};
constexpr COLORREF kDanger = RGB(229, 104, 106);
enum ViewerAction { GiveControl, GiveView, Remove, ActionCount };

std::string shownMode;
std::vector<Viewer> shownViewers;
std::vector<std::wstring> shownBlocked;
uint64_t removing = 0; // viewer whose row offers disconnect and block instead of the roles

size_t viewerCount() { return std::min(model.viewers.size(), size_t(kMaxViewers)); }
size_t blockedCount() { return std::min(model.blocked.size(), size_t(kMaxBlocked)); }
int modeIndex() {
    for (int i = 0; i < 3; ++i)
        if (model.accessMode == kModes[i]) return i;
    return -1;
}
bool isViewerControl(int id) { return id >= FirstViewer && id < FirstBlocked; }
bool isBlockedControl(int id) { return id >= FirstBlocked && id < StatusLabel; }
const Viewer *viewerFor(int id) {
    const size_t i = size_t(id - FirstViewer) / ActionCount;
    return isViewerControl(id) && i < viewerCount() ? &model.viewers[i] : nullptr;
}
int viewerAction(int id) { return (id - FirstViewer) % ActionCount; }
bool isRemoving(int id) {
    const Viewer *v = viewerFor(id);
    return v && v->id == removing;
}
float dip(float pixels) { return pixels * 9600.0f / float(dpi * textScale); }

int roleTrackWidth() {
    float w = 0;
    for (Key k : {Key::AccessControl, Key::AccessView, Key::AccessKick, Key::AccessDeny, Key::AccessBlock})
        w = std::max(w, measureTextWidth(T(k), fmtTabSemiBold.Get()));
    return 2 * (int(std::ceil(dip(w))) + 17);
}
int unblockWidth() { return int(std::ceil(dip(measureTextWidth(T(Key::AccessUnblock), fmtSemiBold.Get())))) + 28; }
int roleTrackX() { return width - 20 - 16 - 34 - 8 - roleTrackWidth(); }

void post(std::string payload) {
    std::thread([owner = window, payload = std::move(payload)] {
        auto conn = tv::http::connectDirect(L"127.0.0.1", apiPort(), 2000, 2000, 2000, 4000);
        const bool ok = conn && request(conn, L"/api/access", payload);
        PostMessageW(owner, accessDone, ok, 0);
    }).detach();
}
} // namespace

bool isAccessPageControl(int id) { return id >= AccessBack && id < StatusLabel; }

bool isAccessChoice(int id) {
    return (id >= AccessModeControl && id <= AccessModeAsk) || (isViewerControl(id) && viewerAction(id) != Remove && !isRemoving(id));
}

bool accessChoiceSelected(int id) {
    if (const Viewer *v = viewerFor(id)) return v->role == kModes[viewerAction(id)];
    return id - AccessModeControl == modeIndex();
}

std::wstring accessControlName(int id) {
    const Viewer *v = viewerFor(id);
    if (isBlockedControl(id) && size_t(id - FirstBlocked) < blockedCount())
        return model.blocked[id - FirstBlocked] + L" · " + controls[id].text;
    return v ? v->address + L" · " + controls[id].text : controls[id].text;
}

float modeAnimTarget() { return float(std::max(0, modeIndex())); }

static int viewersBottom() {
    return kViewersTop + (viewerCount() ? int(viewerCount()) * kRowH + kRowInset * 2 : 56);
}

static int blockedTop() { return viewersBottom() + 44; }

int accessPageBottom() {
    return blockedCount() ? blockedTop() + int(blockedCount()) * kRowH + kRowInset * 2 : viewersBottom();
}

void setAccessOpen(bool open) {
    if (accessOpen == open) return;
    accessOpen = open;
    scrollY = 0;
    removing = 0;
    hovered = pressedControl = 0;
    focused = open ? AccessBack : ViewerAccess;
    if (portWindow) DestroyWindow(portWindow);
    BOOL animate = TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animate, 0);
    pageAnim = animate ? 0.0f : 1.0f;
    modeAnim = modeAnimTarget();
    fitWindowHeight();
    render(true);
}

// Updates texts and visibility; returns true when the page needs a new layout.
bool syncAccessPage() {
    const bool enabled = model.reachable && !model.accessMode.empty();
    const Key labels[] = {Key::AccessBack, Key::AccessControl, Key::AccessView, Key::AccessAsk};
    for (int i = 0; i < 4; ++i) {
        auto &c = controls[AccessBack + i];
        c.text = T(labels[i]);
        c.visible = accessOpen;
        c.enabled = i == 0 || enabled;
    }
    for (int id = FirstBlocked; id < StatusLabel; ++id) {
        auto &c = controls[id];
        c.visible = accessOpen && size_t(id - FirstBlocked) < blockedCount();
        c.enabled = enabled;
        c.text = T(Key::AccessUnblock);
    }
    for (int id = FirstViewer; id < FirstBlocked; ++id) {
        auto &c = controls[id];
        const Viewer *v = viewerFor(id);
        c.visible = accessOpen && v;
        c.enabled = enabled;
        if (!v) continue;
        const int action = viewerAction(id);
        const Key remove = v->role == "ask" ? Key::AccessDeny : Key::AccessKick;
        if (isRemoving(id))
            c.text = T(action == GiveControl ? remove : action == GiveView ? Key::AccessBlock : Key::AccessBack);
        else
            c.text = T(action == GiveControl ? Key::AccessControl : action == GiveView ? Key::AccessView : remove);
    }

    const bool rowsMoved = shownBlocked != model.blocked || !std::equal(shownViewers.begin(), shownViewers.end(), model.viewers.begin(),
                                       model.viewers.end(), [](const Viewer &a, const Viewer &b) { return a.id == b.id; });
    if (rowsMoved) {
        // Rows are addressed by position: never let a started click land on a different viewer.
        for (int *id : {&hovered, &pressedControl, &focused})
            if (isViewerControl(*id) || isBlockedControl(*id)) *id = 0;
    }
    if (accessOpen && (shownMode != model.accessMode || shownViewers != model.viewers))
        InvalidateRect(window, nullptr, FALSE);
    shownMode = model.accessMode;
    shownViewers = model.viewers;
    shownBlocked = model.blocked;
    if (rowsMoved && accessOpen) fitWindowHeight();
    return rowsMoved && accessOpen;
}

void layoutAccessPage() {
    putScrollable(AccessBack, 20, kBackY, 28, 28);
    const int segW = (width - 46) / 3;
    for (int i = 0; i < 3; ++i)
        putScrollable(AccessModeControl + i, 23 + segW * i, kModeY + 3, segW, kModeH - 6);
    const int trackW = roleTrackWidth(), trackX = roleTrackX();
    for (size_t i = 0; i < viewerCount(); ++i) {
        const int id = FirstViewer + int(i) * ActionCount;
        const int y = kViewersTop + kRowInset + int(i) * kRowH + (kRowH - 34) / 2;
        putScrollable(id + GiveControl, trackX, y, trackW / 2, 34);
        putScrollable(id + GiveView, trackX + trackW / 2, y, trackW / 2, 34);
        putScrollable(id + Remove, width - 20 - 16 - 34, y, 34, 34);
    }
    const int unblockW = unblockWidth();
    for (size_t i = 0; i < blockedCount(); ++i)
        putScrollable(FirstBlocked + int(i), width - 36 - unblockW, blockedTop() + kRowInset + int(i) * kRowH + 13, unblockW, 34);
}

void activateAccess(int id) {
    auto body = tv::MutJsonDoc::object();
    if (id == AccessBack) {
        setAccessOpen(false);
        return;
    }
    if (isAccessChoice(id) && accessChoiceSelected(id)) return;
    if (const Viewer *v = viewerFor(id)) {
        const int action = viewerAction(id);
        if (action == Remove) { // first ask whether to disconnect once or block for good
            removing = isRemoving(id) ? 0 : v->id;
            render();
            InvalidateRect(window, nullptr, FALSE);
            return;
        }
        if (isRemoving(id)) {
            body.root().set("id", v->id).set("role", action == GiveControl ? "denied" : "blocked");
            removing = 0;
        } else {
            body.root().set("id", v->id).set("role", kModes[action]);
            model.viewers[size_t(id - FirstViewer) / ActionCount].role = kModes[action];
        }
    } else if (isBlockedControl(id) && size_t(id - FirstBlocked) < blockedCount()) {
        body.root().set("unblock", utf8(model.blocked[id - FirstBlocked]));
    } else if (isAccessChoice(id) && !isViewerControl(id)) {
        model.accessMode = kModes[id - AccessModeControl];
        body.root().set("mode", model.accessMode.c_str());
    } else {
        return;
    }
    post(body.dump());
    render();
}

void syncAccessTooltip(int id) {
    if (!tooltipHwnd) return;
    const bool show = id == AccessBack || (viewerFor(id) && viewerAction(id) == Remove);
    TOOLINFOW tool{sizeof tool};
    tool.hwnd = window;
    tool.uId = kAccessTooltipId;
    if (show) tool.rect = controls[id].rect;
    SendMessageW(tooltipHwnd, TTM_NEWTOOLRECTW, 0, LPARAM(&tool));
    updateTooltipText(int(kAccessTooltipId), show ? controls[id].text : L"");
}

// Draws one control of the page in control-local coordinates.
void drawAccessControl(int id, float w, float h, bool hot, bool pressed) {
    const auto &c = controls[id];
    const float edge = highContrast ? 1.0f : 0.0f;
    const COLORREF buttonFill = pressed ? segSelected : hot ? btnHover : tint;
    auto *rt = theme.drawingTarget();
    if (isBlockedControl(id)) {
        fillRoundRect(0, 0, w, h, pxf(10.0f), buttonFill, line, edge, edge);
        drawText(c.text, fmtSemiBold.Get(), 0, 0, w, h, c.enabled ? ink : muted, DWRITE_TEXT_ALIGNMENT_CENTER);
        return;
    }
    if (id == AccessBack || viewerAction(id) == Remove) {
        const bool back = id == AccessBack || isRemoving(id);
        fillRoundRect(0, 0, w, h, pxf(id == AccessBack ? 6.0f : 10.0f), buttonFill, line, edge, edge);
        auto br = makeBrush(!c.enabled ? muted : back ? ink : kDanger);
        auto st = roundStroke();
        const float cx = w * 0.5f, cy = h * 0.5f, sw = std::max(1.35f, pxf(1.5f));
        const float r = pxf(4.0f);
        if (back) {
            const float x = cx + r * 0.4f;
            rt->DrawLine(D2D1::Point2F(x, cy - r), D2D1::Point2F(x - r, cy), br.Get(), sw, st.Get());
            rt->DrawLine(D2D1::Point2F(x - r, cy), D2D1::Point2F(x, cy + r), br.Get(), sw, st.Get());
        } else {
            rt->DrawLine(D2D1::Point2F(cx - r, cy - r), D2D1::Point2F(cx + r, cy + r), br.Get(), sw, st.Get());
            rt->DrawLine(D2D1::Point2F(cx + r, cy - r), D2D1::Point2F(cx - r, cy + r), br.Get(), sw, st.Get());
        }
        return;
    }

    const bool selected = accessChoiceSelected(id);
    const Viewer *v = viewerFor(id);
    float x = 0, y = 0, segW = w, segH = h;
    if (v) {
        const bool first = viewerAction(id) == GiveControl;
        const float pad = pxf(3.0f);
        segW -= pad;
        if (v->role == "ask" || isRemoving(id)) {
            // These need a decision, so both choices look like buttons.
            x = first ? 0.0f : pad;
            fillRoundRect(x, 0, segW, h, pxf(10.0f), buttonFill, line, edge, edge);
            drawText(c.text, fmtTabSemiBold.Get(), x, 0, segW, h, !c.enabled ? muted : isRemoving(id) ? kDanger : ink, DWRITE_TEXT_ALIGNMENT_CENTER);
            return;
        }
        x = first ? pad : 0.0f;
        y = pad;
        segH -= pad * 2.0f;
        if (selected) fillRoundRect(x, y, segW, segH, pxf(6.0f), segSelected, line, edge, edge);
    }
    if (!selected && hot) fillRoundRect(x, y, segW, segH, pxf(6.0f), tint, line, 0, 0);
    drawText(c.text, (selected ? fmtTabSemiBold : fmtTabMedium).Get(), x, y, segW, segH,
             selected && c.enabled ? ink : muted, DWRITE_TEXT_ALIGNMENT_CENTER);
}

// Expects the render target to be translated by the scroll offset.
void drawAccessPage() {
    auto *rt = theme.drawingTarget();
    const float edge = highContrast ? 1.0f : 0.0f;
    const float cardW = pxf(float(width - 40));
    drawText(T(Key::AccessTitle), fmtHost.Get(), pxf(58.0f), pxf(float(kBackY)), pxf(float(width - 80)), pxf(28.0f), ink);

    drawText(T(Key::AccessNew), fmtMedium.Get(), pxf(22.0f), pxf(float(kModeLabelY)), pxf(float(width - 44)), pxf(20.0f), muted);
    fillRoundRect(pxf(20.0f), pxf(float(kModeY)), cardW, pxf(float(kModeH)), pxf(10.0f), segTrack, line, edge, edge);
    if (modeIndex() >= 0) {
        const float segW = float((width - 46) / 3);
        fillRoundRect(pxf(23.0f + segW * modeAnim), pxf(float(kModeY + 3)), pxf(segW), pxf(float(kModeH - 6)), pxf(6.0f),
                      segSelected, line, edge, edge);
    }

    drawText(T(Key::AccessViewers), fmtMedium.Get(), pxf(22.0f), pxf(float(kViewersTop - 26)), pxf(float(width - 44)),
             pxf(20.0f), muted);
    fillRoundRect(pxf(20.0f), pxf(float(kViewersTop)), cardW, pxf(float(viewersBottom() - kViewersTop)), pxf(16.0f),
                  card, line, edge, edge);
    if (!viewerCount())
        drawText(T(Key::AccessEmpty), fmtRegular.Get(), pxf(36.0f), pxf(float(kViewersTop + 12)), pxf(float(width - 72)),
                 pxf(32.0f), muted);
    const float trackX = float(roleTrackX()), textW = pxf(trackX - 82.0f - 10.0f);
    for (size_t i = 0; i < viewerCount(); ++i) {
        const Viewer &v = model.viewers[i];
        const bool waiting = v.role == "ask";
        const float y = float(kViewersTop + kRowInset + int(i) * kRowH);
        drawLaptopTile(pxf(36.0f), pxf(y + 13.0f), pxf(34.0f), pxf(34.0f), pxf(10.0f), waiting, false,
                       v.role == "control");
        drawText(v.address, fmtPeer.Get(), pxf(82.0f), pxf(y + 10.0f), textW, pxf(22.0f), ink);
        const std::wstring number = L"#" + std::to_wstring(v.id % 10000) + L" · ";
        float subX = pxf(82.0f);
        if (waiting) {
            const float r = pxf(3.0f);
            auto dot = makeBrush(accent);
            rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(subX + r, pxf(y + 40.0f)), r, r), dot.Get());
            subX += pxf(11.0f);
        }
        drawText(number + (waiting ? T(Key::AccessPending) : v.direct ? L"LAN / VPN" : L"Tailscale"), fmtSmall.Get(), subX,
                 pxf(y + 31.0f), textW - (subX - pxf(82.0f)), pxf(18.0f), waiting ? ink : muted);
        if (!waiting && v.id != removing)
            fillRoundRect(pxf(trackX), pxf(y + 13.0f), pxf(float(roleTrackWidth())), pxf(34.0f), pxf(10.0f), bg,
                          line, edge, edge);
    }
    if (blockedCount()) {
        const int top = blockedTop();
        drawText(T(Key::AccessBlocked), fmtMedium.Get(), pxf(22.0f), pxf(float(top - 26)), pxf(float(width - 44)),
                 pxf(20.0f), muted);
        fillRoundRect(pxf(20.0f), pxf(float(top)), cardW, pxf(float(accessPageBottom() - top)), pxf(16.0f), card, line,
                      edge, edge);
        for (size_t i = 0; i < blockedCount(); ++i) {
            const float y = float(top + kRowInset + int(i) * kRowH);
            drawLaptopTile(pxf(36.0f), pxf(y + 13.0f), pxf(34.0f), pxf(34.0f), pxf(10.0f), true);
            drawText(model.blocked[i], fmtPeer.Get(), pxf(82.0f), pxf(y), pxf(float(width - 36 - unblockWidth() - 92)),
                     pxf(float(kRowH)), ink);
        }
    }
    for (int id = AccessBack; id < StatusLabel; ++id) drawControl(id);
}

} // namespace panel_ui
