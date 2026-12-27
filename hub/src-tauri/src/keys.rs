//! Sends the shortcuts of Windows (Alt+Tab, the Windows key, ...) to the device in a viewer window.
//!
//! A browser gets them only in full screen, and only over HTTPS. So a second process of the Hub
//! catches them while a viewer window is in front, and hands them to that window as ordinary keys.
//! It is a process of its own because the Hub may close while the viewer stays open.
//! The page marks its title while it wants the keys (`web/window-identity.js`).

use std::cell::RefCell;
use std::ffi::c_void;
use std::process::Command;
use std::ptr;
use std::time::{Duration, Instant};

pub const ARGUMENT: &str = "viewer-keys";

/// The end of a viewer title, and the invisible mark behind it while the page wants the keys.
const TITLE: &str = "· TailRemote";
const WANTS_KEYS: &str = "· TailRemote\u{200b}";
/// Long enough for a viewer window to open, or to be opened again.
const IDLE_EXIT: Duration = Duration::from_secs(120);
const CHECK_MS: u32 = 10_000;

const VK_TAB: u32 = 0x09;
const VK_SHIFT: u32 = 0x10;
const VK_CONTROL: u32 = 0x11;
const VK_MENU: u32 = 0x12;
const VK_ESCAPE: u32 = 0x1b;
const VK_SPACE: u32 = 0x20;
const VK_SNAPSHOT: u32 = 0x2c;
const VK_LWIN: u32 = 0x5b;
const VK_RWIN: u32 = 0x5c;
const VK_F4: u32 = 0x73;
/// Volume and media keys keep working on this computer.
const MEDIA_KEYS: std::ops::RangeInclusive<u32> = 0xad..=0xb7;
const VK_PACKET: u32 = 0xe7;
const VK_UNASSIGNED: u32 = 0xe8;

const WM_KEYDOWN: u32 = 0x0100;
const WM_KEYUP: u32 = 0x0101;
const WM_SYSKEYDOWN: u32 = 0x0104;
const WM_SYSKEYUP: u32 = 0x0105;

type Handle = *mut c_void;

#[repr(C)]
struct KeyInfo {
    vk: u32,
    scan: u32,
    flags: u32,
    time: u32,
    extra: usize,
}

#[repr(C)]
struct Msg {
    window: Handle,
    message: u32,
    wparam: usize,
    lparam: isize,
    time: u32,
    x: i32,
    y: i32,
}

type HookProc = unsafe extern "system" fn(i32, usize, isize) -> isize;
type EventProc = unsafe extern "system" fn(Handle, u32, Handle, i32, i32, u32, u32);
type TimerProc = unsafe extern "system" fn(Handle, u32, usize, u32);
type EnumProc = unsafe extern "system" fn(Handle, isize) -> i32;

#[link(name = "user32")]
extern "system" {
    fn SetWindowsHookExW(id: i32, proc: HookProc, module: Handle, thread: u32) -> Handle;
    fn CallNextHookEx(hook: Handle, code: i32, wparam: usize, lparam: isize) -> isize;
    fn SetWinEventHook(
        first: u32,
        last: u32,
        module: Handle,
        proc: EventProc,
        process: u32,
        thread: u32,
        flags: u32,
    ) -> Handle;
    fn SetTimer(window: Handle, id: usize, ms: u32, proc: TimerProc) -> usize;
    fn GetMessageW(msg: *mut Msg, window: Handle, first: u32, last: u32) -> i32;
    fn DispatchMessageW(msg: *const Msg) -> isize;
    fn PostMessageW(window: Handle, message: u32, wparam: usize, lparam: isize) -> i32;
    fn PostQuitMessage(code: i32);
    fn GetForegroundWindow() -> Handle;
    fn EnumWindows(proc: EnumProc, lparam: isize) -> i32;
    fn GetWindowTextW(window: Handle, text: *mut u16, len: i32) -> i32;
    fn GetClassNameW(window: Handle, text: *mut u16, len: i32) -> i32;
    fn GetAsyncKeyState(vk: i32) -> i16;
    fn MapVirtualKeyW(code: u32, kind: u32) -> u32;
}
#[link(name = "kernel32")]
extern "system" {
    fn CreateMutexW(attributes: Handle, owner: i32, name: *const u16) -> Handle;
    fn GetLastError() -> u32;
    fn GetModuleHandleW(name: *const u16) -> Handle;
}

/// A key whose press went to a viewer window. Its release has to go there too.
struct Grabbed {
    vk: u32,
    window: Handle,
}

thread_local! {
    static GRABBED: RefCell<Vec<Grabbed>> = const { RefCell::new(Vec::new()) };
    static LAST_SEEN: RefCell<Option<Instant>> = const { RefCell::new(None) };
}

/// Called for every viewer window that opens. A second process ends at once.
pub fn start() {
    if let Ok(exe) = std::env::current_exe() {
        let _ = crate::spawn_quiet(Command::new(exe).arg(ARGUMENT));
    }
}

fn is_win(vk: u32) -> bool {
    vk == VK_LWIN || vk == VK_RWIN
}

/// Whether Windows would act on this key itself instead of leaving it to the window in front.
fn is_system_key(vk: u32, win: bool, alt: bool, ctrl: bool) -> bool {
    if vk == VK_PACKET || MEDIA_KEYS.contains(&vk) {
        return false;
    }
    win || is_win(vk)
        || vk == VK_SNAPSHOT
        || (alt && matches!(vk, VK_TAB | VK_ESCAPE | VK_SPACE | VK_F4))
        || (ctrl && vk == VK_ESCAPE)
}

/// The message a window gets for a key: its number, the key, and the details.
fn key_message(vk: u32, scan: u32, extended: bool, alt: bool, down: bool, repeat: bool) -> (u32, usize, isize) {
    // A hook tells left from right, a window message does not. It also reports the right Shift as extended.
    let (vk, extended) = match vk {
        0xa0 | 0xa1 => (VK_SHIFT, false),
        0xa2 | 0xa3 => (VK_CONTROL, extended),
        0xa4 | 0xa5 => (VK_MENU, extended),
        // Browsers open their window menu on Alt+Space before the page sees it. The page only reads
        // the scan code.
        VK_SPACE if alt => (VK_UNASSIGNED, extended),
        _ => (vk, extended),
    };
    // With Alt this key has another scan code, which browsers do not know.
    let (scan, extended) = if vk == VK_SNAPSHOT { (0x37, true) } else { (scan, extended) };
    let message = match (down, alt) {
        (true, false) => WM_KEYDOWN,
        (true, true) => WM_SYSKEYDOWN,
        (false, false) => WM_KEYUP,
        (false, true) => WM_SYSKEYUP,
    };
    let details = 1
        | (scan & 0xff) << 16
        | u32::from(extended) << 24
        | u32::from(alt) << 29
        | u32::from(repeat || !down) << 30
        | u32::from(!down) << 31;
    (message, vk as usize, details as i32 as isize)
}

fn read_text(read: unsafe extern "system" fn(Handle, *mut u16, i32) -> i32, window: Handle) -> String {
    let mut text = [0u16; 512];
    let len = unsafe { read(window, text.as_mut_ptr(), text.len() as i32) };
    String::from_utf16_lossy(&text[..len.max(0) as usize])
}

fn is_browser_window_with(window: Handle, title: &str) -> bool {
    !window.is_null()
        && read_text(GetWindowTextW, window).contains(title)
        && read_text(GetClassNameW, window).starts_with("Chrome_WidgetWin_")
}

/// True if the key was taken away from Windows.
fn handle_key(info: &KeyInfo, down: bool) -> bool {
    const EXTENDED: u32 = 0x01;
    const ALT_DOWN: u32 = 0x20;
    let pressed = |vk: u32| unsafe { GetAsyncKeyState(vk as i32) } < 0;

    GRABBED.with(|grabbed| {
        let Ok(mut grabbed) = grabbed.try_borrow_mut() else {
            return false;
        };
        let alt = info.flags & ALT_DOWN != 0 || pressed(VK_MENU);
        let ctrl = pressed(VK_CONTROL);
        let post = |window: Handle, repeat: bool| {
            let scan = if info.scan != 0 { info.scan } else { unsafe { MapVirtualKeyW(info.vk, 0) } };
            let (message, wparam, lparam) =
                key_message(info.vk, scan, info.flags & EXTENDED != 0, alt && !ctrl, down, repeat);
            unsafe { PostMessageW(window, message, wparam, lparam) };
        };

        if let Some(at) = grabbed.iter().position(|key| key.vk == info.vk) {
            let window = grabbed[at].window;
            if !down {
                grabbed.remove(at);
                post(window, false);
            } else if window == unsafe { GetForegroundWindow() } {
                post(window, true);
            }
            return true;
        }
        // A key that Windows already saw go down stays with Windows, or it would stay pressed there.
        let win = grabbed.iter().any(|key| is_win(key.vk));
        if !down || !is_system_key(info.vk, win, alt, ctrl) || pressed(info.vk) {
            return false;
        }
        let window = unsafe { GetForegroundWindow() };
        if !is_browser_window_with(window, WANTS_KEYS) {
            return false;
        }
        grabbed.push(Grabbed { vk: info.vk, window });
        post(window, false);
        true
    })
}

unsafe extern "system" fn on_key(code: i32, wparam: usize, lparam: isize) -> isize {
    if code == 0 {
        let down = matches!(wparam as u32, WM_KEYDOWN | WM_SYSKEYDOWN);
        if handle_key(&*(lparam as *const KeyInfo), down) {
            return 1;
        }
    }
    CallNextHookEx(ptr::null_mut(), code, wparam, lparam)
}

/// The lock screen and approval prompts swallow the release of a key.
unsafe extern "system" fn on_desktop_switch(_: Handle, _: u32, _: Handle, _: i32, _: i32, _: u32, _: u32) {
    GRABBED.with(|grabbed| grabbed.borrow_mut().clear());
}

unsafe extern "system" fn on_window(window: Handle, found: isize) -> i32 {
    if is_browser_window_with(window, TITLE) {
        *(found as *mut bool) = true;
        return 0;
    }
    1
}

unsafe extern "system" fn on_timer(_: Handle, _: u32, _: usize, _: u32) {
    let mut found = false;
    EnumWindows(on_window, &mut found as *mut bool as isize);
    LAST_SEEN.with(|seen| {
        let mut seen = seen.borrow_mut();
        if found || seen.is_none() {
            *seen = Some(Instant::now());
        } else if seen.is_some_and(|at| at.elapsed() > IDLE_EXIT) {
            PostQuitMessage(0);
        }
    });
}

/// Runs until no viewer window has been open for a while.
pub fn run() -> i32 {
    const ERROR_ALREADY_EXISTS: u32 = 183;
    const WH_KEYBOARD_LL: i32 = 13;
    const EVENT_SYSTEM_DESKTOPSWITCH: u32 = 0x0020;

    let name: Vec<u16> = "Local\\TailRemote.ViewerKeys\0".encode_utf16().collect();
    unsafe {
        let mutex = CreateMutexW(ptr::null_mut(), 0, name.as_ptr());
        if mutex.is_null() || GetLastError() == ERROR_ALREADY_EXISTS {
            return 0;
        }
        if SetWindowsHookExW(WH_KEYBOARD_LL, on_key, GetModuleHandleW(ptr::null()), 0).is_null() {
            return 1;
        }
        SetWinEventHook(
            EVENT_SYSTEM_DESKTOPSWITCH,
            EVENT_SYSTEM_DESKTOPSWITCH,
            ptr::null_mut(),
            on_desktop_switch,
            0,
            0,
            0,
        );
        SetTimer(ptr::null_mut(), 0, CHECK_MS, on_timer);
        let mut msg: Msg = std::mem::zeroed();
        while GetMessageW(&mut msg, ptr::null_mut(), 0, 0) > 0 {
            DispatchMessageW(&msg);
        }
    }
    0
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn only_shortcuts_of_windows_are_taken() {
        let key_e = 0x45;
        assert!(is_system_key(VK_LWIN, false, false, false));
        assert!(is_system_key(VK_TAB, false, true, false));
        assert!(is_system_key(VK_ESCAPE, false, false, true));
        assert!(is_system_key(key_e, true, false, false));
        assert!(!is_system_key(key_e, false, true, true));
        assert!(!is_system_key(VK_TAB, false, false, true));
        assert!(!is_system_key(VK_ESCAPE, false, false, false));
        assert!(!is_system_key(0xaf, true, false, false), "volume up");
    }

    #[test]
    fn messages_look_like_those_of_windows() {
        assert_eq!(key_message(VK_LWIN, 0x5b, true, false, true, false), (WM_KEYDOWN, 0x5b, 0x015b_0001));
        assert_eq!(key_message(VK_TAB, 0x0f, false, true, true, true), (WM_SYSKEYDOWN, 0x09, 0x600f_0001));
        assert_eq!(
            key_message(VK_TAB, 0x0f, false, false, false, false),
            (WM_KEYUP, 0x09, 0xc00f_0001u32 as i32 as isize)
        );
        assert_eq!(key_message(VK_SPACE, 0x39, false, true, true, false), (WM_SYSKEYDOWN, 0xe8, 0x2039_0001));
        assert_eq!(key_message(0xa1, 0x36, true, false, true, false), (WM_KEYDOWN, 0x10, 0x0036_0001));
    }
}
