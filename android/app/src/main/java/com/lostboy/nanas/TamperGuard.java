package com.lostboy.nanas;

import android.content.Context;
import android.content.pm.ApplicationInfo;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.content.pm.Signature;
import android.os.Build;
import android.os.Debug;
import android.os.Process;

import java.security.MessageDigest;
import java.util.Locale;

final class TamperGuard {
    private static final int[] PKG_ENC = {
        0x24, 0x35, 0x00, 0xAE, 0xFF, 0xC9, 0xCA, 0xB8,
        0xBD, 0x9D, 0x7C, 0x36, 0x45, 0x5F, 0x3F, 0x05, 0x04
    };
    private static final int[] ALG_ENC = {0xC2, 0xEC, 0xF6, 0xE7, 0xEF, 0xC5, 0x35};
    private static final int[] H1_ENC  = {0x53, 0x4E, 0x3E, 0x17, 0x12, 0xEE};
    private static final int[] H2_ENC  = {0x0F, 0x05, 0xF9, 0xF3, 0xDC, 0xA7, 0xB1};
    private static final int[] H3_ENC  = {0xCC, 0xD8, 0xB7, 0x92, 0x9A, 0x7B, 0x7E, 0x4A};
    private static final int[] H4_ENC  = {0x4E, 0x25, 0x01, 0x05, 0xFD, 0xEE, 0xCE, 0xB6, 0xB0};

    private static final int[] CERT_MASKED = {
        0x33, 0xB0, 0x55, 0x2F, 0x9A, 0xE1, 0x5E, 0xF9,
        0x14, 0x2F, 0x94, 0x37, 0x14, 0xE9, 0x88, 0x1A,
        0xD0, 0xDD, 0x6B, 0xEB, 0x52, 0xB0, 0x9E, 0x0D,
        0xA2, 0x17, 0x16, 0x34, 0x21, 0x75, 0x8C, 0x42
    };

    private TamperGuard() {}

    private static String dec(int[] enc, int key) {
        char[] out = new char[enc.length];
        for (int i = 0; i < enc.length; i++) {
            out[i] = (char) ((enc[i] ^ ((key + i * 19) & 0xFF)) & 0xFF);
        }
        return new String(out);
    }

    private static void fail() {
        Process.killProcess(Process.myPid());
        System.exit(1);
    }

    private static boolean certMatches(Signature[] sigs, String alg) {
        if (sigs == null || sigs.length == 0) return false;
        try {
            MessageDigest md = MessageDigest.getInstance(alg);
            for (Signature s : sigs) {
                if (s == null) continue;
                md.reset();
                byte[] digest = md.digest(s.toByteArray());
                if (digest == null || digest.length != 32) continue;
                int diff = 0;
                for (int i = 0; i < 32; i++) {
                    int expected = (CERT_MASKED[i] ^ ((0x5D + i * 29) & 0xFF)) & 0xFF;
                    diff |= ((digest[i] & 0xFF) ^ expected);
                }
                if (diff == 0) return true;
            }
        } catch (Throwable ignored) {
        }
        return false;
    }

    @SuppressWarnings("deprecation")
    static void verify(Context ctx) {
        if (ctx == null) return;

        if (Debug.isDebuggerConnected() || Debug.waitingForDebugger()) {
            fail();
            return;
        }

        String pkg = ctx.getPackageName();
        if (!dec(PKG_ENC, 71).equals(pkg)) {
            fail();
            return;
        }

        ApplicationInfo ai = ctx.getApplicationInfo();
        if (ai != null && (ai.flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0) {
            fail();
            return;
        }

        // Stack inspection against Java Xposed/LSPosed/Substrate injection
        try {
            String h1 = dec(H1_ENC, 43);
            String h2 = dec(H2_ENC, 99);
            String h3 = dec(H3_ENC, 169);
            String h4 = dec(H4_ENC, 61);
            StackTraceElement[] frames = new Throwable().getStackTrace();
            for (StackTraceElement f : frames) {
                String cn = f.getClassName().toLowerCase(Locale.US);
                if (cn.contains(h1) || cn.contains(h2) || cn.contains(h3) || cn.contains(h4)) {
                    fail();
                    return;
                }
            }
        } catch (Throwable ignored) {
        }

        // Signing certificate SHA-256 pinning
        boolean ok = false;
        try {
            PackageManager pm = ctx.getPackageManager();
            String alg = dec(ALG_ENC, 145);
            if (Build.VERSION.SDK_INT >= 28) {
                PackageInfo pi = pm.getPackageInfo(pkg, PackageManager.GET_SIGNING_CERTIFICATES);
                if (pi != null && pi.signingInfo != null) {
                    ok = certMatches(pi.signingInfo.getApkContentsSigners(), alg);
                }
            }
            if (!ok) {
                PackageInfo piLegacy = pm.getPackageInfo(pkg, PackageManager.GET_SIGNATURES);
                if (piLegacy != null) {
                    ok = certMatches(piLegacy.signatures, alg);
                }
            }
        } catch (Throwable ignored) {
            ok = false;
        }
        if (!ok) {
            fail();
        }
    }
}
