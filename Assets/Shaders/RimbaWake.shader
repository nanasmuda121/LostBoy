Shader "Rimba/Wake"
{
    Properties
    {
        _TimeVal ("Time", Float) = 0
        _DayLevel ("Day Level", Float) = 1
    }
    SubShader
    {
        Tags { "Queue"="Transparent" "RenderType"="Transparent" "IgnoreProjector"="True" }
        Blend SrcAlpha OneMinusSrcAlpha
        ZWrite Off
        Cull Off

        Pass
        {
            CGPROGRAM
            #pragma vertex vert
            #pragma fragment frag
            #include "UnityCG.cginc"

            struct appdata { float4 vertex : POSITION; float2 uv : TEXCOORD0; float4 color : COLOR; };
            struct v2f { float4 pos : SV_POSITION; float4 aux : COLOR; float2 wp : TEXCOORD0; };

            float _TimeVal, _DayLevel;

            v2f vert(appdata v)
            {
                v2f o;
                float4 w = mul(unity_ObjectToWorld, v.vertex);
                o.wp = w.xz;
                o.aux = v.color;
                o.pos = mul(UNITY_MATRIX_VP, w);
                return o;
            }

            float h(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
            float n(float2 p)
            {
                float2 i = floor(p), f = frac(p);
                f = f * f * (3.0 - 2.0 * f);
                return lerp(lerp(h(i), h(i + float2(1, 0)), f.x), lerp(h(i + float2(0, 1)), h(i + float2(1, 1)), f.x), f.y);
            }
            float fbm(float2 p) { return n(p) * 0.5 + n(p * 2.1 + 7.3) * 0.3 + n(p * 4.3 + 1.7) * 0.2; }

            fixed4 frag(v2f i) : SV_Target
            {
                float across = abs(i.aux.r * 2.0 - 1.0);
                float f = i.aux.g;
                float k = i.aux.b;
                float ty = i.aux.a;
                float life = pow(max(0.0, 1.0 - f), 1.35) * k;
                float edge = smoothstep(1.0, 0.45, across);
                float nz = fbm(i.wp * 1.7 + float2(_TimeVal * 0.15, -_TimeVal * 0.1));
                float nz2 = fbm(i.wp * 5.0 - float2(_TimeVal * 0.3, 0.0));
                float thr = lerp(0.28, 0.72, f);
                float foam = smoothstep(thr, thr + 0.16, nz * 0.8 + nz2 * 0.25 + (1.0 - across) * (ty > 0.5 ? 0.18 : 0.3));
                float core = ty > 0.5 ? (0.25 + 0.75 * smoothstep(1.0, 0.0, across)) : 1.0;
                float under = ty < 0.5 ? edge * life * 0.22 * (1.0 - f) : 0.0;
                float a = foam * edge * life * core * 0.95 + under;
                float3 col = lerp(float3(0.45, 0.72, 0.82), float3(1.0, 1.0, 1.0), foam) * (0.4 + 0.6 * _DayLevel);
                return fixed4(col, clamp(a, 0.0, 1.0));
            }
            ENDCG
        }
    }
    FallBack Off
}
