# R8 Full-Mode aggressive obfuscation & shrinking for LostBoy
-repackageclasses 'o'
-allowaccessmodification
-overloadaggressively
-renamesourcefileattribute x

# Preserve NativeActivity subclass & exact JNI entry points used by libmain.so
-keep public class com.lostboy.nanas.LostBoyActivity {
    void vibrateMs(int);
    int[] getSafeInsets();
    void showTextPrompt(int, java.lang.String, java.lang.String);
    void quitApp();
    void openUrl(java.lang.String);
    byte[] buildFontAtlas(float[]);
    void initVideoSlots(int, int);
    void prepareVideoSlot(int, java.lang.String, boolean);
    void startVideoSlot(int, float);
    void setVideoSlotVolume(int, float);
    void stopVideoSlot(int);
    void releaseAllVideos();
    void updateVideoFrames(float[], float[], int[]);
    static native void nativeOnTextResult(int, java.lang.String);
}

# Preserve any remaining JNI native declarations cleanly
-keepclasseswithmembernames,includedescriptorclasses class * {
    native <methods>;
}

# Strip debug Log calls completely in release builds
-assumenosideeffects class android.util.Log {
    public static boolean isLoggable(java.lang.String, int);
    public static int v(...);
    public static int d(...);
    public static int i(...);
    public static int w(...);
    public static int e(...);
}
