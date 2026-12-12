Shader "Rimba/Terrain"
{
    Properties
    {
        _Color ("Tint", Color) = (1,1,1,1)
        _GrassTex ("Grass", 2D) = "white" {}
        _RockTex ("Rock", 2D) = "white" {}
        _SandTex ("Sand", 2D) = "white" {}
        _SnowTex ("Snow", 2D) = "white" {}
        _MacroTex ("Macro", 2D) = "white" {}
        _WaterTex ("Caustic", 2D) = "white" {}
        _UseTextures ("Use Textures", Float) = 1
        _TimeVal ("Time", Float) = 0
        _DayLevel ("Day Level", Float) = 1
        _FogColor ("Fog Color", Color) = (0.53,0.78,0.92,1)
        _FogNear ("Fog Near", Float) = 25
        _FogFar ("Fog Far", Float) = 90
    }
    SubShader
    {
        Tags { "RenderType"="Opaque" "Queue"="Geometry" }
        Pass
        {
            Tags { "LightMode"="ForwardBase" }
            CGPROGRAM
            #pragma vertex vert
            #pragma fragment frag
            #pragma target 3.0
            #pragma multi_compile_fwdbase
            #include "UnityCG.cginc"
            #include "Lighting.cginc"
            #include "AutoLight.cginc"

            struct appdata
            {
                float4 vertex : POSITION;
                float3 normal : NORMAL;
                float4 color : COLOR;
                float2 uv : TEXCOORD0;
                float2 uv1 : TEXCOORD1;
                float2 uv2 : TEXCOORD2;
            };

            struct v2f
            {
                float4 pos : SV_POSITION;
                float3 worldNormal : TEXCOORD0;
                float4 col : COLOR;
                float4 splat : TEXCOORD1;
                float3 worldPos : TEXCOORD2;
                UNITY_SHADOW_COORDS(3)
            };

            fixed4 _Color;
            sampler2D _GrassTex, _RockTex, _SandTex, _SnowTex, _MacroTex, _WaterTex;
            float _UseTextures, _TimeVal, _DayLevel;
            fixed4 _FogColor;
            float _FogNear, _FogFar;

            v2f vert(appdata v)
            {
                v2f o;
                UNITY_INITIALIZE_OUTPUT(v2f, o);
                o.pos = UnityObjectToClipPos(v.vertex);
                o.worldNormal = UnityObjectToWorldNormal(v.normal);
                o.worldPos = mul(unity_ObjectToWorld, v.vertex).xyz;
                o.col = v.color * _Color;
                o.splat = float4(v.uv1.x, v.uv1.y, v.uv2.x, v.uv2.y);
                UNITY_TRANSFER_SHADOW(o, v.uv);
                return o;
            }

            fixed4 frag(v2f i) : SV_Target
            {
                float3 albedo = i.col.rgb;
                float2 wp = i.worldPos.xz;
                float wy = i.worldPos.y;

                if (_UseTextures > 0.5)
                {
                    float4 sw = i.splat;
                    float sws = sw.x + sw.y + sw.z + sw.w + 0.0001;
                    float3 gCol = tex2D(_GrassTex, wp * 0.28).rgb;
                    float3 rCol = tex2D(_RockTex, wp * 0.16).rgb;
                    float3 sCol = tex2D(_SandTex, wp * 0.34).rgb;
                    float3 nCol = tex2D(_SnowTex, wp * 0.22).rgb;
                    float3 tcol = (gCol * sw.x + rCol * sw.y + sCol * sw.z + nCol * sw.w) / sws;
                    float mcr = (tex2D(_MacroTex, wp * 0.031).r + tex2D(_MacroTex, wp * 0.097 + float2(0.4, 0.4)).r) * 0.5;
                    albedo *= tcol * (0.6 + 0.8 * mcr);

                    float inW = 1.0 - smoothstep(-0.42, -0.28, wy);
                    float ud = clamp((-0.35 - wy) / 2.6, 0.0, 1.0);
                    float ca = tex2D(_WaterTex, wp * 0.16 + float2(_TimeVal * 0.02, _TimeVal * 0.015)).r
                             * tex2D(_WaterTex, wp * 0.13 - float2(_TimeVal * 0.017, _TimeVal * 0.02)).r;
                    float wet = (1.0 - smoothstep(0.05, 0.6, wy)) * (1.0 - inW);
                    albedo *= 1.0 - 0.3 * wet;

                    float3 uw = albedo * float3(0.55, 0.8, 0.9) + float3(0.0, 0.05, 0.09);
                    uw += float3(0.5, 0.75, 0.85) * ca * 2.4 * (1.0 - ud) * _DayLevel;
                    uw = lerp(uw, float3(0.02, 0.12, 0.22) * (0.3 + 0.7 * _DayLevel), pow(ud, 0.8) * 0.85);
                    albedo = lerp(albedo, uw, inW);

                    float fb = smoothstep(-0.8, -0.4, wy) * (1.0 - smoothstep(-0.33, -0.12, wy));
                    float fn = tex2D(_WaterTex, wp * 0.5 + float2(_TimeVal * 0.05, 0.0)).r + 0.25 * sin(_TimeVal * 1.3 + wp.x * 0.8 + wp.y * 0.6);
                    albedo = lerp(albedo, float3(1, 1, 1) * (0.4 + 0.55 * _DayLevel), fb * smoothstep(0.15, 0.5, fn) * 0.75);
                }

                float3 n = normalize(i.worldNormal);
                float3 l = normalize(_WorldSpaceLightPos0.xyz);
                float ndl = max(0.0, dot(n, l));
                UNITY_LIGHT_ATTENUATION(atten, i, i.worldPos);
                float3 light = UNITY_LIGHTMODEL_AMBIENT.rgb + ndl * _LightColor0.rgb * atten;
                float3 finalCol = albedo * light;

                float dist = distance(_WorldSpaceCameraPos, i.worldPos);
                float fog = saturate((dist - _FogNear) / max(1.0, _FogFar - _FogNear));
                finalCol = lerp(finalCol, _FogColor.rgb, fog);
                return fixed4(finalCol, 1.0);
            }
            ENDCG
        }
    }
    FallBack "Diffuse"
}
