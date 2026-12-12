package com.lostboy.nanas;

import android.app.AlertDialog;
import android.app.NativeActivity;
import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.os.Build;
import android.os.Bundle;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.text.InputType;
import android.view.DisplayCutout;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowManager;
import android.widget.EditText;

import java.nio.ByteBuffer;

public class LostBoyActivity extends NativeActivity {
    public static final String GLYPHS =
            " !\"#$%&'()*+,-./0123456789:;<=>?@" +
            "ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`" +
            "abcdefghijklmnopqrstuvwxyz{|}~\u00B0\u00B7\u25C0\u25B6\u2014";

    private static native void nativeOnTextResult(int tag, String value);

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        if (Build.VERSION.SDK_INT >= 28) {
            WindowManager.LayoutParams lp = getWindow().getAttributes();
            lp.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
            getWindow().setAttributes(lp);
        }
        applyImmersive();
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) applyImmersive();
    }

    private void applyImmersive() {
        View decor = getWindow().getDecorView();
        decor.setSystemUiVisibility(
                View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                        | View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                        | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                        | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                        | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                        | View.SYSTEM_UI_FLAG_FULLSCREEN);
    }

    public void vibrateMs(int ms) {
        try {
            Vibrator vib = (Vibrator) getSystemService(Context.VIBRATOR_SERVICE);
            if (vib == null || !vib.hasVibrator()) return;
            if (Build.VERSION.SDK_INT >= 26) {
                vib.vibrate(VibrationEffect.createOneShot(ms, VibrationEffect.DEFAULT_AMPLITUDE));
            } else {
                vib.vibrate(ms);
            }
        } catch (Throwable ignored) {
        }
    }

    public int[] getSafeInsets() {
        int[] out = new int[]{0, 0, 0, 0};
        if (Build.VERSION.SDK_INT >= 28) {
            try {
                WindowInsets wi = getWindow().getDecorView().getRootWindowInsets();
                if (wi != null) {
                    DisplayCutout dc = wi.getDisplayCutout();
                    if (dc != null) {
                        out[0] = dc.getSafeInsetLeft();
                        out[1] = dc.getSafeInsetTop();
                        out[2] = dc.getSafeInsetRight();
                        out[3] = dc.getSafeInsetBottom();
                    }
                }
            } catch (Throwable ignored) {
            }
        }
        return out;
    }

    public void showTextPrompt(final int tag, final String title, final String initial) {
        runOnUiThread(() -> {
            final EditText input = new EditText(LostBoyActivity.this);
            input.setInputType(InputType.TYPE_CLASS_TEXT);
            input.setSingleLine(true);
            if (initial != null) {
                input.setText(initial);
                input.setSelection(initial.length());
            }
            new AlertDialog.Builder(LostBoyActivity.this)
                    .setTitle(title != null ? title : "LostBoy")
                    .setView(input)
                    .setPositiveButton("OK", (d, w) -> {
                        nativeOnTextResult(tag, input.getText().toString());
                        applyImmersive();
                    })
                    .setNegativeButton("Batal", (d, w) -> applyImmersive())
                    .setOnCancelListener(d -> applyImmersive())
                    .show();
        });
    }

    public void quitApp() {
        runOnUiThread(this::finish);
    }

    // Renders 1024x512 RGBA8888 crisp sans-serif glyph atlas (16x8 grid of 64x64 cells)
    // metricsOut has length GLYPHS.length() * 6: u0, v0, u1, v1, advancePx, baselineRatio
    public byte[] buildFontAtlas(float[] metricsOut) {
        final int W = 1024, H = 512, CELL = 64, COLS = 16;
        Bitmap bmp = Bitmap.createBitmap(W, H, Bitmap.Config.ARGB_8888);
        Canvas cv = new Canvas(bmp);
        cv.drawColor(Color.TRANSPARENT);

        Paint p = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.SUBPIXEL_TEXT_FLAG);
        p.setColor(Color.WHITE);
        p.setTextSize(38f);
        p.setTypeface(Typeface.create(Typeface.SANS_SERIF, Typeface.BOLD));

        Paint.FontMetrics fm = p.getFontMetrics();
        float lineH = fm.descent - fm.ascent;
        float baselineInCell = 46f;

        int n = GLYPHS.length();
        for (int i = 0; i < n; i++) {
            String ch = GLYPHS.substring(i, i + 1);
            int col = i % COLS;
            int row = i / COLS;
            float cx = col * CELL + 6f;
            float cy = row * CELL + baselineInCell;
            cv.drawText(ch, cx, cy, p);

            float adv = p.measureText(ch);
            float padL = 4f;
            float x0 = col * CELL + padL;
            float x1 = x0 + adv + 4f;
            float y0 = row * CELL + 6f;
            float y1 = (row + 1) * CELL - 4f;

            int k = i * 6;
            if (metricsOut != null && k + 5 < metricsOut.length) {
                metricsOut[k + 0] = x0 / W;
                metricsOut[k + 1] = y0 / H;
                metricsOut[k + 2] = x1 / W;
                metricsOut[k + 3] = y1 / H;
                metricsOut[k + 4] = adv / 38f;
                metricsOut[k + 5] = (x1 - x0) / (y1 - y0);
            }
        }

        byte[] rgba = new byte[W * H * 4];
        bmp.copyPixelsToBuffer(ByteBuffer.wrap(rgba));
        bmp.recycle();
        return rgba;
    }
}
