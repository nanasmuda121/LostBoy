Shader "Rimba/Flame"
{
    Properties
    {
        _Seed ("Seed", Float) = 1.0
        _Width ("Width", Float) = 0.5
        _Height ("Height", Float) = 0.9
        _Intensity ("Intensity", Float) = 1.0
        _TimeVal ("Time", Float) = 0
    }
    SubShader
    {
        Tags { "Queue"="Transparent" "RenderType"="Transparent" "IgnoreProjector"="True" }
        Blend SrcAlpha One
        ZWrite Off
        Cull Off

        Pass
        {
            CGPROGRAM
            #pragma vertex vert
            #pragma fragment frag
            #include "UnityCG.cginc"

            struct appdata { float4 vertex : POSITION; float2 uv : TEXCOORD0; };
            struct v2f { float4 pos : SV_POSITION; float2 uv : TEXCOORD0; };

            float _Seed, _Width, _Height, _Intensity, _TimeVal;

            v2f vert(appdata v)
            {
                v2f o;
                o.uv = v.uv;
                float s = v.vertex.y;
                float3 origin = mul(unity_ObjectToWorld, float4(0, 0, 0, 1)).xyz;
                float3 camRight = UNITY_MATRIX_V[0].xyz;
                float sw = sin(_TimeVal * 2.7 + _Seed + s * 3.1) * 0.16 + sin(_TimeVal * 5.1 + _Seed * 1.7 + s * 5.3) * 0.09;
                float taper = 1.0 - s * 0.55;
                float3 wp = origin + camRight * ((v.vertex.x * taper + sw * s * s) * _Width) + float3(0, s * _Height * (1.0 + 0.06 * sin(_TimeVal * 9.0 + _Seed)), 0);
                o.pos = mul(UNITY_MATRIX_VP, float4(wp, 1.0));
                return o;
            }

            float fh(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
            float fn(float2 p)
            {
                float2 i = floor(p), f = frac(p);
                f = f * f * (3.0 - 2.0 * f);
                return lerp(lerp(fh(i), fh(i + float2(1, 0)), f.x), lerp(fh(i + float2(0, 1)), fh(i + float2(1, 1)), f.x), f.y);
            }
            float ffb(float2 p)
            {
                float v = 0.0, a = 0.5;
                for (int i = 0; i < 4; i++) { v += a * fn(p); p = p * 2.03 + float2(1.7, 9.2); a *= 0.5; }
                return v;
            }

            fixed4 frag(v2f i) : SV_Target
            {
                float x = (i.uv.x - 0.5) * 2.0;
                float y = i.uv.y;
                float t = _TimeVal * 1.6 + _Seed;
                float n1 = ffb(float2(x * 1.4 + _Seed, y * 2.2 - t * 1.4));
                float n2 = ffb(float2(x * 2.8 - _Seed, y * 3.4 - t * 2.3));
                float warp = (n1 - 0.5) * 0.9 * y;
                float w = (1.0 - pow(y, 1.15)) * (0.62 + 0.5 * n2);
                float d = abs(x - warp) / max(w, 0.02);
                float body = smoothstep(1.0, 0.15, d);
                float tip = 1.0 - smoothstep(0.35 + 0.25 * n1, 1.0, y + (n2 - 0.5) * 0.45);
                float baseF = smoothstep(0.0, 0.1, y);
                float I = body * tip * baseF * (0.55 + 0.9 * n1);
                float3 c = lerp(float3(0.75, 0.08, 0.0), float3(1.0, 0.42, 0.05), smoothstep(0.0, 0.35, I));
                c = lerp(c, float3(1.0, 0.78, 0.25), smoothstep(0.3, 0.75, I));
                c = lerp(c, float3(1.0, 0.97, 0.75), smoothstep(0.75, 1.15, I) * (1.0 - y));
                return fixed4(c * _Intensity, clamp(I * 1.35, 0.0, 1.0));
            }
            ENDCG
        }
    }
    FallBack Off
}
