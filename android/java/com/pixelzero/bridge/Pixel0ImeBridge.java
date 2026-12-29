package com.pixelzero.bridge;

import android.app.Activity;
import android.content.Context;
import android.graphics.Rect;
import android.os.Build;
import android.text.Editable;
import android.text.InputType;
import android.text.TextWatcher;
import android.view.KeyEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputMethodManager;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.TextView;

public final class Pixel0ImeBridge {
    private static EditText sEditText;
    private static boolean sSuppressCallback = false;
    private static int sLastKeyboardPx = -1;

    public static native void nativeOnImeText(String text);
    public static native void nativeOnImeCursor(int cursorPos);
    public static native void nativeOnImeSubmit();
    public static native void nativeOnKeyboardHeight(int heightPx);
    public static native void nativeOnSafeInsets(int leftPx, int topPx, int rightPx, int bottomPx);

    private static void reportKeyboardHeight(int px) {
        if (px < 0) px = 0;
        if (px != sLastKeyboardPx) {
            sLastKeyboardPx = px;
            try {
                nativeOnKeyboardHeight(px);
            } catch (Throwable ignored) {}
        }
    }

    public static void install(final Activity activity) {
        if (activity == null) return;
        activity.runOnUiThread(new Runnable() {
            @Override
            public void run() {
                try {
                    final View decor = activity.getWindow().getDecorView();
                    if (decor == null) return;
                    if (Build.VERSION.SDK_INT >= 30) {
                        decor.setOnApplyWindowInsetsListener(new View.OnApplyWindowInsetsListener() {
                            @Override
                            public WindowInsets onApplyWindowInsets(View v, WindowInsets insets) {
                                try {
                                    int imeBottom = insets.getInsets(WindowInsets.Type.ime()).bottom;
                                    reportKeyboardHeight(imeBottom);
                                    android.graphics.Insets safe = insets.getInsets(
                                        WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
                                    nativeOnSafeInsets(safe.left, safe.top, safe.right, safe.bottom);
                                } catch (Throwable ignored) {}
                                return v.onApplyWindowInsets(insets);
                            }
                        });
                        decor.requestApplyInsets();
                    } else {
                        decor.getViewTreeObserver().addOnGlobalLayoutListener(new android.view.ViewTreeObserver.OnGlobalLayoutListener() {
                            @Override
                            public void onGlobalLayout() {
                                Rect r = new Rect();
                                decor.getWindowVisibleDisplayFrame(r);
                                int totalH = decor.getHeight();
                                int diff = totalH - r.bottom;
                                reportKeyboardHeight(diff > totalH / 5 ? diff : 0);
                            }
                        });
                    }
                    ensureEditText(activity);
                } catch (Throwable ignored) {}
            }
        });
    }

    private static final class CursorAwareEditText extends EditText {
        CursorAwareEditText(Context ctx) { super(ctx); }
        @Override
        protected void onSelectionChanged(int selStart, int selEnd) {
            super.onSelectionChanged(selStart, selEnd);
            if (!sSuppressCallback && selStart >= 0) {
                try {
                    nativeOnImeCursor(selStart);
                } catch (Throwable ignored) {}
            }
        }
    }

    private static EditText ensureEditText(final Activity activity) {
        if (sEditText != null && sEditText.isAttachedToWindow()) {
            return sEditText;
        }
        final EditText et = new CursorAwareEditText(activity);
        et.setSingleLine(true);
        et.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        et.setImeOptions(EditorInfo.IME_ACTION_DONE | EditorInfo.IME_FLAG_NO_EXTRACT_UI);
        et.setBackgroundColor(0);
        et.setTextColor(0);
        et.setHintTextColor(0);
        et.setCursorVisible(false);
        et.setAlpha(0.01f);
        et.setFocusable(true);
        et.setFocusableInTouchMode(true);

        et.addTextChangedListener(new TextWatcher() {
            @Override public void beforeTextChanged(CharSequence s, int start, int count, int after) {}
            @Override public void onTextChanged(CharSequence s, int start, int before, int count) {}
            @Override public void afterTextChanged(Editable s) {
                if (sSuppressCallback) return;
                try {
                    nativeOnImeText(s != null ? s.toString() : "");
                    int sel = et.getSelectionStart();
                    if (sel >= 0) nativeOnImeCursor(sel);
                } catch (Throwable ignored) {}
            }
        });

        et.setOnEditorActionListener(new TextView.OnEditorActionListener() {
            @Override
            public boolean onEditorAction(TextView v, int actionId, KeyEvent event) {
                if (actionId == EditorInfo.IME_ACTION_DONE ||
                    actionId == EditorInfo.IME_ACTION_SEARCH ||
                    actionId == EditorInfo.IME_ACTION_GO ||
                    actionId == EditorInfo.IME_ACTION_SEND ||
                    (event != null && event.getKeyCode() == KeyEvent.KEYCODE_ENTER && event.getAction() == KeyEvent.ACTION_DOWN)) {
                    try {
                        nativeOnImeSubmit();
                    } catch (Throwable ignored) {}
                    return true;
                }
                return false;
            }
        });

        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(4, 4);
        lp.leftMargin = 0;
        lp.topMargin = 0;
        ViewGroup content = activity.findViewById(android.R.id.content);
        if (content != null) {
            content.addView(et, lp);
        } else {
            activity.addContentView(et, lp);
        }
        sEditText = et;
        return et;
    }

    public static void showKeyboard(final Activity activity, final String initialText) {
        if (activity == null) return;
        activity.runOnUiThread(new Runnable() {
            @Override
            public void run() {
                try {
                    final EditText et = ensureEditText(activity);
                    String safe = initialText != null ? initialText : "";
                    String cur = et.getText() != null ? et.getText().toString() : "";
                    if (!et.hasFocus() || !cur.equals(safe)) {
                        sSuppressCallback = true;
                        et.setText(safe);
                        et.setSelection(safe.length());
                        sSuppressCallback = false;
                    }

                    et.requestFocus();
                    et.post(new Runnable() {
                        @Override
                        public void run() {
                            try {
                                et.requestFocus();
                                InputMethodManager imm = (InputMethodManager) activity.getSystemService(Context.INPUT_METHOD_SERVICE);
                                if (imm != null) {
                                    imm.showSoftInput(et, InputMethodManager.SHOW_IMPLICIT);
                                }
                                if (Build.VERSION.SDK_INT >= 30) {
                                    WindowInsetsController wic = et.getWindowInsetsController();
                                    if (wic != null) {
                                        wic.show(WindowInsets.Type.ime());
                                    }
                                }
                            } catch (Throwable ignored) {}
                        }
                    });
                } catch (Throwable ignored) {}
            }
        });
    }

    public static void setTextAndCursor(final Activity activity, final String text, final int pos) {
        if (activity == null) return;
        activity.runOnUiThread(new Runnable() {
            @Override
            public void run() {
                try {
                    if (sEditText == null) return;
                    String safe = text != null ? text : "";
                    String cur = sEditText.getText() != null ? sEditText.getText().toString() : "";
                    int clamped = Math.max(0, Math.min(pos, safe.length()));
                    if (!cur.equals(safe) || sEditText.getSelectionStart() != clamped) {
                        sSuppressCallback = true;
                        sEditText.setText(safe);
                        sEditText.setSelection(clamped);
                        sSuppressCallback = false;
                    }
                } catch (Throwable ignored) {}
            }
        });
    }

    public static void setCursor(final Activity activity, final int pos) {
        if (activity == null) return;
        activity.runOnUiThread(new Runnable() {
            @Override
            public void run() {
                try {
                    if (sEditText == null || sEditText.getText() == null) return;
                    int len = sEditText.getText().length();
                    int clamped = Math.max(0, Math.min(pos, len));
                    if (sEditText.getSelectionStart() != clamped || sEditText.getSelectionEnd() != clamped) {
                        sSuppressCallback = true;
                        sEditText.setSelection(clamped);
                        sSuppressCallback = false;
                    }
                } catch (Throwable ignored) {}
            }
        });
    }

    public static void hideKeyboard(final Activity activity) {
        if (activity == null) return;
        activity.runOnUiThread(new Runnable() {
            @Override
            public void run() {
                try {
                    View target = sEditText != null ? sEditText : activity.getWindow().getDecorView();
                    if (sEditText != null) {
                        sEditText.clearFocus();
                    }
                    InputMethodManager imm = (InputMethodManager) activity.getSystemService(Context.INPUT_METHOD_SERVICE);
                    if (imm != null && target != null) {
                        imm.hideSoftInputFromWindow(target.getWindowToken(), 0);
                    }
                    if (Build.VERSION.SDK_INT >= 30 && target != null) {
                        WindowInsetsController wic = target.getWindowInsetsController();
                        if (wic != null) {
                            wic.hide(WindowInsets.Type.ime());
                        }
                    }
                } catch (Throwable ignored) {}
            }
        });
    }
}
