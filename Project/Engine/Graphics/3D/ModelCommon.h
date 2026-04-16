#pragma once
#include "DXCommon.h"
#include "MyMath.h" // Vector3, Vector4 等のため

// GPUに送るライトの構造体 (16バイト境界を意識)
struct DirectionalLight{
    Vector4 color;     // 16バイト
    Vector3 direction; // 12バイト
    float intensity;   // 4バイト (合計32バイト)
};

class ModelCommon{
public:
    void Initialize(DXCommon* dxCommon);
    DXCommon* GetDxCommon() const{ return dxCommon_; }
    ID3D12Resource* GetLightResource() const{ return lightResource.Get(); }
    DirectionalLight* GetLightData() const{ return lightData; }

private:
    DXCommon* dxCommon_;
    // ライト用のリソース
    Microsoft::WRL::ComPtr<ID3D12Resource> lightResource;
    // Map用ポインタ
    DirectionalLight* lightData = nullptr;
};