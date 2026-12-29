package com.tailremote.viewer;

import android.app.Activity;
import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.ServiceInfo;
import android.content.res.Configuration;
import android.graphics.drawable.Icon;
import android.hardware.display.DisplayManager;
import android.media.projection.MediaProjection;
import android.media.projection.MediaProjectionManager;
import android.net.Uri;
import android.net.ConnectivityManager;
import android.net.Network;
import android.os.Build;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.IBinder;
import android.os.Looper;
import android.os.PowerManager;
import android.os.SystemClock;
import android.provider.Settings;
import android.util.DisplayMetrics;
import android.util.Log;
import android.view.Display;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.URLDecoder;
import java.net.URLConnection;
import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import java.util.UUID;
import java.util.concurrent.Callable;
import java.util.concurrent.FutureTask;
import java.util.concurrent.TimeUnit;

/**
 * Shares the screen of this phone (beta). Another device opens the viewer page from here.
 * Control is opt-in through Android's Accessibility service. Android 10 and newer can also send
 * captured playback audio when the viewer asks for it.
 *
 * <p>One viewer at a time. The connection, the encoder and the viewer belong to the "share" thread, the
 * requests of the page come in on the threads of {@link ShareServer}.
 */
public class ScreenShareService extends Service implements RtcSession.Listener, ScreenEncoder.Sink {
    private static final String TAG = "TailRemote";
    private static final String ACTION_STOP = "com.tailremote.viewer.STOP_SHARING";
    private static final String EXTRA_RESULT = "result";
    private static final String EXTRA_DATA = "data";
    private static final String CHANNEL = "share";
    private static final String KEY_CODE = "share_code";
    private static final String COOKIE = "tr_auth";
    private static final String DISPLAY_ID = "screen";
    private static final int NOTIFICATION = 3;
    private static final int FIRST_PORT = 7444;
    private static final int PORT_TRIES = 6;
    private static final int MAX_FPS = 60;
    private static final int START_BITRATE = 6_000_000;
    private static final int MAX_BITRATE = 25_000_000;
    private static final long CONNECT_TIMEOUT_MS = 20_000;
    private static final long REQUEST_TIMEOUT_S = 10;

    private static final class Viewer {
        final String id = UUID.randomUUID().toString().replace("-", "");
        String address;
        String page;
        RtcSession rtc;
        boolean connected;
        int fps;
        int maxWidth;
        int maxHeight;
        int maxBitrate;
        int bitrate;
        long firstTimeUs = -1;
        long frames;
        StreamSize size;
    }

    private static final class Refused extends Exception {
        final int status;
        final String code;

        Refused(int status, String message, String code) {
            super(message);
            this.status = status;
            this.code = code;
        }
    }

    private static volatile ScreenShareService running;
    private static volatile Runnable onChange;
    private static volatile boolean failed;

    private final Handler main = new Handler(Looper.getMainLooper());
    private HandlerThread thread;
    private Handler share;
    private ShareAccess access;
    private ShareServer server;
    private ShareAnnouncer announcer;
    private volatile int port;
    private MediaProjection projection;
    private ScreenEncoder encoder;
    private AudioEncoder audio;
    private PowerManager.WakeLock screenOn;
    private volatile Viewer viewer;
    private volatile int screenWidth;
    private volatile int screenHeight;
    private boolean stopped;

    private final DisplayManager.DisplayListener displayListener = new DisplayManager.DisplayListener() {
        @Override
        public void onDisplayAdded(int id) {}

        @Override
        public void onDisplayRemoved(int id) {}

        @Override
        public void onDisplayChanged(int id) {
            if (id == Display.DEFAULT_DISPLAY) followScreen();
        }
    };

    private final ConnectivityManager.NetworkCallback networkCallback = new ConnectivityManager.NetworkCallback() {
        @Override
        public void onAvailable(Network network) {
            announcer.now();
            changed();
        }

        @Override
        public void onLost(Network network) {
            changed();
        }
    };

    // The rest of the app.

    /** Whether the app contains the video connection for the processor of this device. */
    static boolean supported() {
        for (String abi : Build.SUPPORTED_ABIS) {
            if (abi.equals("arm64-v8a") || abi.equals("armeabi-v7a") || abi.equals("x86_64")) return true;
        }
        return false;
    }

    /** Runs on any thread whenever {@link #stateJson} gives a new answer. */
    static void setOnChange(Runnable listener) {
        onChange = listener;
    }

    /** `result` and `data` are the user's answer to the question of Android whether to record the screen. */
    static void start(Context context, int result, Intent data) {
        failed = false;
        context.startForegroundService(new Intent(context, ScreenShareService.class)
                .putExtra(EXTRA_RESULT, result)
                .putExtra(EXTRA_DATA, data));
    }

    /** Tells the PCs again right now. False when this phone does not share its screen. */
    static boolean announce() {
        ScreenShareService service = running;
        if (service == null || service.port == 0) return false;
        service.announcer.now();
        return true;
    }

    static void stop(Context context) {
        context.stopService(new Intent(context, ScreenShareService.class));
    }

    static void changeCode(Context context) {
        String next = ShareAccess.newCode();
        context.getSharedPreferences(MainActivity.PREFS_NAME, MODE_PRIVATE).edit().putString(KEY_CODE, next).apply();
        ScreenShareService service = running;
        if (service == null) return;
        service.access.setCode(next);
        service.announcer.share(service.port, next);
        service.share.post(() -> service.closeViewer(service.viewer));
        changed();
    }

    /** Shows the notification in the language the user just chose. */
    static void languageChanged() {
        ScreenShareService service = running;
        if (service != null) service.share.post(() -> {
            if (!service.stopped) service.showNotification(false);
        });
    }

    static String stateJson(Context context) {
        JSONObject out = new JSONObject();
        try {
            ScreenShareService service = running;
            boolean active = service != null && service.port != 0;
            out.put("supported", supported());
            out.put("control", RemoteControlService.enabled());
            out.put("active", active);
            out.put("failed", failed);
            if (active) {
                out.put("code", service.access.code());
                JSONArray links = new JSONArray();
                for (ShareNetwork.Address address : ShareNetwork.addresses(context)) {
                    links.put(new JSONObject()
                            .put("kind", address.kind)
                            .put("address", address.ip + ":" + service.port));
                }
                out.put("links", links);
                out.put("told", new JSONArray(service.announcer.names()));
                Viewer now = service.viewer;
                out.put("viewer", now != null && now.connected ? now.address : "");
            }
        } catch (JSONException ignored) {}
        return out.toString();
    }

    private static void changed() {
        Runnable listener = onChange;
        if (listener != null) listener.run();
    }

    // Start and end.

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        if (intent == null || ACTION_STOP.equals(intent.getAction())) {
            stopSelf();
            return START_NOT_STICKY;
        }
        try {
            // Android wants to see the notification before it hands out the picture of the screen.
            showNotification(true);
            if (projection == null) begin(intent);
        } catch (Exception | UnsatisfiedLinkError e) {
            Log.w(TAG, "sharing did not start", e);
            failed = true;
            stopSelf();
        }
        changed();
        return START_NOT_STICKY;
    }

    @SuppressWarnings("deprecation")
    private void begin(Intent intent) throws IOException {
        Intent data = intent.getParcelableExtra(EXTRA_DATA);
        projection = getSystemService(MediaProjectionManager.class)
                .getMediaProjection(intent.getIntExtra(EXTRA_RESULT, Activity.RESULT_CANCELED), data);
        if (projection == null) throw new IOException("no permission for the screen");

        thread = new HandlerThread("share");
        thread.start();
        share = new Handler(thread.getLooper());
        projection.registerCallback(new MediaProjection.Callback() {
            @Override
            public void onStop() {
                // The user stopped it in the status bar, or Android did because the phone got locked.
                stopSelf();
            }
        }, main);

        SharedPreferences prefs = getSharedPreferences(MainActivity.PREFS_NAME, MODE_PRIVATE);
        String code = prefs.getString(KEY_CODE, "");
        if (!ShareAccess.isCode(code)) {
            code = ShareAccess.newCode();
            prefs.edit().putString(KEY_CODE, code).apply();
        }
        access = new ShareAccess(code);
        readScreenSize();
        encoder = new ScreenEncoder(projection, screenWidth, screenHeight,
                getResources().getDisplayMetrics().densityDpi, share, this);
        audio = new AudioEncoder(projection, this::onAudio);
        // A dark phone shows nothing, and newer ones end the sharing when they lock. Works in services too.
        screenOn = getSystemService(PowerManager.class).newWakeLock(
                PowerManager.SCREEN_DIM_WAKE_LOCK, "tailremote:watched");
        screenOn.setReferenceCounted(false);

        server = new ShareServer(this::handle);
        running = this;
        announcer = new ShareAnnouncer(this, ScreenShareService::changed);
        port = server.start(FIRST_PORT, PORT_TRIES);
        announcer.share(port, access.code());
        getSystemService(DisplayManager.class).registerDisplayListener(displayListener, share);
        getSystemService(ConnectivityManager.class).registerDefaultNetworkCallback(networkCallback);
    }

    @Override
    public void onDestroy() {
        running = null;
        if (announcer != null) announcer.stop();
        if (server != null) server.stop();
        if (port != 0) {
            getSystemService(DisplayManager.class).unregisterDisplayListener(displayListener);
            getSystemService(ConnectivityManager.class).unregisterNetworkCallback(networkCallback);
        }
        if (share != null) {
            share.post(() -> {
                stopped = true;
                closeViewer(viewer);
                if (encoder != null) encoder.release();
                if (audio != null) audio.stop();
                projection.stop();
            });
            thread.quitSafely();
        } else if (projection != null) {
            projection.stop();
        }
        changed();
        super.onDestroy();
    }

    /** Since Android 12 the size of the screen comes from here, and that is later than the display listener. */
    @Override
    public void onConfigurationChanged(Configuration now) {
        super.onConfigurationChanged(now);
        if (share != null) share.post(this::followScreen);
    }

    private void showNotification(boolean first) {
        NotificationManager notifications = getSystemService(NotificationManager.class);
        NotificationChannel channel = new NotificationChannel(
                CHANNEL, AppLanguage.texts(this).getString(R.string.channel_share), NotificationManager.IMPORTANCE_LOW);
        channel.setShowBadge(false);
        notifications.createNotificationChannel(channel);
        Viewer now = viewer;
        Context texts = AppLanguage.texts(this);
        PendingIntent open = PendingIntent.getActivity(this, 1,
                new Intent(this, MainActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK),
                PendingIntent.FLAG_IMMUTABLE);
        PendingIntent stop = PendingIntent.getService(this, 2,
                new Intent(this, ScreenShareService.class).setAction(ACTION_STOP), PendingIntent.FLAG_IMMUTABLE);
        Notification notification = new Notification.Builder(this, CHANNEL)
                .setSmallIcon(R.drawable.ic_notification)
                .setContentTitle(texts.getString(R.string.share_title))
                .setContentText(now != null && now.connected
                        ? texts.getString(R.string.share_watched, now.address)
                        : texts.getString(R.string.share_waiting))
                .setContentIntent(open)
                .setOngoing(true)
                .setOnlyAlertOnce(true)
                .addAction(new Notification.Action.Builder(
                        Icon.createWithResource(this, R.drawable.ic_notification),
                        texts.getString(R.string.share_stop), stop).build())
                .build();
        if (!first) {
            notifications.notify(NOTIFICATION, notification);
        } else if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
            startForeground(NOTIFICATION, notification, ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PROJECTION);
        } else {
            startForeground(NOTIFICATION, notification);
        }
    }

    /** Returns true if the screen has another size than before, usually because the phone was turned. */
    @SuppressWarnings("deprecation")
    private boolean readScreenSize() {
        DisplayMetrics metrics = new DisplayMetrics();
        getSystemService(DisplayManager.class).getDisplay(Display.DEFAULT_DISPLAY).getRealMetrics(metrics);
        if (metrics.widthPixels == screenWidth && metrics.heightPixels == screenHeight) return false;
        screenWidth = metrics.widthPixels;
        screenHeight = metrics.heightPixels;
        Log.i(TAG, "screen " + screenWidth + "x" + screenHeight);
        return true;
    }

    // The viewer. Everything here runs on the "share" thread.

    private <T> T onShareThread(Callable<T> work) throws Exception {
        FutureTask<T> task = new FutureTask<>(work);
        if (!share.post(task)) throw new Refused(503, "Sharing has ended.", null);
        try {
            return task.get(REQUEST_TIMEOUT_S, TimeUnit.SECONDS);
        } catch (java.util.concurrent.ExecutionException e) {
            if (e.getCause() instanceof Refused) throw (Refused) e.getCause();
            throw e;
        }
    }

    private JSONObject openViewer(Viewer next, String offer, String[] addresses) throws Exception {
        if (stopped) throw new Refused(503, "Sharing has ended.", null);
        Viewer old = viewer;
        // The same device may come back after a lost connection. Another one has to wait its turn.
        if (old != null && !old.address.equals(next.address)) {
            throw new Refused(409, "Another device is already watching this phone.", null);
        }
        closeViewer(old);
        next.rtc = new RtcSession(share, this, next.maxBitrate);
        String answer = next.rtc.answer(offer, addresses);
        if (answer == null) {
            next.rtc.close();
            throw new Refused(400, "SDP offer negotiation failed", null);
        }
        viewer = next;
        share.postDelayed(() -> {
            if (!next.connected) closeViewer(next);
        }, CONNECT_TIMEOUT_MS);
        return new JSONObject().put("sessionID", next.id).put("sdp", answer)
                .put("viewOnly", !RemoteControlService.enabled());
    }

    private void closeViewer(Viewer which) {
        if (which == null || which != viewer) return;
        viewer = null;
        encoder.stop();
        if (audio != null) audio.stop();
        which.rtc.close();
        if (screenOn.isHeld()) screenOn.release();
        if (!stopped) showNotification(false);
        changed();
    }

    /** Gives the picture the shape of the screen again, for example after the phone was turned. */
    private void followScreen() {
        if (!stopped && readScreenSize() && viewer != null && encoder.running()) startEncoder(viewer);
    }

    private void startEncoder(Viewer to) {
        to.size = StreamSize.fit(screenWidth, screenHeight, to.fps, to.rtc.profile(), to.maxWidth, to.maxHeight);
        try {
            encoder.start(to.size, to.fps, to.bitrate, to.rtc.profile().startsWith("64"));
        } catch (IOException | RuntimeException e) {
            Log.w(TAG, "cannot record the screen", e);
            closeViewer(to);
        }
    }

    private Viewer viewerOf(RtcSession session) {
        Viewer now = viewer;
        return now != null && now.rtc == session ? now : null;
    }

    @Override
    public void onConnected(RtcSession session) {
        Viewer now = viewerOf(session);
        if (now == null || now.connected) return;
        now.connected = true;
        screenOn.acquire();
        readScreenSize();
        startEncoder(now);
        if (audio != null && AudioEncoder.supported() && !audio.start()) {
            Log.i(TAG, "playback audio is not available on this phone");
        }
        if (viewer == now) showNotification(false);
        changed();
    }

    @Override
    public void onDisconnected(RtcSession session) {
        closeViewer(viewerOf(session));
    }

    @Override
    public void onKeyframeWanted(RtcSession session) {
        if (viewerOf(session) != null) encoder.requestKeyframe();
    }

    @Override
    public void onTargetBitrate(RtcSession session, int bitsPerSecond) {
        Viewer now = viewerOf(session);
        if (now == null) return;
        now.bitrate = Math.max(RtcSession.MIN_BITRATE, Math.min(bitsPerSecond, now.maxBitrate));
        encoder.setBitrate(now.bitrate);
    }

    @Override
    public void onChannelOpen(RtcSession session, String label) {
        // The picture of a phone has no mouse pointer in it.
        if ("input".equals(label)) session.send(new byte[] {0x10, 0});
    }

    @Override
    public void onMessage(RtcSession session, byte[] data) {
        if (viewerOf(session) == null || data.length == 0) return;
        if ((data[0] & 0xff) >= 0x20) {
            if ("request-keyframe".equals(new String(data, StandardCharsets.UTF_8))) encoder.requestKeyframe();
            return;
        }
        if (RemoteControlService.enabled()) handleInput(session, data);
    }

    private void handleInput(RtcSession session, byte[] data) {
        int op = data[0] & 0xff;
        try {
            switch (op) {
                case 0x01: // pointer move
                    if (data.length >= 6) RemoteControlService.pointerMove(u16(data, 2), u16(data, 4));
                    break;
                case 0x02: // pointer down
                    if (data.length >= 7) RemoteControlService.pointerDown(u16(data, 3), u16(data, 5));
                    break;
                case 0x03: // pointer up
                    if (data.length >= 8) RemoteControlService.pointerUp(u16(data, 3), u16(data, 5), data[2] & 0xff);
                    break;
                case 0x04: // wheel
                    if (data.length >= 15) {
                        float x = u16(data, 3), y = u16(data, 5);
                        float dy = ByteBuffer.wrap(data).order(java.nio.ByteOrder.LITTLE_ENDIAN).getFloat(11);
                        RemoteControlService.scroll(x, y, Math.max(-900, Math.min(900, dy)));
                    }
                    break;
                case 0x05: // key down
                case 0x06: // key up
                    if (data.length >= 4) {
                        int size = Math.min(data[3] & 0xff, data.length - 4);
                        String code = new String(data, 4, size, StandardCharsets.UTF_8);
                        int modifiers = data[1] & 0xff;
                        RemoteControlService.key(code, op == 0x05, modifiers);
                        if (op == 0x05 && "KeyC".equals(code) && (modifiers & 10) != 0 && (modifiers & 4) == 0) {
                            share.postDelayed(() -> sendClipboard(session), 120);
                        }
                    }
                    break;
                case 0x07: // text
                    if (data.length >= 3) {
                        int size = Math.min((data[1] & 0xff) | ((data[2] & 0xff) << 8), data.length - 3);
                        RemoteControlService.text(new String(data, 3, size, StandardCharsets.UTF_8));
                    }
                    break;
                default:
                    break;
            }
        } catch (RuntimeException ignored) {
            // A malformed input packet must not end the sharing service.
        }
    }

    private static float u16(byte[] data, int offset) {
        return ((data[offset] & 0xff) | ((data[offset + 1] & 0xff) << 8)) / 65535f;
    }

    private void sendClipboard(RtcSession session) {
        if (viewerOf(session) == null) return;
        Uri image = RemoteControlService.clipboardUri(this);
        if (image != null && sendClipboardImage(session, image)) return;
        byte[] text = RemoteControlService.clipboardText(this).getBytes(StandardCharsets.UTF_8);
        if (text.length > 4 * 1024 * 1024) return;
        ByteBuffer packet = ByteBuffer.allocate(6 + text.length).order(java.nio.ByteOrder.LITTLE_ENDIAN);
        packet.put((byte) 0x12).put((byte) 0).putInt(text.length).put(text);
        session.send(packet.array());
    }

    private boolean sendClipboardImage(RtcSession session, Uri source) {
        String mime = getContentResolver().getType(source);
        String extension = mime != null && mime.equals("image/jpeg") ? ".jpg"
                : mime != null && mime.equals("image/webp") ? ".webp" : ".png";
        String name = "clipboard-" + UUID.randomUUID().toString().replace("-", "") + extension;
        File file = ApkFileProvider.getClipboardFile(this, name);
        if (file == null) return false;
        long size = 0;
        try (InputStream in = getContentResolver().openInputStream(source);
             FileOutputStream out = new FileOutputStream(file)) {
            if (in == null) return false;
            byte[] chunk = new byte[16 * 1024];
            for (int count; (count = in.read(chunk)) > 0; ) {
                size += count;
                if (size > 16L * 1024 * 1024) return false;
                out.write(chunk, 0, count);
            }
        } catch (IOException | SecurityException e) {
            return false;
        }
        byte[] token = name.getBytes(StandardCharsets.UTF_8);
        byte[] display = name.getBytes(StandardCharsets.UTF_8);
        if (token.length > 255 || display.length > 255) return false;
        ByteBuffer packet = ByteBuffer.allocate(3 + 8 + 2 + token.length + 2 + display.length)
                .order(java.nio.ByteOrder.LITTLE_ENDIAN);
        packet.put((byte) 0x13).putShort((short) 1).putLong(size)
                .putShort((short) token.length).put(token)
                .putShort((short) display.length).put(display);
        session.send(packet.array());
        return true;
    }

    private ShareServer.Response uploadClipboardFile(ShareServer.Request request) throws Exception {
        String rawName = request.header("X-Filename");
        String name = rawName.isEmpty() ? "clipboard-file" : URLDecoder.decode(rawName, StandardCharsets.UTF_8.name());
        name = new File(name).getName().replaceAll("[^A-Za-z0-9._-]", "_");
        if (name.isEmpty() || name.equals(".") || name.equals("..")) name = "clipboard-file";
        String token = UUID.randomUUID().toString().replace("-", "") + "-" + name;
        File file = ApkFileProvider.getClipboardFile(this, token);
        if (file == null) throw new Refused(400, "Invalid clipboard file name", null);
        try (FileOutputStream out = new FileOutputStream(file)) {
            out.write(request.bytes);
        }
        return json(new JSONObject().put("name", name).put("path", token));
    }

    private ShareServer.Response downloadClipboardFile(ShareServer.Request request) throws Exception {
        String token = query(request.query, "token");
        File file = ApkFileProvider.getClipboardFile(this, token);
        if (file == null || !file.isFile() || file.length() > 16L * 1024 * 1024) {
            throw new Refused(404, "File not found", null);
        }
        byte[] bytes = java.nio.file.Files.readAllBytes(file.toPath());
        String type = URLConnection.guessContentTypeFromName(file.getName());
        return new ShareServer.Response(200, type == null ? "application/octet-stream" : type, bytes);
    }

    private static String query(String raw, String wanted) {
        for (String part : raw.split("&")) {
            String[] pair = part.split("=", 2);
            if (pair.length == 2 && wanted.equals(pair[0])) {
                try { return URLDecoder.decode(pair[1], StandardCharsets.UTF_8.name()); }
                catch (Exception ignored) { return ""; }
            }
        }
        return "";
    }

    @Override
    public void onFrame(ByteBuffer data, int offset, int size, long timeUs, boolean keyframe) {
        Viewer now = viewer;
        if (now == null) return;
        if (now.firstTimeUs < 0) now.firstTimeUs = timeUs;
        now.frames++;
        now.rtc.sendFrame(data, offset, size, (int) ((timeUs - now.firstTimeUs) * 9 / 100), keyframe);
    }

    private void onAudio(byte[] packet, long timeUs) {
        Viewer now = viewer;
        if (now != null && now.connected) now.rtc.sendAudio(packet, timeUs);
    }

    @Override
    public void onEncoderFailed() {
        Viewer now = viewer;
        // The page connects again by itself, and that starts a new encoder.
        if (now != null) closeViewer(now);
    }

    // The requests of the viewer page. Everything here runs on the threads of the server.

    private ShareServer.Response handle(ShareServer.Request request) {
        try {
            return route(request);
        } catch (Refused e) {
            return error(e.status, e.getMessage(), e.code);
        } catch (JSONException e) {
            return error(400, "Invalid JSON body", null);
        } catch (Exception e) {
            Log.w(TAG, request.method + " " + request.path, e);
            return error(500, "The phone could not do that.", null);
        }
    }

    private ShareServer.Response route(ShareServer.Request request) throws Exception {
        List<ShareNetwork.Address> addresses = ShareNetwork.addresses(this);
        String here = request.local.getHostAddress();
        boolean allowed = false;
        for (ShareNetwork.Address address : addresses) allowed |= address.ip.equals(here);
        if (!allowed) throw new Refused(403, "Private connection required.", null);
        // A name that points here could belong to a page that wants to use the login of the browser.
        String host = here + ":" + request.port;
        if (!host.equals(request.header("Host"))) throw new Refused(403, "Unknown host.", null);

        String method = request.method;
        boolean reads = "GET".equals(method) || "HEAD".equals(method);
        if (!reads && !("http://" + host).equals(request.header("Origin"))) {
            throw new Refused(403, "Open this action from TailRemote.", null);
        }
        String path = request.path;
        String from = request.remote.getHostAddress();

        if (reads && path.regionMatches(true, 0, "/t/", 0, 3)) return enterByLink(from, path.substring(3));
        if ("POST".equals(method) && "/api/auth".equals(path)) {
            String typed = new JSONObject(request.body).optString("token");
            switch (access.check(from, typed, SystemClock.elapsedRealtime())) {
                case ShareAccess.OK: return login(ShareServer.Response.json(200, "{}"));
                case ShareAccess.WAIT: return tooManyTries();
                default: return needsCode("Invalid access token.");
            }
        }

        boolean api = path.startsWith("/api/");
        boolean index = path.equals("/") || path.equals("/index.html") || path.startsWith("/display/");
        // The files of the page are the same for everyone. Checking the cookie there as well would count an
        // old code once for each file and lock the device out.
        if (!api && !index) {
            if (!reads) throw new Refused(405, "Not found", null);
            return asset(path);
        }
        boolean loggedIn = false;
        String cookie = request.cookie(COOKIE);
        if (!cookie.isEmpty()) {
            int result = access.check(from, cookie, SystemClock.elapsedRealtime());
            if (result == ShareAccess.WAIT) return logout(tooManyTries());
            loggedIn = result == ShareAccess.OK;
        }
        if (api && loggedIn) return api(request, from, addresses);
        ShareServer.Response response = api ? needsCode("Authentication required.") : index(loggedIn);
        return cookie.isEmpty() || loggedIn ? response : logout(response);
    }

    private ShareServer.Response api(ShareServer.Request request, String from,
                                     List<ShareNetwork.Address> addresses) throws Exception {
        String page = request.header("X-TailRemote-Viewer");
        String what = request.method + " " + request.path;
        switch (what) {
            case "GET /api/status":
                return json(status());
            case "GET /api/device":
                return json(new JSONObject().put("service", "tailremote").put("name", name())
                        .put("deviceType", "phone").put("viewing", false));
            case "GET /api/control-state":
                return json(new JSONObject().put("viewing", false));
            case "POST /api/access/request":
                access.addPage(from, page);
                // fall through
            case "GET /api/access/request":
                return json(new JSONObject().put("role", access.hasPage(from, page) ? "view" : "denied").put("id", 1));
            default:
        }
        if (!access.hasPage(from, page)) throw new Refused(403, "Viewer access required", "access-denied");
        if (what.equals("GET /api/clipboard")) {
            return json(new JSONObject().put("text", RemoteControlService.clipboardText(this)));
        }
        if (what.equals("GET /api/files/download")) return downloadClipboardFile(request);
        if (what.equals("POST /api/files/upload")) {
            if (!"clipboard".equalsIgnoreCase(request.header("X-Destination"))) {
                throw new Refused(400, "Only clipboard files are supported on Android", null);
            }
            return uploadClipboardFile(request);
        }
        if (what.equals("POST /api/clipboard")) {
            JSONObject body = request.body.isEmpty() ? new JSONObject() : new JSONObject(request.body);
            if (body.has("files")) {
                JSONArray files = body.optJSONArray("files");
                List<Uri> uris = new ArrayList<>();
                if (files != null) {
                    for (int i = 0; i < files.length(); i++) {
                        File file = ApkFileProvider.getClipboardFile(this, files.optString(i, ""));
                        if (file != null && file.isFile()) uris.add(ApkFileProvider.getClipboardUri(file.getName()));
                    }
                }
                if (uris.isEmpty()) throw new Refused(400, "No valid clipboard files", null);
                RemoteControlService.setClipboardFiles(this, uris);
                return json(new JSONObject());
            }
            if (body.has("text") || body.has("html")) {
                RemoteControlService.setClipboardText(this, body.optString("text", ""));
                return json(new JSONObject());
            }
            throw new Refused(400, "Expected clipboard text, html, or files", null);
        }
        if (what.equals("POST /api/offer")) {
            JSONObject body = new JSONObject(request.body);
            Viewer next = new Viewer();
            next.address = from;
            next.page = page;
            next.fps = fps(body);
            next.maxWidth = side(body, "maxWidth");
            next.maxHeight = side(body, "maxHeight");
            next.maxBitrate = maxBitrate(body);
            next.bitrate = Math.min(START_BITRATE, next.maxBitrate);
            String offer = body.getString("sdp");
            String[] ips = ipsFor(request.local.getHostAddress(), addresses);
            return json(onShareThread(() -> openViewer(next, offer, ips)));
        }
        String[] parts = request.path.split("/");
        if (parts.length >= 4 && parts[2].equals("sessions")) {
            String action = request.method + (parts.length > 4 ? " " + parts[4] : "");
            JSONObject body = request.body.isEmpty() ? new JSONObject() : new JSONObject(request.body);
            return json(onShareThread(() -> sessionAction(parts[3], page, action, body)));
        }
        throw new Refused(404, "Endpoint not implemented", null);
    }

    // On the "share" thread.
    private JSONObject sessionAction(String id, String page, String action, JSONObject body) throws Exception {
        Viewer now = viewer;
        if (now == null || !now.id.equals(id) || !now.page.equals(page)) throw new Refused(404, "Session closed", null);
        switch (action) {
            case "DELETE":
                closeViewer(now);
                return new JSONObject();
            case "GET stats":
                return new JSONObject()
                        .put("encoderImplementation", "MediaCodec")
                        .put("powerEfficientEncoder", true)
                        .put("framesEncoded", now.frames)
                        .put("frameWidth", now.size == null ? 0 : now.size.width)
                        .put("frameHeight", now.size == null ? 0 : now.size.height)
                        .put("targetBitrate", now.bitrate)
                        .put("maxBitrate", now.maxBitrate)
                        .put("captureFps", now.fps);
            case "POST stream":
            case "POST display":
                if (body.optBoolean("updateBitrate")) {
                    now.maxBitrate = maxBitrate(body);
                    now.rtc.setMaxBitrate(now.maxBitrate);
                    now.bitrate = Math.min(now.bitrate, now.maxBitrate);
                    encoder.setBitrate(now.bitrate);
                }
                if (body.has("fps") && fps(body) != now.fps) {
                    now.fps = fps(body);
                    if (now.connected) startEncoder(now);
                }
                return new JSONObject();
            default:
                throw new Refused(404, "Not found", null);
        }
    }

    private static int fps(JSONObject body) {
        return Math.max(10, Math.min(body.optInt("fps", MAX_FPS), MAX_FPS));
    }

    private static int side(JSONObject body, String name) {
        int value = body.optInt(name, 0);
        return value >= 320 && value <= 16384 ? value : 0;
    }

    private static int maxBitrate(JSONObject body) {
        double mbps = body.optDouble("maxBitrateMbps", 0);
        return mbps >= 1 ? (int) Math.min(mbps * 1_000_000, MAX_BITRATE) : MAX_BITRATE;
    }

    /** The address the page came from works for sure, so it goes first. */
    private static String[] ipsFor(String here, List<ShareNetwork.Address> addresses) {
        java.util.LinkedHashSet<String> ips = new java.util.LinkedHashSet<>();
        ips.add(here);
        for (ShareNetwork.Address address : addresses) ips.add(address.ip);
        return ips.toArray(new String[0]);
    }

    private JSONObject status() throws JSONException {
        int width = screenWidth;
        int height = screenHeight;
        JSONObject screen = new JSONObject()
                .put("id", DISPLAY_ID).put("name", name())
                .put("width", width).put("height", height)
                .put("pixelWidth", width).put("pixelHeight", height)
                .put("refreshRate", MAX_FPS).put("primary", true).put("isVirtual", false)
                .put("modes", new JSONArray());
        return new JSONObject()
                .put("name", name())
                .put("platform", "android")
                .put("deviceType", "phone")
                .put("audio", AudioEncoder.supported())
                .put("codecs", new JSONArray().put("H264"))
                .put("sameDevice", false).put("localSettings", false).put("viewerAccess", true)
                .put("screenRecording", true).put("accessibility", RemoteControlService.enabled())
                .put("displays", new JSONArray().put(screen))
                .put("displayModes", false).put("virtualDisplays", false)
                .put("connections", viewer == null ? 0 : 1)
                .put("sessions", new JSONArray())
                .put("update", new JSONObject().put("current", version()).put("state", "idle"));
    }

    private String name() {
        String name = Settings.Global.getString(getContentResolver(), "device_name");
        return name == null || name.trim().isEmpty() ? Build.MODEL : name.trim();
    }

    private String version() {
        try {
            return getPackageManager().getPackageInfo(getPackageName(), 0).versionName;
        } catch (Exception e) {
            return "";
        }
    }

    private ShareServer.Response enterByLink(String from, String typed) {
        int result = access.check(from, typed, SystemClock.elapsedRealtime());
        if (result == ShareAccess.WAIT) return tooManyTries();
        ShareServer.Response home = new ShareServer.Response(302, "text/plain", new byte[0]).with("Location", "/");
        // With a wrong code the page itself asks for the right one.
        return result == ShareAccess.OK ? login(home) : home;
    }

    private ShareServer.Response login(ShareServer.Response response) {
        return response.with("Set-Cookie",
                COOKIE + "=" + access.code() + "; HttpOnly; SameSite=Lax; Path=/; Max-Age=31536000");
    }

    private static ShareServer.Response logout(ShareServer.Response response) {
        return response.with("Set-Cookie", COOKIE + "=; HttpOnly; SameSite=Lax; Path=/; Max-Age=0");
    }

    private static ShareServer.Response needsCode(String message) {
        return ShareServer.Response.json(401, "{\"error\":\"" + message + "\",\"authRequired\":true}");
    }

    private static ShareServer.Response tooManyTries() {
        return ShareServer.Response.json(429,
                "{\"error\":\"Too many failed attempts. Try again in a minute.\",\"authRequired\":true}")
                .with("Retry-After", "60");
    }

    private static ShareServer.Response json(JSONObject body) {
        return ShareServer.Response.json(200, body.toString());
    }

    private static ShareServer.Response error(int status, String message, String code) {
        JSONObject body = new JSONObject();
        try {
            body.put("error", message);
            if (code != null) body.put("code", code);
        } catch (JSONException ignored) {}
        return ShareServer.Response.json(status, body.toString());
    }

    /** The page with the status already in it, which saves the viewer one request. */
    private ShareServer.Response index(boolean withStatus) throws Exception {
        String html = new String(read("viewer/index.html"), StandardCharsets.UTF_8);
        int at = html.indexOf("<script");
        if (withStatus && at >= 0) {
            String json = status().toString()
                    .replace("<", "\\u003c").replace("\u2028", "\\u2028").replace("\u2029", "\\u2029");
            html = html.substring(0, at) + "<script>window.__trInitialStatus=" + json + ";</script>" + html.substring(at);
        }
        return new ShareServer.Response(200, "text/html; charset=utf-8", html.getBytes(StandardCharsets.UTF_8));
    }

    private ShareServer.Response asset(String path) throws Refused {
        String type = typeOf(path);
        if (type == null || path.contains("..") || path.contains("//")) throw new Refused(404, "Not found", null);
        try {
            return new ShareServer.Response(200, type, read("viewer" + path)).with("Cache-Control", "no-cache");
        } catch (IOException e) {
            throw new Refused(404, "Not found", null);
        }
    }

    private static String typeOf(String path) {
        switch (path.substring(path.lastIndexOf('.') + 1)) {
            case "js": return "text/javascript; charset=utf-8";
            case "css": return "text/css; charset=utf-8";
            case "json": return "application/json";
            case "webmanifest": return "application/manifest+json";
            case "svg": return "image/svg+xml";
            case "png": return "image/png";
            default: return null;
        }
    }

    private byte[] read(String asset) throws IOException {
        try (InputStream in = getAssets().open(asset)) {
            ByteArrayOutputStream out = new ByteArrayOutputStream();
            byte[] part = new byte[16 * 1024];
            for (int count; (count = in.read(part)) > 0; ) out.write(part, 0, count);
            return out.toByteArray();
        }
    }
}
