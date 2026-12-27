package com.tailremote.viewer;

import android.content.Context;
import android.content.SharedPreferences;
import android.os.PowerManager;

import org.json.JSONObject;

import java.net.HttpURLConnection;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.concurrent.CopyOnWriteArraySet;

/**
 * Learns when a saved PC wants to see the screen of this phone, because its user clicked Connect there.
 *
 * <p>One thread per PC keeps a request open, like {@link PromptWatcher}. While the app is on screen this
 * covers every PC. In the background it covers all of them with "Show this phone" on, otherwise only the
 * PCs with notifications on.
 */
final class ShareAsks {
    interface Listener {
        void onAsksChanged();
    }

    static final class Ask {
        final PromptWatcher.Host host;
        final String id;

        Ask(PromptWatcher.Host host, String id) {
            this.host = host;
            this.id = id;
        }

        boolean same(Ask other) {
            return other != null && id.equals(other.id) && host.id.equals(other.host.id);
        }
    }

    private static final int HOLD_SECONDS = 110;
    private static final long RETRY_MS = 8000L;
    private static final long RETRY_MAX_MS = 5 * 60_000L;

    private static ShareAsks instance;

    static synchronized ShareAsks get(Context context) {
        if (instance == null) instance = new ShareAsks(context.getApplicationContext());
        return instance;
    }

    private final Context context;
    private final SharedPreferences prefs;
    private final PowerManager.WakeLock wakeLock;
    private final Set<Listener> listeners = new CopyOnWriteArraySet<>();
    private final Map<String, Watch> watches = new HashMap<>();
    private boolean visible;
    private boolean background;

    private ShareAsks(Context context) {
        this.context = context;
        prefs = context.getSharedPreferences(MainActivity.PREFS_NAME, Context.MODE_PRIVATE);
        wakeLock = context.getSystemService(PowerManager.class)
                .newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "tailremote:ask");
        wakeLock.setReferenceCounted(false);
    }

    /** The switch "Show this phone". */
    static boolean phoneShown(SharedPreferences prefs) {
        try {
            return new JSONObject(prefs.getString(MainActivity.KEY_SETTINGS, "{}")).optBoolean("phonePresence", false);
        } catch (Exception ignored) {
            return false;
        }
    }

    /** The PCs that may ask while the app is closed. */
    static List<PromptWatcher.Host> backgroundHosts(SharedPreferences prefs) {
        List<PromptWatcher.Host> out = new ArrayList<>();
        if (!ScreenShareService.supported()) return out;
        boolean all = phoneShown(prefs);
        for (PromptWatcher.Host host : PromptWatcher.savedHosts(prefs)) {
            if (all || host.notify) out.add(host);
        }
        return out;
    }

    void addListener(Listener listener) {
        listeners.add(listener);
    }

    void removeListener(Listener listener) {
        listeners.remove(listener);
    }

    void setVisible(boolean on) {
        synchronized (this) {
            visible = on;
        }
        sync();
        changed();
    }

    /** While the app is on screen it asks the user itself. */
    synchronized boolean visible() {
        return visible;
    }

    void setBackground(boolean on) {
        synchronized (this) {
            background = on;
        }
        sync();
    }

    /** Starts and stops requests to match the saved PCs. */
    synchronized void sync() {
        Map<String, PromptWatcher.Host> wanted = new HashMap<>();
        if (visible && ScreenShareService.supported()) {
            for (PromptWatcher.Host host : PromptWatcher.savedHosts(prefs)) wanted.put(host.id, host);
        } else if (background) {
            for (PromptWatcher.Host host : backgroundHosts(prefs)) wanted.put(host.id, host);
        }
        for (String id : new ArrayList<>(watches.keySet())) {
            Watch watch = watches.get(id);
            PromptWatcher.Host host = wanted.get(id);
            if (host != null && host.sameAddress(watch.host)) {
                watch.host = host;
            } else {
                watch.stop();
                watches.remove(id);
            }
        }
        for (PromptWatcher.Host host : wanted.values()) {
            if (watches.containsKey(host.id)) continue;
            Watch watch = new Watch(host);
            watches.put(host.id, watch);
            Thread thread = new Thread(watch, "asks");
            thread.setDaemon(true);
            thread.start();
        }
        notifyAll();
    }

    /** Asks again at once, for example because the network changed. */
    synchronized void reconnect() {
        for (Watch watch : watches.values()) watch.abort();
        notifyAll();
    }

    synchronized List<Ask> open() {
        List<Ask> out = new ArrayList<>();
        for (Watch watch : watches.values()) {
            if (!watch.seen.isEmpty() && !watch.settled) out.add(new Ask(watch.host, watch.seen));
        }
        return out;
    }

    /** The user answered. A PC that got a yes learns it from {@link ShareAnnouncer}. */
    void settle(Ask ask, boolean yes) {
        synchronized (this) {
            Watch watch = watches.get(ask.host.id);
            if (watch != null && watch.seen.equals(ask.id)) watch.settled = true;
        }
        changed();
        if (yes) return;
        new Thread(() -> {
            try {
                JSONObject body = new JSONObject().put("ask", ask.id);
                if (ask.host.link != null) ask.host.link.request(context, "decline", body, 5000, conn -> {});
                else HostApi.post(ask.host.origin, "/api/phone/decline", body.toString(), null, 5000);
            } catch (Exception ignored) {} // the question on the PC ends by itself
        }, "decline").start();
    }

    private void changed() {
        for (Listener listener : listeners) listener.onAsksChanged();
    }

    private final class Watch implements Runnable {
        volatile PromptWatcher.Host host;
        String seen = ""; // the open question of the PC
        boolean settled;

        private volatile boolean stopped;
        private volatile HttpURLConnection connection;
        private int failures;

        Watch(PromptWatcher.Host host) {
            this.host = host;
        }

        void stop() {
            stopped = true;
            abort();
        }

        void abort() {
            failures = 0;
            HttpURLConnection open = connection;
            // Closing waits for the network, which is not allowed on the main thread.
            if (open != null) new Thread(open::disconnect, "asks-abort").start();
        }

        @Override
        public void run() {
            while (!stopped) {
                HostApi.Answer answer = request();
                if (stopped) return;
                // Keeps the phone awake until the notification is out and the next request is on its way.
                wakeLock.acquire(5000L);
                long pause = apply(answer);
                if (pause > 0) rest(pause);
            }
        }

        private HostApi.Answer request() {
            HttpURLConnection conn = null;
            PromptWatcher.Host pc = host;
            int timeout = (HOLD_SECONDS + 20) * 1000;
            try {
                if (pc.link != null) {
                    JSONObject more = new JSONObject().put("hold", HOLD_SECONDS).put("seen", seen);
                    return pc.link.request(context, "asks", more, timeout, open -> connection = open);
                }
                conn = HostApi.open(pc.origin, "/api/phone/asks?hold=" + HOLD_SECONDS + "&seen=" + seen, timeout);
                connection = conn;
                return HostApi.read(conn);
            } catch (Exception e) {
                return new HostApi.Answer(0, "");
            } finally {
                connection = null;
                if (conn != null) conn.disconnect();
            }
        }

        /** Takes over the answer. Returns how long to wait before the next request. */
        private long apply(HostApi.Answer answer) {
            String next = null;
            if (answer.status == 200) {
                try {
                    next = new JSONObject(answer.body).getString("ask");
                    if (!next.matches("[0-9]{0,20}")) next = null;
                } catch (Exception ignored) {}
            }
            boolean update = false;
            long pause = 0;
            synchronized (ShareAsks.this) {
                if (stopped) return 0;
                if (next != null) {
                    failures = 0;
                    update = !next.equals(seen);
                    if (update) settled = false;
                    seen = next;
                } else if (answer.status == 0) {
                    pause = visible ? RETRY_MS : Math.min(RETRY_MAX_MS, 30_000L << Math.min(4, failures++));
                } else {
                    // A PC before this feature, or one with a new passcode.
                    pause = visible ? 60_000L : RETRY_MAX_MS;
                }
            }
            if (update) changed();
            return pause;
        }

        /** Waits, but starts again early when the app opens or the network changes. */
        private void rest(long ms) {
            synchronized (ShareAsks.this) {
                if (stopped) return;
                try {
                    ShareAsks.this.wait(ms);
                } catch (InterruptedException ignored) {}
            }
        }
    }
}
