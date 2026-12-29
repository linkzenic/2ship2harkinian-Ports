package com.twoshipfork.mm;

import android.content.Intent;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.content.pm.Signature;
import android.net.Uri;
import android.os.Build;
import android.provider.Settings;
import androidx.core.content.FileProvider;

import java.io.File;
import java.io.IOException;
import java.util.Arrays;
import java.util.concurrent.atomic.AtomicBoolean;

/** One non-blocking check per launch. Only install after an explicit choice in the foreground. */
final class AppUpdate {
    private static final AtomicBoolean checked = new AtomicBoolean();
    private static final String APK_TYPE = "application/vnd.android.package-archive";
    private final MainActivity activity;
    private final UpdateTransfer transfer = new UpdateTransfer();
    private volatile boolean closed;
    private boolean resumed;
    private boolean awaitingPermission;
    private Runnable pending;
    private UpdateStrip strip;
    void refreshColors() {
        if (strip != null) strip.refreshColors(activity);
    }
    private final LaunchNotice launchNotice = new LaunchNotice();
    void updateLaunchNotice(boolean menu, boolean end) {
        launchNotice.update(menu, end);
        refreshLaunchNotice();
    }
    private void refreshLaunchNotice() {
        if (strip == null) return;
        switch (launchNotice.state()) {
            case HIDE: strip.setVisibility(android.view.View.GONE); break;
            case SHOW: strip.setVisibility(android.view.View.VISIBLE); break;
            case DISMISS: strip.dismiss(); break;
            case USER_TRANSFER: break;
        }
    }
    private File verified;


    AppUpdate(MainActivity activity) {
        this.activity = activity;
    }

    void check() {
        if (!"com.twoshipfork.mm".equals(activity.getPackageName()) || BuildConfig.DEBUG) return;
        if (closed || launchNotice.ended() || !checked.compareAndSet(false, true)) return;
        strip = new UpdateStrip(activity, "Checking for updates…", null, null, null, null);
        refreshLaunchNotice();
        new Thread(() -> {
            try {
                File directory = new File(activity.getCacheDir(), "app-update");
                File[] old = directory.listFiles();
                if (old != null) {
                    for (File file : old) if (file.getName().endsWith(".apk")) file.delete();
                }
                AndroidRelease release = AndroidRelease.select(transfer.releases(), BuildConfig.VERSION_NAME);
                post(() -> {
                    if (launchNotice.ended()) return;
                    strip.dismiss();
                    if (release != null) { offer(release, directory); refreshLaunchNotice(); }
                });
            } catch (IOException | RuntimeException ignored) {
                post(() -> {
                    if (launchNotice.ended()) return;
                    strip.dismiss();
                    strip = new UpdateStrip(activity, "Couldn’t check for updates", null, null, null, null);
                    refreshLaunchNotice();
                    UpdateStrip error = strip;
                    error.postDelayed(error::dismiss, LaunchNotice.CHECK_ERROR_MS);
                });
            }
        }, "2ShipUpdateCheck").start();
    }

    void resume() {
        resumed = true;
        if (awaitingPermission) {
            awaitingPermission = false;
            pending = () -> {
                if (Build.VERSION.SDK_INT >= 26 && activity.getPackageManager().canRequestPackageInstalls()) {
                    install();
                } else {
                    showError("Installation permission was not granted. 2 Ship has not been changed.");
                }
            };
        }
        showPending();
    }

    void pause() { resumed = false; }

    void close() {
        closed = true;
        transfer.cancel();
        pending = null;
        if (strip != null) strip.dismiss();
    }

    private void post(Runnable action) {
        activity.runOnUiThread(() -> {
            if (closed) return;
            pending = action;
            showPending();
        });
    }

    void showPending() {
        if (pending == null || closed || !resumed || activity.isFinishing() || activity.isDestroyed()) return;
        if (!activity.hasWindowFocus()) return;
        Runnable action = pending;
        pending = null;
        action.run();
    }

    private void offer(AndroidRelease release, File directory) {
        long size = release.size;
        strip = new UpdateStrip(activity, "Update available!", "DOWNLOAD " + release.tag + " (" +
                ((size + 999999) / 1000000) + " MB)", () -> download(release, size, directory), "Not now", null);
    }

    private void download(AndroidRelease release, long size, File directory) {
        launchNotice.startTransfer();
        AtomicBoolean cancelled = new AtomicBoolean();
        Runnable cancel = () -> {
            cancelled.set(true);
            transfer.cancel();
        };
        strip = new UpdateStrip(activity, "Downloading " + release.tag, null, null, "Cancel", cancel);
        UpdateStrip bar = strip;
        new Thread(() -> {
            File apk = null;
            try {
                if (!directory.isDirectory() && !directory.mkdirs()) throw new IOException();
                apk = File.createTempFile("2ship-", ".apk", directory);
                transfer.download(release.url, apk, size, release.sha256, percent -> bar.post(() -> bar.setStatus("Downloading " + release.tag + " · " + percent + "%")));
                verifyPackage(apk, release.tag);
                File ready = apk;
                post(() -> {
                    if (cancelled.get()) {
                        ready.delete();
                        return;
                    }
                    strip.dismiss();
                    verified = ready;
                    strip = new UpdateStrip(activity, "Save first. Android will close 2 Ship to install the update.",
                            "INSTALL " + release.tag, this::install, "Not now", ready::delete);
                });
            } catch (Exception failure) {
                if (apk != null) apk.delete();
                post(() -> {
                    if (!cancelled.get()) {
                        strip.dismiss();
                        showError(failure instanceof SecurityException
                                ? "The update doesn’t match this installation. Check the app version and signing key."
                                : "The download could not be verified. Check your connection and free space, then reopen 2 Ship to retry.");
                    }
                });
            }
        }, "2ShipApkDownload").start();
    }

    @SuppressWarnings("deprecation")
    private static Signature[] signers(PackageInfo info) {
        if (Build.VERSION.SDK_INT >= 28) {
            return info.signingInfo == null ? null : info.signingInfo.getApkContentsSigners();
        }
        return info.signatures;
    }

    @SuppressWarnings("deprecation")
    private void verifyPackage(File apk, String tag) throws PackageManager.NameNotFoundException {
        PackageManager pm = activity.getPackageManager();
        int flags = Build.VERSION.SDK_INT >= 28 ? PackageManager.GET_SIGNING_CERTIFICATES : PackageManager.GET_SIGNATURES;
        PackageInfo installed = pm.getPackageInfo(activity.getPackageName(), flags);
        PackageInfo next = pm.getPackageArchiveInfo(apk.getAbsolutePath(), flags);
        if (next == null || !installed.packageName.equals(next.packageName)
                || !tag.substring(1).equals(next.versionName)
                || androidx.core.content.pm.PackageInfoCompat.getLongVersionCode(next)
                   <= androidx.core.content.pm.PackageInfoCompat.getLongVersionCode(installed)) {
            throw new SecurityException();
        }
        Signature[] current = signers(installed);
        if (current == null || current.length == 0 || !Arrays.equals(current, signers(next))) {
            throw new SecurityException();
        }
    }

    private void install() {
        try {
            if (Build.VERSION.SDK_INT >= 26 && !activity.getPackageManager().canRequestPackageInstalls()) {
                // Returning from Settings must never reopen it in a loop.
                strip = new UpdateStrip(activity, "Allow installs from 2 Ship in Android settings, then return here.",
                        "OPEN SETTINGS", this::openSettings, "Cancel", null);
                return;
            }
            Uri uri = FileProvider.getUriForFile(activity, activity.getPackageName() + ".updates", verified);
            Intent installer = new Intent(Intent.ACTION_VIEW).setDataAndType(uri, APK_TYPE)
                    .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_ACTIVITY_NEW_TASK);
            activity.startActivity(installer);
        } catch (RuntimeException failure) {
            showError("Android couldn’t open the package installer. Check your device’s installation restrictions.");
        }
    }

    private void openSettings() {
        try {
            awaitingPermission = true;
            activity.startActivity(new Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,
                    Uri.parse("package:" + activity.getPackageName())));
        } catch (RuntimeException failure) {
            awaitingPermission = false;
            showError("Open Android settings and allow 2 Ship to install unknown apps, then try again.");
        }
    }

    private void showError(String message) {
        strip = new UpdateStrip(activity, message, null, null, "Dismiss", null);
    }
}
