Shader "Rimba/Foliage"
{
    Properties
    {
        _Color ("Tint", Color) = (1,1,1,1)
        _MainTex ("Texture", 2D) = "white" {}
        _Cutoff ("Alpha Cutoff", Range(0,1)) = 0.45
        _WindAmp ("Wind Amp", Float) = 0
        _WindTime ("Wind Time", Float) = 0
        _SwayHeight ("Sway Height", Float) = 6
        _FogColor ("Fog Color", Color) = (0.53,0.78,0.92,1)
        _FogNear ("Fog Near", Float) = 25
        _FogFar ("Fog Far", Float) = 90
    }
    SubShader
    {
        Tags { "RenderType"="TransparentCutout" "Queue"="AlphaTest" }
        Cull Off
        Pass
        {
            Tags { "LightMode"="ForwardBase" }
            CGPROGRAM
            #pragma vertex vert
            #pragma fragment frag
            #pragma target 3.0
            #pragma multi_compile_instancing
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
                UNITY_VERTEX_INPUT_INSTANCE_ID
            };

            struct v2f
            {
                float4 pos : SV_POSITION;
                float3 n : TEXCOORD0;
                float4 col : COLOR;
                float2 uv : TEXCOORD1;
                float3 wpos : TEXCOORD2;
                float shimmer : TEXCOORD3;
                UNITY_SHADOW_COORDS(4)
                UNITY_VERTEX_INPUT_INSTANCE_ID
            };

            fixed4 _Color, _FogColor;
            sampler2D _MainTex;
            float _Cutoff, _WindAmp, _WindTime, _SwayHeight, _FogNear, _FogFar;

            v2f vert(appdata v)
            {
                v2f o;
                UNITY_INITIALIZE_OUTPUT(v2f, o);
                UNITY_SETUP_INSTANCE_ID(v);
                UNITY_TRANSFER_INSTANCE_ID(v, o);
                float3 objPos = mul(unity_ObjectToWorld, float4(0, 0, 0, 1)).xyz;
                float3 lp = v.vertex.xyz;
                float sh = 0.0;
                if (_WindAmp > 0.001)
                {
                    float wph = objPos.x * 0.23 + objPos.z * 0.19;
                    float gu = 0.5 + 0.5 * sin(_WindTime * 0.31 + wph * 0.7) * sin(_WindTime * 0.17 + wph * 0.4 + 1.3);
                    float hf = clamp(lp.y / max(0.5, _SwayHeight), 0.0, 1.0);
                    hf *= hf;
                    float sw = sin(_WindTime * 1.05 + wph) * 0.6 + sin(_WindTime * 1.73 + wph * 1.9 + lp.y * 0.12) * 0.4;
                    lp.xz += float2(0.87, 0.49) * sw * _WindAmp * (0.35 + 0.9 * gu) * (0.06 + 0.22 * hf) * 0.9;
                    float fp = lp.x * 2.7 + lp.y * 3.1 + lp.z * 2.3 + wph * 3.0;
                    float3 fl = float3(sin(_WindTime * 5.3 + fp), sin(_WindTime * 4.1 + fp * 1.7) * 0.5, cos(_WindTime * 6.1 + fp * 0.9));
                    lp += fl * _WindAmp * (0.02 + 0.08 * gu) * (0.4 + 0.6 * hf);
                    sh = _WindAmp * (fl.x + fl.z) * 0.5 * (0.04 + 0.06 * gu);
                }
                float4 vertMod = float4(lp, 1.0);
                o.pos = UnityObjectToClipPos(vertMod);
                o.n = UnityObjectToWorldNormal(v.normal);
                o.col = v.color * _Color;
                o.uv = v.uv;
                o.wpos = mul(unity_ObjectToWorld, vertMod).xyz;
                o.shimmer = sh;
                UNITY_TRANSFER_SHADOW(o, v.uv);
                return o;
            }

            fixed4 frag(v2f i, fixed facing : VFACE) : SV_Target
            {
                UNITY_SETUP_INSTANCE_ID(i);
                fixed4 tex = tex2D(_MainTex, i.uv);
                clip(tex.a - _Cutoff);
                float3 n = normalize(i.n) * (facing < 0 ? -1.0 : 1.0);
                float3 l = normalize(_WorldSpaceLightPos0.xyz);
                float ndl = abs(dot(n, l)) * 0.65 + max(0.0, dot(n, l)) * 0.35;
                UNITY_LIGHT_ATTENUATION(atten, i, i.wpos);
                float3 light = UNITY_LIGHTMODEL_AMBIENT.rgb + ndl * _LightColor0.rgb * atten;
                float3 c = i.col.rgb * tex.rgb * (1.0 + i.shimmer) * light;
                float dist = distance(_WorldSpaceCameraPos, i.wpos);
                float fog = saturate((dist - _FogNear) / max(1.0, _FogFar - _FogNear));
                c = lerp(c, _FogColor.rgb, fog);
                return fixed4(c, 1.0);
            }
            ENDCG
        }
        Pass
        {
            Tags { "LightMode"="ShadowCaster" }
            Cull Off
            CGPROGRAM
            #pragma vertex vert
            #pragma fragment frag
            #pragma target 3.0
            #pragma multi_compile_instancing
            #pragma multi_compile_shadowcaster
            #include "UnityCG.cginc"

            struct appdata
            {
                float4 vertex : POSITION;
                float3 normal : NORMAL;
                float2 uv : TEXCOORD0;
                UNITY_VERTEX_INPUT_INSTANCE_ID
            };

            struct v2f
            {
                V2F_SHADOW_CASTER;
                float2 uv : TEXCOORD1;
            };

            sampler2D _MainTex;
            float _Cutoff;

            v2f vert(appdata v)
            {
                v2f o;
                UNITY_INITIALIZE_OUTPUT(v2f, o);
                UNITY_SETUP_INSTANCE_ID(v);
                o.uv = v.uv;
                TRANSFER_SHADOW_CASTER_NORMALOFFSET(o)
                return o;
            }

            fixed4 frag(v2f i) : SV_Target
            {
                fixed4 tex = tex2D(_MainTex, i.uv);
                clip(tex.a - _Cutoff);
                SHADOW_CASTER_FRAGMENT(i)
            }
            ENDCG
        }
    }
    FallBack "Transparent/Cutout/VertexLit"
}
