package com.tailremote.viewer;

import android.content.Context;
import android.os.Handler;
import android.os.Looper;

import org.json.JSONObject;

import java.util.ArrayList;
import java.util.List;
import java.util.Map;
import java.util.TreeMap;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/**
 * Tells the saved PCs that this phone shares its screen, so that they list it with a Connect button.
 *
 * <p>A PC forgets the phone 75 seconds after the last message. The code only travels encrypted: through
 * {@link HostLink}, or HTTPS with Tailscale.
 */
final class ShareAnnouncer {
    private static final long EVERY_MS = 25_000;
    private static final int TIMEOUT_MS = 5000;

    private final Context context;
    private final Runnable onChange;
    private final Handler main = new Handler(Looper.getMainLooper());
    private final ExecutorService pool = Executors.newCachedThreadPool();
    // One lock for each PC, so that a slow message cannot arrive after the one that ends the sharing.
    private final Map<String, Object> locks = new ConcurrentHashMap<>();
    private final Map<String, String> reached = new TreeMap<>();
    private final Runnable round = this::now;
    private volatile int port; // 0 when the sharing has ended
    private volatile String code = "";

    ShareAnnouncer(Context context, Runnable onChange) {
        this.context = context.getApplicationContext();
        this.onChange = onChange;
    }

    void share(int port, String code) {
        this.code = code;
        this.port = port;
        now();
    }

    void now() {
        main.removeCallbacks(round);
        if (port == 0) return;
        sendAll();
        main.postDelayed(round, EVERY_MS);
    }

    void stop() {
        port = 0;
        main.removeCallbacks(round);
        sendAll();
        pool.shutdown(); // what is already on its way still goes out
    }

    /** The names of the PCs that list this phone now. */
    List<String> names() {
        synchronized (reached) {
            return new ArrayList<>(reached.values());
        }
    }

    private void sendAll() {
        List<PromptWatcher.Host> hosts = PromptWatcher.savedHosts(
                context.getSharedPreferences(MainActivity.PREFS_NAME, Context.MODE_PRIVATE));
        synchronized (reached) {
            reached.keySet().removeIf(id -> hosts.stream().noneMatch(host -> host.id.equals(id)));
        }
        for (PromptWatcher.Host host : hosts) pool.execute(() -> send(host));
    }

    private void send(PromptWatcher.Host host) {
        boolean ok = false;
        synchronized (locks.computeIfAbsent(host.id, id -> new Object())) {
            int open = port;
            try {
                JSONObject body = new JSONObject().put("port", open);
                if (open != 0) body.put("code", code);
                HostApi.Answer answer = host.link != null
                        ? host.link.request(context, "share", body, TIMEOUT_MS, conn -> {})
                        : HostApi.post(host.origin, "/api/phone/share", body.toString(), null, TIMEOUT_MS);
                ok = open != 0 && answer.status == 200;
            } catch (Exception ignored) {}
        }
        boolean changed;
        synchronized (reached) {
            changed = ok ? !host.name.equals(reached.put(host.id, host.name)) : reached.remove(host.id) != null;
        }
        if (changed) onChange.run();
    }
}
