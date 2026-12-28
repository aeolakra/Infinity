package com.pixelzero.bridge;

import android.app.Activity;
import android.content.ClipData;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.os.Environment;
import android.provider.OpenableColumns;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.util.ArrayList;
import java.util.List;

public class Pixel0PickerActivity extends Activity {
    private static final int REQ_PICK_FILES = 7101;
    private static final int REQ_PICK_DIR   = 7102;
    private static final String EXTRA_MODE  = "pz_mode";
    private static final String EXTRA_MULTI = "pz_multi";

    private boolean delivered = false;
    private String mode = "files";

    public static native void nativeOnFilesPicked(String[] paths);
    public static native void nativeOnDirPicked(String path);
    public static native void nativeOnSharedFiles(String[] paths);

    public static void launchFilePicker(Activity host, boolean allowMultiple) {
        if (host == null) return;
        host.runOnUiThread(() -> {
            Intent i = new Intent(host, Pixel0PickerActivity.class);
            i.putExtra(EXTRA_MODE, "files");
            i.putExtra(EXTRA_MULTI, allowMultiple);
            host.startActivity(i);
        });
    }

    public static void launchDirPicker(Activity host) {
        if (host == null) return;
        host.runOnUiThread(() -> {
            Intent i = new Intent(host, Pixel0PickerActivity.class);
            i.putExtra(EXTRA_MODE, "dir");
            host.startActivity(i);
        });
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        Intent incoming = getIntent();
        String action = incoming != null ? incoming.getAction() : null;
        if (Intent.ACTION_SEND.equals(action) || Intent.ACTION_SEND_MULTIPLE.equals(action)) {
            mode = "share";
            delivered = true;
            new Thread(() -> {
                List<String> sharedPaths = new ArrayList<>();
                if (Intent.ACTION_SEND.equals(action)) {
                    Uri u = incoming.getParcelableExtra(Intent.EXTRA_STREAM);
                    String p = copyUriToCache(u);
                    if (p != null) sharedPaths.add(p);
                } else {
                    ArrayList<Uri> uris = incoming.getParcelableArrayListExtra(Intent.EXTRA_STREAM);
                    if (uris != null) {
                        for (Uri u : uris) {
                            String p = copyUriToCache(u);
                            if (p != null) sharedPaths.add(p);
                        }
                    }
                }
                if (!sharedPaths.isEmpty()) {
                    try { nativeOnSharedFiles(sharedPaths.toArray(new String[0])); } catch (Throwable ignored) {}
                }
                Intent launch = new Intent(this, android.app.NativeActivity.class);
                launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_REORDER_TO_FRONT);
                startActivity(launch);
                finish();
            }).start();
            return;
        }
        String m = incoming != null ? incoming.getStringExtra(EXTRA_MODE) : null;
        if (m != null) mode = m;
        try {
            if ("dir".equals(mode)) {
                Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
                intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_WRITE_URI_PERMISSION);
                startActivityForResult(intent, REQ_PICK_DIR);
            } else {
                boolean multi = getIntent().getBooleanExtra(EXTRA_MULTI, true);
                Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
                intent.addCategory(Intent.CATEGORY_OPENABLE);
                intent.setType("*/*");
                intent.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, multi);
                startActivityForResult(intent, REQ_PICK_FILES);
            }
        } catch (Throwable t) {
            deliverCancel();
            finish();
        }
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == REQ_PICK_DIR) {
            String resolved = "";
            if (resultCode == RESULT_OK && data != null && data.getData() != null) {
                resolved = resolveTreeUriToPath(data.getData());
            }
            delivered = true;
            try { nativeOnDirPicked(resolved); } catch (Throwable ignored) {}
            finish();
            return;
        }
        if (requestCode == REQ_PICK_FILES) {
            List<String> out = new ArrayList<>();
            if (resultCode == RESULT_OK && data != null) {
                ClipData clip = data.getClipData();
                if (clip != null && clip.getItemCount() > 0) {
                    for (int i = 0; i < clip.getItemCount(); i++) {
                        String p = copyUriToCache(clip.getItemAt(i).getUri());
                        if (p != null) out.add(p);
                    }
                } else if (data.getData() != null) {
                    String p = copyUriToCache(data.getData());
                    if (p != null) out.add(p);
                }
            }
            delivered = true;
            try { nativeOnFilesPicked(out.toArray(new String[0])); } catch (Throwable ignored) {}
            finish();
        }
    }

    @Override
    protected void onDestroy() {
        super.onDestroy();
        if (!delivered) deliverCancel();
    }

    private void deliverCancel() {
        if (delivered) return;
        delivered = true;
        try {
            if ("dir".equals(mode)) nativeOnDirPicked("");
            else nativeOnFilesPicked(new String[0]);
        } catch (Throwable ignored) {}
    }

    private String resolveTreeUriToPath(Uri treeUri) {
        try {
            String last = treeUri.getLastPathSegment();
            if (last != null && last.startsWith("primary:")) {
                String rel = last.substring("primary:".length());
                File base = Environment.getExternalStorageDirectory();
                File target = rel.isEmpty() ? base : new File(base, rel);
                if (!target.exists()) target.mkdirs();
                return target.getAbsolutePath();
            }
        } catch (Throwable ignored) {}
        File dl = Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS);
        if (!dl.exists()) dl.mkdirs();
        return dl.getAbsolutePath();
    }

    private String copyUriToCache(Uri uri) {
        if (uri == null) return null;
        String name = "shared_file";
        try (Cursor c = getContentResolver().query(uri, null, null, null, null)) {
            if (c != null && c.moveToFirst()) {
                int idx = c.getColumnIndex(OpenableColumns.DISPLAY_NAME);
                if (idx >= 0) {
                    String dn = c.getString(idx);
                    if (dn != null && !dn.isEmpty()) name = dn;
                }
            }
        } catch (Throwable ignored) {}

        File dir = new File(getCacheDir(), "picked");
        if (!dir.exists()) dir.mkdirs();
        File dst = new File(dir, name);
        try (InputStream in = getContentResolver().openInputStream(uri);
             FileOutputStream out = new FileOutputStream(dst)) {
            if (in == null) return null;
            byte[] buf = new byte[128 * 1024];
            int n;
            while ((n = in.read(buf)) > 0) {
                out.write(buf, 0, n);
            }
            return dst.getAbsolutePath();
        } catch (Throwable t) {
            return null;
        }
    }
}
