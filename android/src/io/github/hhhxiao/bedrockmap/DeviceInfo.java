package io.github.hhhxiao.bedrockmap;

import android.app.ActivityManager;
import android.content.Context;
import android.content.res.Resources;
import android.os.Build;
import android.provider.Settings;
import android.text.TextUtils;
import android.util.DisplayMetrics;

import java.util.Locale;

/** Collects stable device and platform details for startup diagnostics. */
public final class DeviceInfo {
    private DeviceInfo() {}

    private static void append(StringBuilder output, String name, String value) {
        if (TextUtils.isEmpty(value)) return;
        if (output.length() > 0) output.append(" | ");
        output.append(name).append('=').append(value);
    }

    public static String describe(Context context) {
        final String model = Build.MODEL == null ? "" : Build.MODEL.trim();
        String deviceName = "";
        if (context != null && Build.VERSION.SDK_INT >= Build.VERSION_CODES.N) {
            try {
                deviceName = Settings.Global.getString(context.getContentResolver(), Settings.Global.DEVICE_NAME);
            } catch (RuntimeException ignored) {
                // Some vendors restrict global settings without a system permission.
            }
        }
        if (TextUtils.isEmpty(deviceName)) deviceName = model;

        final StringBuilder output = new StringBuilder();
        append(output, "name", deviceName);
        append(output, "manufacturer", Build.MANUFACTURER);
        append(output, "brand", Build.BRAND);
        append(output, "model", model);
        append(output, "device", Build.DEVICE);
        append(output, "product", Build.PRODUCT);
        append(output, "hardware", Build.HARDWARE);
        append(output, "android", Build.VERSION.RELEASE);
        append(output, "sdk", Integer.toString(Build.VERSION.SDK_INT));
        append(output, "buildId", Build.ID);
        append(output, "display", Build.DISPLAY);
        append(output, "securityPatch", Build.VERSION.SECURITY_PATCH);
        append(output, "abis", TextUtils.join(",", Build.SUPPORTED_ABIS));
        append(output, "arch", System.getProperty("os.arch"));
        append(output, "locale", Locale.getDefault().toLanguageTag());

        if (context != null) {
            final Resources resources = context.getResources();
            if (resources != null) {
                final DisplayMetrics metrics = resources.getDisplayMetrics();
                append(output, "screen", metrics.widthPixels + "x" + metrics.heightPixels +
                        "@" + String.format(Locale.ROOT, "%.2f", metrics.density));
            }

            final ActivityManager activityManager =
                    (ActivityManager) context.getSystemService(Context.ACTIVITY_SERVICE);
            if (activityManager != null) {
                final ActivityManager.MemoryInfo memory = new ActivityManager.MemoryInfo();
                activityManager.getMemoryInfo(memory);
                append(output, "ram", String.format(Locale.ROOT, "%.0f MiB", memory.totalMem / 1048576.0));
            }
        }

        append(output, "cpus", Integer.toString(Runtime.getRuntime().availableProcessors()));
        return output.toString();
    }
}
