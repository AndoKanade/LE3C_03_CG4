#include "ModelManager.h"
#include "DXCommon.h"
#include "ModelCommon.h"
#include "ImGui.h"

// --- シングルトン ---

ModelManager* ModelManager::GetInstance(){
    static ModelManager instance;
    return &instance;
}

// --- 初期化・終了 ---

void ModelManager::Initialize(DXCommon* dxCommon){
    // 共通リソースの生成と初期化
    modelCommon = std::make_unique<ModelCommon>();
    modelCommon->Initialize(dxCommon);
}

void ModelManager::Finalize(){
    // 保持している全モデルと共通設定を明示的に解放
    models.clear();
    modelCommon.reset();
}

// --- モデル操作 ---

void ModelManager::LoadModel(const std::string& filePath){
    // 読み込み済みチェック
    if(models.contains(filePath)){
        return;
    }

    // モデルの生成と初期化
    std::unique_ptr<Model> model = std::make_unique<Model>();
    model->Initialize(modelCommon.get(),"resource",filePath);

    // 管理マップに登録
    models.insert(std::make_pair(filePath,std::move(model)));
}

Model* ModelManager::FindModel(const std::string& filePath){
    // 指定されたモデルを検索
    if(models.contains(filePath)){
        return models.at(filePath).get();
    }
    return nullptr;
}

void ModelManager::UpdateLightGui(){
#ifdef _DEBUG
    // ModelCommonからMap済みのポインタを取得
    // ※ModelCommonに DirectionalLight* GetLightData() を追加してください
    DirectionalLight* data = modelCommon->GetLightData();
    if(!data) return;

    ImGui::Begin("Lighting Control");

    // 色の編集 (Vector4)
    ImGui::ColorEdit4("Light Color",&data->color.x);

    // 向きの編集 (Vector3) - スライダーで -1.0 ~ 1.0 の範囲
    ImGui::SliderFloat3("Light Direction",&data->direction.x,-1.0f,1.0f);
    // 向きは常に正規化しておくのが安全
    data->direction = Normalize(data->direction);

    // 輝度の編集 (float)
    ImGui::DragFloat("Intensity",&data->intensity,0.01f,0.0f,10.0f);

    ImGui::End();
#endif
}