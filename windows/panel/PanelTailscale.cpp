// Shows whether Tailscale is running on this PC and turns it on from the share card.
#include "PanelState.h"

namespace panel_ui {
namespace {
using tv::TailscaleState;

struct TurnOnResult {
    TailscaleState state = TailscaleState::Unknown;
    bool signInOpened = false;
};

TailscaleState current = TailscaleState::Unknown;
bool probing = false, turningOn = false, failed = false;
ULONGLONG turnedOnAt = 0;

// Runs on a worker thread. Never changes Tailscale settings: it starts the service if needed and runs a plain
// "tailscale up", which is the opposite of "tailscale down".
TurnOnResult turnOn() {
    TurnOnResult out;
    if (!tv::startTailscaleService()) return out;
    bool upSent = false, trayStarted = false;
    const ULONGLONG deadline = GetTickCount64() + 25000;
    while (GetTickCount64() < deadline) {
        auto status = tv::tailscaleStatus();
        out.state = status.state;
        if (status.state == TailscaleState::Missing) return out;
        if (status.state == TailscaleState::On) {
            // Without its tray app Tailscale can disconnect again as soon as the CLI exits.
            Sleep(1500);
            if (tv::tailscaleStatus().state == TailscaleState::On) return out;
            if (trayStarted) continue;
            trayStarted = tv::startTailscaleTray();
            upSent = false;
            continue;
        }
        if (status.state == TailscaleState::SignIn && status.authUrl.starts_with("https://")) {
            out.signInOpened = openUrl(wide(status.authUrl));
            return out;
        }
        if (!upSent && (status.state == TailscaleState::Off || status.state == TailscaleState::SignIn)) {
            std::string ignored, err;
            tv::tailscale(L"up", ignored, err); // blocks while signed out; the sign-in URL then shows up in status
            upSent = true;
            continue;
        }
        Sleep(400);
    }
    return out;
}
} // namespace

bool tailscaleTurningOn() { return turningOn; }
bool tailscaleTurnOnFailed() { return failed && tailscaleNeedsAction(); }

bool tailscaleNeedsAction() {
    return turningOn || current == TailscaleState::Missing || current == TailscaleState::Off ||
           current == TailscaleState::SignIn;
}

bool tailscaleSettling() {
    return current == TailscaleState::On && turnedOnAt && GetTickCount64() - turnedOnAt < 30000;
}

std::wstring tailscaleStateLabel() {
    using tv::i18n::Key;
    if (turningOn) return T(Key::TsStateStarting);
    switch (current) {
    case TailscaleState::Missing:  return T(Key::TsStateMissing);
    case TailscaleState::Off:      return T(Key::TsStateOff);
    case TailscaleState::SignIn:   return T(Key::TsStateSignIn);
    case TailscaleState::Starting: return T(Key::TsStateStarting);
    case TailscaleState::On:       return T(Key::TsStateOn);
    default:                       return model.url.empty() ? std::wstring() : T(Key::TsStateOn);
    }
}

bool tailscaleIsOn() {
    return !turningOn && (current == TailscaleState::On || (current == TailscaleState::Unknown && !model.url.empty()));
}

std::wstring tailscaleHint() {
    using tv::i18n::Key;
    return T(tailscaleTurnOnFailed() ? Key::TsTurnOnFailed : Key::TsOffHint);
}

std::wstring tailscaleButtonLabel() {
    using tv::i18n::Key;
    if (turningOn) return T(Key::TsTurningOn);
    return T(current == TailscaleState::Missing  ? Key::TsInstall
             : current == TailscaleState::SignIn ? Key::TsSignIn
                                                 : Key::TsTurnOn);
}

MenuIcon tailscaleButtonIcon() {
    if (turningOn) return MenuIcon::Wake;
    return current == TailscaleState::Missing  ? MenuIcon::Download
           : current == TailscaleState::SignIn ? MenuIcon::SignIn
                                               : MenuIcon::Wake;
}

void probeTailscale() {
    // Isolated panels show a scripted host, so the real state of this PC only matters when that host is offline.
    if (probing || turningOn || (panel::isIsolated() && !model.url.empty())) return;
    probing = true;
    HWND owner = window;
    std::thread([owner] {
        const auto state = tv::tailscaleStatus().state;
        PostMessageW(owner, tailscaleProbed, WPARAM(state), 0);
    }).detach();
}

void onTailscaleProbed(WPARAM state) {
    probing = false;
    const auto next = static_cast<TailscaleState>(state);
    // A single failed status call says nothing about the connection; keep the last known state.
    if (turningOn || next == TailscaleState::Unknown || next == current) return;
    current = next;
    if (current == TailscaleState::On) failed = false;
    render(true);
    startCardAnimation();
    refresh();
}

void activateTailscaleButton() {
    if (turningOn) return;
    if (current == TailscaleState::Missing) {
        if (!openUrl(L"https://tailscale.com/download/windows"))
            MessageBoxW(window, T(tv::i18n::Key::ErrOpenBrowser).c_str(), T(tv::i18n::Key::AppTitle).c_str(),
                        MB_ICONWARNING);
        return;
    }
    turningOn = true;
    failed = false;
    render(true);
    HWND owner = window;
    std::thread([owner] {
        const auto result = turnOn();
        PostMessageW(owner, tailscaleTurnOnDone, WPARAM(result.state), result.signInOpened ? 1 : 0);
    }).detach();
}

void onTailscaleTurnOnDone(WPARAM state, bool signInOpened) {
    turningOn = false;
    const auto next = static_cast<TailscaleState>(state);
    if (next != TailscaleState::Unknown) current = next;
    failed = next != TailscaleState::On && !signInOpened;
    if (next == TailscaleState::On) turnedOnAt = GetTickCount64();
    render(true);
    startCardAnimation();
    refresh();
    beginDiscovery();
}

} // namespace panel_ui
