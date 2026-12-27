package com.tailremote.viewer;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.graphics.drawable.Icon;
import android.net.ConnectivityManager;
import android.net.Network;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;

import java.util.HashSet;
import java.util.List;
import java.util.Set;

/**
 * Waits in the background for approval prompts, and for PCs that want to see the screen of this phone.
 * Shows a notification for each of them.
 */
public class PromptService extends Service implements PromptWatcher.Listener, ShareAsks.Listener {
    private static final String ACTION_DECLINE = "com.tailremote.viewer.DECLINE_SHARING";
    private static final String EXTRA_HOST = "host";
    private static final String EXTRA_ASK = "ask";
    private static final String CHANNEL_ASK = "asks";
    private static final String CHANNEL_PROMPT = "prompts";
    private static final String CHANNEL_WAITING = "waiting";
    private static final int ID_WAITING = 1;
    private static final int ID_PROMPT = 2;
    private static final int ID_ASK = 4; // 3 belongs to ScreenShareService

    private static PromptService running;

    private final Handler main = new Handler(Looper.getMainLooper());
    private final Set<String> shown = new HashSet<>();
    private final Set<String> shownAsks = new HashSet<>();
    private NotificationManager notifications;
    private PromptWatcher watcher;
    private ShareAsks asks;
    private ConnectivityManager.NetworkCallback networkCallback;

    /** Starts or stops the service to match the switches the user set. */
    static void sync(Context context) {
        Intent intent = new Intent(context, PromptService.class);
        if (!wanted(context)) {
            context.stopService(intent);
            return;
        }
        if (running != null) {
            running.main.post(running::showWaiting);
            return;
        }
        try {
            context.startForegroundService(intent);
        } catch (Exception ignored) {
            // Android can refuse a start from the background. Opening the app starts it again.
        }
    }

    private static boolean wanted(Context context) {
        return PromptWatcher.notificationsWanted(context) || !ShareAsks.backgroundHosts(
                context.getSharedPreferences(MainActivity.PREFS_NAME, MODE_PRIVATE)).isEmpty();
    }

    @Override
    public void onCreate() {
        super.onCreate();
        running = this;
        notifications = getSystemService(NotificationManager.class);
        createChannels();
        startForeground(ID_WAITING, waitingNotification());

        watcher = PromptWatcher.get(this);
        watcher.addListener(this);
        watcher.setBackground(true);
        asks = ShareAsks.get(this);
        asks.addListener(this);
        asks.setBackground(true);

        networkCallback = new ConnectivityManager.NetworkCallback() {
            private boolean first = true;

            @Override
            public void onAvailable(Network network) {
                // Android reports the current network once right after registering.
                if (!first) {
                    watcher.reconnect();
                    asks.reconnect();
                }
                first = false;
            }
        };
        getSystemService(ConnectivityManager.class).registerDefaultNetworkCallback(networkCallback);
        showPrompts();
        showAsks();
    }

    /** Also gives existing channels their name in a newly chosen language. */
    private void createChannels() {
        Context texts = AppLanguage.texts(this);
        NotificationChannel prompts = new NotificationChannel(
                CHANNEL_PROMPT, texts.getString(R.string.channel_prompts), NotificationManager.IMPORTANCE_HIGH);
        prompts.enableVibration(true);
        NotificationChannel share = new NotificationChannel(
                CHANNEL_ASK, texts.getString(R.string.channel_asks), NotificationManager.IMPORTANCE_HIGH);
        share.enableVibration(true);
        notifications.createNotificationChannel(share);
        NotificationChannel waiting = new NotificationChannel(
                CHANNEL_WAITING, texts.getString(R.string.channel_waiting), NotificationManager.IMPORTANCE_MIN);
        waiting.setShowBadge(false);
        notifications.createNotificationChannel(prompts);
        notifications.createNotificationChannel(waiting);
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        startForeground(ID_WAITING, waitingNotification());
        if (intent != null && ACTION_DECLINE.equals(intent.getAction())) {
            for (ShareAsks.Ask ask : asks.open()) {
                if (ask.id.equals(intent.getStringExtra(EXTRA_ASK)) && ask.host.id.equals(intent.getStringExtra(EXTRA_HOST)))
                    asks.settle(ask, false);
            }
        }
        if (!wanted(this)) {
            stopSelf();
            return START_NOT_STICKY;
        }
        return START_STICKY;
    }

    @Override
    public void onDestroy() {
        running = null;
        getSystemService(ConnectivityManager.class).unregisterNetworkCallback(networkCallback);
        watcher.removeListener(this);
        watcher.setBackground(false);
        asks.removeListener(this);
        asks.setBackground(false);
        main.removeCallbacksAndMessages(null);
        for (String host : shown) notifications.cancel(host, ID_PROMPT);
        for (String host : shownAsks) notifications.cancel(host, ID_ASK);
        super.onDestroy();
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }

    @Override
    public void onPromptsChanged() {
        main.post(this::showPrompts);
    }

    @Override
    public void onAsksChanged() {
        main.post(this::showAsks);
    }

    private void showWaiting() {
        createChannels();
        notifications.notify(ID_WAITING, waitingNotification());
    }

    private void showPrompts() {
        if (running != this) return;
        Set<String> open = new HashSet<>();
        for (PromptWatcher.Prompt prompt : watcher.prompts()) {
            if (!prompt.host.notify || watcher.onScreen(prompt.host)) continue;
            open.add(prompt.host.id);
            notifications.notify(prompt.host.id, ID_PROMPT, promptNotification(prompt));
        }
        for (String host : shown) {
            if (!open.contains(host)) notifications.cancel(host, ID_PROMPT);
        }
        shown.clear();
        shown.addAll(open);
    }

    private void showAsks() {
        if (running != this) return;
        Set<String> open = new HashSet<>();
        for (ShareAsks.Ask ask : asks.open()) {
            // The app on screen asks by itself, and a phone that already shares has nothing to ask.
            if (asks.visible() || ScreenShareService.announce()) continue;
            open.add(ask.host.id);
            notifications.notify(ask.host.id, ID_ASK, askNotification(ask));
        }
        for (String host : shownAsks) {
            if (!open.contains(host)) notifications.cancel(host, ID_ASK);
        }
        shownAsks.clear();
        shownAsks.addAll(open);
    }

    // Android only lets an app that is on screen ask for the picture of the screen, so this opens the app.
    private Notification askNotification(ShareAsks.Ask ask) {
        Context texts = AppLanguage.texts(this);
        PendingIntent open = PendingIntent.getActivity(this, 1,
                new Intent(this, MainActivity.class)
                        .setAction(MainActivity.ACTION_SHARE)
                        .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK),
                PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
        PendingIntent decline = PendingIntent.getService(this, ask.host.id.hashCode(),
                new Intent(this, PromptService.class)
                        .setAction(ACTION_DECLINE)
                        .putExtra(EXTRA_HOST, ask.host.id)
                        .putExtra(EXTRA_ASK, ask.id),
                PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
        Icon icon = Icon.createWithResource(this, R.drawable.ic_notification);
        return new Notification.Builder(this, CHANNEL_ASK)
                .setSmallIcon(R.drawable.ic_notification)
                .setContentTitle(texts.getString(R.string.ask_title, ask.host.name))
                .setContentText(texts.getString(R.string.ask_text))
                .setContentIntent(open)
                .setAutoCancel(true)
                .setOnlyAlertOnce(true)
                .addAction(new Notification.Action.Builder(icon, texts.getString(R.string.ask_decline), decline).build())
                .addAction(new Notification.Action.Builder(icon, texts.getString(R.string.ask_share), open).build())
                .build();
    }

    private Notification waitingNotification() {
        StringBuilder names = new StringBuilder();
        SharedPreferences prefs = getSharedPreferences(MainActivity.PREFS_NAME, MODE_PRIVATE);
        boolean prompts = PromptWatcher.notificationsWanted(this);
        List<PromptWatcher.Host> hosts =
                prompts ? PromptWatcher.savedHosts(prefs) : ShareAsks.backgroundHosts(prefs);
        for (PromptWatcher.Host host : hosts) {
            if (prompts && !host.notify) continue;
            if (names.length() > 0) names.append(", ");
            names.append(host.name);
        }
        return new Notification.Builder(this, CHANNEL_WAITING)
                .setSmallIcon(R.drawable.ic_notification)
                .setContentTitle(AppLanguage.texts(this).getString(prompts ? R.string.waiting_title : R.string.waiting_asks))
                .setContentText(names)
                .setContentIntent(openRequests())
                .setOngoing(true)
                .setShowWhen(false)
                .build();
    }

    // Without a picture, because the notification can show up on the lock screen. Answering happens in
    // the app, so Android asks for the phone's own lock first.
    private Notification promptNotification(PromptWatcher.Prompt prompt) {
        int text = "credentials".equals(prompt.kind) ? R.string.prompt_code
                : "confirm".equals(prompt.kind) ? R.string.prompt_confirm
                : R.string.prompt_unreachable;
        return new Notification.Builder(this, CHANNEL_PROMPT)
                .setSmallIcon(R.drawable.ic_notification)
                .setContentTitle(AppLanguage.texts(this).getString(R.string.prompt_title, prompt.host.name))
                .setContentText(AppLanguage.texts(this).getString(text))
                .setContentIntent(openRequests())
                .setAutoCancel(true)
                .setOnlyAlertOnce(true)
                .build();
    }

    private PendingIntent openRequests() {
        Intent intent = new Intent(this, MainActivity.class)
                .setAction(MainActivity.ACTION_REQUESTS)
                .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        return PendingIntent.getActivity(
                this, 0, intent, PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
    }
}
