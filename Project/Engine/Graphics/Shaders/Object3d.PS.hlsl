#include "Object3d.hlsli"

struct Material
{
    float32_t4 color;
    int32_t enableLighting;
    float32_t4x4 uvTransform;
    float32_t shininess;
};

struct DirectionalLight
{
    float32_t4 color;
    float32_t3 direction;
    float intensity;
};

struct Camera
{
    float32_t3 worldPosition;
};

struct PixelShaderOutput
{
    float32_t4 color : SV_TARGET0;
};

ConstantBuffer<Material> gMaterial : register(b0);
ConstantBuffer<DirectionalLight> gDirectionalLight : register(b2);
ConstantBuffer<Camera> gCamera : register(b3);

Texture2D<float32_t4> gTexture : register(t0);
SamplerState gSampler : register(s0);

PixelShaderOutput main(VertexShaderOutput input)
{
    PixelShaderOutput output;

    float4 transformedUV = mul(float32_t4(input.texcoord, 0.0f, 1.0f), gMaterial.uvTransform);
    float32_t4 textureColor = gTexture.Sample(gSampler, transformedUV.xy);

    if (gMaterial.enableLighting != 0)
    {
        float32_t3 normal = normalize(input.normal);

        // 拡散反射 (Half Lambert)
        float NdotL = dot(normal, -gDirectionalLight.direction);
        float cos = pow(NdotL * 0.5f + 0.5f, 2.0f);
        float32_t3 diffuse = gMaterial.color.rgb * textureColor.rgb * gDirectionalLight.color.rgb * cos * gDirectionalLight.intensity;

        // --- 鏡面反射 (Blinn-Phong 反射) 修正目印 ---
        float32_t3 toEye = normalize(gCamera.worldPosition - input.worldPosition);
        // ハーフベクトル：光源への方向と視線方向の中間ベクトル
        float32_t3 halfVector = normalize(-gDirectionalLight.direction + toEye);
        // 法線とハーフベクトルの内積
        float NDotH = dot(normal, halfVector);
        // 鏡面反射強度：内積の結果を反射強度(shininess)で累乗
        float specularPow = pow(saturate(NDotH), gMaterial.shininess);
        
        float32_t3 specular = gDirectionalLight.color.rgb * gDirectionalLight.intensity * specularPow;
        // ------------------------------------------

        // 合成
        output.color.rgb = diffuse + specular;
        output.color.a = gMaterial.color.a * textureColor.a;
    }
    else
    {
        output.color = gMaterial.color * textureColor;
    }

    if (textureColor.a <= 0.5f || textureColor.a == 0.0f || output.color.a == 0.0f)
    {
        discard;
    }

    return output;
}