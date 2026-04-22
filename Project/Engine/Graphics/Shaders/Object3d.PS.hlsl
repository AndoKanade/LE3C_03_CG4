#include "Object3d.hlsli"

// --- 構造体定義 ---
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

struct PointLight
{
    float32_t4 color;
    float32_t3 position;
    float intensity;
    float radius;
    float decay;
};

struct SpotLight
{
    float32_t4 color;
    float32_t3 position;
    float intensity;
    float32_t3 direction;
    float distance;
    float cosAngle;
    float decay;
    float cosFalloffStart;
    float padding[2];
};

struct Camera
{
    float32_t3 worldPosition;
};

struct PixelShaderOutput
{
    float32_t4 color : SV_TARGET0;
};

// --- 定数バッファ・テクスチャ ---
ConstantBuffer<Material> gMaterial : register(b0);
ConstantBuffer<DirectionalLight> gDirectionalLight : register(b2);
ConstantBuffer<Camera> gCamera : register(b3);
ConstantBuffer<PointLight> gPointLight : register(b4);
ConstantBuffer<SpotLight> gSpotLight : register(b5);

Texture2D<float32_t4> gTexture : register(t0);
SamplerState gSampler : register(s0);

// --- メイン関数 ---
PixelShaderOutput main(VertexShaderOutput input)
{
    PixelShaderOutput output;

    // UV Transform適用
    float4 transformedUV = mul(float32_t4(input.texcoord, 0.0f, 1.0f), gMaterial.uvTransform);
    float32_t4 textureColor = gTexture.Sample(gSampler, transformedUV.xy);

    // ライティング計算
    if (gMaterial.enableLighting != 0)
    {
        float32_t3 normal = normalize(input.normal);
        float32_t3 toEye = normalize(gCamera.worldPosition - input.worldPosition);

        // --- 1. Directional Light ---
        float32_t3 dirFactor = normalize(-gDirectionalLight.direction);
        float NdotL = dot(normal, dirFactor);
        float cos = pow(NdotL * 0.5f + 0.5f, 2.0f);
        float32_t3 diffuse = gMaterial.color.rgb * textureColor.rgb * gDirectionalLight.color.rgb * cos * gDirectionalLight.intensity;

        float32_t3 halfVector = normalize(dirFactor + toEye);
        float NDotH = dot(normal, halfVector);
        float specularPow = pow(saturate(NDotH), gMaterial.shininess);
        float32_t3 specular = gDirectionalLight.color.rgb * gDirectionalLight.intensity * specularPow;

        // --- 2. Point Light ---
        float32_t3 pointLightDirection = input.worldPosition - gPointLight.position;
        float32_t pDistance = length(pointLightDirection);
        float32_t3 pFactor = normalize(-pointLightDirection);
        float pAttenuation = pow(saturate(1.0f - (pDistance / gPointLight.radius)), gPointLight.decay);

        float pNdotL = dot(normal, pFactor);
        float pCos = pow(pNdotL * 0.5f + 0.5f, 2.0f);
        float32_t3 pDiffuse = gMaterial.color.rgb * textureColor.rgb * gPointLight.color.rgb * pCos * gPointLight.intensity * pAttenuation;

        float32_t3 pHalfVector = normalize(pFactor + toEye);
        float pNDotH = dot(normal, pHalfVector);
        float pSpecularPow = pow(saturate(pNDotH), gMaterial.shininess);
        float32_t3 pSpecular = gPointLight.color.rgb * gPointLight.intensity * pSpecularPow * pAttenuation;

        // --- 3. Spot Light ---
        float32_t3 spotVec = input.worldPosition - gSpotLight.position;
        float32_t sDistance = length(spotVec);
        float32_t3 spotDirP = normalize(spotVec); // 光源からピクセルへの方向
        
        // 角度判定：ImGuiのDirと光の向きを一致させる
        float sCosAngle = dot(spotDirP, normalize(gSpotLight.direction));
        float falloff = saturate((sCosAngle - gSpotLight.cosAngle) / (gSpotLight.cosFalloffStart - gSpotLight.cosAngle));
        
        // 距離減衰
        float sAttenuation = pow(saturate(1.0f - (sDistance / gSpotLight.distance)), gSpotLight.decay);

        // ライティング用ベクトル
        float32_t3 sFactor = -spotDirP;

        float sNdotL = dot(normal, sFactor);
        float sCos = pow(sNdotL * 0.5f + 0.5f, 2.0f);
        float32_t3 sDiffuse = gMaterial.color.rgb * textureColor.rgb * gSpotLight.color.rgb * sCos * gSpotLight.intensity * sAttenuation * falloff;

        float32_t3 sHalfVector = normalize(sFactor + toEye);
        float sNDotH = dot(normal, sHalfVector);
        float sSpecularPow = pow(saturate(sNDotH), gMaterial.shininess);
        float32_t3 sSpecular = gSpotLight.color.rgb * gSpotLight.intensity * sSpecularPow * sAttenuation * falloff;

        // 合成
        output.color.rgb = diffuse + specular + pDiffuse + pSpecular + sDiffuse + sSpecular;
        output.color.a = gMaterial.color.a * textureColor.a;
    }
    else
    {
        output.color = gMaterial.color * textureColor;
    }

    // アルファテスト
    if (textureColor.a <= 0.5f || output.color.a == 0.0f)
    {
        discard;
    }

    return output;
}