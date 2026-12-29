package com.tailremote.viewer;

import android.accessibilityservice.AccessibilityService;
import android.accessibilityservice.GestureDescription;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.graphics.Path;
import android.media.AudioManager;
import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.view.accessibility.AccessibilityNodeInfo;

import java.util.List;

/** The opt-in Android bridge used when another device controls this phone's screen share. */
public final class RemoteControlService extends AccessibilityService {
    private static volatile RemoteControlService current;

    private final Handler main = new Handler(Looper.getMainLooper());
    private Path stroke;
    private long strokeStarted;
    private float lastX;
    private float lastY;

    static boolean enabled() {
        return current != null;
    }

    static void pointerDown(float x, float y) {
        RemoteControlService service = current;
        if (service != null) service.main.post(() -> service.beginStroke(x, y));
    }

    static void pointerMove(float x, float y) {
        RemoteControlService service = current;
        if (service != null) service.main.post(() -> service.extendStroke(x, y));
    }

    static void pointerUp(float x, float y, int button) {
        RemoteControlService service = current;
        if (service != null) service.main.post(() -> service.endStroke(x, y, button));
    }

    static void scroll(float x, float y, float amount) {
        RemoteControlService service = current;
        if (service != null) service.main.post(() -> service.scrollAt(x, y, amount));
    }

    static void text(String text) {
        RemoteControlService service = current;
        if (service != null && text != null && !text.isEmpty()) service.main.post(() -> service.insertText(text));
    }

    static void key(String code, boolean down, int modifiers) {
        RemoteControlService service = current;
        if (service != null && code != null) service.main.post(() -> service.applyKey(code, down, modifiers));
    }

    static void cancelGesture() {
        RemoteControlService service = current;
        if (service != null) service.main.post(() -> service.stroke = null);
    }

    static String clipboardText(android.content.Context context) {
        try {
            ClipboardManager clipboard = context.getSystemService(ClipboardManager.class);
            if (clipboard == null || !clipboard.hasPrimaryClip()) return "";
            ClipData data = clipboard.getPrimaryClip();
            if (data == null || data.getItemCount() == 0) return "";
            CharSequence text = data.getItemAt(0).coerceToText(context);
            return text == null ? "" : text.toString();
        } catch (SecurityException ignored) {
            return "";
        }
    }

    static void setClipboardText(android.content.Context context, String text) {
        try {
            ClipboardManager clipboard = context.getSystemService(ClipboardManager.class);
            if (clipboard != null) clipboard.setPrimaryClip(ClipData.newPlainText("TailRemote", text == null ? "" : text));
        } catch (SecurityException ignored) {}
    }

    static void setClipboardFiles(android.content.Context context, List<Uri> files) {
        if (files == null || files.isEmpty()) return;
        try {
            ClipboardManager clipboard = context.getSystemService(ClipboardManager.class);
            if (clipboard == null) return;
            ClipData data = ClipData.newUri(context.getContentResolver(), "TailRemote", files.get(0));
            for (int i = 1; i < files.size(); i++) data.addItem(new ClipData.Item(files.get(i)));
            clipboard.setPrimaryClip(data);
        } catch (SecurityException ignored) {}
    }

    static Uri clipboardUri(android.content.Context context) {
        try {
            ClipboardManager clipboard = context.getSystemService(ClipboardManager.class);
            if (clipboard == null || !clipboard.hasPrimaryClip()) return null;
            ClipData data = clipboard.getPrimaryClip();
            if (data == null || data.getItemCount() == 0) return null;
            Uri uri = data.getItemAt(0).getUri();
            String type = data.getDescription().getMimeTypeCount() > 0
                    ? data.getDescription().getMimeType(0) : "";
            return uri != null && type.startsWith("image/") ? uri : null;
        } catch (SecurityException ignored) {
            return null;
        }
    }

    @Override
    protected void onServiceConnected() {
        super.onServiceConnected();
        current = this;
    }

    @Override
    public void onAccessibilityEvent(android.view.accessibility.AccessibilityEvent event) {}

    @Override
    public void onInterrupt() {
        stroke = null;
    }

    @Override
    public void onDestroy() {
        if (current == this) current = null;
        stroke = null;
        super.onDestroy();
    }

    private float screenX(float normalized) {
        return Math.max(0, Math.min(getResources().getDisplayMetrics().widthPixels - 1,
                normalized * getResources().getDisplayMetrics().widthPixels));
    }

    private float screenY(float normalized) {
        return Math.max(0, Math.min(getResources().getDisplayMetrics().heightPixels - 1,
                normalized * getResources().getDisplayMetrics().heightPixels));
    }

    private void beginStroke(float x, float y) {
        stroke = new Path();
        lastX = screenX(x);
        lastY = screenY(y);
        stroke.moveTo(lastX, lastY);
        strokeStarted = System.currentTimeMillis();
    }

    private void extendStroke(float x, float y) {
        if (stroke == null) return;
        float nextX = screenX(x);
        float nextY = screenY(y);
        if (Math.abs(nextX - lastX) + Math.abs(nextY - lastY) < 1) return;
        stroke.lineTo(nextX, nextY);
        lastX = nextX;
        lastY = nextY;
    }

    private void endStroke(float x, float y, int button) {
        if (stroke == null) return;
        extendStroke(x, y);
        Path path = stroke;
        stroke = null;
        long duration = Math.max(45, Math.min(10_000, System.currentTimeMillis() - strokeStarted));
        if (button == 2) duration = Math.max(duration, 550);
        dispatchGesture(new GestureDescription.Builder()
                .addStroke(new GestureDescription.StrokeDescription(path, 0, duration))
                .build(), null, main);
    }

    private void scrollAt(float x, float y, float amount) {
        float sx = screenX(x);
        float sy = screenY(y);
        float ey = Math.max(0, Math.min(getResources().getDisplayMetrics().heightPixels - 1, sy + amount));
        Path path = new Path();
        path.moveTo(sx, sy);
        path.lineTo(sx, ey);
        dispatchGesture(new GestureDescription.Builder()
                .addStroke(new GestureDescription.StrokeDescription(path, 0, 260))
                .build(), null, main);
    }

    private AccessibilityNodeInfo focusedInput() {
        AccessibilityNodeInfo root = getRootInActiveWindow();
        if (root == null) return null;
        AccessibilityNodeInfo node = root.findFocus(AccessibilityNodeInfo.FOCUS_INPUT);
        return node != null ? node : root.findFocus(AccessibilityNodeInfo.FOCUS_ACCESSIBILITY);
    }

    private void insertText(String value) {
        AccessibilityNodeInfo node = focusedInput();
        if (node == null) return;
        CharSequence old = node.getText();
        String next = (old == null ? "" : old.toString()) + value;
        Bundle args = new Bundle();
        args.putCharSequence(AccessibilityNodeInfo.ACTION_ARGUMENT_SET_TEXT_CHARSEQUENCE, next);
        node.performAction(AccessibilityNodeInfo.ACTION_SET_TEXT, args);
        node.recycle();
    }

    private void applyKey(String code, boolean down, int modifiers) {
        if (!down) return;
        if ("Backspace".equals(code) || "Delete".equals(code)) {
            AccessibilityNodeInfo node = focusedInput();
            if (node != null) {
                CharSequence old = node.getText();
                if (old != null && old.length() > 0) {
                    Bundle args = new Bundle();
                    args.putCharSequence(AccessibilityNodeInfo.ACTION_ARGUMENT_SET_TEXT_CHARSEQUENCE,
                            old.subSequence(0, old.length() - 1));
                    node.performAction(AccessibilityNodeInfo.ACTION_SET_TEXT, args);
                }
                node.recycle();
            }
        } else if ("KeyV".equals(code) && (modifiers & 10) != 0 && (modifiers & 4) == 0) {
            AccessibilityNodeInfo node = focusedInput();
            if (node != null) {
                node.performAction(AccessibilityNodeInfo.ACTION_PASTE);
                node.recycle();
            }
        } else if ("KeyC".equals(code) && (modifiers & 10) != 0 && (modifiers & 4) == 0) {
            AccessibilityNodeInfo node = focusedInput();
            if (node != null) {
                node.performAction(AccessibilityNodeInfo.ACTION_COPY);
                node.recycle();
            }
        } else if ("KeyX".equals(code) && (modifiers & 10) != 0 && (modifiers & 4) == 0) {
            AccessibilityNodeInfo node = focusedInput();
            if (node != null) {
                node.performAction(AccessibilityNodeInfo.ACTION_CUT);
                node.recycle();
            }
        } else if ("Enter".equals(code)) {
            insertText("\n");
        } else if ("Tab".equals(code)) {
            insertText("\t");
        } else if ("ArrowLeft".equals(code)) {
            moveSelection(-1);
        } else if ("ArrowRight".equals(code)) {
            moveSelection(1);
        } else if ("ArrowUp".equals(code)) {
            scrollAt(.5f, .5f, -500);
        } else if ("ArrowDown".equals(code)) {
            scrollAt(.5f, .5f, 500);
        } else if ("PageUp".equals(code)) {
            scrollAt(.5f, .5f, -900);
        } else if ("PageDown".equals(code)) {
            scrollAt(.5f, .5f, 900);
        } else if ("Escape".equals(code)) {
            performGlobalAction(GLOBAL_ACTION_BACK);
        } else if ("BrowserBack".equals(code) || "Back".equals(code)) {
            performGlobalAction(GLOBAL_ACTION_BACK);
        } else if ("BrowserForward".equals(code)) {
            performGlobalAction(GLOBAL_ACTION_RECENTS);
        } else if ("AudioVolumeUp".equals(code) || "VolumeUp".equals(code)) {
            adjustVolume(AudioManager.ADJUST_RAISE);
        } else if ("AudioVolumeDown".equals(code) || "VolumeDown".equals(code)) {
            adjustVolume(AudioManager.ADJUST_LOWER);
        } else if ("AudioVolumeMute".equals(code) || "VolumeMute".equals(code)) {
            adjustVolume(AudioManager.ADJUST_TOGGLE_MUTE);
        } else if ("Power".equals(code)) {
            performGlobalAction(GLOBAL_ACTION_POWER_DIALOG);
        } else if ("LaunchApp1".equals(code) || "LaunchApplication1".equals(code)) {
            performGlobalAction(GLOBAL_ACTION_QUICK_SETTINGS);
        } else if ("LaunchMail".equals(code)) {
            performGlobalAction(GLOBAL_ACTION_NOTIFICATIONS);
        } else if ("Home".equals(code)) {
            if (!moveSelectionTo(0)) performGlobalAction(GLOBAL_ACTION_HOME);
        } else if ("End".equals(code)) {
            AccessibilityNodeInfo node = focusedInput();
            if (node == null || !moveSelectionTo(node.getText() == null ? 0 : node.getText().length())) {
                if (node != null) node.recycle();
                performGlobalAction(GLOBAL_ACTION_RECENTS);
            }
            if (node != null) node.recycle();
        } else {
            String typed = printableKey(code, modifiers);
            if (typed != null) insertText(typed);
        }
    }

    private void moveSelection(int delta) {
        AccessibilityNodeInfo node = focusedInput();
        if (node == null) return;
        int at = node.getTextSelectionStart();
        if (at >= 0) {
            int next = Math.max(0, Math.min(node.getText() == null ? 0 : node.getText().length(), at + delta));
            Bundle args = new Bundle();
            args.putInt(AccessibilityNodeInfo.ACTION_ARGUMENT_SELECTION_START_INT, next);
            args.putInt(AccessibilityNodeInfo.ACTION_ARGUMENT_SELECTION_END_INT, next);
            node.performAction(AccessibilityNodeInfo.ACTION_SET_SELECTION, args);
        }
        node.recycle();
    }

    private boolean moveSelectionTo(int position) {
        AccessibilityNodeInfo node = focusedInput();
        if (node == null) return false;
        boolean ok = node.getText() != null && node.isEditable();
        if (ok) {
            int next = Math.max(0, Math.min(node.getText().length(), position));
            Bundle args = new Bundle();
            args.putInt(AccessibilityNodeInfo.ACTION_ARGUMENT_SELECTION_START_INT, next);
            args.putInt(AccessibilityNodeInfo.ACTION_ARGUMENT_SELECTION_END_INT, next);
            ok = node.performAction(AccessibilityNodeInfo.ACTION_SET_SELECTION, args);
        }
        node.recycle();
        return ok;
    }

    private static String printableKey(String code, int modifiers) {
        boolean shift = (modifiers & 1) != 0;
        if (code != null && code.length() == 4 && code.startsWith("Key")
                && code.charAt(3) >= 'A' && code.charAt(3) <= 'Z') {
            String value = String.valueOf(code.charAt(3));
            return shift ? value : value.toLowerCase();
        }
        if (code != null && code.startsWith("Digit") && code.length() == 6) {
            char digit = code.charAt(5);
            if (!shift) return String.valueOf(digit);
            return ")!@#$%^&*(".substring(digit - '0', digit - '0' + 1);
        }
        if ("Space".equals(code)) return " ";
        return null;
    }

    private void adjustVolume(int direction) {
        AudioManager audio = getSystemService(AudioManager.class);
        if (audio != null) audio.adjustStreamVolume(AudioManager.STREAM_MUSIC, direction, 0);
    }
}
