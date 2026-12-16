#pragma once
#include <chrono>

class WebTerrainCpuTimer
{
public:
    /// @brief 開始を更新する。
    explicit WebTerrainCpuTimer(float* destination) : m_destination(destination)
    {
        if (m_destination) m_start = std::chrono::steady_clock::now();
    }

    /// @brief WebTerrainCpuTimer が破棄されるときに保持している状態を終了する。
    ~WebTerrainCpuTimer()
    {
        if (m_destination)
            *m_destination = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now()-m_start).count();
    }
private:
    /// m_destination は 移動先を保持し、条件を満たすか判定するために使う。
    float* m_destination;
    /// m_start は 開始を作業値として保持し、処理中に更新する。
    std::chrono::steady_clock::time_point m_start;
};

#include "SceneNaraku.h"

#include "NarakuStageGenerator.h"
#include "SceneManager.h"
#include "Defines.h"
#include "DirectX.h"
#include "Geometory.h"
#include "Input.h"
#include "NarakuUiNavigation.h"
#include "MeshBuffer.h"
#include "Model.h"
#include "Shader.h"
#include "ShaderList.h"
#include "Sprite.h"
#include "Texture.h"
#include "imgui.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <direct.h>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#include <numeric>
#include <random>
#include <sstream>
#include <stdexcept>

namespace SceneNarakuImplementation
{
    // kWebTerrainTrialLightIntensity は k Web 地形 Trial 光 Intensityの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kWebTerrainTrialLightIntensity = 0.65f;
    // kPlaytestConfigPath は k Playtest Config パスの固定値。対応する処理の既定値や計算の基準にする。
    constexpr const char* kPlaytestConfigPath = "Assets/Config/naraku_playtest.json";
    // kEnvironmentModelCatalogRelativePath は k 環境 モデル Catalog Relative パスの固定値。対応する処理の既定値や計算の基準にする。
    constexpr const wchar_t* kEnvironmentModelCatalogRelativePath = L"Assets/Naraku/environment_models.cfg";
    // kRopeModelRelativePath は k ロープ モデル Relative パスの固定値。対応する処理の既定値や計算の基準にする。
    constexpr const wchar_t* kRopeModelRelativePath = L"Assets/Model/rope/source/RoupeWithSceleton.fbx";
    // kRopeTextureRelativePath は k ロープ テクスチャ Relative パスの固定値。対応する処理の既定値や計算の基準にする。
    constexpr const wchar_t* kRopeTextureRelativePath = L"Assets/Model/rope/textures/txtr.png";
    // kRopeSupportModelRelativePath は k ロープ 支持 モデル Relative パスの固定値。対応する処理の既定値や計算の基準にする。
    constexpr const wchar_t* kRopeSupportModelRelativePath = L"Assets/Model/rope/rope.fbx";
    // kRopeSupportTextureRelativePath は k ロープ 支持 テクスチャ Relative パスの固定値。対応する処理の既定値や計算の基準にする。
    constexpr const wchar_t* kRopeSupportTextureRelativePath = L"Assets/Base/texture/tree_bark1.jpg";
    // kMiningPointModelRelativePath は k Mining 地点 モデル Relative パスの固定値。対応する処理の既定値や計算の基準にする。
    constexpr const wchar_t* kMiningPointModelRelativePath = L"Assets/Model/Mining/garakuta.fbx";
    // kPickaxeModelRelativePath は k Pickaxe モデル Relative パスの固定値。対応する処理の既定値や計算の基準にする。
    constexpr const wchar_t* kPickaxeModelRelativePath = L"Assets/Model/weapon/pickaxe.fbx";
    // kDepthDirectionColumns は k 深度 方向 Columnsの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kDepthDirectionColumns = 11;
    // kDepthDirectionFirstTextureColumns は k 深度 方向 先頭 テクスチャ Columnsの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kDepthDirectionFirstTextureColumns = 6;
    // kDepthDirectionRows は k 深度 方向 Rowsの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kDepthDirectionRows = 9;
    // kDepthDirectionFrameCount は k 深度 方向 フレーム 件数の固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kDepthDirectionFrameCount = kDepthDirectionColumns * kDepthDirectionRows;
    // kDepthDirectionFramesPerSecond は k 深度 方向 Frames Per Secondの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kDepthDirectionFramesPerSecond = 30.0f;
    // kDepthDirectionAcceleratedScale は k 深度 方向 Accelerated 倍率の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kDepthDirectionAcceleratedScale = 2.0f;
    // kPickaxeVisualLength は k Pickaxe Visual 長さの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kPickaxeVisualLength = 0.6f;
    // kRopeVisualDiameter は k ロープ Visual Diameterの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kRopeVisualDiameter = 0.08f;
    // kRopeSupportHeight は k ロープ 支持 高さの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kRopeSupportHeight = 1.6f;
    // kRopeAnchorHeight は k ロープ Anchor 高さの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kRopeAnchorHeight = 1.5f;
    // kRopePlayerHangOffset は k ロープ プレイヤー Hang オフセットの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kRopePlayerHangOffset = 1.4f;
    // kBottomRopeGrabClearance は k Bottom ロープ Grab Clearanceの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kBottomRopeGrabClearance = 0.1f;
    // kProgressDirectory は k 進捗 Directoryの固定値。対応する処理の既定値や計算の基準にする。
    constexpr const wchar_t* kProgressDirectory = L"Assets/Save";
    // kProgressPath は k 進捗 パスの固定値。対応する処理の既定値や計算の基準にする。
    constexpr const wchar_t* kProgressPath = L"Assets/Save/naraku_save.dat";
    constexpr const wchar_t* kWebProgressPath = L"Assets/Save/naraku_web_save.dat";
    constexpr const wchar_t* kWebProgressTempPath = L"Assets/Save/naraku_web_save.tmp";
    // kProgressTempPath は k 進捗 Temp パスの固定値。対応する処理の既定値や計算の基準にする。
    constexpr const wchar_t* kProgressTempPath = L"Assets/Save/naraku_save.tmp";
    // kWeeklyWorldDirectory は kWeeklyWorldDirectoryの固定値。対応する処理の既定値や計算の基準にする。
    constexpr const wchar_t* kWeeklyWorldDirectory = L"Assets/Save/WeeklyWorld";
    // kWeeklyWorldPath は k Weekly World パスの固定値。対応する処理の既定値や計算の基準にする。
    constexpr const wchar_t* kWeeklyWorldPath = L"Assets/Save/WeeklyWorld/world.dat";
    // kWeeklyWorldTempPath は k Weekly World Temp パスの固定値。対応する処理の既定値や計算の基準にする。
    constexpr const wchar_t* kWeeklyWorldTempPath = L"Assets/Save/WeeklyWorld/world.tmp";
    // kSaveVersion は k 保存 Versionの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kSaveVersion = 14;
    // kPreviousSaveVersion は k 直前 保存 Versionの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kPreviousSaveVersion = 13;
    // kSurfaceFacilityOrder は kSurfaceFacilityOrderの固定値。対応する処理の既定値や計算の基準にする。
    constexpr std::array<NarakuPiece::SurfaceFacilityType, 5> kSurfaceFacilityOrder = {
        NarakuPiece::SurfaceFacilityType::Home,
        NarakuPiece::SurfaceFacilityType::Shop,
        NarakuPiece::SurfaceFacilityType::Armory,
        NarakuPiece::SurfaceFacilityType::RestaurantQuestDesk,
        NarakuPiece::SurfaceFacilityType::AbyssEntrance };
    // kGameDaySeconds は k ゲーム Day Secondsの固定値。対応する処理の既定値や計算の基準にする。
    constexpr double kGameDaySeconds = 24.0 * 60.0 * 60.0;
    // kGameWeekSeconds は k ゲーム Week Secondsの固定値。対応する処理の既定値や計算の基準にする。
    constexpr double kGameWeekSeconds = 7.0 * kGameDaySeconds;
    // 実時間30分をゲーム内の1日として進めます。
    constexpr double kGameTimeScale = (24.0 * 60.0 * 60.0) / (30.0 * 60.0);
    // kQuestSlotCooldownSeconds は k 依頼 枠 Cooldown Secondsを保持し、更新時の経過や発動の可否を判定するために使う。
    constexpr double kQuestSlotCooldownSeconds = 5.0 * 60.0;
    // kQuestBoardSize は k 依頼 Board サイズの固定値。対応する処理の既定値や計算の基準にする。
    constexpr std::size_t kQuestBoardSize = 7;
    // kMaximumActiveQuests は k 最大 有効 Questsの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kMaximumActiveQuests = 3;
    // kWorldTimeDepthMultipliers は k World 時間 深度 Multipliersの固定値。対応する処理の既定値や計算の基準にする。
    constexpr std::array<float, 5> kWorldTimeDepthMultipliers = { 1.0f, 1.5f, 4.0f, 10.0f, 30.0f };

    /**
     * @brief 地上施設種別に対応するランタイムモデルIDを返します。
     * @param type 変換する地上施設種別です。
     * @return 対応するモデルIDです。未対応種別の場合は空文字列です。
     */
    inline const char* GetSurfaceFacilityModelId(NarakuPiece::SurfaceFacilityType type)
    {
        // (type) に応じて NarakuPiece::SurfaceFacilityType::Home と NarakuPiece::SurfaceFacilityType::Shop と NarakuPiece::SurfaceFacilityType::Armory と NarakuPiece::SurfaceFacilityType::RestaurantQuestDesk と NarakuPiece::SurfaceFacilityType::AbyssEntrance などの処理を振り分ける。
        switch (type)
        {
        case NarakuPiece::SurfaceFacilityType::Home: return "surface_facility_home";
        case NarakuPiece::SurfaceFacilityType::Shop: return "surface_facility_shop";
        case NarakuPiece::SurfaceFacilityType::Armory: return "surface_facility_armory";
        case NarakuPiece::SurfaceFacilityType::RestaurantQuestDesk: return "surface_facility_restaurant_quest_desk";
        case NarakuPiece::SurfaceFacilityType::AbyssEntrance: return "surface_facility_abyss_entrance";
        default: return "";
        }
    }

    /**
     * @brief 現在発行されているマップの時刻印と識別子を読み取ります。
     * @return 読み取った2行を結合したバージョン文字列です。読取不能時は空文字列です。
     */
    inline std::string ReadCurrentMapVersion()
    {
        // stream は streamを保持し、処理結果として呼び出し元へ返す。
        std::ifstream stream("Assets/Maps/map_version.txt");
        // stamp は stampを保持し、処理結果として呼び出し元へ返す。
        std::string stamp;
        // identifier は identifierを保持し、処理結果として呼び出し元へ返す。
        std::string identifier;
        std::getline(stream, stamp);
        std::getline(stream, identifier);
        return stream || (!stamp.empty() && !identifier.empty())
            ? stamp + ":" + identifier
            : std::string();
    }

    struct EditorPreviewConfiguration
    {
        /// seed は seedを作業値として保持し、処理中に更新する。
        unsigned long long seed = 1;
        /// depth は 深度を保持し、処理結果として呼び出し元へ返す。
        int depth = 1;
        /// sublayer は sublayerを作業値として保持し、処理中に更新する。
        int sublayer = 0;
        /// area は エリアを作業値として保持し、処理中に更新する。
        int area = 1;
        /// spawnAtReturnArea は spawn At Return エリアのフラグ。対象の状態を表すために使う。
        bool spawnAtReturnArea = false;
        /// areaCounts は エリア Countsの一覧。対応する要素を取り出すときや順番に処理するときに使う。
        std::array<int, 15> areaCounts = {};
    };

    /**
     * @brief Editorプレビュー設定を既定値へ重ねて読み込みます。
     * @return 読込結果です。ゲームビルドまたは項目不正時は該当項目の既定値を保持します。
     */
    inline EditorPreviewConfiguration LoadEditorPreviewConfiguration()
    {
        // result は 処理の途中結果を保持し、呼び出し元へ返す値を組み立てる。
        EditorPreviewConfiguration result;
#if defined(NARAKU_EDITOR_BUILD)
        // stream は streamを保持し、条件を満たすか判定するために使う。
        std::ifstream stream("Assets/Config/naraku_editor_preview.cfg");
        // line は lineを保持し、条件を満たすか判定するために使う。
        std::string line;

        // 条件 (std::getline(stream, line)) を満たす間繰り返す。各回で result.seedを更新する。result.depthを更新する。
        while (std::getline(stream, line))
        {
            // separator は find から取得した separator。後続処理を続けられるか判定するために使う。
            const std::size_t separator = line.find('=');

            if (separator == std::string::npos) continue;
            // key は substr から取得した キー。後続処理を続けられるか判定するために使う。
            const std::string key = line.substr(0, separator);
            // value は substr から取得した 値。stoull に渡すときに使う。
            const std::string value = line.substr(separator + 1);

            try
            {
                if (key == "seed") result.seed = std::stoull(value);
                else if (key == "depth") result.depth = std::stoi(value);
                else if (key == "sublayer") result.sublayer = std::stoi(value);
                else if (key == "area") result.area = std::stoi(value);
                else if (key == "spawnAtReturnArea") result.spawnAtReturnArea = std::stoi(value) != 0;
                else if (key.rfind("areaCount", 0) == 0)
                {
                    // stage は ステージを保持し、配列や一覧の参照位置を指定する。
                    const int stage = std::stoi(key.substr(9));

                    if (stage >= 0 && stage < static_cast<int>(result.areaCounts.size()))
                        result.areaCounts[static_cast<std::size_t>(stage)] = std::stoi(value);
                }
            }
            catch (...) {}
        }
#endif
        return result;
    }

    struct DepthRules
    {
        /// dropWeights は dropWeightsの一覧。対応する要素を取り出すときや順番に処理するときに使う。
        std::array<int, 5> dropWeights;
        /// enemyHp は 敵 HPを保持し、関連する処理で状態や値を参照するために使う。
        float enemyHp;
        /// enemyAttack は 敵 攻撃を保持し、関連する処理で状態や値を参照するために使う。
        float enemyAttack;
        /// enemyMove は 敵 移動を保持し、関連する処理で状態や値を参照するために使う。
        float enemyMove;
        /// enemyInterval は 敵 Intervalを保持し、関連する処理で状態や値を参照するために使う。
        float enemyInterval;
        float regularExp;
        float movementExp;
        int movementExpCap;
        /// reward は 報酬を保持し、関連する処理で状態や値を参照するために使う。
        float reward;
        /// stayReward は stay 報酬を保持し、関連する処理で状態や値を参照するために使う。
        float stayReward;
        /// chargerMax は charger 最大を保持し、関連する処理で状態や値を参照するために使う。
        int chargerMax;
        /// territoryMax は territory 最大を保持し、関連する処理で状態や値を参照するために使う。
        int territoryMax;
        /// chargerMin は charger 最小を保持し、関連する処理で状態や値を参照するために使う。
        int chargerMin;
        /// territoryMin は territory 最小を保持し、関連する処理で状態や値を参照するために使う。
        int territoryMin;
        /// enemySearch は 敵 Searchを保持し、関連する処理で状態や値を参照するために使う。
        float enemySearch;
        /// enemyDropRolls は 敵 Drop Rollsを保持し、関連する処理で状態や値を参照するために使う。
        int enemyDropRolls;
        /// enemyRespawn は 敵 Respawnを保持し、関連する処理で状態や値を参照するために使う。
        float enemyRespawn;
    };

    // kDepthRules は k 深度 Rulesの固定値。対応する処理の既定値や計算の基準にする。
    constexpr DepthRules kDepthRules[] =
    {
        { { 70, 15, 15, 0, 0 }, 1.0f,  1.0f, 1.0f, 1.000f, 1.0f, 1.0f, 100, 1.0f, 0.8f, 4, 2, 2, 1, 1.0f, 1, 1.0f },
        { { 40, 20, 30, 10, 0 }, 5.0f,  2.0f, 2.0f, 0.875f, 5.0f, 2.0f, 200, 1.5f, 1.2f, 6, 2, 3, 1, 1.5f, 3, 0.8f },
        { { 20, 30, 32, 17, 1 }, 12.5f, 5.5f, 3.0f, 0.750f, 25.0f,3.0f, 300, 2.0f, 1.6f, 8, 5, 4, 1, 2.0f, 5, 0.65f },
        { { 10, 29, 35, 25, 1 }, 27.5f, 8.0f, 4.0f, 0.625f, 65.0f,4.0f, 400, 3.5f, 2.0f,10, 7, 6, 3, 3.5f, 8, 0.5f },
        { { 0, 27, 35, 35, 3 }, 50.0f,10.0f, 5.0f, 0.500f,100.0f,5.0f,500, 6.0f, 2.4f,12,10, 8, 5, 4.0f,10, 0.3f }
    };

    using LevelMultiplierRow = std::array<float, 10>;
    using DepthLevelMultiplierTable = std::array<LevelMultiplierRow, 5>;

    // kStaminaConsumptionMultipliers は k スタミナ Consumption Multipliersの固定値。対応する処理の既定値や計算の基準にする。
    constexpr DepthLevelMultiplierTable kStaminaConsumptionMultipliers = { {
        { 1.50f, 1.30f, 1.20f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 0.90f, 0.80f },
        { 1.60f, 1.35f, 1.20f, 1.10f, 1.00f, 1.00f, 1.00f, 1.00f, 0.90f, 0.80f },
        { 2.00f, 1.80f, 1.60f, 1.45f, 1.30f, 1.10f, 1.00f, 1.00f, 1.00f, 1.00f },
        { 2.50f, 2.20f, 1.80f, 1.65f, 1.45f, 1.25f, 1.10f, 1.00f, 1.00f, 1.00f },
        { 3.50f, 2.65f, 2.35f, 1.70f, 1.65f, 1.45f, 1.25f, 1.10f, 1.00f, 1.00f }
    } };

    // kStaminaRecoveryMultipliers は k スタミナ Recovery Multipliersの固定値。対応する処理の既定値や計算の基準にする。
    constexpr DepthLevelMultiplierTable kStaminaRecoveryMultipliers = { {
        { 0.65f, 0.75f, 0.80f, 0.85f, 0.95f, 1.00f, 1.00f, 1.00f, 1.10f, 1.20f },
        { 0.60f, 0.70f, 0.75f, 0.80f, 0.90f, 0.95f, 1.00f, 1.00f, 1.10f, 1.20f },
        { 0.50f, 0.55f, 0.60f, 0.65f, 0.70f, 0.80f, 0.90f, 1.00f, 1.00f, 1.00f },
        { 0.50f, 0.50f, 0.55f, 0.60f, 0.65f, 0.75f, 0.80f, 0.95f, 1.00f, 1.00f },
        { 0.45f, 0.50f, 0.55f, 0.60f, 0.70f, 0.75f, 0.75f, 0.90f, 1.00f, 1.00f }
    } };

    // kMentalConsumptionMultipliers は k 精神力 Consumption Multipliersの固定値。対応する処理の既定値や計算の基準にする。
    constexpr DepthLevelMultiplierTable kMentalConsumptionMultipliers = { {
        { 1.00f, 1.00f, 0.90f, 0.75f, 0.50f, 0.30f, 0.15f, 0.00f, 0.00f, 0.00f },
        { 1.25f, 1.00f, 1.00f, 0.85f, 0.60f, 0.45f, 0.20f, 0.10f, 0.00f, 0.00f },
        { 2.00f, 1.50f, 1.25f, 1.10f, 1.00f, 0.95f, 0.65f, 0.35f, 0.20f, 0.00f },
        { 3.50f, 3.25f, 2.50f, 1.75f, 1.50f, 1.10f, 1.00f, 0.90f, 0.75f, 0.55f },
        { 5.00f, 4.50f, 3.75f, 3.00f, 1.75f, 1.50f, 1.25f, 1.10f, 1.00f, 0.90f }
    } };

    // kFullnessConsumptionMultipliers は kFullnessConsumptionMultipliersの固定値。対応する処理の既定値や計算の基準にする。
    constexpr DepthLevelMultiplierTable kFullnessConsumptionMultipliers = { {
        { 1.10f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f },
        { 1.15f, 1.05f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f },
        { 1.45f, 1.25f, 1.10f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f },
        { 1.60f, 1.45f, 1.30f, 1.25f, 1.10f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f },
        { 1.65f, 1.50f, 1.40f, 1.30f, 1.20f, 1.05f, 1.00f, 1.00f, 1.00f, 1.00f }
    } };

    // kUpperLoadFirstMentalLoss は k Upper Load 先頭 精神力 Lossの固定値。対応する処理の既定値や計算の基準にする。
    constexpr LevelMultiplierRow kUpperLoadFirstMentalLoss =
        { 10.0f, 6.0f, 3.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    // kUpperLoadFirstVisionOcclusion は k Upper Load 先頭 Vision Occlusionの固定値。対応する処理の既定値や計算の基準にする。
    constexpr LevelMultiplierRow kUpperLoadFirstVisionOcclusion =
        { 0.50f, 0.25f, 0.125f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    // kUpperLoadSecondMentalLoss は k Upper Load Second 精神力 Lossの固定値。対応する処理の既定値や計算の基準にする。
    constexpr LevelMultiplierRow kUpperLoadSecondMentalLoss =
        { 30.0f, 24.0f, 15.0f, 8.0f, 3.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    // kUpperLoadSecondVisionOcclusion は kUpperLoadSecondVisionOcclusionの固定値。対応する処理の既定値や計算の基準にする。
    constexpr LevelMultiplierRow kUpperLoadSecondVisionOcclusion =
        { 0.75f, 0.50f, 0.25f, 0.125f, 0.0625f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    // kUpperLoadFourthDamageRatios は k Upper Load Fourth ダメージ Ratiosの固定値。対応する処理の既定値や計算の基準にする。
    constexpr LevelMultiplierRow kUpperLoadFourthDamageRatios =
        { 0.50f, 0.50f, 0.50f, 0.30f, 0.24f, 0.125f, 0.10f, 0.08f, 0.05f, 0.025f };
    // kUpperLoadFifthDamageRatios は k Upper Load Fifth ダメージ Ratiosの固定値。対応する処理の既定値や計算の基準にする。
    constexpr LevelMultiplierRow kUpperLoadFifthDamageRatios =
        { 0.95f, 0.95f, 0.95f, 0.95f, 0.80f, 0.65f, 0.45f, 0.20f, 0.125f, 0.03f };
    // kUpperLoadFifthDurations は kUpperLoadFifthDurationsを保持し、更新時の経過や発動の可否を判定するために使う。
    constexpr LevelMultiplierRow kUpperLoadFifthDurations =
        { 15.0f, 15.0f, 15.0f, 13.0f, 13.0f, 10.0f, 8.0f, 5.0f, 3.0f, 1.0f };

    // kPlayerBaseMaxHp は k プレイヤー Base 最大 HPの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kPlayerBaseMaxHp = 100.0f;
    // kPlayerBaseMaxStamina は k プレイヤー Base 最大 スタミナの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kPlayerBaseMaxStamina = 100.0f;
    // kPlayerBaseMaxMental は k プレイヤー Base 最大 精神力の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kPlayerBaseMaxMental = 100.0f;
    // kPlayerBaseAttack は k プレイヤー Base 攻撃の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kPlayerBaseAttack = 10.0f;
    // kPlayerBaseDefense は k プレイヤー Base Defenseの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kPlayerBaseDefense = 1.0f;
    // kFullnessMaximum は k Fullness 最大の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kFullnessMaximum = 100.0f;
    // kFullnessWarning は kFullnessWarningの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kFullnessWarning = 30.0f;
    // kFullnessCritical は kFullnessCriticalの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kFullnessCritical = 10.0f;
    // kRestaurantHpRatio は k Restaurant HP 比率の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kRestaurantHpRatio = 0.75f;
    // kRestaurantMentalRatio は k Restaurant 精神力 比率の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kRestaurantMentalRatio = 0.50f;
    // kRestaurantPrice は kRestaurantPriceの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kRestaurantPrice = 50;
    // kFoodPrice は kFoodPriceの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kFoodPrice = 10;
    // kFoodHpRecovery は k Food HP Recoveryの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kFoodHpRecovery = 20.0f;
    // kFoodFullnessRecovery は kFoodFullnessRecoveryの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kFoodFullnessRecovery = 10.0f;
    // kFoodHydrationRecovery は kFoodHydrationRecoveryの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kFoodHydrationRecovery = 75.0f;
    // kHeatedFoodHpRecovery は k Heated Food HP Recoveryの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kHeatedFoodHpRecovery = 40.0f;
    // kHeatedFoodFullnessRecovery は kHeatedFoodFullnessRecoveryの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kHeatedFoodFullnessRecovery = 25.0f;
    // kHeatedFoodMentalRecovery は k Heated Food 精神力 Recoveryの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kHeatedFoodMentalRecovery = 5.0f;
    // kHydrationMaximum は k Hydration 最大の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kHydrationMaximum = 100.0f;
    // kWaterDrinkAmount は kWaterDrinkAmountの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kWaterDrinkAmount = 25.0f;
    // kWaterBottleCapacity は kWaterBottleCapacityの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kWaterBottleCapacity = 100.0f;
    // kWaterBottleWeight は kWaterBottleWeightの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kWaterBottleWeight = 15.0f;
    // kCookingKitWeight は kCookingKitWeightの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kCookingKitWeight = 5.0f;
    // kWaterBottlePrice は kWaterBottlePriceの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kWaterBottlePrice = 500;
    // kCookingKitPrice は kCookingKitPriceの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kCookingKitPrice = 100;
    // kCookingKitMaxUses は k Cooking Kit 最大 Usesの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kCookingKitMaxUses = 5;
    // kPortableLightPrice は k Portable 光 Priceの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kPortableLightPrice = 250;
    // kPortableLightSellPrice は k Portable 光 Sell Priceの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kPortableLightSellPrice = 25;
    // kBrokenPortableLightSellPrice は k Broken Portable 光 Sell Priceの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kBrokenPortableLightSellPrice = 5;
    // kPortableLightWeight は k Portable 光 Weightの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kPortableLightWeight = 5.0f;
    // kPortableLightDuration は k Portable 光 Durationを保持し、更新時の経過や発動の可否を判定するために使う。
    constexpr float kPortableLightDuration = 15.0f * 60.0f;
    // kCookingDuration は kCookingDurationを保持し、更新時の経過や発動の可否を判定するために使う。
    constexpr float kCookingDuration = 60.0f;
    // kSecondBaseMealPrice は kSecondBaseMealPriceの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kSecondBaseMealPrice = kRestaurantPrice * 2;
    // kSecondBaseLodgingPrice は kSecondBaseLodgingPriceの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kSecondBaseLodgingPrice = 1000;
    // kForwardBaseMealPrice は kForwardBaseMealPriceの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kForwardBaseMealPrice = 200;
    // kForwardBaseMealRecoveryRatio は k Forward Base Meal Recovery 比率の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kForwardBaseMealRecoveryRatio = 0.80f;
    // kRationOnePrice は kRationOnePriceの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kRationOnePrice = 200;
    // kRationOneWeight は kRationOneWeightの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kRationOneWeight = 1.0f;
    // kRationFullnessWardDuration は kRationFullnessWardDurationを保持し、更新時の経過や発動の可否を判定するために使う。
    constexpr float kRationFullnessWardDuration = 300.0f;
    // kRationHydrationPenaltyDuration は kRationHydrationPenaltyDurationを保持し、更新時の経過や発動の可否を判定するために使う。
    constexpr float kRationHydrationPenaltyDuration = 30.0f;
    // kRationHydrationPenaltyMultiplier は kRationHydrationPenaltyMultiplierの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kRationHydrationPenaltyMultiplier = 1.25f;
    // kUnknownHeadPrice は kUnknownHeadPriceの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kUnknownHeadPrice = 300000;
    // kUnknownBodyPrice は kUnknownBodyPriceの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kUnknownBodyPrice = 500000;
    // kCartridgePrice は kCartridgePriceの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kCartridgePrice = 100000;
    // kCartridgeWeight は kCartridgeWeightの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kCartridgeWeight = 1.0f;
    // kUnknownWeaponPrice は kUnknownWeaponPriceの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kUnknownWeaponPrice = 1000000;
    // kUnknownWeaponChargeDuration は kUnknownWeaponChargeDurationを保持し、更新時の経過や発動の可否を判定するために使う。
    constexpr float kUnknownWeaponChargeDuration = 1.0f;
    // kUnknownWeaponCooldownDuration は kUnknownWeaponCooldownDurationを保持し、更新時の経過や発動の可否を判定するために使う。
    constexpr float kUnknownWeaponCooldownDuration = 5.0f;
    // kUnknownWeaponHalfWidth は k Unknown Weapon Half 幅の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kUnknownWeaponHalfWidth = 0.25f;
    // kUnknownFishPrice は kUnknownFishPriceの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kUnknownFishPrice = 750;
    // kUnknownFishWeight は kUnknownFishWeightの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kUnknownFishWeight = 20.0f;
    // kSizedFishWeights は kSizedFishWeightsの固定値。対応する処理の既定値や計算の基準にする。
    constexpr std::array<float, 3> kSizedFishWeights = { 10.0f, 20.0f, 30.0f };
    // kRawSizedFishSellValues は kRawSizedFishSellValuesの固定値。対応する処理の既定値や計算の基準にする。
    constexpr std::array<int, 3> kRawSizedFishSellValues = { 100, 300, 500 };
    // kCookedSizedFishSellValues は kCookedSizedFishSellValuesの固定値。対応する処理の既定値や計算の基準にする。
    constexpr std::array<int, 3> kCookedSizedFishSellValues = { 50, 150, 250 };
    // kRawSizedFishFullness は kRawSizedFishFullnessの固定値。対応する処理の既定値や計算の基準にする。
    constexpr std::array<float, 3> kRawSizedFishFullness = { 10.0f, 20.0f, 30.0f };
    // kRawSizedFishMental は k Raw Sized Fish 精神力の固定値。対応する処理の既定値や計算の基準にする。
    constexpr std::array<float, 3> kRawSizedFishMental = { 5.0f, 10.0f, 15.0f };
    // kCookedSizedFishFullness は kCookedSizedFishFullnessの固定値。対応する処理の既定値や計算の基準にする。
    constexpr std::array<float, 3> kCookedSizedFishFullness = { 50.0f, 70.0f, 100.0f };
    // kCookedSizedFishMental は k Cooked Sized Fish 精神力の固定値。対応する処理の既定値や計算の基準にする。
    constexpr std::array<float, 3> kCookedSizedFishMental = { 25.0f, 35.0f, 50.0f };
    // kFishingMaximumUses は k Fishing 最大 Usesの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kFishingMaximumUses = 5;
    // kFishingRechargeGameSeconds は k Fishing Recharge ゲーム Secondsの固定値。対応する処理の既定値や計算の基準にする。
    constexpr double kFishingRechargeGameSeconds = 10.0 * 60.0;
    // kFishingStartStaminaRatio は k Fishing 開始 スタミナ 比率の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kFishingStartStaminaRatio = 0.10f;
    // kFishingLandingDuration は kFishingLandingDurationを保持し、更新時の経過や発動の可否を判定するために使う。
    constexpr float kFishingLandingDuration = 1.0f;
    // kDehydrationDelay は kDehydrationDelayの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kDehydrationDelay = 60.0f;
    // kDehydrationTransitionDuration は kDehydrationTransitionDurationを保持し、更新時の経過や発動の可否を判定するために使う。
    constexpr float kDehydrationTransitionDuration = 60.0f;
    // kDehydrationMaxOcclusion は k Dehydration 最大 Occlusionの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kDehydrationMaxOcclusion = 0.50f;
    // kRelicAttackRadius は k Relic 攻撃 半径の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kRelicAttackRadius = 2.0f;
    // kRelicAttackDamageScale は k Relic 攻撃 ダメージ 倍率の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kRelicAttackDamageScale = 12.0f;
    // kMentalSenseDuration は k 精神力 Sense Durationを保持し、更新時の経過や発動の可否を判定するために使う。
    constexpr float kMentalSenseDuration = 15.0f;
    // kQHoldThreshold は k Q Hold 閾値の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kQHoldThreshold = 1.0f;
    // kEnemyRespawnTime は k 敵 Respawn 時間の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kEnemyRespawnTime = 300.0f;
    // kEnemyRespawnRetry は k 敵 Respawn Retryの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kEnemyRespawnRetry = 15.0f;
    // kMiningPointRespawnTime は k Mining 地点 Respawn 時間の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kMiningPointRespawnTime = 10.0f * 60.0f;
    // kEnemyRespawnMinPlayerDistance は k 敵 Respawn 最小 プレイヤー 距離の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kEnemyRespawnMinPlayerDistance = 15.0f;
    // kDiscoveryRange は k Discovery 範囲の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kDiscoveryRange = 7.5f;
    // kLevel100ProtectionExp は kLevel100ProtectionExpの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kLevel100ProtectionExp = 1500000;

    /**
     * @brief 深度をゲームで扱う第一層から第五層の範囲へ制限します。
     * @param depth 制限前の深度です。
     * @return 1以上5以下へ制限した深度です。
     */
    inline int ClampDepth(int depth)
    {
        return std::max(1, std::min(5, depth));
    }

    /**
     * @brief 10レベル刻みの補正表を現在レベルに合わせて線形補間します。
     * @param row レベル10刻みの補正値です。
     * @param level 補間対象のプレイヤーレベルです。
     * @return レベル1から100の範囲で補間した補正値です。
     */
    inline float GetLevelInterpolatedValue(const LevelMultiplierRow& row, int level)
    {
        // clampedLevel は clampedLevelを保持し、条件を満たすか判定するために使う。
        const int clampedLevel = std::max(1, std::min(100, level));

        if (clampedLevel <= 10)
        {
            return row.front();
        }

        // upper インデックスを用意する。
        // upperIndex は upper インデックスを保持し、配列や一覧の参照位置を指定する。
        const int upperIndex = (clampedLevel - 1) / 10;
        // lowerIndex は lower インデックスを保持し、配列や一覧の参照位置を指定する。
        const int lowerIndex = upperIndex - 1;
        const int lowerLevel = upperIndex * 10;
        // t は tを保持し、処理結果として呼び出し元へ返す。
        const float t = static_cast<float>(clampedLevel - lowerLevel) / 10.0f;
        return row[static_cast<std::size_t>(lowerIndex)] +
            (row[static_cast<std::size_t>(upperIndex)] - row[static_cast<std::size_t>(lowerIndex)]) * t;
    }

    /**
     * @brief 深度別レベル補正表から対象深度・レベルの補正値を求めます。
     * @param table 深度別のレベル補正表です。
     * @param depth 対象深度です。
     * @param level 対象レベルです。
     * @return 深度を制限し、レベル間を補間した補正値です。
     */
    inline float GetDepthLevelMultiplier(const DepthLevelMultiplierTable& table, int depth, int level)
    {
        return GetLevelInterpolatedValue(table[static_cast<std::size_t>(ClampDepth(depth) - 1)], level);
    }

    /**
     * @brief 精神能力の消費量へ適用する深度倍率を返します。
     * @param depth 対象深度です。
     * @return 第一層から第五層に対応する消費倍率です。
     */
    inline float GetMentalAbilityDepthMultiplier(int depth)
    {
        // (ClampDepth(depth)) に応じて 1 と 2 と 3 と 4 と 既定値 などの処理を振り分ける。
        switch (ClampDepth(depth))
        {
        case 1: return 1.0f;
        case 2: return 1.5f;
        case 3: return 2.25f;
        case 4: return 3.75f;
        default: return 7.5f;
        }
    }

    /**
     * @brief 浮動小数値を小数第2位へ丸めます。
     * @param value 丸める値です。
     * @return 小数第2位へ丸めた値です。
     */
    inline float RoundToHundredth(float value)
    {
        return std::round(value * 100.0f) / 100.0f;
    }

    /**
     * @brief 対象深度に適用する戦闘・報酬ルールを返します。
     * @param depth 対象深度です。
     * @return 第一層から第五層へ制限した深度ルールへの参照です。
     */
    inline const DepthRules& GetRulesForDepth(int depth)
    {
        return kDepthRules[static_cast<std::size_t>(ClampDepth(depth) - 1)];
    }

    /**
     * @brief 全責務ファイルで共有するゲーム進行用乱数エンジンを返します。
     * @return プログラム内で1つだけ保持される乱数エンジンへの参照です。
     */
    inline std::mt19937& RuntimeRandomEngine()
    {
        // engine は engineを保持し、処理結果として呼び出し元へ返す。
        static std::mt19937 engine(std::random_device{}());
        return engine;
    }

    /**
     * @brief ゲーム進行用乱数と既存の標準乱数へ同じ生成元シードを設定します。
     * @param seed 64bitの生成シードです。
     */
    inline void SeedRuntimeRandom(unsigned long long seed)
    {
        // low は lowを保持し、srand に渡すときに使う。
        const unsigned int low = static_cast<unsigned int>(seed);
        // high は highを保持し、srand に渡すときに使う。
        const unsigned int high = static_cast<unsigned int>(seed >> 32);
        // sequence は sequenceを保持し、seed に渡すときに使う。
        std::seed_seq sequence = { low, high };
        RuntimeRandomEngine().seed(sequence);
        std::srand(low ^ high);
    }

    /**
     * @brief 共有乱数エンジンから指定範囲の浮動小数乱数を生成します。
     * @param minimum 生成範囲の下限です。
     * @param maximum 生成範囲の上限です。
     * @return 一様分布から生成した値です。
     */
    inline float RandomFloat(float minimum, float maximum)
    {
        /// @brief distributionを処理する。
        std::uniform_real_distribution<float> distribution(minimum, maximum);
        return distribution(RuntimeRandomEngine());
    }

    /**
     * @brief 共有乱数エンジンから指定範囲の整数乱数を生成します。
     * @param minimum 生成範囲の下限です。
     * @param maximum 生成範囲の上限です。
     * @return 両端を含む一様分布から生成した値です。
     */
    inline int RandomInt(int minimum, int maximum)
    {
        /// @brief distributionを処理する。
        std::uniform_int_distribution<int> distribution(minimum, maximum);
        return distribution(RuntimeRandomEngine());
    }

    /**
     * @brief UTF-8文字列をWindows API用のワイド文字列へ変換します。
     * @param text 変換するUTF-8文字列です。
     * @return 変換後の文字列です。空入力または変換失敗時は空文字列です。
     */
    inline std::wstring Utf8ToWide(const std::string& text)
    {
        if (text.empty()) return {};
        // length は MultiByteToWideChar から取得した 長さ。後続処理を続けられるか判定するために使う。
        const int length = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);

        if (length <= 1) return {};
        // result は 処理の途中結果を保持し、呼び出し元へ返す値を組み立てる。
        std::wstring result(static_cast<size_t>(length), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, &result[0], length);
        result.pop_back();
        return result;
    }

    /**
     * @brief ワイド文字列を保存・表示用のUTF-8文字列へ変換します。
     * @param text 変換するワイド文字列です。
     * @return 変換後の文字列です。空入力または変換失敗時は空文字列です。
     */
    inline std::string WideToUtf8(const std::wstring& text)
    {
        if (text.empty()) return {};
        // length は WideCharToMultiByte から取得した 長さ。後続処理を続けられるか判定するために使う。
        const int length = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, nullptr, 0, nullptr, nullptr);

        if (length <= 1) return {};
        // result は 処理の途中結果を保持し、呼び出し元へ返す値を組み立てる。
        std::string result(static_cast<size_t>(length), '\0');
        WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, &result[0], length, nullptr, nullptr);
        result.pop_back();
        return result;
    }

    /**
     * @brief 既定マップの解決先からNarakuプロジェクトルートを求めます。
     * @return 解決したプロジェクトルートです。判定不能時は空文字列です。
     */
    inline std::wstring GetNarakuProjectRoot()
    {
        // mapPath は ResolveMapPathForFileSystem から取得した マップ パス。処理結果として呼び出し元に返す。
        std::wstring mapPath = NarakuMap::ResolveMapPathForFileSystem(NarakuMap::GetDefaultMapPath());
        std::replace(mapPath.begin(), mapPath.end(), L'\\', L'/');
        // marker は markerを保持し、find に渡すときに使う。
        const std::wstring marker = L"/Assets/Maps/";
        // markerPos は find から取得した marker 位置。処理結果として呼び出し元に返す。
        const size_t markerPos = mapPath.find(marker);
        return markerPos == std::wstring::npos ? std::wstring() : mapPath.substr(0, markerPos);
    }

    /**
     * @brief 相対パスをNarakuプロジェクトルート基準のパスへ解決します。
     * @param path 解決する絶対または相対パスです。
     * @return 絶対パスはそのまま、相対パスはプロジェクトルートと結合して返します。
     */
    inline std::wstring ResolveProjectPath(const std::wstring& path)
    {
        if (path.size() >= 2 && path[1] == L':') return path;
        // root は GetNarakuProjectRoot から取得した root。処理結果として呼び出し元に返す。
        const std::wstring root = GetNarakuProjectRoot();

        if (root.empty()) return path;
        return root + L"/" + path;
    }

    /**
     * @brief 実行ディレクトリとプロジェクトルートの順にアセットパスを解決します。
     * @param path 解決するアセットパスです。
     * @return 実在する実行時パス、またはプロジェクトルート基準へ解決したパスです。
     */
    inline std::wstring ResolveRuntimeAssetPath(const std::wstring& path)
    {
        if (path.size() >= 2 && path[1] == L':') return path;
        if (::GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) return path;
        return ResolveProjectPath(path);
    }

    /**
     * @brief 簡易設定JSONから指定キーの有限な浮動小数値を読み取ります。
     * @param json 検索するJSON文字列です。
     * @param key 読み取るキー名です。
     * @param outValue 読取成功時に値を書き込む出力先です。
     * @return キーと有限値を読み取れた場合はtrueです。
     */
    inline bool TryReadJsonFloat(const std::string& json, const char* key, float& outValue)
    {
        // token は tokenを保持し、find に渡すときに使う。
        const std::string token = std::string("\"") + key + "\"";
        // keyPos は find から取得した キー 位置。後続処理を続けられるか判定するために使う。
        const std::size_t keyPos = json.find(token);

        if (keyPos == std::string::npos)
        {
            return false;
        }

        // colonPos は find から取得した colon 位置。後続処理を続けられるか判定するために使う。
        const std::size_t colonPos = json.find(':', keyPos + token.size());

        if (colonPos == std::string::npos)
        {
            return false;
        }

        // end は 終了を保持し、条件を満たすか判定するために使う。
        char* end = nullptr;
        // value は strtof から取得した 値。後続処理を続けられるか判定するために使う。
        const float value = std::strtof(json.c_str() + colonPos + 1, &end);

        if (end == json.c_str() + colonPos + 1 || !std::isfinite(value))
        {
            return false;
        }

        outValue = value;
        return true;
    }

    // 既存プロジェクトは固定FPS前提なので、1フレーム秒数も固定値で扱います。
    constexpr float kDt = 1.0f / fFPS;
    // ステップで進む距離です。
    constexpr float kStepDistance = 5.0f;
    // ステップの無敵時間です。
    constexpr float kStepInvincibleTime = 0.5f;
    // ステップ後に操作を戻すまでの硬直時間です。
    constexpr float kStepRecoveryTime = 0.5f;
    // 攻撃ボタンを押してから攻撃判定が出るまでの時間です。
    constexpr float kAttackStartup = 0.10f;
    // 攻撃判定が有効な時間です。
    constexpr float kAttackActive = 0.08f;
    // 攻撃判定後の硬直時間です。
    constexpr float kAttackRecovery = 0.16f;
    // kStandardStaminaConsumptionScale は k Standard スタミナ Consumption 倍率の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kStandardStaminaConsumptionScale = 0.25f;
    // kSurvivalConsumptionScale は k Survival Consumption 倍率の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kSurvivalConsumptionScale = 1.0f / 6.0f;
    // kAttackComboStepCount は k 攻撃 Combo ステップ 件数の固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kAttackComboStepCount = 3;
    // kAttackComboWindow は k 攻撃 Combo ウィンドウの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kAttackComboWindow = 0.45f;
    // kAttackStartupScales は k 攻撃 Startup Scalesの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kAttackStartupScales[kAttackComboStepCount] = { 1.0f, 0.8f, 1.4f };
    // kAttackActiveScales は k 攻撃 有効 Scalesの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kAttackActiveScales[kAttackComboStepCount] = { 1.0f, 1.0f, 1.25f };
    // kAttackRecoveryScales は k 攻撃 Recovery Scalesの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kAttackRecoveryScales[kAttackComboStepCount] = { 1.0f, 1.125f, 1.625f };
    // kAttackHitMomentRatios は k 攻撃 命中 Moment Ratiosの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kAttackHitMomentRatios[kAttackComboStepCount] = { 0.55f, 0.55f, 0.75f };
    // 採掘モーション完了までの時間です。
    constexpr float kMiningTime = 2.0f;
    // 現在層の上昇負荷が発症する累計上昇量です。
    constexpr float kUpperLoadLimit = 20.0f;
    // 上昇していない時に1秒あたり回復する上昇負荷ゲージ量です。
    constexpr float kUpperLoadRecoveryPerSecond = 1.0f;
    // kUpperLoadFifthDamageInterval は k Upper Load Fifth ダメージ Intervalの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kUpperLoadFifthDamageInterval = 1.0f;
    // 通常の最大重量です。100%以上でも歩けますが一部行動が制限されます。
    constexpr float kMaxWeight = 100.0f;
    // 拾える限界重量です。これを超える拾得は拒否します。
    constexpr float kPickupWeightLimit = 150.0f;
    // 敵の通常移動速度です。既定プレイヤー通常速度1.5m/sの50%です。
    constexpr float kEnemyWalkSpeed = 0.75f;
    // 敵の体当たり速度です。敵通常移動の3倍です。
    constexpr float kEnemyChargeSpeed = kEnemyWalkSpeed * 3.0f;
    // 敵が次の体当たりを開始するまでの間隔です。
    constexpr float kEnemyAttackInterval = 5.0f;
    // 敵の体当たり前予備動作時間です。
    constexpr float kEnemyTelegraphTime = 0.55f;
    // 敵の体当たり移動時間です。
    constexpr float kEnemyChargeTime = 0.45f;
    // kEnemyChargeStartSpeedScale は k 敵 Charge 開始 速度 倍率の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kEnemyChargeStartSpeedScale = 0.35f;
    // kEnemyChargeEndSpeedScale は k 敵 Charge 終了 速度 倍率の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kEnemyChargeEndSpeedScale = 1.65f;
    // 敵の体当たりが命中する距離です。
    constexpr float kEnemyHitRange = 0.45f;
    // 敵の体当たり命中時に押し出す距離です。
    constexpr float kKnockbackDistance = 1.5f;
    // ノックバックが続く時間です。
    constexpr float kKnockbackTime = 0.25f;
    // 採掘、ロープ、地面旧器に反応する距離です。
    constexpr float kInteractRange = 1.0f;
    // 落下中にロープをつかめる円柱状の判定半径です（直径1m）。
    constexpr float kFallingRopeGrabRadius = 0.5f;
    // 帰還地点に反応する距離です。
    constexpr float kReturnRange = 1.4f;
    // 未発見採掘ポイントを発見する距離です。
    constexpr float kDiscoverRange = 3.0f;
    // kNearbyMiningVisibleRange は k Nearby Mining 表示 範囲の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kNearbyMiningVisibleRange = 8.0f;
    // つるはし攻撃の射程です。
    constexpr float kAttackRange = 1.15f;
    // kAttackHitEffectFrameCount は k 攻撃 命中 Effect フレーム 件数の固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kAttackHitEffectFrameCount = 10;
    // kAttackHitEffectFrameTime は k 攻撃 命中 Effect フレーム 時間の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kAttackHitEffectFrameTime = 1.0f / 30.0f;
    // kAttackHitEffectDuration は k 攻撃 命中 Effect Durationを保持し、更新時の経過や発動の可否を判定するために使う。
    constexpr float kAttackHitEffectDuration = kAttackHitEffectFrameCount * kAttackHitEffectFrameTime;
    // kEnemyHpBarDuration は k 敵 HP Bar Durationを保持し、更新時の経過や発動の可否を判定するために使う。
    constexpr float kEnemyHpBarDuration = 3.0f;
    // kDamageNumberDuration は k ダメージ Number Durationを保持し、更新時の経過や発動の可否を判定するために使う。
    constexpr float kDamageNumberDuration = 1.0f;
    // kCharacterSpriteColumns は kCharacterSpriteColumnsの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kCharacterSpriteColumns = 9;
    // kCharacterSpriteRows は kCharacterSpriteRowsの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kCharacterSpriteRows = 7;
    // kPlayerMoveAnimationFps は k プレイヤー 移動 Animation Fpsの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kPlayerMoveAnimationFps = 10.0f;
    // kEnemyMoveAnimationFps は k 敵 移動 Animation Fpsの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kEnemyMoveAnimationFps = 8.0f;
    // kEnemyAttackAnimationFps は k 敵 攻撃 Animation Fpsの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kEnemyAttackAnimationFps = 16.0f;
    // kIdleDownFrames は kIdleDownFramesの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kIdleDownFrames[] = { 0, 1, 2, 3 };
    // kIdleDownRightFrames は kIdleDownRightFramesの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kIdleDownRightFrames[] = { 4, 5, 6, 7 };
    // kIdleRightFrames は kIdleRightFramesの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kIdleRightFrames[] = { 8, 9, 10, 11 };
    // kIdleRightUpFrames は kIdleRightUpFramesの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kIdleRightUpFrames[] = { 12, 13, 14, 15 };
    // kIdleUpFrames は kIdleUpFramesの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kIdleUpFrames[] = { 16, 17, 18, 19 };
    // kMoveDownFrames は k 移動 Down Framesの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kMoveDownFrames[] = { 20, 21, 22, 23, 24, 25, 26, 27 };
    // kMoveDownRightFrames は k 移動 Down Right Framesの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kMoveDownRightFrames[] = { 28, 29, 30, 31, 32, 33, 34, 35 };
    // kMoveRightFrames は k 移動 Right Framesの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kMoveRightFrames[] = { 36, 37, 38, 39, 40, 41, 42, 43 };
    // kMoveRightUpFrames は k 移動 Right Up Framesの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kMoveRightUpFrames[] = { 53, 54, 55, 56, 57, 58, 59 };
    // kMoveUpFrames は k 移動 Up Framesの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kMoveUpFrames[] = { 44, 45, 46, 47, 48, 49, 50, 51 };

    struct CharacterFrameSequence
    {
        const int* frames = nullptr;
        /// count は 件数を保持し、関連する処理で状態や値を参照するために使う。
        int count = 0;
        /// mirror は mirrorのフラグ。判定結果として呼び出し元に返す。
        bool mirror = false;
    };

    /**
     * @brief 画面上の移動方向と移動状態からプレイヤーのアニメーション列を選択します。
     * @param screenRight 画面右方向の移動成分です。
     * @param screenUp 画面上方向の移動成分です。
     * @param moving 移動アニメーションを選ぶ場合はtrueです。
     * @return 使用するフレーム列、枚数、左右反転状態です。
     */
    inline CharacterFrameSequence GetCharacterFrameSequence(
        float screenRight,
        float screenUp,
        bool moving)
    {
        // kPi は kPiの固定値。分岐する境界の判定に使う。
        constexpr float kPi = 3.14159265358979323846f;
        // directionAngle は atan2 から取得した 方向 角度。後続処理を続けられるか判定するために使う。
        const float directionAngle = std::atan2(std::fabs(screenRight), screenUp);
        // mirror は mirrorのフラグ。判定結果として呼び出し元に返す。
        const bool mirror = screenRight < 0.0f;

        // 条件 (directionAngle < kPi * 0.125f) を確認する。
        if (directionAngle < kPi * 0.125f)
        {
            return moving
                ? CharacterFrameSequence{ kMoveUpFrames, 8, false }
                : CharacterFrameSequence{ kIdleUpFrames, 4, false };
        }

        if (directionAngle < kPi * 0.375f)
        {
            return moving
                ? CharacterFrameSequence{ kMoveRightUpFrames, 7, mirror }
                : CharacterFrameSequence{ kIdleRightUpFrames, 4, mirror };
        }

        if (directionAngle < kPi * 0.625f)
        {
            return moving
                ? CharacterFrameSequence{ kMoveRightFrames, 8, mirror }
                : CharacterFrameSequence{ kIdleRightFrames, 4, mirror };
        }

        if (directionAngle < kPi * 0.875f)
        {
            return moving
                ? CharacterFrameSequence{ kMoveDownRightFrames, 8, mirror }
                : CharacterFrameSequence{ kIdleDownRightFrames, 4, mirror };
        }

        return moving
            ? CharacterFrameSequence{ kMoveDownFrames, 8, false }
            : CharacterFrameSequence{ kIdleDownFrames, 4, false };
    }

    // kJumpEffectColumns は kJumpEffectColumnsの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kJumpEffectColumns = 4;
    // kJumpEffectRows は kJumpEffectRowsの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kJumpEffectRows = 2;
    // kJumpEffectFrameCount は k Jump Effect フレーム 件数の固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kJumpEffectFrameCount = kJumpEffectColumns * kJumpEffectRows;
    // kJumpEffectFrameTime は k Jump Effect フレーム 時間の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kJumpEffectFrameTime = 1.0f / 12.0f;
    // kJumpEffectDuration は kJumpEffectDurationを保持し、更新時の経過や発動の可否を判定するために使う。
    constexpr float kJumpEffectDuration = kJumpEffectFrameCount * kJumpEffectFrameTime;
    // kCameraShakeDuration は k カメラ Shake Durationを保持し、更新時の経過や発動の可否を判定するために使う。
    constexpr float kCameraShakeDuration = 0.24f;
    // kCameraShakeAmplitude は k カメラ Shake Amplitudeの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kCameraShakeAmplitude = 0.18f;
    // kSkySphereRadius は k Sky Sphere 半径の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kSkySphereRadius = 180.0f;
    /** @brief 探索カメラの注視点からの固定距離です。 */
    constexpr float kCameraDefaultDistance = 13.8564f;
    /** @brief カメラ仰角の下限（真横を0度、真上を90度）です。 */
    constexpr float kCameraMinPitchDegrees = 1.0f;
    // kCameraMaxPitchDegrees は k カメラ 最大 上下角 Degreesの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kCameraMaxPitchDegrees = 89.0f;
    // kCameraDefaultMinPitchDegrees は k カメラ 既定 最小 上下角 Degreesの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kCameraDefaultMinPitchDegrees = 10.0f;
    // kCameraDefaultMaxPitchDegrees は k カメラ 既定 最大 上下角 Degreesの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kCameraDefaultMaxPitchDegrees = 60.0f;
    // kCameraMinDistance は k カメラ 最小 距離の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kCameraMinDistance = 6.0f;
#if defined(NARAKU_EDITOR_BUILD)
    // kCameraMaxDistance は k カメラ 最大 距離の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kCameraMaxDistance = 120.0f;
#else
    // kCameraMaxDistance は k カメラ 最大 距離の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kCameraMaxDistance = kCameraDefaultDistance;
#endif
    // kMapGenerationMaxAttempts は k マップ Generation 最大 Attemptsの固定値。対応する処理の既定値や計算の基準にする。
    constexpr int kMapGenerationMaxAttempts = 5;
    // kLayerTransitionDuration は k レイヤー Transition Durationを保持し、更新時の経過や発動の可否を判定するために使う。
    constexpr float kLayerTransitionDuration = 1.5f;
    // kLayerTransitionHeight は k レイヤー Transition 高さの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kLayerTransitionHeight = 6.0f;
    // kScreenFadeDuration は kScreenFadeDurationを保持し、更新時の経過や発動の可否を判定するために使う。
    constexpr float kScreenFadeDuration = 0.4f;
    // kCompassRadius は k Compass 半径の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kCompassRadius = 30.0f;
    // kCompassMargin は kCompassMarginの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kCompassMargin = 12.0f;
    // kCompassLineThickness は kCompassLineThicknessの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kCompassLineThickness = 1.5f;
    // kCompassLinePadding は kCompassLinePaddingの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kCompassLinePadding = 2.0f;
    // kCompassLabelDistance は k Compass Label 距離の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kCompassLabelDistance = 8.0f;
    // kCompassDirectionLabels は k Compass 方向 Labelsを保持し、関連する処理で状態や値を参照するために使う。
    const char* const kCompassDirectionLabels[] = { u8"北", u8"南", u8"東", u8"西" };
    // Shiftをこの秒数以上押し続けたら走り扱いにします。
    constexpr float kShiftRunThreshold = 0.18f;
    // 通常歩行で乗り越えられる上り段差です。
    constexpr float kMaxWalkClimbHeight = 0.55f;
    // 通常歩行でそのまま降りられる下り段差です。これを超える下りは落下可属性が必要です。
    constexpr float kMaxWalkDropHeight = 0.80f;
    // 歩行移動後に地面へ即吸着せず、そのまま落下へ移る下り落差です。
    constexpr float kAutoFallStartHeight = 0.90f;
    // 崖境界セルで通常歩行を止める下り段差です。
    constexpr float kCliffEdgeBlockDropHeight = 0.20f;
    // 危険地形の継続ダメージ間隔です。
    constexpr float kHazardTickInterval = 0.50f;
    // 危険地形1回ぶんのダメージです。
    constexpr float kHazardDamage = 5.0f;
    // 斜面移動時に経路を分割する1区間の基準長です。
    constexpr float kSlopeMoveSampleStep = 0.25f;
    // セル境界の浮動小数誤差で通行不可になりにくくするための許容値です。
    constexpr float kSlopeHeightTolerance = 0.03f;
    // 歩行不可セルから脱出できない場合に安全地点へ戻すまでの時間です。
    constexpr float kBlockedCellReturnTime = 5.0f;
    // 湖へ落下したと判定する地表からの距離です。
    constexpr float kLakeFallDepth = 1.0f;
    // 湖へ落下した時に失う最大HP割合です。
    constexpr float kLakeFallDamageRatio = 0.15f;
    // 軽い落下で発生する着地硬直時間です。
    constexpr float kLandingRecoveryLight = 0.14f;
    // 中程度の落下で発生する着地硬直時間です。
    constexpr float kLandingRecoveryMedium = 0.24f;
    // 重い落下で発生する着地硬直時間です。
    constexpr float kLandingRecoveryHeavy = 0.38f;

    // プロトタイプで使う4級旧器名です。コード側では文字化け回避のため英字にしています。
    constexpr const char* kRelicNames[] =
    {
        u8"錆びた輪",
        u8"欠けた歯車",
        u8"古びた留め具",
        u8"音のしない鈴",
        u8"黒ずんだ皿片",
        u8"ひび入り硝子",
        u8"曲がった鍵片",
        u8"くすんだ小筒"
    };
}
