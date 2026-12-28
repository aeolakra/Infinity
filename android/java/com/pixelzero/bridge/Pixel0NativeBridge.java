package com.pixelzero.bridge;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.content.Context;
import android.os.Build;

public class Pixel0NativeBridge {
    private static final String CHANNEL_ID = "infinity_transfers";

    public static void showNotification(Context ctx, String id, String title, String body) {
        if (ctx == null) return;
        try {
            NotificationManager nm = (NotificationManager) ctx.getSystemService(Context.NOTIFICATION_SERVICE);
            if (nm == null) return;
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
                NotificationChannel ch = new NotificationChannel(
                    CHANNEL_ID, "Infinity Transfers", NotificationManager.IMPORTANCE_HIGH
                );
                nm.createNotificationChannel(ch);
            }
            Notification.Builder b = (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O)
                ? new Notification.Builder(ctx, CHANNEL_ID)
                : new Notification.Builder(ctx);
            b.setContentTitle(title != null ? title : "Infinity")
             .setContentText(body != null ? body : "")
             .setSmallIcon(android.R.drawable.stat_sys_download_done)
             .setAutoCancel(true);
            int nid = (id != null) ? (id.hashCode() & 0x7FFFFFFF) : 1001;
            nm.notify(nid, b.build());
        } catch (Throwable ignored) {}
    }
}
