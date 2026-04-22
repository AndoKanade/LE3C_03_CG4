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

// 点光源構造体を追加
struct PointLight
{
    float32_t4 color;
    float32_t3 position;
    float intensity;
    float radius;
    float decay;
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
ConstantBuffer<PointLight> gPointLight : register(b4); // b4に割り当て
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
        float32_t3 toEye = normalize(gCamera.worldPosition - input.worldPosition);

        // --- DirectionalLight ---
        float NdotL = dot(normal, -gDirectionalLight.direction);
        float cos = pow(NdotL * 0.5f + 0.5f, 2.0f);
        float32_t3 diffuse = gMaterial.color.rgb * textureColor.rgb * gDirectionalLight.color.rgb * cos * gDirectionalLight.intensity;

        float32_t3 halfVector = normalize(-gDirectionalLight.direction + toEye);
        float NDotH = dot(normal, halfVector);
        float specularPow = pow(saturate(NDotH), gMaterial.shininess);
        float32_t3 specular = gDirectionalLight.color.rgb * gDirectionalLight.intensity * specularPow;

        // --- PointLight (追加部分) ---
        float32_t3 pointLightDirection = input.worldPosition - gPointLight.position;
        float32_t distance = length(pointLightDirection); // 光源からの距離
        float32_t3 factor = normalize(-pointLightDirection); // 方向ベクトル
        
        // 距離による減衰
        float32_t attenuation = pow(saturate(1.0f - (distance / gPointLight.radius)), gPointLight.decay);

        // 点光源の拡散反射
        float pNdotL = dot(normal, factor);
        float pCos = pow(pNdotL * 0.5f + 0.5f, 2.0f);
        float32_t3 pDiffuse = gMaterial.color.rgb * textureColor.rgb * gPointLight.color.rgb * pCos * gPointLight.intensity * attenuation;

        // 点光源の鏡面反射
        float32_t3 pHalfVector = normalize(factor + toEye);
        float pNDotH = dot(normal, pHalfVector);
        float pSpecularPow = pow(saturate(pNDotH), gMaterial.shininess);
        float32_t3 pSpecular = gPointLight.color.rgb * gPointLight.intensity * pSpecularPow * attenuation;

        // すべての光を合成
        output.color.rgb = diffuse + specular + pDiffuse + pSpecular;
        output.color.a = gMaterial.color.a * textureColor.a;
    }
    else
    {
        output.color = gMaterial.color * textureColor;
    }

    // 透明度による破棄
    if (textureColor.a <= 0.5f || output.color.a == 0.0f)
    {
        discard;
    }

    return output;
}