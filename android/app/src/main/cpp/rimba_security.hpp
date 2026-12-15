#pragma once
// Runtime anti-decompile, anti-tamper, certificate pinning & anti-hook shield for LostBoy.
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/prctl.h>
#include <dirent.h>
#include <ctype.h>
#include <jni.h>
#include <android/asset_manager.h>

#ifndef PR_SET_DUMPABLE
#define PR_SET_DUMPABLE 4
#endif

namespace rimba::sec {

// Compile-time XOR string obfuscator: stores ONLY ciphertext in .rodata,
// decrypts on stack when needed, and scrubs stack buffer on scope exit.
template <size_t N, uint8_t K>
struct ObfData {
    uint8_t enc[N];
    constexpr explicit ObfData(const char (&s)[N]) : enc{} {
        for (size_t i = 0; i < N; ++i) {
            enc[i] = static_cast<uint8_t>(s[i]) ^ static_cast<uint8_t>((K + i * 31u) & 0xFFu);
        }
    }
};

template <size_t N>
struct DecodedStr {
    char buf[N];
    template <uint8_t K>
    __attribute__((noinline)) explicit DecodedStr(const ObfData<N, K>& d) {
        volatile const uint8_t* src = d.enc;
        for (size_t i = 0; i < N; ++i) {
            buf[i] = static_cast<char>(src[i] ^ static_cast<uint8_t>((K + i * 31u) & 0xFFu));
        }
        buf[N - 1] = '\0';
    }
    DecodedStr(const DecodedStr&) = delete;
    DecodedStr& operator=(const DecodedStr&) = delete;
    ~DecodedStr() {
        volatile char* p = buf;
        for (size_t i = 0; i < N; ++i) p[i] = 0;
    }
    const char* c_str() const { return buf; }
};

#define RM_OBF(str) ([&]() -> ::rimba::sec::DecodedStr<sizeof(str)> { \
    constexpr ::rimba::sec::ObfData<sizeof(str), static_cast<uint8_t>(((__COUNTER__ + 1u) * 53u + sizeof(str) * 17u) | 1u)> kEnc(str); \
    return ::rimba::sec::DecodedStr<sizeof(str)>(kEnc); \
}())

// Minimal RFC-6234 SHA-256 (zero external deps, stripped cleanly with hidden visibility)
struct Sha256 {
    uint32_t state[8];
    uint64_t bitlen;
    uint8_t data[64];
    size_t datalen;

    static inline uint32_t RotR(uint32_t x, uint32_t n) { return (x >> n) | (x << (32u - n)); }

    void Transform() {
        static constexpr uint32_t K[64] = {
            0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
            0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
            0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
            0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
            0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
            0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
            0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
            0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
        };
        uint32_t m[64];
        for (size_t i = 0, j = 0; i < 16; ++i, j += 4) {
            m[i] = (uint32_t(data[j]) << 24) | (uint32_t(data[j + 1]) << 16) |
                   (uint32_t(data[j + 2]) << 8) | uint32_t(data[j + 3]);
        }
        for (size_t i = 16; i < 64; ++i) {
            uint32_t s0 = RotR(m[i - 15], 7) ^ RotR(m[i - 15], 18) ^ (m[i - 15] >> 3);
            uint32_t s1 = RotR(m[i - 2], 17) ^ RotR(m[i - 2], 19) ^ (m[i - 2] >> 10);
            m[i] = m[i - 16] + s0 + m[i - 7] + s1;
        }
        uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
        uint32_t e = state[4], f = state[5], g = state[6], h = state[7];
        for (size_t i = 0; i < 64; ++i) {
            uint32_t S1 = RotR(e, 6) ^ RotR(e, 11) ^ RotR(e, 25);
            uint32_t ch = (e & f) ^ ((~e) & g);
            uint32_t t1 = h + S1 + ch + K[i] + m[i];
            uint32_t S0 = RotR(a, 2) ^ RotR(a, 13) ^ RotR(a, 22);
            uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            uint32_t t2 = S0 + maj;
            h = g; g = f; f = e; e = d + t1;
            d = c; c = b; b = a; a = t1 + t2;
        }
        state[0] += a; state[1] += b; state[2] += c; state[3] += d;
        state[4] += e; state[5] += f; state[6] += g; state[7] += h;
    }

    void Init() {
        datalen = 0;
        bitlen = 0;
        state[0] = 0x6a09e667u; state[1] = 0xbb67ae85u; state[2] = 0x3c6ef372u; state[3] = 0xa54ff53au;
        state[4] = 0x510e527fu; state[5] = 0x9b05688cu; state[6] = 0x1f83d9abu; state[7] = 0x5be0cd19u;
    }

    void Update(const uint8_t* in, size_t len) {
        for (size_t i = 0; i < len; ++i) {
            data[datalen++] = in[i];
            if (datalen == 64) {
                Transform();
                bitlen += 512;
                datalen = 0;
            }
        }
    }

    void Final(uint8_t hash[32]) {
        size_t i = datalen;
        if (datalen < 56) {
            data[i++] = 0x80;
            while (i < 56) data[i++] = 0x00;
        } else {
            data[i++] = 0x80;
            while (i < 64) data[i++] = 0x00;
            Transform();
            memset(data, 0, 56);
        }
        bitlen += datalen * 8ULL;
        for (int k = 0; k < 8; ++k) data[63 - k] = static_cast<uint8_t>((bitlen >> (k * 8)) & 0xFFu);
        Transform();
        for (int k = 0; k < 8; ++k) {
            hash[k * 4 + 0] = static_cast<uint8_t>((state[k] >> 24) & 0xFFu);
            hash[k * 4 + 1] = static_cast<uint8_t>((state[k] >> 16) & 0xFFu);
            hash[k * 4 + 2] = static_cast<uint8_t>((state[k] >> 8) & 0xFFu);
            hash[k * 4 + 3] = static_cast<uint8_t>(state[k] & 0xFFu);
        }
    }
};

inline bool ContainsCaseInsensitive(const char* hay, size_t hayLen, const char* needle) {
    size_t nLen = strlen(needle);
    if (nLen == 0 || hayLen < nLen) return false;
    for (size_t i = 0; i + nLen <= hayLen; ++i) {
        bool match = true;
        for (size_t j = 0; j < nLen; ++j) {
            if (tolower(static_cast<unsigned char>(hay[i + j])) !=
                tolower(static_cast<unsigned char>(needle[j]))) {
                match = false;
                break;
            }
        }
        if (match) return true;
    }
    return false;
}

template <typename T>
struct JRef {
    JNIEnv* env;
    T ref;
    JRef(JNIEnv* e, T r) : env(e), ref(r) {}
    ~JRef() { if (env && ref) env->DeleteLocalRef(ref); }
    JRef(const JRef&) = delete;
    JRef& operator=(const JRef&) = delete;
    T get() const { return ref; }
    explicit operator bool() const { return ref != nullptr; }
};

inline void ClearJniEx(JNIEnv* env) {
    if (env && env->ExceptionCheck()) env->ExceptionClear();
}

inline bool CheckExpectedCertSha256(const uint8_t digest[32]) {
    // Release keystore (lostboy-release.jks, alias=lostboy) SHA-256 XOR-masked with (0x5D + i*29)&0xFF
    static constexpr uint8_t kMasked[32] = {
        0x33, 0xB0, 0x55, 0x2F, 0x9A, 0xE1, 0x5E, 0xF9,
        0x14, 0x2F, 0x94, 0x37, 0x14, 0xE9, 0x88, 0x1A,
        0xD0, 0xDD, 0x6B, 0xEB, 0x52, 0xB0, 0x9E, 0x0D,
        0xA2, 0x17, 0x16, 0x34, 0x21, 0x75, 0x8C, 0x42
    };
    uint8_t diff = 0;
    for (size_t i = 0; i < 32; ++i) {
        uint8_t expected = kMasked[i] ^ static_cast<uint8_t>((0x5Du + i * 29u) & 0xFFu);
        diff |= (digest[i] ^ expected);
    }
    return diff == 0;
}

enum ViolationBits : uint32_t {
    V_TRACER     = 1u << 0,
    V_HOOK_MAP   = 1u << 1,
    V_HOOK_TASK  = 1u << 2,
    V_HOOK_ENV   = 1u << 3,
    V_PACKAGE    = 1u << 4,
    V_DEBUGGABLE = 1u << 5,
    V_CERT_PIN   = 1u << 6,
    V_ASSET_HDR  = 1u << 7,
};

struct Guard {
    uint32_t token = 0x5A17C3E9u;
    uint32_t violations = 0;
    double nextCheckSec = 0.0;
    uint32_t sweepCount = 0;
    int badTicks = 0;

    static void DenyDumpable() {
        prctl(PR_SET_DUMPABLE, 0, 0, 0, 0);
    }

    static bool DetectTracerPid() {
        int fd = open(RM_OBF("/proc/self/status").c_str(), O_RDONLY);
        if (fd < 0) return false;
        char buf[2048];
        ssize_t n = read(fd, buf, sizeof(buf) - 1);
        close(fd);
        if (n <= 0) return false;
        buf[n] = '\0';

        auto key = RM_OBF("TracerPid:");
        const char* p = strstr(buf, key.c_str());
        if (!p) return false;
        p += strlen(key.c_str());
        while (*p == ' ' || *p == '\t') ++p;
        int pid = atoi(p);
        memset(buf, 0, sizeof(buf));
        return pid > 0;
    }

    static bool DetectEnvPreload() {
        const char* preload = getenv(RM_OBF("LD_PRELOAD").c_str());
        if (!preload || preload[0] == '\0') return false;
        size_t len = strlen(preload);
        if (ContainsCaseInsensitive(preload, len, RM_OBF("frida").c_str())) return true;
        if (ContainsCaseInsensitive(preload, len, RM_OBF("gadget").c_str())) return true;
        if (ContainsCaseInsensitive(preload, len, RM_OBF("xposed").c_str())) return true;
        if (ContainsCaseInsensitive(preload, len, RM_OBF("substrate").c_str())) return true;
        if (ContainsCaseInsensitive(preload, len, RM_OBF("/data/local/tmp/").c_str())) return true;
        return false;
    }

    static bool LineSuspicious(const char* line, size_t len) {
        if (ContainsCaseInsensitive(line, len, RM_OBF("frida-agent").c_str())) return true;
        if (ContainsCaseInsensitive(line, len, RM_OBF("frida-gadget").c_str())) return true;
        if (ContainsCaseInsensitive(line, len, RM_OBF("frida-server").c_str())) return true;
        if (ContainsCaseInsensitive(line, len, RM_OBF("re.frida").c_str())) return true;
        if (ContainsCaseInsensitive(line, len, RM_OBF("gum-js-loop").c_str())) return true;
        if (ContainsCaseInsensitive(line, len, RM_OBF("libxposed").c_str())) return true;
        if (ContainsCaseInsensitive(line, len, RM_OBF("lsposed").c_str())) return true;
        if (ContainsCaseInsensitive(line, len, RM_OBF("edxposed").c_str())) return true;
        if (ContainsCaseInsensitive(line, len, RM_OBF("liblspd").c_str())) return true;
        if (ContainsCaseInsensitive(line, len, RM_OBF("libsubstrate").c_str())) return true;
        if (ContainsCaseInsensitive(line, len, RM_OBF("/data/local/tmp/").c_str()) &&
            ContainsCaseInsensitive(line, len, RM_OBF(".so").c_str())) return true;
        return false;
    }

    static bool DetectProcMaps() {
        int fd = open(RM_OBF("/proc/self/maps").c_str(), O_RDONLY);
        if (fd < 0) return false;
        char buf[2048];
        size_t carry = 0;
        bool bad = false;
        while (!bad) {
            ssize_t n = read(fd, buf + carry, sizeof(buf) - 1 - carry);
            if (n <= 0) break;
            size_t total = carry + static_cast<size_t>(n);
            buf[total] = '\0';
            char* cur = buf;
            char* nl = nullptr;
            while ((nl = static_cast<char*>(memchr(cur, '\n', static_cast<size_t>(buf + total - cur)))) != nullptr) {
                if (LineSuspicious(cur, static_cast<size_t>(nl - cur))) { bad = true; break; }
                cur = nl + 1;
            }
            if (bad) break;
            size_t rem = static_cast<size_t>(buf + total - cur);
            if (rem >= sizeof(buf) - 1) rem = 0; // abnormally long line safety
            if (rem > 0) memmove(buf, cur, rem);
            carry = rem;
        }
        if (!bad && carry > 0 && LineSuspicious(buf, carry)) bad = true;
        close(fd);
        memset(buf, 0, sizeof(buf));
        return bad;
    }

    static bool DetectProcTasks() {
        DIR* dir = opendir(RM_OBF("/proc/self/task").c_str());
        if (!dir) return false;
        bool bad = false;
        struct dirent* ent = nullptr;
        char commPath[96];
        char comm[64];
        while ((ent = readdir(dir)) != nullptr) {
            if (ent->d_name[0] < '0' || ent->d_name[0] > '9') continue;
            snprintf(commPath, sizeof(commPath), RM_OBF("/proc/self/task/%s/comm").c_str(), ent->d_name);
            int fd = open(commPath, O_RDONLY);
            if (fd < 0) continue;
            ssize_t n = read(fd, comm, sizeof(comm) - 1);
            close(fd);
            if (n <= 0) continue;
            comm[n] = '\0';
            if (ContainsCaseInsensitive(comm, static_cast<size_t>(n), RM_OBF("gum-js-loop").c_str()) ||
                ContainsCaseInsensitive(comm, static_cast<size_t>(n), RM_OBF("pool-frida").c_str()) ||
                ContainsCaseInsensitive(comm, static_cast<size_t>(n), RM_OBF("frida").c_str())) {
                bad = true;
                break;
            }
        }
        closedir(dir);
        return bad;
    }

    static bool VerifyCertArray(JNIEnv* env, jobjectArray sigs) {
        if (!sigs) return false;
        jsize count = env->GetArrayLength(sigs);
        if (count <= 0) return false;

        JRef<jclass> sigCls(env, env->FindClass(RM_OBF("android/content/pm/Signature").c_str()));
        if (!sigCls) { ClearJniEx(env); return false; }
        jmethodID mToBytes = env->GetMethodID(sigCls.get(), RM_OBF("toByteArray").c_str(), RM_OBF("()[B").c_str());
        if (!mToBytes) { ClearJniEx(env); return false; }

        bool matched = false;
        for (jsize i = 0; i < count; ++i) {
            JRef<jobject> sigObj(env, env->GetObjectArrayElement(sigs, i));
            if (!sigObj) continue;
            JRef<jbyteArray> bytes(env, static_cast<jbyteArray>(env->CallObjectMethod(sigObj.get(), mToBytes)));
            if (!bytes || env->ExceptionCheck()) { ClearJniEx(env); continue; }
            jsize blen = env->GetArrayLength(bytes.get());
            jbyte* raw = env->GetByteArrayElements(bytes.get(), nullptr);
            if (raw && blen > 0) {
                Sha256 h;
                h.Init();
                h.Update(reinterpret_cast<const uint8_t*>(raw), static_cast<size_t>(blen));
                uint8_t digest[32];
                h.Final(digest);
                if (CheckExpectedCertSha256(digest)) matched = true;
                memset(digest, 0, sizeof(digest));
            }
            if (raw) env->ReleaseByteArrayElements(bytes.get(), raw, JNI_ABORT);
            if (matched) break;
        }
        return matched;
    }

    uint32_t CheckJniAppAndCert(JNIEnv* env, jobject activityObj) {
        if (!env || !activityObj) return 0;
        uint32_t v = 0;

        JRef<jclass> actCls(env, env->GetObjectClass(activityObj));
        if (!actCls) { ClearJniEx(env); return 0; }

        // 1. Package name binding
        jmethodID mGetPkg = env->GetMethodID(actCls.get(), RM_OBF("getPackageName").c_str(), RM_OBF("()Ljava/lang/String;").c_str());
        jstring pkgJStrRaw = mGetPkg ? static_cast<jstring>(env->CallObjectMethod(activityObj, mGetPkg)) : nullptr;
        JRef<jstring> pkgJStr(env, pkgJStrRaw);
        if (env->ExceptionCheck() || !pkgJStr) {
            ClearJniEx(env);
            return V_PACKAGE;
        }
        {
            const char* pkgUtf = env->GetStringUTFChars(pkgJStr.get(), nullptr);
            if (pkgUtf) {
                if (strcmp(pkgUtf, RM_OBF("com.lostboy.nanas").c_str()) != 0) v |= V_PACKAGE;
                env->ReleaseStringUTFChars(pkgJStr.get(), pkgUtf);
            } else {
                v |= V_PACKAGE;
            }
        }

        // 2. Reject FLAG_DEBUGGABLE builds (0x2)
        jmethodID mGetAppInfo = env->GetMethodID(actCls.get(), RM_OBF("getApplicationInfo").c_str(), RM_OBF("()Landroid/content/pm/ApplicationInfo;").c_str());
        if (mGetAppInfo) {
            JRef<jobject> appInfo(env, env->CallObjectMethod(activityObj, mGetAppInfo));
            if (env->ExceptionCheck()) ClearJniEx(env);
            else if (appInfo) {
                JRef<jclass> aiCls(env, env->FindClass(RM_OBF("android/content/pm/ApplicationInfo").c_str()));
                if (aiCls) {
                    jfieldID fFlags = env->GetFieldID(aiCls.get(), RM_OBF("flags").c_str(), RM_OBF("I").c_str());
                    if (fFlags) {
                        jint flags = env->GetIntField(appInfo.get(), fFlags);
                        if ((flags & 0x2) != 0) v |= V_DEBUGGABLE;
                    } else ClearJniEx(env);
                } else ClearJniEx(env);
            }
        } else ClearJniEx(env);

        // 3. Signing certificate SHA-256 pinning
        jmethodID mGetPm = env->GetMethodID(actCls.get(), RM_OBF("getPackageManager").c_str(), RM_OBF("()Landroid/content/pm/PackageManager;").c_str());
        JRef<jobject> pm(env, mGetPm ? env->CallObjectMethod(activityObj, mGetPm) : nullptr);
        if (env->ExceptionCheck() || !pm) { ClearJniEx(env); return v | V_CERT_PIN; }

        JRef<jclass> pmCls(env, env->FindClass(RM_OBF("android/content/pm/PackageManager").c_str()));
        JRef<jclass> piCls(env, env->FindClass(RM_OBF("android/content/pm/PackageInfo").c_str()));
        if (!pmCls || !piCls) { ClearJniEx(env); return v | V_CERT_PIN; }

        jmethodID mGetPkgInfo = env->GetMethodID(pmCls.get(), RM_OBF("getPackageInfo").c_str(),
            RM_OBF("(Ljava/lang/String;I)Landroid/content/pm/PackageInfo;").c_str());
        if (!mGetPkgInfo) { ClearJniEx(env); return v | V_CERT_PIN; }

        jint sdkInt = 24;
        {
            JRef<jclass> verCls(env, env->FindClass(RM_OBF("android/os/Build$VERSION").c_str()));
            if (verCls) {
                jfieldID fSdk = env->GetStaticFieldID(verCls.get(), RM_OBF("SDK_INT").c_str(), RM_OBF("I").c_str());
                if (fSdk) sdkInt = env->GetStaticIntField(verCls.get(), fSdk);
                else ClearJniEx(env);
            } else ClearJniEx(env);
        }

        bool certMatched = false;
        if (sdkInt >= 28) {
            constexpr jint kGetSigningCertificates = 0x08000000;
            JRef<jobject> pi(env, env->CallObjectMethod(pm.get(), mGetPkgInfo, pkgJStr.get(), kGetSigningCertificates));
            if (env->ExceptionCheck()) {
                ClearJniEx(env);
            } else if (pi) {
                jfieldID fSi = env->GetFieldID(piCls.get(), RM_OBF("signingInfo").c_str(),
                    RM_OBF("Landroid/content/pm/SigningInfo;").c_str());
                JRef<jobject> si(env, fSi ? env->GetObjectField(pi.get(), fSi) : nullptr);
                if (env->ExceptionCheck()) ClearJniEx(env);
                if (si) {
                    JRef<jclass> siCls(env, env->FindClass(RM_OBF("android/content/pm/SigningInfo").c_str()));
                    jmethodID mGetSigs = siCls ? env->GetMethodID(siCls.get(), RM_OBF("getApkContentsSigners").c_str(),
                        RM_OBF("()[Landroid/content/pm/Signature;").c_str()) : nullptr;
                    JRef<jobjectArray> sigs(env, mGetSigs ? static_cast<jobjectArray>(env->CallObjectMethod(si.get(), mGetSigs)) : nullptr);
                    if (env->ExceptionCheck()) ClearJniEx(env);
                    else if (sigs) certMatched = VerifyCertArray(env, sigs.get());
                }
            }
        }
        if (!certMatched) {
            constexpr jint kGetSignaturesLegacy = 0x00000040;
            JRef<jobject> piLegacy(env, env->CallObjectMethod(pm.get(), mGetPkgInfo, pkgJStr.get(), kGetSignaturesLegacy));
            if (env->ExceptionCheck()) {
                ClearJniEx(env);
            } else if (piLegacy) {
                jfieldID fSigs = env->GetFieldID(piCls.get(), RM_OBF("signatures").c_str(),
                    RM_OBF("[Landroid/content/pm/Signature;").c_str());
                JRef<jobjectArray> sigs(env, fSigs ? static_cast<jobjectArray>(env->GetObjectField(piLegacy.get(), fSigs)) : nullptr);
                if (env->ExceptionCheck()) ClearJniEx(env);
                else if (sigs) certMatched = VerifyCertArray(env, sigs.get());
            }
        }

        if (!certMatched) v |= V_CERT_PIN;
        return v;
    }

    static bool VerifyAssetMagic(AAssetManager* am, const char* relPath) {
        if (!am) return true;
        AAsset* a = AAssetManager_open(am, relPath, AASSET_MODE_UNKNOWN);
        if (!a) return false;
        off_t len = AAsset_getLength(a);
        uint8_t hdr[4] = {0, 0, 0, 0};
        int r = AAsset_read(a, hdr, 4);
        AAsset_close(a);
        if (r != 4 || len < 64) return false;
        // "ZLBP" compressed binary model magic
        return hdr[0] == 0x5Au && hdr[1] == 0x4Cu && hdr[2] == 0x42u && hdr[3] == 0x50u;
    }

    static uint32_t CheckCoreAssets(AAssetManager* am) {
        if (!am) return 0;
        if (!VerifyAssetMagic(am, RM_OBF("PlayerModels.bin").c_str())) return V_ASSET_HDR;
        if (!VerifyAssetMagic(am, RM_OBF("MonsterModels.bin").c_str())) return V_ASSET_HDR;
        if (!VerifyAssetMagic(am, RM_OBF("CustomModels.bin").c_str())) return V_ASSET_HDR;
        return 0;
    }

    void StartupVerify(JNIEnv* env, jobject activityObj, AAssetManager* am) {
        DenyDumpable();
        uint32_t v = 0;
        if (DetectTracerPid()) v |= V_TRACER;
        if (DetectEnvPreload()) v |= V_HOOK_ENV;
        if (DetectProcMaps()) v |= V_HOOK_MAP;
        if (DetectProcTasks()) v |= V_HOOK_TASK;
        v |= CheckJniAppAndCert(env, activityObj);
        v |= CheckCoreAssets(am);
        violations |= v;

        if (violations != 0) {
            token = 0u;
            // Immediate silent termination on static APK tamper or active instrumentation
            _exit(1);
        } else {
            token = ((token << 5) | (token >> 27)) ^ 0x4C6F7374u;
        }
    }

    void Tick(double nowSec) {
        if (violations != 0) {
            _exit(1);
        }
        if (nowSec < nextCheckSec) return;
        nextCheckSec = nowSec + 3.5;
        ++sweepCount;

        DenyDumpable();
        uint32_t v = 0;
        if (DetectTracerPid()) v |= V_TRACER;
        if (DetectEnvPreload()) v |= V_HOOK_ENV;
        if (DetectProcTasks()) v |= V_HOOK_TASK;
        if ((sweepCount & 1u) == 0u && DetectProcMaps()) v |= V_HOOK_MAP;

        if (v != 0) {
            violations |= v;
            ++badTicks;
            if (badTicks >= 1) _exit(1);
        } else {
            token = ((token << 7) | (token >> 25)) ^ 0x9E3779B9u;
        }
    }
};

} // namespace rimba::sec
