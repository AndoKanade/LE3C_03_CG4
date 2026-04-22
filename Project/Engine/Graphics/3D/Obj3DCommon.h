#pragma once
#include "DXCommon.h"
#include <d3d12.h>
#include <wrl.h>
#include "Camera.h"
#include "ModelCommon.h"

// --- GPU転送用構造体 ---
struct CameraForGPU{
    Vector3 worldPosition;
};

// HLSLの構造体と順番・型を完全に一致させる必要があります
struct PointLight{
    Vector4 color;     // float32_t4
    Vector3 position;  // float32_t3
    float intensity;   // float
    float radius;      // float
    float decay;       // float
    float padding[2];  // 16バイトアライメントのためのパディング（必須）
};

struct SpotLight{
    Vector4 color;             // 色 (RGBA)
    Vector3 position;          // 光源の座標
    float intensity;           // 輝度
    Vector3 direction;         // ライトの向き
    float distance;            // 最大距離
    float cosAngle;            // 照らす範囲（角度の余弦）
    float decay;               // 距離による減衰率
    float cosFalloffStart;     // ぼかし開始角度の余弦
    float padding[2];          // 16バイトアライメント用
};

// --- Obj3dCommonクラス ---
class Obj3dCommon{
public:
    // 初期化・共通描画設定
    void Initialize(DXCommon* dxCommon);
    void Draw();

    // セッター
    void SetDefaultCamera(Camera* camera){ defaultCamera = camera; }

    // ゲッター
    ID3D12RootSignature* GetRootSignature() const{ return rootSignature.Get(); }
    ID3D12PipelineState* GetGraphicsPipelineState() const{ return graphicsPipelineState.Get(); }
    DXCommon* GetDxCommon() const{ return dxCommon_; }
    Camera* GetDefaultCamera() const{ return defaultCamera; }
    ID3D12Resource* GetLightResource() const{ return lightResource.Get(); }
    PointLight* GetPointLightData(){ return pointLightData; }
	SpotLight* GetSpotLightData(){ return spotLightData; }

private:
    // 内部生成関数
    void CreateRootSignature();
    void CreateGraphicsPipelineState();

private:
    // 基本基盤
    DXCommon* dxCommon_ = nullptr;
    Camera* defaultCamera = nullptr;

    // パイプライン・シグネチャ
    Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSignature;
    Microsoft::WRL::ComPtr<ID3D12PipelineState> graphicsPipelineState;

    // カメラリソース (b3用)
    Microsoft::WRL::ComPtr<ID3D12Resource> cameraResource_;
    CameraForGPU* cameraData_ = nullptr;

    // ライトリソース (b2用)
    Microsoft::WRL::ComPtr<ID3D12Resource> lightResource;
    DirectionalLight* lightData = nullptr;

    Microsoft::WRL::ComPtr<ID3D12Resource> pointLightResource;
    PointLight* pointLightData = nullptr;

	Microsoft::WRL::ComPtr<ID3D12Resource> spotLightResource;
	SpotLight* spotLightData = nullptr;
};