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
};