Shader "Rimba/SkyDome"
{
    Properties
    {
        _HorColor ("Horizon", Color) = (0.7,0.82,0.95,1)
        _MidColor ("Mid", Color) = (0.45,0.68,0.95,1)
        _ZenColor ("Zenith", Color) = (0.22,0.48,0.9,1)
        _SunDir ("Sun Dir", Vector) = (0,1,0,0)
        _MoonDir ("Moon Dir", Vector) = (0,-1,0,0)
        _SunsetFactor ("Sunset", Float) = 0
        _NightFactor ("Night", Float) = 0
        _GlowK ("Glow", Float) = 0.25
        _CloudCover ("Cloud Cover", Float) = 0
    }
    SubShader
    {
        Tags { "Queue"="Background" "RenderType"="Background" "PreviewType"="Skybox" }
        Cull Front
        ZWrite Off

        Pass
        {
            CGPROGRAM
            #pragma vertex vert
            #pragma fragment frag
            #include "UnityCG.cginc"

            struct appdata { float4 vertex : POSITION; };
            struct v2f { float4 pos : SV_POSITION; float3 dir : TEXCOORD0; };

            fixed4 _HorColor, _MidColor, _ZenColor;
            float4 _SunDir, _MoonDir;
            float _SunsetFactor, _NightFactor, _GlowK, _CloudCover;

            v2f vert(appdata v)
            {
                v2f o;
                o.dir = v.vertex.xyz;
                o.pos = UnityObjectToClipPos(v.vertex);
                return o;
            }

            fixed4 frag(v2f i) : SV_Target
            {
                float3 d = normalize(i.dir);
                float h = clamp(d.y, 0.0, 1.0);
                float3 c = lerp(_HorColor.rgb, _MidColor.rgb, smoothstep(0.0, 0.2, h));
                c = lerp(c, _ZenColor.rgb, smoothstep(0.15, 0.8, h));

                float3 sDir = normalize(_SunDir.xyz);
                float3 mDir = normalize(_MoonDir.xyz);
                float sd = max(dot(d, sDir), 0.0);
                float3 gc = lerp(float3(1.0, 0.88, 0.6), float3(1.0, 0.42, 0.22), _SunsetFactor);
                c += gc * (pow(sd, 5.0) * _GlowK * 0.55 * (1.0 - h * 0.5) + pow(sd, 48.0) * _GlowK * 0.7);
                float disc = smoothstep(0.9978, 0.9984, sd) * (1.0 - _CloudCover);
                c = lerp(c, lerp(float3(1.0, 0.97, 0.85), float3(1.0, 0.5, 0.2), _SunsetFactor) * 1.4, disc);

                float md = max(dot(d, mDir), 0.0);
                c += float3(0.45, 0.55, 0.9) * pow(md, 40.0) * _NightFactor * 0.35;
                c = lerp(c, float3(0.93, 0.95, 1.0), smoothstep(0.9988, 0.9992, md) * _NightFactor * (1.0 - _CloudCover));

                float2 hd = normalize(float2(d.x + 0.0001, d.z));
                float2 hs = normalize(float2(-sDir.x + 0.0001, -sDir.z));
                float bd = max(dot(hd, hs), 0.0);
                c = lerp(c, float3(0.7, 0.35, 0.6), pow(bd, 3.0) * _SunsetFactor * 0.35 * (1.0 - smoothstep(0.0, 0.35, h)));
                return fixed4(c, 1.0);
            }
            ENDCG
        }
    }
    FallBack Off
}
