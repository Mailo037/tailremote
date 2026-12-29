package com.tailremote.viewer;

import android.Manifest;
import android.app.Activity;
import android.app.AlertDialog;
import android.app.NotificationManager;
import android.content.ClipData;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.graphics.Color;
import android.media.projection.MediaProjectionConfig;
import android.media.projection.MediaProjectionManager;
import android.net.ConnectivityManager;
import android.net.LinkAddress;
import android.net.LinkProperties;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.net.NetworkRequest;
import android.net.Uri;
import android.net.http.SslError;
import android.os.Build;
import android.os.Bundle;
import android.os.PowerManager;
import android.os.SystemClock;
import android.provider.Settings;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.webkit.CookieManager;
import android.webkit.JavascriptInterface;
import android.webkit.PermissionRequest;
import android.webkit.SslErrorHandler;
import android.webkit.ValueCallback;
import android.webkit.WebChromeClient;
import android.webkit.WebResourceError;
import android.webkit.WebResourceRequest;
import android.webkit.WebResourceResponse;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.widget.Toast;

import org.json.JSONArray;
import org.json.JSONObject;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.net.HttpURLConnection;
import java.net.Inet4Address;
import java.net.Inet6Address;
import java.net.InetAddress;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.security.SecureRandom;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.ScheduledExecutorService;
import java.util.concurrent.ScheduledFuture;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicBoolean;

public class MainActivity extends Activity {
    static final String PREFS_NAME = "tailremote_viewer";
    static final String KEY_HOSTS = "hosts";
    static final String ACTION_REQUESTS = "com.tailremote.viewer.REQUESTS";
    static final String ACTION_SHARE = "com.tailremote.viewer.SHARE";
    static final String KEY_SETTINGS = "settings";
    private static final String KEY_VIEWER_KEY = "viewer_key";
    private static final String KEY_ASKED_NOTIFICATIONS = "asked_notifications";
    private static final String TAILSCALE_PKG = "com.tailscale.ipn";
    private static final String GITHUB_RELEASES_API = "https://api.github.com/repos/Mailo037/tailremote/releases/latest";
    private static final String LAUNCHER_HOST = "appassets.tailremote.local";
    private static final String LAUNCHER_URL = "https://" + LAUNCHER_HOST + "/launcher.html";
    private static final int REQ_FILE_CHOOSER = 1001;
    private static final int REQ_CAMERA = 1002;
    private static final int REQ_NOTIFICATIONS = 1003;
    private static final int REQ_SHARE_SCREEN = 1004;

    private WebView webView;
    private SharedPreferences prefs;
    private ExecutorService pingPool;
    private ScheduledExecutorService presencePool;
    private ScheduledFuture<?> presenceTask;
    private ValueCallback<Uri[]> fileUploadCallback;
    private PermissionRequest pendingCameraRequest;

    private volatile boolean onLauncher = true;
    private volatile boolean launcherOverlayOpen = false;
    private final AtomicBoolean appUpdateDownloading = new AtomicBoolean(false);
    private volatile boolean pendingApkInstallAfterPermission = false;
    private volatile String activeHostOrigin = "";
    private volatile String insets = "{}";
    private boolean started = false;
    private ConnectivityManager.NetworkCallback vpnWatcher;
    private final Runnable tailscaleChanged = this::deliverTailscale;
    private PromptWatcher prompts;
    private final PromptWatcher.Listener promptListener = () -> runOnUiThread(this::deliverPrompts);
    private ShareAsks shareAsks;
    private final ShareAsks.Listener askListener = () -> runOnUiThread(this::answerAsks);
    private ShareAsks.Ask currentAsk; // the PC whose user waits for the question of Android
    private boolean shareQuestionOpen;
    private String pendingExternalUrl = null;
    private long lastBackPressAt = 0L;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        prefs = getSharedPreferences(PREFS_NAME, MODE_PRIVATE);
        pingPool = Executors.newCachedThreadPool();
        presencePool = Executors.newSingleThreadScheduledExecutor();

        webView = new WebView(this);
        webView.setBackgroundColor(Color.parseColor("#0E0E0F"));
        setContentView(webView);
        webView.setOnApplyWindowInsetsListener((view, windowInsets) -> {
            takeInsets(windowInsets);
            return view.onApplyWindowInsets(windowInsets);
        });

        configureWebView();
        prompts = PromptWatcher.get(this);
        prompts.addListener(promptListener);
        shareAsks = ShareAsks.get(this);
        shareAsks.addListener(askListener);
        PromptService.sync(this);
        ScreenShareService.setOnChange(() -> runOnUiThread(this::deliverShare));
        pendingExternalUrl = extractIncomingUrl(getIntent());
        if (savedInstanceState == null && asksForRequests(getIntent())) {
            openLauncher("manual=1&screen=requests");
        } else if (savedInstanceState == null && getIntent() != null && ACTION_SHARE.equals(getIntent().getAction())) {
            // Without connecting to a PC by itself, which would cover the question.
            openLauncher("manual=1");
        } else {
            loadLauncher(false, null);
        }
    }

    @Override
    protected void onStart() {
        super.onStart();
        started = true;
        watchVpn();
        syncPromptsOnScreen();
        shareAsks.setVisible(true);
        syncPhonePresenceSchedule();
    }

    @Override
    protected void onStop() {
        started = false;
        unwatchVpn();
        syncPromptsOnScreen();
        shareAsks.setVisible(false);
        super.onStop();
    }

    // Reopening the app from the list of recent apps repeats the old intent.
    private static boolean asksForRequests(Intent intent) {
        return intent != null && ACTION_REQUESTS.equals(intent.getAction())
                && (intent.getFlags() & Intent.FLAG_ACTIVITY_LAUNCHED_FROM_HISTORY) == 0;
    }

    private void syncPromptsOnScreen() {
        prompts.setOnScreen(started && onLauncher, started && !onLauncher ? activeHostOrigin : "");
    }

    private void deliverPrompts() {
        callLauncher("__onPrompts", prompts.toJson());
    }

    private void deliverAlertsSetup() {
        callLauncher("__onAlertsSetup", alertsSetupJson());
    }

    private void deliverShare() {
        callLauncher("__onShare", ScreenShareService.stateJson(this));
    }

    /** Someone clicked Connect on a PC: shows the question of Android at once. */
    private void answerAsks() {
        if (!started || isFinishing()) return;
        List<ShareAsks.Ask> open = shareAsks.open();
        if (currentAsk != null) {
            if (open.stream().anyMatch(currentAsk::same)) return;
            // The PC does not wait any more, so the question goes away as well.
            currentAsk = null;
            if (shareQuestionOpen) {
                finishActivity(REQ_SHARE_SCREEN);
                return;
            }
        }
        if (open.isEmpty() || shareQuestionOpen) return;
        if (ScreenShareService.announce()) {
            for (ShareAsks.Ask ask : open) shareAsks.settle(ask, true);
            return;
        }
        currentAsk = open.get(0);
        Toast.makeText(this, AppLanguage.texts(this).getString(R.string.ask_title, currentAsk.host.name),
                Toast.LENGTH_LONG).show();
        askToShareScreen();
    }

    private void takeShareAnswer(int resultCode, Intent data) {
        shareQuestionOpen = false;
        boolean yes = resultCode == RESULT_OK && data != null;
        ShareAsks.Ask asked = currentAsk;
        currentAsk = null;
        if (yes) {
            ScreenShareService.start(this, resultCode, data);
            // One yes is enough for every PC that waits.
            for (ShareAsks.Ask ask : shareAsks.open()) shareAsks.settle(ask, true);
        } else {
            if (asked != null) shareAsks.settle(asked, false);
            answerAsks(); // another PC may wait as well
        }
    }

    // Android asks each time. Only the whole screen makes sense here, a single app could close.
    private void askToShareScreen() {
        if (shareQuestionOpen) return;
        MediaProjectionManager screens = getSystemService(MediaProjectionManager.class);
        try {
            startActivityForResult(Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE
                    ? screens.createScreenCaptureIntent(MediaProjectionConfig.createConfigForDefaultDisplay())
                    : screens.createScreenCaptureIntent(), REQ_SHARE_SCREEN);
            shareQuestionOpen = true;
        } catch (Exception ignored) {}
    }

    /** Calls a function of the launcher page with one string. */
    private void callLauncher(String function, String payload) {
        if (!onLauncher || webView == null) return;
        // While the launcher loads, the page of the last PC can still be there.
        String url = webView.getUrl();
        if (url == null || !url.startsWith("https://" + LAUNCHER_HOST + "/")) return;
        webView.evaluateJavascript(
                "window." + function + " && window." + function + "(" + JSONObject.quote(payload) + ");", null);
    }

    /** Tells the launcher how much of the page the system bars cover, in CSS pixels. */
    @SuppressWarnings("deprecation")
    private void takeInsets(WindowInsets windowInsets) {
        int left, top, right, bottom;
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            android.graphics.Insets bars = windowInsets.getInsets(
                    WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
            left = bars.left;
            top = bars.top;
            right = bars.right;
            bottom = bars.bottom;
        } else {
            left = windowInsets.getStableInsetLeft();
            top = windowInsets.getStableInsetTop();
            right = windowInsets.getStableInsetRight();
            bottom = windowInsets.getStableInsetBottom();
        }
        float density = getResources().getDisplayMetrics().density;
        JSONObject out = new JSONObject();
        try {
            out.put("left", left / density);
            out.put("top", top / density);
            out.put("right", right / density);
            out.put("bottom", bottom / density);
        } catch (Exception ignored) {}
        insets = out.toString();
        callLauncher("__onInsets", insets);
    }

    private String alertsSetupJson() {
        JSONObject out = new JSONObject();
        try {
            PowerManager power = getSystemService(PowerManager.class);
            out.put("notifications", getSystemService(NotificationManager.class).areNotificationsEnabled());
            out.put("battery", power.isIgnoringBatteryOptimizations(getPackageName()));
        } catch (Exception ignored) {}
        return out.toString();
    }

    private void openAlertsSetting(String which) {
        try {
            if ("battery".equals(which)) {
                startActivity(new Intent(
                        Settings.ACTION_REQUEST_IGNORE_BATTERY_OPTIMIZATIONS,
                        Uri.parse("package:" + getPackageName())));
                return;
            }
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU
                    && checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED
                    && (!prefs.getBoolean(KEY_ASKED_NOTIFICATIONS, false)
                        || shouldShowRequestPermissionRationale(Manifest.permission.POST_NOTIFICATIONS))) {
                prefs.edit().putBoolean(KEY_ASKED_NOTIFICATIONS, true).apply();
                requestPermissions(new String[] { Manifest.permission.POST_NOTIFICATIONS }, REQ_NOTIFICATIONS);
                return;
            }
            // Android asks only twice. After that only its settings can turn notifications on.
            startActivity(new Intent(Settings.ACTION_APP_NOTIFICATION_SETTINGS)
                    .putExtra(Settings.EXTRA_APP_PACKAGE, getPackageName()));
        } catch (Exception ignored) {}
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        setIntent(intent);
        String url = extractIncomingUrl(intent);
        if (url != null) {
            pendingExternalUrl = url;
            if (onLauncher) {
                deliverExternalUrl();
            } else {
                loadLauncher(true, null);
            }
        } else if (asksForRequests(intent)) {
            if (onLauncher) callLauncher("__showScreen", "requests");
            // A session shows the prompts of its own PC. Leave it only for another PC.
            else if (!sessionHasPrompt()) openLauncher("manual=1&screen=requests");
        }
    }

    private boolean sessionHasPrompt() {
        for (PromptWatcher.Prompt prompt : prompts.prompts()) {
            if (prompt.host.origin.equals(activeHostOrigin)) return true;
        }
        return false;
    }

    @Override
    protected void onResume() {
        super.onResume();
        syncPhonePresenceSchedule();
        if (pendingApkInstallAfterPermission) {
            pendingApkInstallAfterPermission = false;
            if (Build.VERSION.SDK_INT < Build.VERSION_CODES.O || getPackageManager().canRequestPackageInstalls()) {
                File apk = ApkFileProvider.getUpdateFile(this);
                if (apk.isFile()) {
                    launchApkInstaller();
                }
            }
        }
        if (onLauncher && webView != null) {
            deliverTailscale();
            deliverAlertsSetup();
            deliverShare();
        }
    }

    @Override
    protected void onPause() {
        super.onPause();
        if (onLauncher && webView != null) {
            webView.evaluateJavascript("window.__pauseQrScanner && window.__pauseQrScanner();", null);
        }
        CookieManager.getInstance().flush();
    }

    @Override
    protected void onDestroy() {
        if (pendingCameraRequest != null) {
            try { pendingCameraRequest.deny(); } catch (Exception ignored) {}
            pendingCameraRequest = null;
        }
        prompts.removeListener(promptListener);
        shareAsks.removeListener(askListener);
        ScreenShareService.setOnChange(null);
        // The page goes first, because it can still ask for something until then.
        if (webView != null) {
            webView.destroy();
            webView = null;
        }
        if (pingPool != null) pingPool.shutdownNow();
        if (presencePool != null) presencePool.shutdownNow();
        super.onDestroy();
    }

    @Override
    @SuppressWarnings("deprecation")
    public void onBackPressed() {
        if (onLauncher) {
            if (launcherOverlayOpen && webView != null) {
                webView.evaluateJavascript("window.__closeLauncherOverlay && window.__closeLauncherOverlay();", null);
                return;
            }
            super.onBackPressed();
            return;
        }
        long now = SystemClock.elapsedRealtime();
        if (now - lastBackPressAt < 2200L) {
            lastBackPressAt = 0L;
            loadLauncher(true, null);
            return;
        }
        lastBackPressAt = now;
        boolean de = AppLanguage.isGerman(MainActivity.this);
        String msg = de ? "Erneut Zurück für Geräteliste" : "Press Back again for devices";
        Toast.makeText(this, msg, Toast.LENGTH_SHORT).show();
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, String[] permissions, int[] grantResults) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults);
        if (requestCode == REQ_NOTIFICATIONS) {
            deliverAlertsSetup();
            PromptService.sync(this);
            return;
        }
        if (requestCode != REQ_CAMERA) return;
        PermissionRequest req = pendingCameraRequest;
        pendingCameraRequest = null;
        if (req == null) return;
        boolean granted = grantResults != null && grantResults.length > 0
                && grantResults[0] == PackageManager.PERMISSION_GRANTED;
        if (granted && onLauncher) {
            List<String> allowed = new ArrayList<>();
            for (String res : req.getResources()) {
                if (PermissionRequest.RESOURCE_VIDEO_CAPTURE.equals(res)
                        || PermissionRequest.RESOURCE_PROTECTED_MEDIA_ID.equals(res)
                        || PermissionRequest.RESOURCE_AUDIO_CAPTURE.equals(res)) {
                    allowed.add(res);
                }
            }
            if (!allowed.isEmpty()) {
                req.grant(allowed.toArray(new String[0]));
                return;
            }
        }
        req.deny();
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == REQ_SHARE_SCREEN) {
            takeShareAnswer(resultCode, data);
            return;
        }
        if (requestCode != REQ_FILE_CHOOSER || fileUploadCallback == null) return;
        Uri[] results = null;
        if (resultCode == RESULT_OK && data != null) {
            ClipData clip = data.getClipData();
            if (clip != null && clip.getItemCount() > 0) {
                List<Uri> list = new ArrayList<>();
                for (int i = 0; i < clip.getItemCount(); i++) {
                    Uri u = clip.getItemAt(i).getUri();
                    if (u != null) list.add(u);
                }
                results = list.toArray(new Uri[0]);
            } else if (data.getData() != null) {
                results = new Uri[] { data.getData() };
            }
        }
        fileUploadCallback.onReceiveValue(results);
        fileUploadCallback = null;
    }

    private void configureWebView() {
        WebSettings ws = webView.getSettings();
        ws.setJavaScriptEnabled(true);
        ws.setDomStorageEnabled(true);
        ws.setMediaPlaybackRequiresUserGesture(false);
        ws.setAllowFileAccess(false);
        ws.setAllowContentAccess(true);
        ws.setSupportZoom(false);
        ws.setBuiltInZoomControls(false);
        ws.setDisplayZoomControls(false);
        ws.setUseWideViewPort(true);
        ws.setLoadWithOverviewMode(true);
        ws.setMixedContentMode(WebSettings.MIXED_CONTENT_COMPATIBILITY_MODE);

        CookieManager cookies = CookieManager.getInstance();
        cookies.setAcceptCookie(true);
        cookies.setAcceptThirdPartyCookies(webView, true);

        webView.addJavascriptInterface(new NativeBridge(), "TailRemoteNative");

        webView.setWebChromeClient(new WebChromeClient() {
            @Override
            public void onPermissionRequest(PermissionRequest request) {
                runOnUiThread(() -> {
                    List<String> allowed = new ArrayList<>();
                    boolean wantsCamera = false;
                    for (String res : request.getResources()) {
                        if (PermissionRequest.RESOURCE_PROTECTED_MEDIA_ID.equals(res)
                                || PermissionRequest.RESOURCE_AUDIO_CAPTURE.equals(res)) {
                            allowed.add(res);
                        } else if (PermissionRequest.RESOURCE_VIDEO_CAPTURE.equals(res) && onLauncher) {
                            wantsCamera = true;
                        }
                    }
                    if (wantsCamera) {
                        if (checkSelfPermission(Manifest.permission.CAMERA) == PackageManager.PERMISSION_GRANTED) {
                            allowed.add(PermissionRequest.RESOURCE_VIDEO_CAPTURE);
                            request.grant(allowed.toArray(new String[0]));
                        } else {
                            if (pendingCameraRequest != null) {
                                try { pendingCameraRequest.deny(); } catch (Exception ignored) {}
                            }
                            pendingCameraRequest = request;
                            requestPermissions(new String[] { Manifest.permission.CAMERA }, REQ_CAMERA);
                        }
                        return;
                    }
                    if (!allowed.isEmpty()) {
                        request.grant(allowed.toArray(new String[0]));
                    } else {
                        request.deny();
                    }
                });
            }

            @Override
            public boolean onShowFileChooser(
                    WebView view,
                    ValueCallback<Uri[]> callback,
                    FileChooserParams params) {
                if (fileUploadCallback != null) {
                    fileUploadCallback.onReceiveValue(null);
                }
                fileUploadCallback = callback;
                Intent intent = new Intent(Intent.ACTION_GET_CONTENT);
                intent.addCategory(Intent.CATEGORY_OPENABLE);
                String mime = "*/*";
                if (params != null && params.getAcceptTypes() != null && params.getAcceptTypes().length > 0) {
                    String first = params.getAcceptTypes()[0];
                    if (first != null && !first.trim().isEmpty()) {
                        mime = first.trim();
                    }
                }
                intent.setType(mime);
                boolean allowMultiple = params == null || params.getMode() == FileChooserParams.MODE_OPEN_MULTIPLE;
                intent.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, allowMultiple);
                try {
                    startActivityForResult(intent, REQ_FILE_CHOOSER);
                    return true;
                } catch (Exception e) {
                    fileUploadCallback = null;
                    return false;
                }
            }
        });

        webView.setWebViewClient(new WebViewClient() {
            @Override
            public WebResourceResponse shouldInterceptRequest(WebView view, WebResourceRequest request) {
                Uri uri = request.getUrl();
                if (uri != null && LAUNCHER_HOST.equalsIgnoreCase(uri.getHost())) {
                    return serveAsset(uri.getPath());
                }
                return super.shouldInterceptRequest(view, request);
            }

            @Override
            public boolean shouldOverrideUrlLoading(WebView view, WebResourceRequest request) {
                Uri uri = request.getUrl();
                if (uri == null) return false;
                String scheme = uri.getScheme();
                if (!"http".equalsIgnoreCase(scheme) && !"https".equalsIgnoreCase(scheme)) {
                    openExternal(uri);
                    return true;
                }
                if (LAUNCHER_HOST.equalsIgnoreCase(uri.getHost())) {
                    return false;
                }
                String origin = HostApi.originOf(uri);
                if (!activeHostOrigin.isEmpty() && origin.equalsIgnoreCase(activeHostOrigin)) {
                    return false;
                }
                openExternal(uri);
                return true;
            }

            @Override
            public void onPageFinished(WebView view, String url) {
                super.onPageFinished(view, url);
                if (url != null && url.startsWith("https://" + LAUNCHER_HOST + "/")) {
                    onLauncher = true;
                    deliverExternalUrl();
                }
            }

            @Override
            public void onReceivedError(WebView view, WebResourceRequest request, WebResourceError error) {
                super.onReceivedError(view, request, error);
                if (request != null && request.isForMainFrame() && !onLauncher) {
                    String failedUrl = request.getUrl() != null ? request.getUrl().toString() : activeHostOrigin;
                    runOnUiThread(() -> loadLauncher(true, failedUrl));
                }
            }

            @Override
            public void onReceivedSslError(WebView view, SslErrorHandler handler, SslError error) {
                if (isFinishing() || isDestroyed()) {
                    handler.cancel();
                    return;
                }
                String host = activeHostOrigin;
                try {
                    Uri u = Uri.parse(error.getUrl());
                    if (u.getHost() != null) host = u.getHost();
                } catch (Exception ignored) {}
                boolean de = AppLanguage.isGerman(MainActivity.this);
                new AlertDialog.Builder(MainActivity.this, android.R.style.Theme_DeviceDefault_Dialog_Alert)
                        .setTitle(de ? "Zertifikat nicht vertrauenswürdig" : "Untrusted certificate")
                        .setMessage(de
                                ? "Das Zertifikat von " + host + " konnte nicht geprüft werden. Trotzdem verbinden?"
                                : "Could not verify the certificate for " + host + ". Connect anyway?")
                        .setPositiveButton(de ? "Verbinden" : "Connect", (d, w) -> handler.proceed())
                        .setNegativeButton(de ? "Abbrechen" : "Cancel", (d, w) -> {
                            handler.cancel();
                            loadLauncher(true, activeHostOrigin);
                        })
                        .setOnCancelListener(d -> {
                            handler.cancel();
                            loadLauncher(true, activeHostOrigin);
                        })
                        .show();
            }
        });
    }

    private WebResourceResponse serveAsset(String rawPath) {
        String name = rawPath == null ? "launcher.html" : rawPath.replaceFirst("^/+", "");
        if (name.isEmpty()) name = "launcher.html";
        if (name.contains("..") || name.contains("/")) {
            return new WebResourceResponse("text/plain", "utf-8", 404, "Not Found", null, null);
        }
        String mime;
        if (name.endsWith(".html")) mime = "text/html";
        else if (name.endsWith(".css")) mime = "text/css";
        else if (name.endsWith(".js")) mime = "text/javascript";
        else if (name.endsWith(".svg")) mime = "image/svg+xml";
        else return new WebResourceResponse("text/plain", "utf-8", 404, "Not Found", null, null);
        try {
            InputStream stream = getAssets().open(name);
            return new WebResourceResponse(mime, "utf-8", stream);
        } catch (Exception e) {
            return new WebResourceResponse("text/plain", "utf-8", 404, "Not Found", null, null);
        }
    }

    private void loadLauncher(boolean manual, String failedUrl) {
        StringBuilder query = new StringBuilder(manual ? "manual=1" : "");
        if (failedUrl != null && !failedUrl.isEmpty()) {
            if (query.length() > 0) query.append('&');
            query.append("failed=").append(Uri.encode(failedUrl));
        }
        openLauncher(query.toString());
    }

    private void openLauncher(String query) {
        onLauncher = true;
        launcherOverlayOpen = false;
        if (pendingCameraRequest != null) {
            try { pendingCameraRequest.deny(); } catch (Exception ignored) {}
            pendingCameraRequest = null;
        }
        activeHostOrigin = "";
        setRemoteMode(false);
        syncPromptsOnScreen();
        webView.stopLoading();
        webView.loadUrl(query.isEmpty() ? LAUNCHER_URL : LAUNCHER_URL + "?" + query);
    }

    private void connectHostInternal(String rawUrl) {
        if (rawUrl == null) return;
        Uri uri = Uri.parse(rawUrl.trim());
        String scheme = uri.getScheme();
        if (!"http".equalsIgnoreCase(scheme) && !"https".equalsIgnoreCase(scheme)) return;
        if (uri.getHost() == null || uri.getHost().isEmpty()) return;
        onLauncher = false;
        launcherOverlayOpen = false;
        if (pendingCameraRequest != null) {
            try { pendingCameraRequest.deny(); } catch (Exception ignored) {}
            pendingCameraRequest = null;
        }
        activeHostOrigin = HostApi.originOf(uri);
        syncPromptsOnScreen();
        setRemoteMode(true);
        webView.loadUrl(rawUrl.trim());
    }

    private void setRemoteMode(boolean remote) {
        if (remote) {
            getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        } else {
            getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        }
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            WindowInsetsController controller = getWindow().getInsetsController();
            if (controller != null) {
                if (remote) {
                    controller.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
                    controller.hide(WindowInsets.Type.statusBars() | WindowInsets.Type.navigationBars());
                } else {
                    controller.show(WindowInsets.Type.statusBars() | WindowInsets.Type.navigationBars());
                }
            }
        } else {
            setLegacyImmersive(remote);
        }
    }

    // Android 10 and older have no WindowInsetsController.
    @SuppressWarnings("deprecation")
    private void setLegacyImmersive(boolean immersive) {
        getWindow().getDecorView().setSystemUiVisibility(immersive
                ? (View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                    | View.SYSTEM_UI_FLAG_FULLSCREEN
                    | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                    | View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                    | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                    | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION)
                : View.SYSTEM_UI_FLAG_VISIBLE);
    }

    private void deliverExternalUrl() {
        if (pendingExternalUrl == null || webView == null || !onLauncher) return;
        String url = pendingExternalUrl;
        pendingExternalUrl = null;
        String quoted = JSONObject.quote(url);
        webView.evaluateJavascript("window.__onExternalUrl && window.__onExternalUrl(" + quoted + ");", null);
    }

    private String extractIncomingUrl(Intent intent) {
        if (intent == null) return null;
        String action = intent.getAction();
        if (Intent.ACTION_VIEW.equals(action) && intent.getData() != null) {
            Uri data = intent.getData();
            if ("tailremote".equalsIgnoreCase(data.getScheme())) {
                String q = data.getQueryParameter("url");
                if (q != null && !q.trim().isEmpty()) return q.trim();
            }
        } else if (Intent.ACTION_SEND.equals(action)) {
            String text = intent.getStringExtra(Intent.EXTRA_TEXT);
            if (text != null) {
                for (String token : text.trim().split("\\s+")) {
                    if (token.startsWith("http://") || token.startsWith("https://")) {
                        return token;
                    }
                }
            }
        }
        return null;
    }

    private String getOrCreateViewerKey() {
        String existing = prefs.getString(KEY_VIEWER_KEY, "");
        if (existing != null && existing.length() == 32 && existing.matches("[0-9a-f]{32}")) {
            return existing;
        }
        byte[] raw = new byte[16];
        new SecureRandom().nextBytes(raw);
        StringBuilder sb = new StringBuilder(32);
        for (byte b : raw) {
            sb.append(String.format(Locale.US, "%02x", b & 0xff));
        }
        String key = sb.toString();
        prefs.edit().putString(KEY_VIEWER_KEY, key).apply();
        return key;
    }

    /** Whether this phone should announce itself to the saved PCs over their encrypted LAN link. */
    private boolean phonePresenceEnabled() {
        return ShareAsks.phoneShown(prefs);
    }

    private synchronized void syncPhonePresenceSchedule() {
        if (presencePool == null) return;
        if (!phonePresenceEnabled()) {
            if (presenceTask != null) {
                presenceTask.cancel(false);
                presenceTask = null;
            }
            return;
        }
        if (presenceTask == null || presenceTask.isCancelled()) {
            presenceTask = presencePool.scheduleWithFixedDelay(
                    this::syncPhonePresenceNow, 0, 30, TimeUnit.SECONDS);
        }
    }

    private void syncPhonePresenceNow() {
        if (!phonePresenceEnabled()) return;
        try {
            JSONArray saved = new JSONArray(prefs.getString(KEY_HOSTS, "[]"));
            for (int i = 0; i < saved.length(); i++) {
                JSONObject host = saved.optJSONObject(i);
                if (host == null) continue;
                HostLink link = HostLink.of(host.optString("url", ""));
                if (link == null) continue;
                try {
                    link.request(this, "presence", new JSONObject(), 4000, conn -> {});
                } catch (Exception ignored) {}
            }
        } catch (Exception ignored) {}
    }

    private boolean isTailscaleInstalled() {
        try {
            PackageManager pm = getPackageManager();
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                pm.getPackageInfo(TAILSCALE_PKG, PackageManager.PackageInfoFlags.of(0));
            } else {
                @SuppressWarnings("deprecation")
                Object ignored = pm.getPackageInfo(TAILSCALE_PKG, 0);
            }
            return true;
        } catch (Exception e) {
            return false;
        }
    }

    /**
     * The address of this phone in Tailscale, or an empty string without a connection. Only VPNs count:
     * mobile networks use the same addresses, and another VPN does not reach the PCs.
     */
    // getAllNetworks() has no synchronous replacement and is needed for VPNs that are not the default network.
    @SuppressWarnings("deprecation")
    private String findTailscaleIp() {
        String v6 = "";
        try {
            ConnectivityManager networks = getSystemService(ConnectivityManager.class);
            for (Network network : networks.getAllNetworks()) {
                NetworkCapabilities can = networks.getNetworkCapabilities(network);
                LinkProperties link = networks.getLinkProperties(network);
                if (can == null || link == null || !can.hasTransport(NetworkCapabilities.TRANSPORT_VPN)) continue;
                for (LinkAddress card : link.getLinkAddresses()) {
                    InetAddress address = card.getAddress();
                    String ip = address.getHostAddress();
                    if (address instanceof Inet4Address && ShareNetwork.isTailscale(ip)) return ip;
                    if (address instanceof Inet6Address && isTailscaleV6(address.getAddress())) v6 = ip;
                }
            }
        } catch (Exception ignored) {}
        return v6;
    }

    /** fd7a:115c:a1e0::/48 */
    private static boolean isTailscaleV6(byte[] b) {
        return (b[0] & 0xff) == 0xfd && b[1] == 0x7a && b[2] == 0x11 && b[3] == 0x5c
                && (b[4] & 0xff) == 0xa1 && (b[5] & 0xff) == 0xe0;
    }

    private void deliverTailscale() {
        callLauncher("__onTailscaleStatus", probeTailscaleStatusJson());
    }

    /** Tells the launcher at once when Tailscale goes on or off, also from the quick settings of Android. */
    private void watchVpn() {
        if (vpnWatcher != null) return;
        ConnectivityManager.NetworkCallback watcher = new ConnectivityManager.NetworkCallback() {
            @Override
            public void onLinkPropertiesChanged(Network network, LinkProperties link) {
                changed();
            }

            @Override
            public void onLost(Network network) {
                changed();
            }

            private void changed() {
                runOnUiThread(() -> {
                    if (webView == null) return;
                    // The network that was lost can still be in the list for a moment.
                    webView.removeCallbacks(tailscaleChanged);
                    webView.postDelayed(tailscaleChanged, 300);
                });
            }
        };
        try {
            getSystemService(ConnectivityManager.class).registerNetworkCallback(new NetworkRequest.Builder()
                    .addTransportType(NetworkCapabilities.TRANSPORT_VPN)
                    .removeCapability(NetworkCapabilities.NET_CAPABILITY_NOT_VPN)
                    .build(), watcher);
            vpnWatcher = watcher;
        } catch (Exception ignored) {}
    }

    private void unwatchVpn() {
        if (vpnWatcher == null) return;
        try {
            getSystemService(ConnectivityManager.class).unregisterNetworkCallback(vpnWatcher);
        } catch (Exception ignored) {}
        vpnWatcher = null;
    }

    private String probeTailscaleStatusJson() {
        JSONObject out = new JSONObject();
        try {
            boolean installed = isTailscaleInstalled();
            String tsIp = findTailscaleIp();
            String state;
            if (!tsIp.isEmpty()) {
                state = "on";
            } else if (installed) {
                state = "off";
            } else {
                state = "missing";
            }
            out.put("state", state);
            out.put("installed", installed);
            out.put("ip", tsIp);
        } catch (Exception ignored) {}
        return out.toString();
    }

    private static String readResponseStream(HttpURLConnection conn) {
        try {
            InputStream stream = conn.getResponseCode() >= 400 ? conn.getErrorStream() : conn.getInputStream();
            if (stream == null) return "";
            StringBuilder body = new StringBuilder();
            try (BufferedReader br = new BufferedReader(new InputStreamReader(stream, StandardCharsets.UTF_8))) {
                String line;
                while ((line = br.readLine()) != null && body.length() < 32768) {
                    body.append(line);
                }
            }
            return body.toString();
        } catch (Exception e) {
            return "";
        }
    }

    private HostApi.Answer askStatus(String rawUrl) throws Exception {
        HostLink link = HostLink.of(rawUrl);
        if (link != null) return link.request(this, "status", new JSONObject(), 4000, conn -> {});
        HttpURLConnection conn = HostApi.open(HostApi.originOf(Uri.parse(rawUrl.trim())), "/api/status", 2500);
        try {
            return HostApi.read(conn);
        } finally {
            conn.disconnect();
        }
    }

    private String ensureViewerControlAccess(String origin, String viewerKey) {
        try {
            HostApi.Answer answer = HostApi.post(origin, "/api/access/request", "{}", viewerKey, 3000);
            if (answer.status == 200 && !answer.body.isEmpty()) {
                String role = new JSONObject(answer.body).optString("role", "");
                if ("control".equals(role)) return "ok";
                if ("ask".equals(role)) return "approval_required";
                return "access_denied";
            }
            if (answer.status == 401) return "auth_required";
        } catch (Exception ignored) {}
        return "ok"; // Older hosts have no Viewer Access. Others explain a refusal in the next answer.
    }

    /**
     * Sends a request that needs full control. Without `json` it only asks. Fills `out` with ok, status,
     * error and code. Returns the answer, or null when the PC has not allowed this phone.
     */
    private JSONObject controlHost(String rawUrl, String action, JSONObject more, String path, JSONObject json,
                                   int timeoutMs, JSONObject out) throws Exception {
        HostLink link = HostLink.of(rawUrl);
        String origin = HostApi.originOf(Uri.parse(rawUrl.trim()));
        String viewerKey = getOrCreateViewerKey();
        String access = link != null ? "ok" : ensureViewerControlAccess(origin, viewerKey);
        if (!"ok".equals(access)) {
            out.put("ok", false);
            out.put("code", access);
            return null;
        }
        HostApi.Answer answer = link != null
                ? link.request(this, action, more, timeoutMs, conn -> {})
                : json == null
                ? HostApi.get(origin, path, viewerKey, timeoutMs)
                : HostApi.post(origin, path, json.toString(), viewerKey, timeoutMs);
        out.put("status", answer.status);
        out.put("ok", answer.status >= 200 && answer.status < 300);
        JSONObject doc = answer.body.isEmpty() ? new JSONObject() : new JSONObject(answer.body);
        if (doc.has("error")) out.put("error", doc.optString("error", ""));
        if (doc.has("code")) out.put("code", doc.optString("code", ""));
        return doc;
    }

    private void wake(JSONArray cards, JSONArray relays, JSONObject out) throws Exception {
        if (WakePacket.send(this, cards)) {
            out.put("ok", true);
            return;
        }
        out.put("ok", false);
        out.put("code", "other-network");
        for (int i = 0; i < relays.length(); i++) {
            JSONObject relay = relays.getJSONObject(i);
            // The answer of this PC replaces the one before.
            for (String key : new String[] {"code", "error", "status"}) out.remove(key);
            out.put("via", relay.optString("name", ""));
            try {
                for (int j = 0; j < cards.length(); j++) {
                    JSONObject card = cards.getJSONObject(j);
                    JSONObject body = new JSONObject().put("mac", card.getString("mac"))
                            .put("broadcast", card.getString("broadcast"));
                    if (controlHost(relay.getString("url"), "wake", new JSONObject(), "/api/wake", body, 8000, out) == null) break;
                    if (out.optBoolean("ok")) return;
                }
            } catch (Exception e) {
                putFailure(out, e);
            }
        }
    }

    private static void putFailure(JSONObject out, Exception e) {
        try {
            out.put("ok", false);
            out.put("error", e.getMessage() != null ? e.getMessage() : "Request failed");
        } catch (Exception ignored) {}
    }

    private String getInstalledAppVersion() {
        try {
            PackageManager pm = getPackageManager();
            PackageInfo info = Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU
                    ? pm.getPackageInfo(getPackageName(), PackageManager.PackageInfoFlags.of(0))
                    : getPackageInfoLegacy(pm);
            if (info != null && info.versionName != null && !info.versionName.trim().isEmpty()) {
                return info.versionName.trim().replaceFirst("^[vV]", "");
            }
        } catch (Exception ignored) {}
        return "1.0.0";
    }

    @SuppressWarnings("deprecation")
    private PackageInfo getPackageInfoLegacy(PackageManager pm) throws PackageManager.NameNotFoundException {
        return pm.getPackageInfo(getPackageName(), 0);
    }

    private static int[] parseSemver(String raw) {
        int[] out = new int[] { 0, 0, 0 };
        if (raw == null) return out;
        String clean = raw.trim().replaceFirst("^[vV]", "");
        int dash = clean.indexOf('-');
        if (dash >= 0) clean = clean.substring(0, dash);
        String[] parts = clean.split("\\.");
        for (int i = 0; i < Math.min(3, parts.length); i++) {
            try {
                out[i] = Integer.parseInt(parts[i].replaceAll("[^0-9]", ""));
            } catch (Exception ignored) {}
        }
        return out;
    }

    private static boolean isVersionNewer(String candidate, String current) {
        int[] a = parseSemver(candidate);
        int[] b = parseSemver(current);
        for (int i = 0; i < 3; i++) {
            if (a[i] != b[i]) return a[i] > b[i];
        }
        return false;
    }

    private static boolean isTrustedGithubUrl(String rawUrl) {
        try {
            Uri u = Uri.parse(rawUrl);
            if (!"https".equalsIgnoreCase(u.getScheme())) return false;
            String host = u.getHost();
            if (host == null) return false;
            String lower = host.toLowerCase(Locale.US);
            return lower.equals("github.com")
                    || lower.endsWith(".github.com")
                    || lower.equals("githubusercontent.com")
                    || lower.endsWith(".githubusercontent.com");
        } catch (Exception e) {
            return false;
        }
    }

    private void emitAppUpdateProgress(String state, double progress, String error) {
        JSONObject obj = new JSONObject();
        try {
            obj.put("state", state);
            obj.put("progress", progress);
            if (error != null && !error.isEmpty()) obj.put("error", error);
        } catch (Exception ignored) {}
        String payload = obj.toString();
        runOnUiThread(() -> {
            if (!onLauncher || webView == null) return;
            webView.evaluateJavascript(
                    "window.__onAppUpdateProgress && window.__onAppUpdateProgress(" + JSONObject.quote(payload) + ");",
                    null);
        });
    }

    private void launchApkInstaller() {
        runOnUiThread(() -> {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O && !getPackageManager().canRequestPackageInstalls()) {
                pendingApkInstallAfterPermission = true;
                emitAppUpdateProgress("permission", 1.0, "");
                try {
                    Intent perm = new Intent(
                            Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,
                            Uri.parse("package:" + getPackageName()));
                    startActivity(perm);
                } catch (Exception e) {
                    pendingApkInstallAfterPermission = false;
                    emitAppUpdateProgress("error", 0.0, "Could not open install permission settings");
                }
                return;
            }
            try {
                Intent install = new Intent(Intent.ACTION_VIEW);
                install.setDataAndType(ApkFileProvider.UPDATE_URI, "application/vnd.android.package-archive");
                install.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_ACTIVITY_NEW_TASK);
                startActivity(install);
                emitAppUpdateProgress("installing", 1.0, "");
            } catch (Exception e) {
                emitAppUpdateProgress("error", 0.0, e.getMessage() != null ? e.getMessage() : "Could not launch installer");
            }
        });
    }

    private void openExternal(Uri uri) {
        try {
            startActivity(new Intent(Intent.ACTION_VIEW, uri));
        } catch (Exception ignored) {}
    }

    private final class NativeBridge {
        @JavascriptInterface
        public void setOverlayOpen(boolean open) {
            launcherOverlayOpen = open;
        }

        /** The Disconnect button of the viewer. */
        @JavascriptInterface
        public void exitViewer() {
            runOnUiThread(() -> {
                if (!onLauncher && webView != null) loadLauncher(true, null);
            });
        }

        @JavascriptInterface
        public String getInsets() {
            return insets;
        }

        @JavascriptInterface
        public String getAppVersion() {
            if (!onLauncher) return "";
            return getInstalledAppVersion();
        }

        @JavascriptInterface
        public void checkAppUpdate(boolean manual) {
            if (!onLauncher) return;
            pingPool.execute(() -> {
                JSONObject out = new JSONObject();
                String current = getInstalledAppVersion();
                try {
                    out.put("manual", manual);
                    out.put("currentVersion", current);
                    HttpURLConnection conn = (HttpURLConnection) new URL(GITHUB_RELEASES_API).openConnection();
                    conn.setConnectTimeout(6000);
                    conn.setReadTimeout(8000);
                    conn.setRequestMethod("GET");
                    conn.setRequestProperty("Accept", "application/vnd.github+json");
                    conn.setRequestProperty("User-Agent", "TailRemote-Android/" + current);
                    int code = conn.getResponseCode();
                    String body = readResponseStream(conn);
                    conn.disconnect();
                    if (code != 200 || body.isEmpty()) {
                        out.put("ok", false);
                        out.put("error", "HTTP " + code);
                    } else {
                        JSONObject rel = new JSONObject(body);
                        String tag = rel.optString("tag_name", "").trim();
                        String latest = tag.replaceFirst("^[vV]", "");
                        String apkUrl = "";
                        long apkSize = 0L;
                        JSONArray assets = rel.optJSONArray("assets");
                        if (assets != null) {
                            for (int i = 0; i < assets.length(); i++) {
                                JSONObject a = assets.optJSONObject(i);
                                if (a == null) continue;
                                String name = a.optString("name", "").toLowerCase(Locale.US);
                                String dl = a.optString("browser_download_url", "");
                                if (name.endsWith(".apk") && isTrustedGithubUrl(dl)) {
                                    apkUrl = dl;
                                    apkSize = a.optLong("size", 0L);
                                    if (name.contains("android")) break;
                                }
                            }
                        }
                        boolean avail = !latest.isEmpty() && !apkUrl.isEmpty() && isVersionNewer(latest, current);
                        out.put("ok", true);
                        out.put("latestVersion", latest.isEmpty() ? current : latest);
                        out.put("updateAvailable", avail);
                        out.put("apkUrl", apkUrl);
                        out.put("apkSize", apkSize);
                    }
                } catch (Exception e) {
                    try {
                        out.put("ok", false);
                        out.put("error", e.getMessage() != null ? e.getMessage() : "Request failed");
                    } catch (Exception ignored) {}
                }
                String payload = out.toString();
                runOnUiThread(() -> {
                    if (!onLauncher || webView == null) return;
                    webView.evaluateJavascript(
                            "window.__onAppUpdateResult && window.__onAppUpdateResult(" + JSONObject.quote(payload) + ");",
                            null);
                });
            });
        }

        @JavascriptInterface
        public void installAppUpdate(String apkUrl) {
            if (!onLauncher || apkUrl == null || !isTrustedGithubUrl(apkUrl)) {
                emitAppUpdateProgress("error", 0.0, "Invalid update URL");
                return;
            }
            if (!appUpdateDownloading.compareAndSet(false, true)) {
                return;
            }
            pingPool.execute(() -> {
                File target = ApkFileProvider.getUpdateFile(MainActivity.this);
                File part = new File(target.getParentFile(), ApkFileProvider.UPDATE_FILE_NAME + ".part");
                try {
                    emitAppUpdateProgress("downloading", 0.0, "");
                    String currentUrl = apkUrl;
                    HttpURLConnection conn = null;
                    for (int hop = 0; hop < 6; hop++) {
                        if (!isTrustedGithubUrl(currentUrl)) {
                            throw new SecurityException("Untrusted redirect URL");
                        }
                        conn = (HttpURLConnection) new URL(currentUrl).openConnection();
                        conn.setConnectTimeout(10000);
                        conn.setReadTimeout(20000);
                        conn.setInstanceFollowRedirects(false);
                        conn.setRequestProperty("User-Agent", "TailRemote-Android/" + getInstalledAppVersion());
                        int code = conn.getResponseCode();
                        if (code == 301 || code == 302 || code == 303 || code == 307 || code == 308) {
                            String loc = conn.getHeaderField("Location");
                            conn.disconnect();
                            conn = null;
                            if (loc == null || loc.isEmpty()) throw new IllegalStateException("Empty redirect");
                            currentUrl = loc;
                            continue;
                        }
                        if (code != 200) {
                            conn.disconnect();
                            throw new IllegalStateException("Download failed (HTTP " + code + ")");
                        }
                        break;
                    }
                    if (conn == null) throw new IllegalStateException("Too many redirects");
                    long total = conn.getContentLengthLong();
                    long received = 0L;
                    long lastEmit = 0L;
                    try (InputStream in = conn.getInputStream();
                         FileOutputStream out = new FileOutputStream(part)) {
                        byte[] buf = new byte[16384];
                        int n;
                        while ((n = in.read(buf)) > 0) {
                            out.write(buf, 0, n);
                            received += n;
                            long now = SystemClock.elapsedRealtime();
                            if (now - lastEmit >= 120L) {
                                lastEmit = now;
                                double pct = total > 0 ? Math.min(0.99, (double) received / (double) total) : 0.5;
                                emitAppUpdateProgress("downloading", pct, "");
                            }
                        }
                    } finally {
                        conn.disconnect();
                    }

                    emitAppUpdateProgress("verifying", 1.0, "");
                    if (!part.isFile() || part.length() < 20000) {
                        throw new IllegalStateException("Downloaded APK is incomplete");
                    }
                    byte[] magic = new byte[4];
                    try (FileInputStream fis = new FileInputStream(part)) {
                        if (fis.read(magic) != 4 || magic[0] != 0x50 || magic[1] != 0x4B || magic[2] != 0x03 || magic[3] != 0x04) {
                            throw new IllegalStateException("Invalid APK archive");
                        }
                    }
                    if (target.exists() && !target.delete()) {
                        throw new IllegalStateException("Could not replace cached APK");
                    }
                    if (!part.renameTo(target)) {
                        throw new IllegalStateException("Could not stage APK");
                    }
                    launchApkInstaller();
                } catch (Exception e) {
                    if (part.exists()) part.delete();
                    emitAppUpdateProgress("error", 0.0, e.getMessage() != null ? e.getMessage() : "Update failed");
                } finally {
                    appUpdateDownloading.set(false);
                }
            });
        }

        @JavascriptInterface
        public String getHosts() {
            if (!onLauncher) return "[]";
            return prefs.getString(KEY_HOSTS, "[]");
        }

        @JavascriptInterface
        public void saveHosts(String json) {
            if (!onLauncher || json == null) return;
            prefs.edit().putString(KEY_HOSTS, json).apply();
            prompts.sync();
            shareAsks.sync();
            PromptService.sync(MainActivity.this);
            if (phonePresenceEnabled() && presencePool != null) presencePool.execute(MainActivity.this::syncPhonePresenceNow);
        }

        @JavascriptInterface
        public String getPrompts() {
            return onLauncher ? prompts.toJson() : "[]";
        }

        @JavascriptInterface
        public String getAlertsSetup() {
            return onLauncher ? alertsSetupJson() : "{}";
        }

        @JavascriptInterface
        public void openAlertsSetting(String which) {
            if (onLauncher) runOnUiThread(() -> MainActivity.this.openAlertsSetting(which));
        }

        @JavascriptInterface
        public String getShare() {
            return onLauncher ? ScreenShareService.stateJson(MainActivity.this) : "{}";
        }

        @JavascriptInterface
        public void startShare() {
            if (onLauncher) runOnUiThread(MainActivity.this::askToShareScreen);
        }

        @JavascriptInterface
        public void stopShare() {
            if (onLauncher) ScreenShareService.stop(MainActivity.this);
        }

        @JavascriptInterface
        public void newShareCode() {
            if (onLauncher) ScreenShareService.changeCode(MainActivity.this);
        }

        @JavascriptInterface
        public void openRemoteControlSettings() {
            if (!onLauncher) return;
            try {
                startActivity(new Intent(Settings.ACTION_ACCESSIBILITY_SETTINGS));
            } catch (Exception ignored) {}
        }

        @JavascriptInterface
        public void answerPrompt(String hostId, String promptId, boolean allow, String code) {
            if (!onLauncher || hostId == null || promptId == null || code == null) return;
            pingPool.execute(() -> {
                JSONObject out = new JSONObject();
                try {
                    out.put("host", hostId);
                    out.put("prompt", promptId);
                    out.put("ok", prompts.answer(hostId, promptId, allow, code).status == 200);
                } catch (Exception e) {
                    try {
                        out.put("ok", false);
                    } catch (Exception ignored) {}
                }
                runOnUiThread(() -> callLauncher("__onPromptAnswer", out.toString()));
            });
        }

        @JavascriptInterface
        public String getSettings() {
            if (!onLauncher) return "{}";
            return prefs.getString(KEY_SETTINGS, "{}");
        }

        @JavascriptInterface
        public void saveSettings(String json) {
            if (!onLauncher || json == null) return;
            String before = AppLanguage.chosen(MainActivity.this);
            prefs.edit().putString(KEY_SETTINGS, json).apply();
            syncPhonePresenceSchedule();
            shareAsks.sync();
            PromptService.sync(MainActivity.this);
            if (before.equals(AppLanguage.chosen(MainActivity.this))) return;
            ScreenShareService.languageChanged();
        }

        @JavascriptInterface
        public void connectHost(String url) {
            if (!onLauncher || url == null) return;
            runOnUiThread(() -> connectHostInternal(url));
        }

        @JavascriptInterface
        public String getTailscaleStatus() {
            if (!onLauncher) return "{\"state\":\"unknown\"}";
            return probeTailscaleStatusJson();
        }

        @JavascriptInterface
        public void openTailscale() {
            if (!onLauncher) return;
            runOnUiThread(() -> {
                try {
                    Intent launch = getPackageManager().getLaunchIntentForPackage(TAILSCALE_PKG);
                    if (launch != null) {
                        launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
                        startActivity(launch);
                        return;
                    }
                } catch (Exception ignored) {}
                try {
                    startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse("market://details?id=" + TAILSCALE_PKG)));
                } catch (Exception e) {
                    openExternal(Uri.parse("https://play.google.com/store/apps/details?id=" + TAILSCALE_PKG));
                }
            });
        }

        @JavascriptInterface
        public boolean canWakeLocally(String cards) {
            if (!onLauncher) return false;
            try {
                return WakePacket.canSend(new JSONArray(cards));
            } catch (Exception ignored) {
                return false;
            }
        }

        @JavascriptInterface
        public void pingHost(String id, String rawUrl) {
            if (!onLauncher || id == null || rawUrl == null) return;
            pingPool.execute(() -> {
                JSONObject out = new JSONObject();
                try {
                    long startedAt = System.nanoTime();
                    HostApi.Answer answer = askStatus(rawUrl);
                    int code = answer.status;
                    if (code == 200) {
                        JSONObject doc = new JSONObject(answer.body);
                        out.put("online", true);
                        out.put("latencyMs", Math.max(1L, (System.nanoTime() - startedAt) / 1_000_000L));
                        out.put("name", doc.optString("name", ""));
                        out.put("platform", doc.optString("platform", ""));
                        JSONArray lan = doc.optJSONArray("lan");
                        if (lan != null) {
                            out.put("lan", lan);
                            try {
                                out.put("sameNetwork", WakePacket.canSend(lan));
                                out.put("networkKnown", true);
                            } catch (Exception ignored) {
                                out.put("networkKnown", false);
                            }
                        }
                        if (doc.has("power")) out.put("power", doc.optJSONArray("power"));
                        if (doc.has("phones")) out.put("phones", doc.optJSONArray("phones"));
                        JSONObject upd = doc.optJSONObject("update");
                        if (upd != null) {
                            out.put("version", upd.optString("current", ""));
                            out.put("updateState", upd.optString("state", "idle"));
                            out.put("updateAvailable", upd.optString("available", ""));
                            out.put("updateProgress", upd.optDouble("progress", 0.0));
                            out.put("updateNotes", upd.optString("notes", ""));
                            out.put("updateError", upd.optString("error", ""));
                        }
                    } else if (code == 401 || code == 429) { // 429: the PC pauses after wrong passcodes
                        out.put("online", true);
                        out.put("authRequired", true);
                    } else {
                        out.put("online", false);
                    }
                } catch (Exception e) {
                    try {
                        out.put("online", false);
                    } catch (Exception ignored) {}
                }
                String payload = out.toString();
                runOnUiThread(() -> {
                    if (!onLauncher || webView == null) return;
                    String js = "window.__onHostPingResult && window.__onHostPingResult("
                            + JSONObject.quote(id) + "," + JSONObject.quote(payload) + ");";
                    webView.evaluateJavascript(js, null);
                });
            });
        }

        @JavascriptInterface
        public void hostUpdateAction(String id, String rawUrl, String action) {
            if (!onLauncher || id == null || rawUrl == null || action == null) return;
            if (!"check".equals(action) && !"install".equals(action)) return;
            pingPool.execute(() -> {
                JSONObject out = new JSONObject();
                try {
                    out.put("action", action);
                    String path = "install".equals(action) ? "/api/update/install" : "/api/update/check";
                    JSONObject doc = controlHost(rawUrl, action, new JSONObject(), path,
                            new JSONObject().put("manual", true), 20000, out);
                    if (doc != null) {
                        if (doc.has("updateAvailable")) out.put("updateAvailableFlag", doc.optBoolean("updateAvailable", false));
                        JSONObject upd = doc.optJSONObject("update");
                        if (upd != null) {
                            out.put("version", upd.optString("current", ""));
                            out.put("updateState", upd.optString("state", "idle"));
                            out.put("updateAvailable", upd.optString("available", ""));
                            out.put("updateProgress", upd.optDouble("progress", 0.0));
                            out.put("updateNotes", upd.optString("notes", ""));
                            out.put("updateError", upd.optString("error", ""));
                        }
                    }
                } catch (Exception e) {
                    putFailure(out, e);
                }
                String payload = out.toString();
                runOnUiThread(() -> {
                    if (!onLauncher || webView == null) return;
                    String js = "window.__onHostUpdateResult && window.__onHostUpdateResult("
                            + JSONObject.quote(id) + "," + JSONObject.quote(payload) + ");";
                    webView.evaluateJavascript(js, null);
                });
            });
        }

        /** Asks a PC for its memory, storage and Tailscale version. */
        @JavascriptInterface
        public void hostInfo(String id, String rawUrl) {
            if (!onLauncher || id == null || rawUrl == null) return;
            pingPool.execute(() -> {
                JSONObject out = new JSONObject();
                try {
                    out.put("host", id);
                    JSONObject info = controlHost(rawUrl, "system", new JSONObject(), "/api/system", null, 15000, out);
                    if (info != null && out.optBoolean("ok")) out.put("info", info);
                } catch (Exception e) {
                    putFailure(out, e);
                }
                runOnUiThread(() -> callLauncher("__onHostInfo", out.toString()));
            });
        }

        /** Keeps a PC from going to sleep by itself, or lets it sleep again. */
        @JavascriptInterface
        public void keepAwake(String id, String rawUrl, boolean on) {
            if (!onLauncher || id == null || rawUrl == null) return;
            pingPool.execute(() -> {
                JSONObject out = new JSONObject();
                try {
                    out.put("host", id);
                    out.put("on", on);
                    JSONObject what = new JSONObject().put("on", on);
                    controlHost(rawUrl, "awake", what, "/api/awake", what, 10000, out);
                } catch (Exception e) {
                    putFailure(out, e);
                }
                runOnUiThread(() -> callLauncher("__onKeepAwake", out.toString()));
            });
        }

        /** Updates Tailscale on a PC. The answer only says whether the update started. */
        @JavascriptInterface
        public void updateTailscale(String id, String rawUrl) {
            if (!onLauncher || id == null || rawUrl == null) return;
            pingPool.execute(() -> {
                JSONObject out = new JSONObject();
                try {
                    out.put("host", id);
                    controlHost(rawUrl, "tailscale", new JSONObject(), "/api/tailscale/update", new JSONObject(), 20000, out);
                } catch (Exception e) {
                    putFailure(out, e);
                }
                runOnUiThread(() -> callLauncher("__onTailscaleUpdate", out.toString()));
            });
        }

        /** Puts a PC to sleep or shuts it down. */
        @JavascriptInterface
        public void powerHost(String id, String rawUrl, String action, boolean force) {
            if (!onLauncher || id == null || rawUrl == null) return;
            if (!"sleep".equals(action) && !"shutdown".equals(action)) return;
            pingPool.execute(() -> {
                JSONObject out = new JSONObject();
                try {
                    out.put("host", id);
                    JSONObject what = new JSONObject().put("action", action).put("force", force);
                    controlHost(rawUrl, "power", new JSONObject().put("power", what), "/api/power", what, 10000, out);
                } catch (Exception e) {
                    putFailure(out, e);
                }
                runOnUiThread(() -> callLauncher("__onPowerResult", out.toString()));
            });
        }

        /**
         * Wakes a PC. `cards` are its network cards, `relays` the addresses of PCs in its network that
         * can do it when this phone is somewhere else.
         */
        @JavascriptInterface
        public void wakeHost(String id, String cards, String relays) {
            if (!onLauncher || id == null || cards == null || relays == null) return;
            pingPool.execute(() -> {
                JSONObject out = new JSONObject();
                try {
                    out.put("host", id);
                    wake(new JSONArray(cards), new JSONArray(relays), out);
                } catch (Exception e) {
                    putFailure(out, e);
                }
                runOnUiThread(() -> callLauncher("__onPowerResult", out.toString()));
            });
        }
    }
}
