package com.lostboy.nanas;

import android.app.AlertDialog;
import android.app.NativeActivity;
import android.content.Context;
import android.content.Intent;
import android.content.res.AssetFileDescriptor;
import android.net.Uri;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.SurfaceTexture;
import android.graphics.Typeface;
import android.media.AudioAttributes;
import android.media.MediaPlayer;
import android.os.Build;
import android.os.Bundle;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.text.InputType;
import android.view.Display;
import android.view.DisplayCutout;
import android.view.Surface;
import android.view.SurfaceHolder;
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

    // Dual-slot hardware video decoder engine for zero-stutter intro sequence
    private static final class VideoSlot {
        int texId = 0;
        SurfaceTexture st;
        Surface surface;
        MediaPlayer mp;
        boolean prepared = false;
        boolean pendingPlay = false;
        boolean completed = false;
        boolean hasFrame = false;
        boolean looping = false;
        boolean pausedByLifecycle = false;
        boolean prerollWait = false;
        volatile boolean frameDirty = false;
        int width = 1280, height = 720;
        int durationMs = 0;
        int lastPosMs = 0;
        int gen = 0;
        float volume = 1.0f;
        final float[] stMat = new float[16];
    }

    private final Object videoLock = new Object();
    private final VideoSlot[] videoSlots = new VideoSlot[]{new VideoSlot(), new VideoSlot()};
    private float maxRefreshHz = 0.0f;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        TamperGuard.verify(this);
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        if (Build.VERSION.SDK_INT >= 28) {
            WindowManager.LayoutParams lp = getWindow().getAttributes();
            lp.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
            getWindow().setAttributes(lp);
        }
        requestMaxRefreshRate();
        applyImmersive();
    }

    @Override
    protected void onPause() {
        synchronized (videoLock) {
            for (VideoSlot s : videoSlots) {
                try {
                    if (s.mp != null && s.prepared && s.mp.isPlaying()) {
                        s.lastPosMs = s.mp.getCurrentPosition();
                        s.mp.pause();
                        s.pausedByLifecycle = true;
                    }
                } catch (Throwable ignored) {
                }
            }
        }
        super.onPause();
    }

    @Override
    protected void onResume() {
        TamperGuard.verify(this);
        super.onResume();
        requestMaxRefreshRate();
        synchronized (videoLock) {
            for (VideoSlot s : videoSlots) {
                try {
                    if (s.mp != null && s.prepared && s.pausedByLifecycle) {
                        s.pausedByLifecycle = false;
                        s.mp.start();
                    }
                } catch (Throwable ignored) {
                }
            }
        }
    }

    @Override
    protected void onDestroy() {
        releaseAllVideos();
        super.onDestroy();
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) {
            requestMaxRefreshRate();
            applyImmersive();
        }
    }

    @Override
    public void surfaceCreated(SurfaceHolder holder) {
        super.surfaceCreated(holder);
        applySurfaceFrameRate(holder);
    }

    @Override
    public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
        super.surfaceChanged(holder, format, width, height);
        applySurfaceFrameRate(holder);
    }

    @SuppressWarnings("deprecation")
    private void requestMaxRefreshRate() {
        try {
            Display disp = (Build.VERSION.SDK_INT >= 30) ? getDisplay() : null;
            if (disp == null) {
                WindowManager wm = (WindowManager) getSystemService(Context.WINDOW_SERVICE);
                if (wm != null) disp = wm.getDefaultDisplay();
            }
            if (disp == null) return;
            Display.Mode cur = disp.getMode();
            Display.Mode best = cur;
            Display.Mode[] modes = disp.getSupportedModes();
            if (modes != null) {
                for (Display.Mode m : modes) {
                    if (m.getPhysicalWidth() == cur.getPhysicalWidth()
                            && m.getPhysicalHeight() == cur.getPhysicalHeight()
                            && m.getRefreshRate() > best.getRefreshRate() + 0.1f) {
                        best = m;
                    }
                }
            }
            maxRefreshHz = best.getRefreshRate();
            WindowManager.LayoutParams lp = getWindow().getAttributes();
            lp.preferredDisplayModeId = best.getModeId();
            if (Build.VERSION.SDK_INT >= 21) {
                lp.preferredRefreshRate = best.getRefreshRate();
            }
            getWindow().setAttributes(lp);
        } catch (Throwable ignored) {
        }
    }

    private void applySurfaceFrameRate(SurfaceHolder holder) {
        if (holder == null) return;
        try {
            Surface sf = holder.getSurface();
            if (sf == null || !sf.isValid()) return;
            if (maxRefreshHz <= 1.0f) requestMaxRefreshRate();
            float targetHz = (maxRefreshHz > 1.0f) ? maxRefreshHz : 120.0f;
            if (Build.VERSION.SDK_INT >= 31) {
                sf.setFrameRate(targetHz, Surface.FRAME_RATE_COMPATIBILITY_DEFAULT, Surface.CHANGE_FRAME_RATE_ALWAYS);
            } else if (Build.VERSION.SDK_INT >= 30) {
                sf.setFrameRate(targetHz, Surface.FRAME_RATE_COMPATIBILITY_DEFAULT);
            }
        } catch (Throwable ignored) {
        }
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

    // ---- Video JNI Bridge (called from C++ OpenGL render thread) ----

    public void initVideoSlots(int tex0, int tex1) {
        synchronized (videoLock) {
            releaseAllVideosLocked();
            int[] tids = new int[]{tex0, tex1};
            for (int i = 0; i < 2; i++) {
                final VideoSlot s = videoSlots[i];
                s.texId = tids[i];
                s.st = new SurfaceTexture(tids[i]);
                s.st.setDefaultBufferSize(1280, 720);
                s.st.setOnFrameAvailableListener(surfaceTexture -> {
                    synchronized (videoLock) {
                        s.frameDirty = true;
                        if (s.prerollWait && s.mp != null && s.prepared && !s.pendingPlay) {
                            s.prerollWait = false;
                            try {
                                if (s.mp.isPlaying()) s.mp.pause();
                                s.mp.seekTo(0);
                            } catch (Throwable ignored) {
                            }
                        }
                    }
                });
                s.surface = new Surface(s.st);
                android.opengl.Matrix.setIdentityM(s.stMat, 0);
            }
        }
    }

    public void prepareVideoSlot(final int idx, final String assetName, final boolean loop) {
        if (idx < 0 || idx > 1 || assetName == null) return;
        synchronized (videoLock) {
            final VideoSlot s = videoSlots[idx];
            if (s.surface == null || !s.surface.isValid()) return;
            final int gen = ++s.gen;
            releasePlayerOnly(s);
            s.prepared = false;
            s.pendingPlay = false;
            s.completed = false;
            s.hasFrame = false;
            s.frameDirty = false;
            s.looping = loop;
            s.pausedByLifecycle = false;
            s.prerollWait = false;
            s.durationMs = 0;
            s.lastPosMs = 0;

            try {
                MediaPlayer mp = new MediaPlayer();
                mp.setAudioAttributes(new AudioAttributes.Builder()
                        .setUsage(AudioAttributes.USAGE_GAME)
                        .setContentType(AudioAttributes.CONTENT_TYPE_MOVIE)
                        .build());
                AssetFileDescriptor afd = getAssets().openFd(assetName);
                mp.setDataSource(afd.getFileDescriptor(), afd.getStartOffset(), afd.getLength());
                afd.close();
                mp.setSurface(s.surface);
                mp.setLooping(loop);
                mp.setOnPreparedListener(player -> {
                    synchronized (videoLock) {
                        if (s.gen != gen || s.mp != player) return;
                        s.prepared = true;
                        try {
                            s.durationMs = Math.max(0, player.getDuration());
                            int vw = player.getVideoWidth();
                            int vh = player.getVideoHeight();
                            if (vw > 0 && vh > 0) {
                                s.width = vw; s.height = vh;
                                if (s.st != null) {
                                    try { s.st.setDefaultBufferSize(vw, vh); } catch (Throwable ignored) {}
                                }
                            }
                            if (s.pendingPlay) {
                                s.pendingPlay = false;
                                s.prerollWait = false;
                                player.setVolume(s.volume, s.volume);
                                player.start();
                            } else {
                                // Silently decode initial keyframe into SurfaceTexture before transition completes
                                s.prerollWait = true;
                                player.setVolume(0f, 0f);
                                player.start();
                            }
                        } catch (Throwable ignored) {
                        }
                    }
                });
                mp.setOnCompletionListener(player -> {
                    synchronized (videoLock) {
                        if (s.gen != gen || s.mp != player) return;
                        if (!s.looping) {
                            s.completed = true;
                            s.lastPosMs = s.durationMs;
                        }
                    }
                });
                mp.setOnErrorListener((player, what, extra) -> {
                    synchronized (videoLock) {
                        if (s.gen == gen && !s.looping) s.completed = true;
                    }
                    return true;
                });
                s.mp = mp;
                mp.prepareAsync();
            } catch (Throwable e) {
                s.completed = !loop;
            }
        }
    }

    public void startVideoSlot(int idx, float volume) {
        if (idx < 0 || idx > 1) return;
        synchronized (videoLock) {
            VideoSlot s = videoSlots[idx];
            s.volume = Math.max(0f, Math.min(1f, volume));
            s.completed = false;
            s.prerollWait = false;
            if (s.mp != null && s.prepared) {
                try {
                    s.mp.setVolume(s.volume, s.volume);
                    if (!s.mp.isPlaying()) s.mp.start();
                    s.pendingPlay = false;
                } catch (Throwable ignored) {
                }
            } else if (s.mp != null) {
                s.pendingPlay = true;
            }
        }
    }

    public void setVideoSlotVolume(int idx, float volume) {
        if (idx < 0 || idx > 1) return;
        synchronized (videoLock) {
            VideoSlot s = videoSlots[idx];
            s.volume = Math.max(0f, Math.min(1f, volume));
            if (s.mp != null && s.prepared) {
                try { s.mp.setVolume(s.volume, s.volume); } catch (Throwable ignored) {}
            }
        }
    }

    public void stopVideoSlot(int idx) {
        if (idx < 0 || idx > 1) return;
        synchronized (videoLock) {
            VideoSlot s = videoSlots[idx];
            s.gen++;
            releasePlayerOnly(s);
            s.prepared = false;
            s.pendingPlay = false;
            s.completed = false;
            s.hasFrame = false;
            s.frameDirty = false;
            s.pausedByLifecycle = false;
            s.prerollWait = false;
        }
    }

    public void releaseAllVideos() {
        synchronized (videoLock) {
            releaseAllVideosLocked();
        }
    }

    // Must run on OpenGL render thread! Updates SurfaceTextures & returns transforms + slot status.
    // outInfo layout per slot (6 ints * 2 = 12): [hasFrame, prepared, completed, posMs, durMs, vidW, ... wait 6: vidH packed? Use 12 ints]
    public void updateVideoFrames(float[] outStMat0, float[] outStMat1, int[] outInfo) {
        for (int i = 0; i < 2; i++) {
            SurfaceTexture stToUpdate = null;
            VideoSlot s = videoSlots[i];
            synchronized (videoLock) {
                if (s.st != null && s.frameDirty) {
                    s.frameDirty = false;
                    stToUpdate = s.st;
                }
            }
            if (stToUpdate != null) {
                try {
                    stToUpdate.updateTexImage();
                    stToUpdate.getTransformMatrix(s.stMat);
                    synchronized (videoLock) { s.hasFrame = true; }
                } catch (Throwable ignored) {
                }
            }
            synchronized (videoLock) {
                float[] dst = (i == 0) ? outStMat0 : outStMat1;
                if (dst != null && dst.length >= 16) {
                    System.arraycopy(s.stMat, 0, dst, 0, 16);
                }
                if (s.mp != null && s.prepared) {
                    try {
                        if (s.mp.isPlaying()) s.lastPosMs = Math.max(0, s.mp.getCurrentPosition());
                    } catch (Throwable ignored) {
                    }
                }
                int base = i * 6;
                if (outInfo != null && outInfo.length >= base + 6) {
                    outInfo[base + 0] = s.hasFrame ? 1 : 0;
                    outInfo[base + 1] = s.prepared ? 1 : 0;
                    outInfo[base + 2] = s.completed ? 1 : 0;
                    outInfo[base + 3] = s.lastPosMs;
                    outInfo[base + 4] = s.durationMs;
                    outInfo[base + 5] = (s.width << 16) | (s.height & 0xFFFF);
                }
            }
        }
    }

    private void releasePlayerOnly(VideoSlot s) {
        if (s.mp != null) {
            try { if (s.mp.isPlaying()) s.mp.stop(); } catch (Throwable ignored) {}
            try { s.mp.reset(); } catch (Throwable ignored) {}
            try { s.mp.release(); } catch (Throwable ignored) {}
            s.mp = null;
        }
    }

    private void releaseAllVideosLocked() {
        for (VideoSlot s : videoSlots) {
            s.gen++;
            releasePlayerOnly(s);
            if (s.surface != null) { try { s.surface.release(); } catch (Throwable ignored) {} s.surface = null; }
            if (s.st != null) { try { s.st.release(); } catch (Throwable ignored) {} s.st = null; }
            s.prepared = false; s.pendingPlay = false; s.completed = false;
            s.hasFrame = false; s.frameDirty = false; s.pausedByLifecycle = false; s.prerollWait = false;
            s.texId = 0;
        }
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

    public void openUrl(final String url) {
        runOnUiThread(() -> {
            try {
                Intent i = new Intent(Intent.ACTION_VIEW, Uri.parse(url));
                startActivity(i);
            } catch (Throwable ignored) {}
        });
    }

    public byte[] buildFontAtlas(float[] metricsOut) {
        final int W = 1024, H = 512, CELL = 64, COLS = 16;
        Bitmap bmp = Bitmap.createBitmap(W, H, Bitmap.Config.ARGB_8888);
        Canvas cv = new Canvas(bmp);
        cv.drawColor(Color.TRANSPARENT);

        Paint p = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.SUBPIXEL_TEXT_FLAG);
        p.setColor(Color.WHITE);
        p.setTextSize(38f);
        p.setTypeface(Typeface.create(Typeface.SANS_SERIF, Typeface.BOLD));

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
