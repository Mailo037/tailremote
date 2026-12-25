package com.tailremote.viewer;

import android.content.Context;
import android.content.SharedPreferences;
import android.net.Uri;
import android.os.PowerManager;
import android.os.SystemClock;

import org.json.JSONArray;
import org.json.JSONObject;

import java.net.HttpURLConnection;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.Objects;
import java.util.Set;
import java.util.concurrent.CopyOnWriteArraySet;

/**
 * Follows the approval prompts (UAC) of the saved Windows PCs.
 *
 * One thread per PC keeps a request open that the PC answers when a prompt opens or closes. While the
 * device list is on screen this covers every PC, in the background only those with notifications on.
 */
final class PromptWatcher {
    interface Listener {
        void onPromptsChanged();
    }

    static final class Host {
        final String id;
        final String name;
        final String origin;
        final boolean notify;
        final HostLink link; // null for a PC reached through Tailscale

        Host(String id, String name, String origin, boolean notify, HostLink link) {
            this.id = id;
            this.name = name;
            this.origin = origin;
            this.notify = notify;
            this.link = link;
        }

        boolean sameAddress(Host other) {
            return origin.equals(other.origin) && Objects.equals(link, other.link);
        }
    }

    static final class Prompt {
        final Host host;
        final String id;
        final String revision;
        final String kind;
        final String image;

        Prompt(Host host, String id, String revision, String kind, String image) {
            this.host = host;
            this.id = id;
            this.revision = revision;
            this.kind = kind;
            this.image = image;
        }

        Prompt on(Host saved) {
            return new Prompt(saved, id, revision, kind, image);
        }
    }

    // Every request wakes the radio, so ask for a long wait. Hosts before 2.7.3 answer after 25 s.
    private static final int HOLD_SECONDS = 110;
    private static final long BACKGROUND_RETRY_MS = 30_000L;
    private static final long BACKGROUND_RETRY_MAX_MS = 5 * 60_000L;

    private static PromptWatcher instance;

    static synchronized PromptWatcher get(Context context) {
        if (instance == null) instance = new PromptWatcher(context.getApplicationContext());
        return instance;
    }

    private final Context context;
    private final SharedPreferences prefs;
    private final PowerManager.WakeLock wakeLock;
    private final Set<Listener> listeners = new CopyOnWriteArraySet<>();
    private final Map<String, Watch> watches = new HashMap<>();
    private boolean visible;
    private boolean background;
    private String sessionOrigin = "";

    private PromptWatcher(Context context) {
        this.context = context;
        prefs = context.getSharedPreferences(MainActivity.PREFS_NAME, Context.MODE_PRIVATE);
        PowerManager power = (PowerManager) context.getSystemService(Context.POWER_SERVICE);
        wakeLock = power.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "tailremote:prompt");
        wakeLock.setReferenceCounted(false);
    }

    void addListener(Listener listener) {
        listeners.add(listener);
    }

    void removeListener(Listener listener) {
        listeners.remove(listener);
    }

    /** What the user sees right now: the launcher, a session with one PC, or nothing of this app. */
    void setOnScreen(boolean launcher, String session) {
        synchronized (this) {
            visible = launcher;
            sessionOrigin = session;
        }
        sync();
        changed();
    }

    void setBackground(boolean on) {
        synchronized (this) {
            background = on;
        }
        sync();
    }

    /** True while the user already sees the prompts of this PC in the app. */
    synchronized boolean onScreen(Host host) {
        return visible || host.origin.equals(sessionOrigin);
    }

    /** Starts and stops requests to match the saved PCs. */
    synchronized void sync() {
        Map<String, Host> wanted = new HashMap<>();
        for (Host host : savedHosts(prefs)) {
            if (visible || (background && host.notify)) wanted.put(host.id, host);
        }
        for (String id : new ArrayList<>(watches.keySet())) {
            Watch watch = watches.get(id);
            Host host = wanted.get(id);
            if (host != null && host.sameAddress(watch.host)) {
                watch.host = host;
                if (watch.prompt != null) watch.prompt = watch.prompt.on(host);
            } else {
                watch.stop();
                watches.remove(id);
            }
        }
        for (Host host : wanted.values()) {
            if (watches.containsKey(host.id)) continue;
            Watch watch = new Watch(host);
            watches.put(host.id, watch);
            Thread thread = new Thread(watch, "prompts");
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

    synchronized List<Prompt> prompts() {
        List<Prompt> out = new ArrayList<>();
        for (Watch watch : watches.values()) {
            if (watch.prompt != null) out.add(watch.prompt);
        }
        return out;
    }

    synchronized String toJson() {
        JSONArray out = new JSONArray();
        try {
            for (Watch watch : watches.values()) {
                JSONObject row = new JSONObject().put("id", watch.host.id).put("state", watch.state);
                Prompt prompt = watch.prompt;
                if (prompt != null) {
                    row.put("prompt", new JSONObject()
                            .put("id", prompt.id)
                            .put("revision", prompt.revision)
                            .put("kind", prompt.kind)
                            .put("image", prompt.image));
                }
                out.put(row);
            }
        } catch (Exception ignored) {}
        return out.toString();
    }

    /** Sends the reply. The code goes straight to the PC and is kept nowhere. */
    HostApi.Answer answer(String hostId, String promptId, boolean allow, String code) throws Exception {
        Host host = null;
        for (Host saved : savedHosts(prefs)) {
            if (saved.id.equals(hostId)) host = saved;
        }
        if (host == null) throw new IllegalArgumentException("Unknown PC");
        JSONObject body = new JSONObject().put("id", promptId).put("allow", allow).put("code", code);
        if (host.link != null) return host.link.request(context, "answer", body, 15000, conn -> {});
        return HostApi.post(host.origin, "/api/uac", body.toString(), null, 15000);
    }

    static boolean notificationsWanted(Context context) {
        for (Host host : savedHosts(context.getSharedPreferences(MainActivity.PREFS_NAME, Context.MODE_PRIVATE))) {
            if (host.notify) return true;
        }
        return false;
    }

    /**
     * The PCs that can have prompts: Windows, and reached in a way that proves who asks. That is
     * Tailscale, or the QR code of the PC in the local network.
     */
    static List<Host> savedHosts(SharedPreferences prefs) {
        List<Host> out = new ArrayList<>();
        try {
            JSONArray rows = new JSONArray(prefs.getString(MainActivity.KEY_HOSTS, "[]"));
            for (int i = 0; i < rows.length(); i++) {
                JSONObject row = rows.optJSONObject(i);
                if (row == null) continue;
                String platform = row.optString("platform", "");
                if (!platform.isEmpty() && !"windows".equalsIgnoreCase(platform)) continue;
                String url = row.optString("url", "");
                HostLink link = HostLink.of(url);
                String origin = HostApi.originOf(Uri.parse(url));
                String authority = origin.replaceFirst(":\\d+$", "");
                if (link == null && (!authority.startsWith("https://") || !authority.endsWith(".ts.net"))) continue;
                String id = row.optString("id", "");
                if (id.isEmpty()) continue;
                String name = row.optString("name", "").trim();
                if (name.isEmpty()) {
                    name = authority.replaceFirst("^https?://", "");
                    if (link == null) name = name.replaceFirst("\\..*$", "");
                }
                out.add(new Host(id, name, origin, row.optBoolean("alerts", false), link));
            }
        } catch (Exception ignored) {}
        return out;
    }

    private void changed() {
        for (Listener listener : listeners) listener.onPromptsChanged();
    }

    private static boolean isNumber(String text) {
        return text.matches("[0-9]{1,20}");
    }

    private final class Watch implements Runnable {
        volatile Host host;
        String state = "checking"; // checking | ready | refused | passcode | unsupported | offline
        Prompt prompt;

        private volatile boolean stopped;
        private volatile HttpURLConnection connection;
        private String seen = "";
        private int failures;

        Watch(Host host) {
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
            if (open != null) new Thread(open::disconnect, "prompts-abort").start();
        }

        @Override
        public void run() {
            while (!stopped) {
                long started = SystemClock.elapsedRealtime();
                HostApi.Answer answer = ask();
                if (stopped) return;
                // Windows closes the prompt after a while, so do not fall asleep before the user knows.
                wakeLock.acquire(5000L);
                long pause = apply(answer, SystemClock.elapsedRealtime() - started);
                if (pause > 0) rest(pause);
            }
        }

        private HostApi.Answer ask() {
            HttpURLConnection conn = null;
            Host pc = host;
            try {
                if (pc.link != null) {
                    JSONObject more = new JSONObject().put("hold", HOLD_SECONDS).put("seen", seen);
                    return pc.link.request(context, "uac", more, (HOLD_SECONDS + 20) * 1000, open -> connection = open);
                }
                String path = "/api/uac?hold=" + HOLD_SECONDS + (seen.isEmpty() ? "" : "&seen=" + seen);
                conn = HostApi.open(pc.origin, path, (HOLD_SECONDS + 20) * 1000);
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
        private long apply(HostApi.Answer answer, long tookMs) {
            String next = "offline";
            Prompt open = null;
            String revision = "";
            if (answer.status == 200) {
                try {
                    JSONObject doc = new JSONObject(answer.body);
                    revision = doc.optString("revision", "");
                    String id = doc.optString("id", "");
                    String kind = doc.optString("prompt", "");
                    if (isNumber(revision)) {
                        next = "ready";
                        boolean known = "confirm".equals(kind) || "credentials".equals(kind) || "unreachable".equals(kind);
                        String image = doc.optString("image", "");
                        if (!image.matches("[A-Za-z0-9+/=]*")) image = "";
                        if (known && isNumber(id)) open = new Prompt(host, id, revision, kind, image);
                    } else {
                        revision = "";
                    }
                } catch (Exception ignored) {}
            } else if (answer.status == 403) {
                next = "refused";
            } else if (answer.status == 401 || answer.status == 429) {
                next = "passcode";
            } else if (answer.status == 404) {
                next = "unsupported";
            }

            boolean update;
            long pause;
            synchronized (PromptWatcher.this) {
                if (stopped) return 0;
                boolean changed = !revision.equals(seen);
                seen = revision;
                failures = "offline".equals(next) ? failures + 1 : 0;
                // One lost request says nothing yet. The next one tells whether the prompt is still open.
                if (failures == 1 && "ready".equals(state)) return 1000L;
                update = changed || !next.equals(state);
                state = next;
                prompt = open;
                pause = pauseAfter(next, !changed && tookMs < 1000);
            }
            if (update) changed();
            return pause;
        }

        private long pauseAfter(String next, boolean tooFast) {
            switch (next) {
                case "ready":
                    return tooFast ? 2000L : 0L;
                case "refused":
                    return visible ? 5000L : 2 * 60_000L;
                case "passcode": // until the user scans the new QR code, which starts another watch
                case "unsupported":
                    return visible ? 60_000L : BACKGROUND_RETRY_MAX_MS;
                default:
                    if (visible) return 8000L;
                    return Math.min(BACKGROUND_RETRY_MAX_MS, BACKGROUND_RETRY_MS << Math.min(4, failures));
            }
        }

        /** Waits, but starts again early when the app opens or the network changes. */
        private void rest(long ms) {
            synchronized (PromptWatcher.this) {
                if (stopped) return;
                try {
                    PromptWatcher.this.wait(ms);
                } catch (InterruptedException ignored) {}
            }
        }
    }
}
