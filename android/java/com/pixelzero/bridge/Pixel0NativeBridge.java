package com.pixelzero.bridge;

import android.app.DownloadManager;
import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.content.Context;
import android.content.Intent;
import android.net.Uri;
import android.os.Build;
import android.os.Environment;

import java.io.File;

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

    public static boolean openFile(Context ctx, String path) {
        if (ctx == null || path == null || path.isEmpty()) return false;
        File f = new File(path);
        if (!f.exists()) return false;
        if (f.isDirectory()) return revealInExplorer(ctx, path);
        try {
            Uri uri = Pixel0FileProvider.uriForPath(ctx, f.getAbsolutePath());
            String mime = Pixel0FileProvider.mimeForPath(f.getAbsolutePath());
            Intent view = new Intent(Intent.ACTION_VIEW);
            view.setDataAndType(uri, mime);
            view.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_GRANT_READ_URI_PERMISSION);
            try {
                ctx.startActivity(view);
                return true;
            } catch (Throwable noDefault) {
                Intent chooser = Intent.createChooser(view, "Open with");
                chooser.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_GRANT_READ_URI_PERMISSION);
                ctx.startActivity(chooser);
                return true;
            }
        } catch (Throwable ignored) {
            return false;
        }
    }

    public static boolean revealInExplorer(Context ctx, String path) {
        if (ctx == null || path == null || path.isEmpty()) return false;
        File f = new File(path);
        File dir = f.isDirectory() ? f : f.getParentFile();
        String dirPath = (dir != null) ? dir.getAbsolutePath() : path;

        // 1) If targeting public Downloads, open the native Android Downloads / Files view directly
        String dlPath = Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS).getAbsolutePath();
        if (dirPath.equals(dlPath) || dirPath.startsWith(dlPath + "/")) {
            try {
                Intent dl = new Intent(DownloadManager.ACTION_VIEW_DOWNLOADS);
                dl.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
                ctx.startActivity(dl);
                return true;
            } catch (Throwable ignored) {}
        }

        // 2) Try Android DocumentsUI directory URI for primary external storage paths
        String extRoot = Environment.getExternalStorageDirectory().getAbsolutePath();
        if (dirPath.startsWith(extRoot)) {
            String rel = dirPath.substring(extRoot.length());
            while (rel.startsWith("/")) rel = rel.substring(1);
            try {
                Uri docUri = Uri.parse("content://com.android.externalstorage.documents/document/primary%3A" + Uri.encode(rel));
                Intent viewDir = new Intent(Intent.ACTION_VIEW);
                viewDir.setDataAndType(docUri, "vnd.android.document/directory");
                viewDir.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
                ctx.startActivity(viewDir);
                return true;
            } catch (Throwable ignored) {}
        }

        // 3) Fallback to native Downloads viewer
        try {
            Intent dl = new Intent(DownloadManager.ACTION_VIEW_DOWNLOADS);
            dl.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
            ctx.startActivity(dl);
            return true;
        } catch (Throwable ignored) {
            return false;
        }
    }
}
