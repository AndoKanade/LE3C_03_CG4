#include "Obj3D.h"
#include "Obj3dCommon.h"
#include "Model.h"
#include "ModelManager.h"
#include "Camera.h"
#include "MyMath.h"
#include <cassert>

// --- 初期化・設定 ---

void Obj3D::Initialize(Obj3dCommon* object3dCommon){
    this->object3dCommon = object3dCommon;
    this->camera = object3dCommon->GetDefaultCamera();

    // トランスフォームの初期値
    transform = {{1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}};

    // 定数バッファの生成
    CreateTransformationMatrixData();
    CreateDirectionalLightData();
}

void Obj3D::SetModel(const std::string& filePath){
    model = ModelManager::GetInstance()->FindModel(filePath);
}

void Obj3D::SetParent(const std::weak_ptr<Obj3D>& parent){
    this->parent_ = parent;
}

// --- 更新・描画 ---

void Obj3D::Update(){
    // 1. ワールド行列の計算 (Scale -> Rotate -> Translate & Parent)
    Matrix4x4 localMatrix = MakeAffineMatrix(transform.scale,transform.rotate,transform.translate);
    Matrix4x4 worldMatrix = localMatrix;

    std::shared_ptr<Obj3D> parentPtr = parent_.lock();
    if(parentPtr){
        worldMatrix = Multiply(localMatrix,parentPtr->GetWorldMatrix());
    }

    // 2. WVP行列の計算
    Matrix4x4 worldViewProjectionMatrix;
    Camera* cameraPtr = this->camera?this->camera:object3dCommon->GetDefaultCamera();

    if(cameraPtr){
        worldViewProjectionMatrix = Multiply(worldMatrix,cameraPtr->GetViewProjectionMatrix());
    } else{
        worldViewProjectionMatrix = worldMatrix;
    }

    // 3. 逆転置行列の計算 (法線変換用)
    Matrix4x4 inverseWorldMatrix = Inverse(worldMatrix);
 //   Matrix4x4 worldInverseTransposeMatrix = Transpose(inverseWorldMatrix);

    // 4. GPUバッファへ書き込み
    transformationMatrixData->WVP = worldViewProjectionMatrix;
    transformationMatrixData->World = worldMatrix;
    //transformationMatrixData->WorldInverseTranspose = worldInverseTransposeMatrix;
}

void Obj3D::Draw(){
    auto* commandList = object3dCommon->GetDxCommon()->commandList.Get();

    if(model){
        // 座標変換行列をセット (RootParameter[1])
        commandList->SetGraphicsRootConstantBufferView(1,transformationMatrixResource->GetGPUVirtualAddress());

        // 平行光源をセット (RootParameter[3])
        commandList->SetGraphicsRootConstantBufferView(3,directionalLightResource->GetGPUVirtualAddress());

        model->Draw();
    }
}

// --- リソース生成 ---

void Obj3D::CreateTransformationMatrixData(){
    transformationMatrixResource = object3dCommon->GetDxCommon()->CreateBufferResource(sizeof(TransformationMatrix));
    transformationMatrixResource->Map(0,nullptr,reinterpret_cast<void**>(&transformationMatrixData));

    // 初期化
    transformationMatrixData->WVP = MakeIdentity4x4();
    transformationMatrixData->World = MakeIdentity4x4();
    transformationMatrixData->WorldInverseTranspose = MakeIdentity4x4();
}

void Obj3D::CreateDirectionalLightData(){
    directionalLightResource = object3dCommon->GetDxCommon()->CreateBufferResource(sizeof(DirectionalLight));
    directionalLightResource->Map(0,nullptr,reinterpret_cast<void**>(&directionalLightData));

    // 初期値
    directionalLightData->color = {1.0f, 1.0f, 1.0f, 1.0f};
    directionalLightData->direction = {0.0f, 0.0f, -1.0f};
    directionalLightData->intensity = 1.0f;
}