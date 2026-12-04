#pragma once

#include <string>
#include <vector>

namespace NarakuCombat
{
    enum class UserKind { Player, Enemy };
    enum class PresentationKind { WeaponTransform, SpriteSequence, ModelAnimation };
    enum class DataType { All, Attack, Movement, Guard, Invincible };
    enum class PhaseType { Startup, Attack, Gap, Recovery, Invincible };

    struct Vec3
    {
        /// x は X座標を保持し、関連する処理で状態や値を参照するために使う。
        float x = 0.0f;
        /// y は Y座標を保持し、関連する処理で状態や値を参照するために使う。
        float y = 0.0f;
        /// z は Z座標を保持し、関連する処理で状態や値を参照するために使う。
        float z = 0.0f;
    };

    struct TransformKey
    {
        /// frame は フレームを保持し、関連する処理で状態や値を参照するために使う。
        int frame = 0;
        /// position は 位置を保持し、関連する処理で状態や値を参照するために使う。
        Vec3 position;
        Vec3 rotationDegrees;
        /// scale は 倍率を保持し、関連する処理で状態や値を参照するために使う。
        Vec3 scale = { 1.0f, 1.0f, 1.0f };
    };

    struct HitboxKey
    {
        /// frame は フレームを保持し、関連する処理で状態や値を参照するために使う。
        int frame = 0;
        /// center は 中心を保持し、関連する処理で状態や値を参照するために使う。
        Vec3 center;
        /// size は サイズを保持し、関連する処理で状態や値を参照するために使う。
        Vec3 size = { 1.0f, 1.0f, 1.0f };
    };

    struct FrameKey
    {
        /// frame は フレームを保持し、関連する処理で状態や値を参照するために使う。
        int frame = 0;
        HitboxKey hurtbox;
        /// attackBox は 攻撃 Boxを保持し、関連する処理で状態や値を参照するために使う。
        HitboxKey attackBox;
    };

    struct Phase
    {
        PhaseType type = PhaseType::Startup;
        int frames = 1;
        HitboxKey hurtbox;
        /// hasAttackBox は has 攻撃 Boxのフラグ。対象の状態を表すために使う。
        bool hasAttackBox = false;
        /// attackBox は 攻撃 Boxを保持し、関連する処理で状態や値を参照するために使う。
        HitboxKey attackBox;
        /// keys は keysの一覧。対応する要素を取り出すときや順番に処理するときに使う。
        std::vector<FrameKey> keys;
    };

    struct FrameState
    {
        /// phaseIndex は phase インデックスを保持し、一覧から対象を特定するために使う。
        int phaseIndex = -1;
        HitboxKey hurtbox;
        /// attackBox は 攻撃 Boxを保持し、関連する処理で状態や値を参照するために使う。
        HitboxKey attackBox;
        /// hasAttackBox は has 攻撃 Boxのフラグ。対象の状態を表すために使う。
        bool hasAttackBox = false;
        /// invincible は invincibleのフラグ。対象の状態を表すために使う。
        bool invincible = false;
    };

    struct ModelDefinition
    {
        /// sourcePath は 元 パスを保持し、関連する処理で状態や値を参照するために使う。
        std::string sourcePath;
        /// id は IDを保持し、関連する処理で状態や値を参照するために使う。
        std::string id;
        /// filePath は ファイル パスを保持し、関連する処理で状態や値を参照するために使う。
        std::string filePath;
        /// scale は 倍率を保持し、関連する処理で状態や値を参照するために使う。
        float scale = 1.0f;
        /// zFlip は Z座標 Flipのフラグ。対象の状態を表すために使う。
        bool zFlip = true;
    };

    struct AttackDefinition
    {
        /// sourcePath は 元 パスを保持し、関連する処理で状態や値を参照するために使う。
        std::string sourcePath;
        /// id は IDを保持し、関連する処理で状態や値を参照するために使う。
        std::string id;
        /// displayName は display 名前を保持し、関連する処理で状態や値を参照するために使う。
        std::string displayName;
        UserKind userKind = UserKind::Player;
        /// userId は user IDを保持し、関連する処理で状態や値を参照するために使う。
        std::string userId;
        PresentationKind presentation = PresentationKind::WeaponTransform;
        /// modelId は モデル IDを保持し、関連する処理で状態や値を参照するために使う。
        std::string modelId;
        /// animationPath は animation パスを保持し、関連する処理で状態や値を参照するために使う。
        std::string animationPath;
        std::string animationClip;
        /// spriteStartFrame は sprite 開始 フレームを保持し、関連する処理で状態や値を参照するために使う。
        int spriteStartFrame = 0;
        /// spriteFrameCount は sprite フレーム 件数を保持し、処理対象の数や範囲を決めるために使う。
        int spriteFrameCount = 1;
        int totalFrames = 30;
        int framesPerSecond = 30;
        /// dataType は データ Typeを保持し、関連する処理で状態や値を参照するために使う。
        DataType dataType = DataType::All;
        /// completed は completedのフラグ。対象の状態を表すために使う。
        bool completed = false;
        /// defaultHurtbox は 既定 Hurtboxを保持し、関連する処理で状態や値を参照するために使う。
        HitboxKey defaultHurtbox = { 0, { 0.0f, 0.7f, 0.0f }, { 0.3f, 0.7f, 0.3f } };
        /// phases は phasesの一覧。対応する要素を取り出すときや順番に処理するときに使う。
        std::vector<Phase> phases;
        /// telegraphStartFrame は telegraph 開始 フレームを保持し、関連する処理で状態や値を参照するために使う。
        int telegraphStartFrame = 0;
        /// attackStartFrame は 攻撃 開始 フレームを保持し、関連する処理で状態や値を参照するために使う。
        int attackStartFrame = 5;
        /// attackEndFrame は 攻撃 終了 フレームを保持し、関連する処理で状態や値を参照するために使う。
        int attackEndFrame = 10;
        /// parryStartFrame は parry 開始 フレームを保持し、関連する処理で状態や値を参照するために使う。
        int parryStartFrame = -1;
        /// parryEndFrame は parry 終了 フレームを保持し、関連する処理で状態や値を参照するために使う。
        int parryEndFrame = -1;
        /// movementStartFrame は movement 開始 フレームを保持し、関連する処理で状態や値を参照するために使う。
        int movementStartFrame = -1;
        /// movementEndFrame は movement 終了 フレームを保持し、関連する処理で状態や値を参照するために使う。
        int movementEndFrame = -1;
        /// turnStartFrame は turn 開始 フレームを保持し、関連する処理で状態や値を参照するために使う。
        int turnStartFrame = -1;
        /// turnEndFrame は turn 終了 フレームを保持し、関連する処理で状態や値を参照するために使う。
        int turnEndFrame = -1;
        /// comboInputStartFrame は combo 入力 開始 フレームを保持し、関連する処理で状態や値を参照するために使う。
        int comboInputStartFrame = -1;
        /// comboInputEndFrame は combo 入力 終了 フレームを保持し、関連する処理で状態や値を参照するために使う。
        int comboInputEndFrame = -1;
        /// dodgeCancelStartFrame は dodge Cancel 開始 フレームを保持し、関連する処理で状態や値を参照するために使う。
        int dodgeCancelStartFrame = -1;
        /// dodgeCancelEndFrame は dodge Cancel 終了 フレームを保持し、関連する処理で状態や値を参照するために使う。
        int dodgeCancelEndFrame = -1;
        /// nextAttackId は 次 攻撃 IDを保持し、関連する処理で状態や値を参照するために使う。
        std::string nextAttackId;
        /// damageMultiplier は ダメージ Multiplierを保持し、関連する処理で状態や値を参照するために使う。
        float damageMultiplier = 1.0f;
        float knockback = 0.0f;
        /// staminaCost は スタミナ Costを保持し、関連する処理で状態や値を参照するために使う。
        float staminaCost = 0.0f;
        /// cooldownSeconds は cooldownSecondsを保持し、更新時の経過や発動の可否を判定するために使う。
        float cooldownSeconds = 0.0f;
        /// piercesWalls は piercesWallsのフラグ。対象の状態を表すために使う。
        bool piercesWalls = true;
        /// piercesEnemies は pierces 敵一覧のフラグ。対象の状態を表すために使う。
        bool piercesEnemies = true;
        /// singleHitPerTarget は single 命中 Per 対象のフラグ。対象の状態を表すために使う。
        bool singleHitPerTarget = true;
        /// transformKeys は transformKeysの一覧。対応する要素を取り出すときや順番に処理するときに使う。
        std::vector<TransformKey> transformKeys;
        /// hitboxKeys は hitboxKeysの一覧。対応する要素を取り出すときや順番に処理するときに使う。
        std::vector<HitboxKey> hitboxKeys;
    };

    struct Catalog
    {
        /// models は modelsの一覧。対応する要素を取り出すときや順番に処理するときに使う。
        std::vector<ModelDefinition> models;
        /// attacks は attacksの一覧。対応する要素を取り出すときや順番に処理するときに使う。
        std::vector<AttackDefinition> attacks;
    };

    /// @brief Catalogを読み込む。
    bool LoadCatalog(const std::string& directory, Catalog& outCatalog, std::string* error = nullptr);
    /// @brief モデルを保存する。
    bool SaveModel(const std::string& path, const ModelDefinition& value, std::string* error = nullptr);
    /// @brief 攻撃を保存する。
    bool SaveAttack(const std::string& path, const AttackDefinition& value, std::string* error = nullptr);
    /// @brief モデルを読み込む。
    bool LoadModel(const std::string& path, ModelDefinition& outValue, std::string* error = nullptr);
    /// @brief 攻撃を読み込む。
    bool LoadAttack(const std::string& path, AttackDefinition& outValue, std::string* error = nullptr);
    /// @brief Validateを処理する。
    std::vector<std::string> Validate(const Catalog& catalog);
    const ModelDefinition* FindModel(const Catalog& catalog, const std::string& id);
    const AttackDefinition* FindAttack(const Catalog& catalog, const std::string& id);
    /// @brief Evaluate 変換を処理する。
    TransformKey EvaluateTransform(const AttackDefinition& attack, float frame);
    /// @brief EvaluateHitboxを処理する。
    HitboxKey EvaluateHitbox(const AttackDefinition& attack, float frame);
    /// @brief Evaluate フレームを処理する。
    FrameState EvaluateFrame(const AttackDefinition& attack, float frame);
    /// @brief PhaseFramesを処理する。
    int PhaseFrames(const AttackDefinition& attack);
    /// @brief ResizeTimelineを処理する。
    void ResizeTimeline(AttackDefinition& attack, int frames);
    /// @brief Warningsを保存する。
    std::vector<std::string> SaveWarnings(const AttackDefinition& attack);
    /// @brief BoxesOverlap の条件を判定して結果を返す。
    bool BoxesOverlap(const HitboxKey& a, const Vec3& positionA, float yawA,
        const HitboxKey& b, const Vec3& positionB, float yawB);
}
