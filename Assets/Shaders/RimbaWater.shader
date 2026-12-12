Shader "Rimba/Water"
{
    Properties
    {
        _DepthTex ("Depth Map", 2D) = "black" {}
        _NormalTex ("Water Normal", 2D) = "bump" {}
        _DepthRegion ("Depth Region", Vector) = (0,0,260,0)
        _TimeVal ("Time", Float) = 0
        _DayLevel ("Day Level", Float) = 1
        _Quality ("Quality", Float) = 1
        _HorColor ("Horizon Color", Color) = (0.7,0.82,0.95,1)
        _ZenColor ("Zenith Color", Color) = (0.22,0.48,0.9,1)
        _FogColor ("Fog Color", Color) = (0.7,0.82,0.95,1)
        _FogNear ("Fog Near", Float) = 25
        _FogFar ("Fog Far", Float) = 90
        _SunDir ("Sun Dir", Vector) = (0.3,0.8,0.3,0)
        _SunCol ("Sun Color", Color) = (1,0.93,0.82,1)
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
            #pragma target 3.0
            #include "UnityCG.cginc"

            struct appdata { float4 vertex : POSITION; };
            struct v2f
            {
                float4 pos : SV_POSITION;
                float3 wpos : TEXCOORD0;
                float3 waveGrad : TEXCOORD1;
            };

            sampler2D _DepthTex, _NormalTex;
            float4 _DepthRegion;
            float _TimeVal, _DayLevel, _Quality, _FogNear, _FogFar;
            fixed4 _HorColor, _ZenColor, _FogColor, _SunCol;
            float4 _SunDir;
            float4 _BoatPos[4];
            float4 _BoatPose[4];

            float wvA(float2 p)
            {
                float2 uv = (p - _DepthRegion.xy) / max(1.0, _DepthRegion.z) + 0.5;
                return tex2Dlod(_DepthTex, float4(uv, 0, 0)).r;
            }

            void ws(float2 p, float2 d, float k, float w, float a, inout float3 r, inout float2 o)
            {
                float t = k * dot(d, p) - w * _TimeVal;
                float c = cos(t);
                r.x += a * sin(t);
                r.yz += a * k * c * d;
                o += 0.55 * a * c * d;
            }

            void wvS(float2 p, inout float3 r, inout float2 o)
            {
                ws(p, float2(0.8, 0.6), 0.2856, 1.673, 0.5, r, o);
                ws(p, float2(-0.4, 0.92), 0.449, 2.098, 0.3, r, o);
                ws(p, float2(0.98, -0.2), 0.698, 2.616, 0.17, r, o);
                ws(p, float2(-0.7, -0.71), 0.898, 2.966, 0.08, r, o);
            }

            float bBm(float lz)
            {
                float u = (lz + 3.4) / 8.0;
                if (u < 0.0 || u > 1.0) return 0.0;
                float t = (u - 0.55) / 0.45;
                return u < 0.55 ? 1.3 * (0.82 + 0.18 * min(1.0, u / 0.12)) : 1.3 * pow(max(0.0, 1.0 - t * t), 0.55);
            }

            float bK(float u)
            {
                return (u < 0.15 ? 0.28 * (1.0 - u / 0.15) : 0.0) + (u > 0.5 ? 0.85 * pow(max((u - 0.5) / 0.5, 0.0), 2.2) : 0.0);
            }

            float bH(float u)
            {
                return 1.12 + (u > 0.55 ? 0.55 * pow(max((u - 0.55) / 0.45, 0.0), 2.0) : 0.0) + (u < 0.1 ? 0.04 : 0.0);
            }

            bool inHull(float3 pw)
            {
                for (int i = 0; i < 4; i++)
                {
                    float4 b = _BoatPos[i];
                    if (b.w < 0.5) continue;
                    float2 d = pw.xz - b.xy;
                    float s = sin(b.z), c = cos(b.z);
                    float lz = d.x * s + d.y * c, lx = d.x * c - d.y * s;
                    float u = (lz + 3.4) / 8.0;
                    if (u < 0.0 || u > 1.0) continue;
                    float4 q = _BoatPose[i];
                    float ly = pw.y - q.x + lz * sin(q.y) - lx * sin(q.z);
                    float k = bK(u), h = bH(u);
                    if (ly < k) continue;
                    float t = clamp((ly - k) / max(0.01, h - k), 0.0, 1.0);
                    if (abs(lx) < bBm(lz) * (0.2 + 0.8 * pow(t, 0.7)) * 0.97) return true;
                }
                return false;
            }

            v2f vert(appdata v)
            {
                v2f o;
                float4 w = mul(unity_ObjectToWorld, v.vertex);
                float A = wvA(w.xz);
                float3 r = float3(0, 0, 0);
                float2 off = float2(0, 0);
                wvS(w.xz, r, off);
                w.xz += off * A;
                w.y += r.x * A;
                o.wpos = w.xyz;
                o.waveGrad = float3(r.yz * A, r.x * A);
                o.pos = mul(UNITY_MATRIX_VP, w);
                return o;
            }

            fixed4 frag(v2f i) : SV_Target
            {
                if (inHull(i.wpos)) discard;

                float dist = distance(_WorldSpaceCameraPos, i.wpos);
                float fog = smoothstep(_FogNear, _FogFar, dist);

                if (_Quality < 0.5)
                {
                    float3 simpleN = normalize(float3(-i.waveGrad.x, 1.0, -i.waveGrad.y));
                    float ndl = max(0.2, dot(simpleN, normalize(_SunDir.xyz)));
                    float3 c0 = float3(0.14, 0.44, 0.76) * (0.25 + 0.75 * _DayLevel) * (0.65 + 0.35 * ndl);
                    c0 = lerp(c0, _FogColor.rgb, fog);
                    return fixed4(c0, lerp(0.8, 1.0, fog));
                }

                float2 p = i.wpos.xz;
                float3 a = tex2D(_NormalTex, p * 0.045 + float2(_TimeVal * 0.018, _TimeVal * 0.011)).xyz * 2.0 - 1.0;
                float3 b = tex2D(_NormalTex, p * 0.11 - float2(_TimeVal * 0.021, -_TimeVal * 0.016)).xyz * 2.0 - 1.0;
                float3 c = tex2D(_NormalTex, p * 0.31 + float2(_TimeVal * 0.03, -_TimeVal * 0.04)).xyz * 2.0 - 1.0;
                float3 n = normalize(float3((a.x + b.x * 0.7 + c.x * 0.45) * 0.55 - i.waveGrad.x, 1.0, (a.y + b.y * 0.7 + c.y * 0.45) * 0.55 - i.waveGrad.y));

                float3 V = normalize(_WorldSpaceCameraPos - i.wpos);
                float ndv = clamp(dot(n, V), 0.0, 1.0);
                float F = 0.02 + 0.98 * pow(1.0 - ndv, 5.0);
                float3 R = reflect(-V, n);
                float3 sky = lerp(_HorColor.rgb, _ZenColor.rgb, pow(max(R.y, 0.0), 0.6));
                float sd = max(dot(R, normalize(_SunDir.xyz)), 0.0);
                float sp = pow(sd, 220.0) * 2.6 + pow(sd, 24.0) * 0.25;

                float3 deep = float3(0.02, 0.2, 0.34) * (0.25 + 0.75 * _DayLevel);
                float3 shal = float3(0.1, 0.5, 0.58) * (0.2 + 0.8 * _DayLevel);
                float3 body = lerp(shal, deep, clamp((1.0 - ndv) * 0.9 + 0.1, 0.0, 1.0));
                float3 col = lerp(body, sky, F) + _SunCol.rgb * sp;
                float al = clamp(lerp(0.52, 0.96, F) + sp * 0.2, 0.0, 1.0);

                float fm = smoothstep(0.55, 0.85, i.waveGrad.z) * smoothstep(0.1, 0.7, b.x + c.x * 0.5);
                col = lerp(col, float3(0.9, 0.96, 1.0) * (0.25 + 0.75 * _DayLevel), fm * 0.45);
                al = max(al, fm * 0.7);
                col = lerp(col, _FogColor.rgb, fog);
                al = lerp(al, 1.0, fog);
                return fixed4(col, al);
            }
            ENDCG
        }
    }
    FallBack "Transparent/Diffuse"
}
