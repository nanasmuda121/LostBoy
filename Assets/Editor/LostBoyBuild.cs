using System;
using System.IO;
using UnityEditor;
using UnityEditor.Android;
using UnityEditor.Build;
using UnityEditor.Build.Reporting;
using UnityEngine;

namespace RimbaSunyi.Editor
{
    [InitializeOnLoad]
    public sealed class LostBoyBuild : IPreprocessBuildWithReport
    {
        private const string IconAssetPath = "Assets/Icons/lostboy.png";
        private const string AnimJsonPath = "Assets/Editor/QuaterniusUAL.json";
        private const string AnimOutDir = "Assets/Resources/Animations";

        public int callbackOrder { get { return 0; } }

        static LostBoyBuild()
        {
            if (Application.isPlaying) return;
            if (SessionState.GetBool("LostBoy_Initialized", false)) return;
            SessionState.SetBool("LostBoy_Initialized", true);
            EditorApplication.delayCall += () =>
            {
                if (!Application.isPlaying) PrepareProject();
            };
        }

        public void OnPreprocessBuild(BuildReport report)
        {
            PrepareProject();
        }

        [MenuItem("LostBoy/Prepare Project & Icons")]
        public static void PrepareProject()
        {
            ApplyAndroidSettingsAndIcons();
            EnsureQuaterniusAnimations();
        }

        public static void ApplyAndroidSettingsAndIcons()
        {
            PlayerSettings.companyName = "LostBoy";
            PlayerSettings.productName = "LostBoy";
            PlayerSettings.bundleVersion = "1.4.0";

            PlayerSettings.SetApplicationIdentifier(NamedBuildTarget.Android, "com.lostboy.nanas");
            PlayerSettings.SetApplicationIdentifier(NamedBuildTarget.Standalone, "com.lostboy.nanas");

            PlayerSettings.defaultInterfaceOrientation = UIOrientation.AutoRotation;
            PlayerSettings.allowedAutorotateToPortrait = false;
            PlayerSettings.allowedAutorotateToPortraitUpsideDown = false;
            PlayerSettings.allowedAutorotateToLandscapeLeft = true;
            PlayerSettings.allowedAutorotateToLandscapeRight = true;

            PlayerSettings.SetScriptingBackend(NamedBuildTarget.Android, ScriptingImplementation.IL2CPP);
            PlayerSettings.Android.targetArchitectures = AndroidArchitecture.ARMv7 | AndroidArchitecture.ARM64;
            PlayerSettings.Android.minSdkVersion = AndroidSdkVersions.AndroidApiLevel22;
            PlayerSettings.Android.targetSdkVersion = (AndroidSdkVersions)33;

            if (File.Exists(IconAssetPath))
            {
                TextureImporter ti = AssetImporter.GetAtPath(IconAssetPath) as TextureImporter;
                if (ti != null && (ti.mipmapEnabled || ti.npotScale != TextureImporterNPOTScale.None || !ti.isReadable || ti.maxTextureSize > 512))
                {
                    ti.textureType = TextureImporterType.Default;
                    ti.npotScale = TextureImporterNPOTScale.None;
                    ti.mipmapEnabled = false;
                    ti.isReadable = true;
                    ti.maxTextureSize = 512;
                    ti.SaveAndReimport();
                }

                Texture2D iconTex = AssetDatabase.LoadAssetAtPath<Texture2D>(IconAssetPath);
                if (iconTex != null)
                {
                    SetKind(AndroidPlatformIconKind.Legacy, iconTex);
                    SetKind(AndroidPlatformIconKind.Round, iconTex);
                    SetKind(AndroidPlatformIconKind.Adaptive, iconTex);
                }
            }
            AssetDatabase.SaveAssets();
        }

        private static void SetKind(PlatformIconKind kind, Texture2D tex)
        {
            PlatformIcon[] icons = PlayerSettings.GetPlatformIcons(NamedBuildTarget.Android, kind);
            if (icons == null || icons.Length == 0) return;
            for (int i = 0; i < icons.Length; i++)
            {
                if (icons[i].maxLayerCount >= 2) icons[i].SetTextures(tex, tex);
                else icons[i].SetTextures(tex);
            }
            PlayerSettings.SetPlatformIcons(NamedBuildTarget.Android, kind, icons);
        }

        public static void EnsureQuaterniusAnimations()
        {
            if (!File.Exists(AnimJsonPath)) return;
            QuatBank bank = JsonUtility.FromJson<QuatBank>(File.ReadAllText(AnimJsonPath));
            if (bank == null || bank.clips == null || bank.clips.Length == 0) return;

            if (!Directory.Exists(AnimOutDir)) Directory.CreateDirectory(AnimOutDir);
            bool dirty = false;

            foreach (QuatClip c in bank.clips)
            {
                string path = AnimOutDir + "/" + c.name + ".anim";
                AnimationClip existing = AssetDatabase.LoadAssetAtPath<AnimationClip>(path);
                if (existing != null && existing.legacy && existing.length > 0.01f) continue;

                AnimationClip clip = new AnimationClip();
                clip.name = c.name;
                clip.legacy = true;
                clip.frameRate = 24f;
                clip.wrapMode = c.loop ? WrapMode.Loop : (c.clamp ? WrapMode.ClampForever : WrapMode.Once);

                if (c.times != null && c.times.Length > 0)
                {
                    AddPosCurves(clip, "Hips", c.times, c.hx, c.hy, c.hz);
                    if (c.tracks != null)
                    {
                        foreach (QuatTrack tr in c.tracks)
                            AddRotCurves(clip, tr.path, c.times, tr.qx, tr.qy, tr.qz, tr.qw);
                    }
                    clip.EnsureQuaternionContinuity();
                }

                if (existing != null) AssetDatabase.DeleteAsset(path);
                AssetDatabase.CreateAsset(clip, path);
                dirty = true;
            }

            if (dirty)
            {
                AssetDatabase.SaveAssets();
                AssetDatabase.Refresh();
            }
        }

        private static void AddPosCurves(AnimationClip clip, string path, float[] times, float[] xs, float[] ys, float[] zs)
        {
            if (xs == null || ys == null || zs == null) return;
            int n = Math.Min(times.Length, Math.Min(xs.Length, Math.Min(ys.Length, zs.Length)));
            Keyframe[] kx = new Keyframe[n], ky = new Keyframe[n], kz = new Keyframe[n];
            for (int i = 0; i < n; i++)
            {
                kx[i] = new Keyframe(times[i], xs[i]);
                ky[i] = new Keyframe(times[i], ys[i]);
                kz[i] = new Keyframe(times[i], zs[i]);
            }
            clip.SetCurve(path, typeof(Transform), "localPosition.x", new AnimationCurve(kx));
            clip.SetCurve(path, typeof(Transform), "localPosition.y", new AnimationCurve(ky));
            clip.SetCurve(path, typeof(Transform), "localPosition.z", new AnimationCurve(kz));
        }

        private static void AddRotCurves(AnimationClip clip, string path, float[] times, float[] qx, float[] qy, float[] qz, float[] qw)
        {
            if (qx == null || qy == null || qz == null || qw == null) return;
            int n = Math.Min(times.Length, Math.Min(qx.Length, Math.Min(qy.Length, Math.Min(qz.Length, qw.Length))));
            Keyframe[] kx = new Keyframe[n], ky = new Keyframe[n], kz = new Keyframe[n], kw = new Keyframe[n];
            for (int i = 0; i < n; i++)
            {
                kx[i] = new Keyframe(times[i], qx[i]);
                ky[i] = new Keyframe(times[i], qy[i]);
                kz[i] = new Keyframe(times[i], qz[i]);
                kw[i] = new Keyframe(times[i], qw[i]);
            }
            clip.SetCurve(path, typeof(Transform), "localRotation.x", new AnimationCurve(kx));
            clip.SetCurve(path, typeof(Transform), "localRotation.y", new AnimationCurve(ky));
            clip.SetCurve(path, typeof(Transform), "localRotation.z", new AnimationCurve(kz));
            clip.SetCurve(path, typeof(Transform), "localRotation.w", new AnimationCurve(kw));
        }

        [Serializable] private sealed class QuatBank { public QuatClip[] clips; }
        [Serializable] private sealed class QuatClip { public string name; public float duration; public bool loop, clamp; public float[] times, hx, hy, hz; public QuatTrack[] tracks; }
        [Serializable] private sealed class QuatTrack { public string path; public float[] qx, qy, qz, qw; }
    }
}
