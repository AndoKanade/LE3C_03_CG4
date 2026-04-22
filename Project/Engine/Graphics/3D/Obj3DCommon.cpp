#include "Obj3DCommon.h"
#include "Logger.h"
#include <cassert>

using namespace Microsoft::WRL;

void Obj3dCommon::Initialize(DXCommon* dxcommon){
    assert(dxcommon);
    dxCommon_ = dxcommon;
    auto device = dxCommon_->GetDevice();
    if(!device){
        // もしここで落ちるなら、Frameworkで Initialize されていない
        // dxCommon オブジェクトを渡してしまっています。
        assert(false && "dxCommon exists but its Device is NULL!");
    }

    // パイプライン生成
    CreateGraphicsPipelineState();

    // カメラリソース作成
    size_t sizeInBytesCamera = (sizeof(CameraForGPU) + 0xff) & ~0xff;
    cameraResource_ = dxCommon_->CreateBufferResource(sizeInBytesCamera);
    cameraResource_->Map(0,nullptr,reinterpret_cast<void**>(&cameraData_));
    cameraData_->worldPosition = {0.0f, 0.0f, 0.0f};

    // ライトリソース作成
    size_t sizeInBytesLight = (sizeof(DirectionalLight) + 0xff) & ~0xff;
    lightResource = dxCommon_->CreateBufferResource(sizeInBytesLight);
    lightResource->Map(0,nullptr,reinterpret_cast<void**>(&lightData));

    // ライト初期値設定
    lightData->color = {1.0f, 1.0f, 1.0f, 1.0f};
    lightData->direction = {0.0f, -1.0f, 0.0f};
    lightData->intensity = 1.0f;

    pointLightResource = dxCommon_->CreateBufferResource(sizeof(PointLight));

    // 2. Mapして、そのアドレスをメンバ変数の pointLightData に保存する！
    // ここで代入していないと、GetPointLightData() が常に nullptr を返してしまいます
    pointLightResource->Map(0,nullptr,reinterpret_cast<void**>(&pointLightData));

    // 3. 初期値を設定しておく
    pointLightData->color = {1.0f, 1.0f, 1.0f, 1.0f};
    pointLightData->position = {0.0f, 2.0f, 0.0f};
    pointLightData->intensity = 1.0f;
    pointLightData->radius = 10.0f;
    pointLightData->decay = 2.0f;

    spotLightResource = dxCommon_->CreateBufferResource(sizeof(SpotLight));

    // 2. Mapして、そのアドレスをメンバ変数に保存
    spotLightResource->Map(0,nullptr,reinterpret_cast<void**>(&spotLightData));

    // 3. 初期値を設定 (とりあえず見える位置に置く)
    spotLightData->color = {1.0f, 1.0f, 1.0f, 1.0f};      // 白色
    spotLightData->position = {0.0f, 5.0f, 0.0f};        // 少し高い位置
    spotLightData->intensity = 2.0f;                      // 輝度
    spotLightData->direction = {0.0f, -1.0f, 0.0f};      // 真下を向く
    spotLightData->distance = 20.0f;                      // 届く距離
    spotLightData->decay = 2.0f;                          // 減衰率
    spotLightData->cosAngle = cosf(30.0f * 3.141592f / 180.0f);        // 30度
    spotLightData->cosFalloffStart = cosf(20.0f * 3.141592f / 180.0f); // 20度からボケ始める
}

void Obj3dCommon::Draw(){
    auto commandList = dxCommon_->GetCommandList();

    // パイプライン・トポロジ設定
    commandList->SetGraphicsRootSignature(rootSignature.Get());
    commandList->SetPipelineState(graphicsPipelineState.Get());
    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    // ライト設定 (b2)
    if(lightResource){
        commandList->SetGraphicsRootConstantBufferView(3,lightResource->GetGPUVirtualAddress());
    }

    // カメラ設定 (b3)
    if(cameraResource_){
        if(defaultCamera){
            cameraData_->worldPosition = defaultCamera->GetTranslate();
        }
        commandList->SetGraphicsRootConstantBufferView(4,cameraResource_->GetGPUVirtualAddress());
    }
    // Obj3dCommon.cpp
    if(pointLightResource){ // ← nullチェックを入れると安全
        commandList->SetGraphicsRootConstantBufferView(5,pointLightResource->GetGPUVirtualAddress());
    }

    if(spotLightResource){
        commandList->SetGraphicsRootConstantBufferView(6,spotLightResource->GetGPUVirtualAddress());
    }
}

void Obj3dCommon::CreateRootSignature(){
    HRESULT hr;

    // デスクリプタレンジ (t0-t1)
    D3D12_DESCRIPTOR_RANGE descriptorRange[1] = {};
    descriptorRange[0].BaseShaderRegister = 0;
    descriptorRange[0].NumDescriptors = 2;
    descriptorRange[0].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    descriptorRange[0].OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

    // ルートパラメータ設定：サイズを 5 から 6 に変更
    D3D12_ROOT_PARAMETER rootParameters[7] = {};
    rootParameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;    // Material (b0)
    rootParameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    rootParameters[0].Descriptor.ShaderRegister = 0;

    rootParameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;    // WorldTransform (b1)
    rootParameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;
    rootParameters[1].Descriptor.ShaderRegister = 1;

    rootParameters[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE; // Texture (t0-t1)
    rootParameters[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    rootParameters[2].DescriptorTable.pDescriptorRanges = descriptorRange;
    rootParameters[2].DescriptorTable.NumDescriptorRanges = _countof(descriptorRange);

    rootParameters[3].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;    // Light (b2)
    rootParameters[3].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    rootParameters[3].Descriptor.ShaderRegister = 2;

    rootParameters[4].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;    // Camera (b3)
    rootParameters[4].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    rootParameters[4].Descriptor.ShaderRegister = 3;

    // --- 追加: PointLight (b4) ---
    rootParameters[5].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    rootParameters[5].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    rootParameters[5].Descriptor.ShaderRegister = 4;
    // ----------------------------

    rootParameters[6].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    rootParameters[6].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    rootParameters[6].Descriptor.ShaderRegister = 5; // register(b5)

    // サンプラー設定
    D3D12_STATIC_SAMPLER_DESC staticSamplers[1] = {};
    staticSamplers[0].Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    staticSamplers[0].AddressU = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    staticSamplers[0].AddressV = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    staticSamplers[0].AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    staticSamplers[0].ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
    staticSamplers[0].MaxLOD = D3D12_FLOAT32_MAX;
    staticSamplers[0].ShaderRegister = 0;
    staticSamplers[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    // シリアライズ・生成
    D3D12_ROOT_SIGNATURE_DESC descriptionRootSignature{};
    descriptionRootSignature.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
    descriptionRootSignature.pParameters = rootParameters;
    descriptionRootSignature.NumParameters = _countof(rootParameters); // 自動的に 6 になる
    descriptionRootSignature.pStaticSamplers = staticSamplers;
    descriptionRootSignature.NumStaticSamplers = _countof(staticSamplers);

    ComPtr<ID3DBlob> signatureBlob;
    ComPtr<ID3DBlob> errorBlob;
    hr = D3D12SerializeRootSignature(&descriptionRootSignature,D3D_ROOT_SIGNATURE_VERSION_1,&signatureBlob,&errorBlob);
    if(FAILED(hr)){
        Logger::Log(reinterpret_cast<char*>(errorBlob->GetBufferPointer()));
        assert(false);
    }

    hr = dxCommon_->GetDevice()->CreateRootSignature(0,signatureBlob->GetBufferPointer(),signatureBlob->GetBufferSize(),IID_PPV_ARGS(&rootSignature));
    assert(SUCCEEDED(hr));
}
void Obj3dCommon::CreateGraphicsPipelineState(){
    HRESULT hr;
    CreateRootSignature();

    // シェーダーコンパイル
    ComPtr<IDxcBlob> vertexShaderBlob = dxCommon_->CompileShader(L"Engine/Graphics/Shaders/Object3d.VS.hlsl",L"vs_6_0");
    assert(vertexShaderBlob != nullptr);
    ComPtr<IDxcBlob> pixelShaderBlob = dxCommon_->CompileShader(L"Engine/Graphics/Shaders/Object3d.PS.hlsl",L"ps_6_0");
    assert(pixelShaderBlob != nullptr);

    // インプットレイアウト
    D3D12_INPUT_ELEMENT_DESC inputElementDescs[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT,    0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    };

    D3D12_INPUT_LAYOUT_DESC inputLayoutDesc{};
    inputLayoutDesc.pInputElementDescs = inputElementDescs;
    inputLayoutDesc.NumElements = _countof(inputElementDescs);

    // 状態設定
    D3D12_BLEND_DESC blendDesc{};
    blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;

    D3D12_RASTERIZER_DESC rasterizerDesc{};
    rasterizerDesc.CullMode = D3D12_CULL_MODE_BACK;
    rasterizerDesc.FillMode = D3D12_FILL_MODE_SOLID;

    D3D12_DEPTH_STENCIL_DESC depthStencilDesc{};
    depthStencilDesc.DepthEnable = true;
    depthStencilDesc.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
    depthStencilDesc.DepthFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;

    // パイプラインステート生成
    D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc{};
    psoDesc.pRootSignature = rootSignature.Get();
    psoDesc.InputLayout = inputLayoutDesc;
    psoDesc.VS = {vertexShaderBlob->GetBufferPointer(), vertexShaderBlob->GetBufferSize()};
    psoDesc.PS = {pixelShaderBlob->GetBufferPointer(), pixelShaderBlob->GetBufferSize()};
    psoDesc.BlendState = blendDesc;
    psoDesc.RasterizerState = rasterizerDesc;
    psoDesc.DepthStencilState = depthStencilDesc;
    psoDesc.DSVFormat = DXGI_FORMAT_D24_UNORM_S8_UINT;
    psoDesc.NumRenderTargets = 1;
    psoDesc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    psoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    psoDesc.SampleDesc.Count = 1;
    psoDesc.SampleMask = D3D12_DEFAULT_SAMPLE_MASK;

    hr = dxCommon_->GetDevice()->CreateGraphicsPipelineState(&psoDesc,IID_PPV_ARGS(&graphicsPipelineState));
    assert(SUCCEEDED(hr));
}