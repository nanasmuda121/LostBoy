Shader "Rimba/Ghost"
{
    Properties
    {
        _Color ("Color", Color) = (0.3,1,0.4,0.5)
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

            struct appdata { float4 vertex : POSITION; float3 normal : NORMAL; };
            struct v2f { float4 pos : SV_POSITION; float3 n : TEXCOORD0; };

            fixed4 _Color;

            v2f vert(appdata v)
            {
                v2f o;
                o.pos = UnityObjectToClipPos(v.vertex);
                o.n = UnityObjectToWorldNormal(v.normal);
                return o;
            }

            fixed4 frag(v2f i) : SV_Target
            {
                float ndl = 0.65 + 0.35 * max(0.0, dot(normalize(i.n), normalize(float3(0.4, 0.8, 0.3))));
                return fixed4(_Color.rgb * ndl, _Color.a);
            }
            ENDCG
        }
    }
    FallBack "Transparent/Diffuse"
}
