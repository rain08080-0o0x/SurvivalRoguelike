// Naraku マップ データに関する宣言と定義をまとめる。
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace NarakuMap
{
    /** @brief プレイヤーと敵が歩行できる最大斜度（度）です。 */
    constexpr float MaximumWalkableSlopeDegrees = 35.0f;

    /**
     * @brief XZ 平面上の座標を表します。
     */
    struct Vec2
    {
        /** @brief X 方向の座標値です。 */
        float x = 0.0f;

        /** @brief Z 方向の座標値です。 */
        float z = 0.0f;
    };

    /**
     * @brief レイヤーに属する点オブジェクトの共通情報です。
     * @details
     * 開始地点、帰還地点、将来のスポーン地点など、
     * 「どのレイヤーのどこにあるか」を持つ軽量なポイント情報として使います。
     */
    struct LayerPoint
    {
        /** @brief ポイントの XZ 座標です。 */
        Vec2 xz;

        /** @brief ポイントが属するレイヤー ID です。 */
        int layerId = 0;
    };

    /**
     * @brief 1 マス単位の地形セルに付与する属性フラグです。
     * @details
     * 複数の属性をビットフラグとして同時に持てます。
     */
    enum CellAttributeFlags : std::uint32_t
    {
        /** @brief 属性なしです。 */
        CellAttributeNone = 0u,

        /** @brief このセルを歩行不可として扱います。 */
        CellAttributeBlocked = 1u << 0,

        /** @brief 崖境界セルとして扱い、境界表示にも使います。 */
        CellAttributeCliffEdge = 1u << 1,

        /** @brief 落下可能セルとして扱います。 */
        CellAttributeDropAllowed = 1u << 2,

        /** @brief ロープ接続候補セルとして扱います。 */
        CellAttributeRopeAnchor = 1u << 3,

        /** @brief 危険地形セルとして扱います。 */
        CellAttributeHazard = 1u << 4,

        /** @brief 削除済みセルとして扱い、描画と床判定から除外します。 */
        CellAttributeRemoved = 1u << 5,

        /** @brief 浅い溜りとして扱います。 */
        CellAttributeWaterPuddle = 1u << 6,

        /** @brief 歩行可能な池として扱います。 */
        CellAttributeWaterPond = 1u << 7,

        /** @brief 進入できない湖として扱います。 */
        CellAttributeWaterLake = 1u << 8,

        /** @brief 通行は可能ですが通常の敵生成候補から除外します。 */
        CellAttributeEnemySpawnBlocked = 1u << 9,

        /** @brief 地面を描画せず段階落下判定を行う穴です。 */
        CellAttributeHole = 1u << 10,
    };

    /**
     * @brief 1 枚分のグリッド地形レイヤーです。
     * @details
     * layerDepth が層としての深度、heights が頂点ごとの相対高さです。
     * cellAttributeFlags は各セルの属性を保持し、visible / locked はエディタの表示制御に使います。
     */
    struct TerrainLayer
    {
        /** @brief レイヤー固有の ID です。 */
        int id = 0;

        /** @brief レイヤー中心の XZ 座標です。 */
        Vec2 center;

        /** @brief 層としての深度値です。大きいほど下層を表します。 */
        float layerDepth = 0.0f;

        /** @brief この床レイヤーの基準ワールドYです。 */
        float baseWorldY = 0.0f;

        /** @brief X 方向の頂点数です。 */
        int gridWidth = 0;

        /** @brief Z 方向の頂点数です。 */
        int gridHeight = 0;

        /** @brief 1 セルの大きさです。 */
        float cellSize = 1.0f;

        /** @brief レイヤー単位で選ぶ地面テクスチャ ID です。 */
        int groundTextureId = 0;

        /** @brief エディタ上でこのレイヤーを表示するかどうかです。 */
        bool visible = true;

        /** @brief エディタ上でこのレイヤーを編集ロックするかどうかです。 */
        bool locked = false;

        /** @brief 接続先を先行表示するだけの当たり判定を持たない床ならtrueです。 */
        bool previewOnly = false;

        /** @brief 頂点ごとの Y 相対高さです。サイズは gridWidth * gridHeight です。 */
        std::vector<float> heights;

        /** @brief 頂点が有効かどうかです。1 は有効、0 は削除済み頂点を表します。 */
        std::vector<std::uint8_t> vertexEnabled;

        /** @brief セルごとの属性フラグです。サイズは (gridWidth - 1) * (gridHeight - 1) です。 */
        std::vector<std::uint32_t> cellAttributeFlags;

        /** @brief セルごとの地面テクスチャIDです。空の場合はgroundTextureIdを使用します。 */
        std::vector<int> cellGroundTextureIds;
    };

    /**
     * @brief 上層と下層をつなぐロープ配置情報です。
     */
    struct RopePoint
    {
        /** @brief ロープ上端の XZ 座標です。 */
        Vec2 topXZ;

        /** @brief ロープ下端の XZ 座標です。 */
        Vec2 bottomXZ;

        /** @brief 上側に接続するレイヤー ID です。 */
        int topLayerId = 0;

        /** @brief 下側に接続するレイヤー ID です。 */
        int bottomLayerId = 0;
    };

    /** @brief 高さが揃った床レイヤー同士の徒歩接続です。 */
    struct FloorWalkConnection
    {
        Vec2 fromXZ;
        Vec2 toXZ;
        /// fromLayerId は from レイヤー IDを保持し、関連する処理で状態や値を参照するために使う。
        int fromLayerId = 0;
        /// toLayerId は to レイヤー IDを保持し、関連する処理で状態や値を参照するために使う。
        int toLayerId = 0;
    };

    /**
     * @brief レイヤー上に置く採掘ポイント情報です。
     * @details
     * visualType や discovered に加えて、採掘物名や有効状態などの編集情報も持ちます。
     */
    struct MiningPoint
    {
        /** @brief 採掘ポイントの XZ 座標です。 */
        Vec2 xz;

        /** @brief 所属するレイヤー ID です。 */
        int layerId = 0;

        /** @brief 見た目種別です。 */
        int visualType = 0;

        /** @brief 初期状態で発見済みとして扱うかどうかです。 */
        bool discovered = false;

        /** @brief この採掘ポイントを有効として扱うかどうかです。 */
        bool enabled = true;

        /** @brief 再出現候補ポイントとして扱うかどうかです。 */
        bool respawnCandidate = false;

        /** @brief 採掘時に得られる旧器名や識別名です。 */
        std::string relicName;
    };

    /** @brief 生成済みマップ上の釣り地点です。 */
    struct FishingPoint
    {
        Vec2 xz;
        /// layerId は レイヤー IDを保持し、関連する処理で状態や値を参照するために使う。
        int layerId = 0;
        /// lake は lakeのフラグ。対象の状態を表すために使う。
        bool lake = false;
        /// id は IDを保持し、関連する処理で状態や値を参照するために使う。
        std::string id;
    };

    /** @brief 生成エリア内に配置された層入口または層出口です。 */
    struct LayerGatePoint
    {
        /// isEntry は isEntryのフラグ。対象の状態を表すために使う。
        bool isEntry = false;
        /// ropeXZ は ロープ XZを保持し、関連する処理で状態や値を参照するために使う。
        Vec2 ropeXZ;
        Vec2 loadXZ;
        /// layerId は レイヤー IDを保持し、関連する処理で状態や値を参照するために使う。
        int layerId = 0;
    };

    enum class BaseType
    {
        SecondBase,
        ForwardBase,
    };

    /** @brief 生成マップ上の拠点中心と占有セル数です。 */
    struct BasePoint
    {
        BaseType type = BaseType::SecondBase;
        Vec2 xz;
        /// layerId は レイヤー IDを保持し、関連する処理で状態や値を参照するために使う。
        int layerId = 0;
        int footprintCells = 2;
        /// modelOffsetX は モデル オフセット X座標を保持し、関連する処理で状態や値を参照するために使う。
        float modelOffsetX = 0.0f;
        /// modelOffsetY は モデル オフセット Y座標を保持し、関連する処理で状態や値を参照するために使う。
        float modelOffsetY = 0.0f;
        /// modelOffsetZ は モデル オフセット Z座標を保持し、関連する処理で状態や値を参照するために使う。
        float modelOffsetZ = 0.0f;
    };

    /** @brief 生成マップ上へ配置する環境モデル情報です。 */
    struct EnvironmentObject
    {
        /** @brief 環境モデル登録簿のモデルIDです。 */
        std::string modelId;

        /** @brief 配置先のワールドXZ座標です。 */
        Vec2 xz;

        /** @brief 所属する地形レイヤーIDです。 */
        int layerId = 0;

        /** @brief モデルへ適用する軸別倍率です。 */
        float scaleX = 1.0f;
        /// scaleY は 倍率 Y座標を保持し、関連する処理で状態や値を参照するために使う。
        float scaleY = 1.0f;
        /// scaleZ は 倍率 Z座標を保持し、関連する処理で状態や値を参照するために使う。
        float scaleZ = 1.0f;
        /// offsetY は オフセット Y座標を保持し、関連する処理で状態や値を参照するために使う。
        float offsetY = 0.0f;
        /** @brief falseの場合は地形高の代わりにworldYを使い、offsetYを加算します。 */
        bool followTerrain = true;
        /// worldY は world Y座標を保持し、関連する処理で状態や値を参照するために使う。
        float worldY = 0.0f;
        int rotationQuarterTurns = 0;
        /// footprintAnchored は footprintAnchoredのフラグ。対象の状態を表すために使う。
        bool footprintAnchored = false;
        /// pointLightEnabled は 地点 光 有効のフラグ。対象の状態を表すために使う。
        bool pointLightEnabled = false;
        /// pointLightOffsetY は 地点 光 オフセット Y座標を保持し、関連する処理で状態や値を参照するために使う。
        float pointLightOffsetY = 1.0f;
        /// pointLightColorR は 地点 光 色 Rを保持し、関連する処理で状態や値を参照するために使う。
        float pointLightColorR = 1.0f;
        /// pointLightColorG は 地点 光 色 Gを保持し、関連する処理で状態や値を参照するために使う。
        float pointLightColorG = 0.55f;
        /// pointLightColorB は 地点 光 色 Bを保持し、関連する処理で状態や値を参照するために使う。
        float pointLightColorB = 0.20f;
        /// pointLightIntensity は 地点 光 Intensityを保持し、関連する処理で状態や値を参照するために使う。
        float pointLightIntensity = 1.0f;
        /// pointLightRange は 地点 光 範囲を保持し、関連する処理で状態や値を参照するために使う。
        float pointLightRange = 8.0f;
    };

    enum class CollisionBoxRole { Solid, Floor, Wall, Ceiling };

    /** @brief マップ内の独立したボックスです。座標・寸法はワールド単位、回転はY軸の度数です。 */
    struct CollisionBox
    {
        /// id は IDを保持し、関連する処理で状態や値を参照するために使う。
        std::string id;
        /// centerX は 中心 X座標を保持し、関連する処理で状態や値を参照するために使う。
        float centerX = 0.0f;
        /// centerY は 中心 Y座標を保持し、関連する処理で状態や値を参照するために使う。
        float centerY = 0.0f;
        /// centerZ は 中心 Z座標を保持し、関連する処理で状態や値を参照するために使う。
        float centerZ = 0.0f;
        /// sizeX は サイズ X座標を保持し、関連する処理で状態や値を参照するために使う。
        float sizeX = 1.0f;
        /// sizeY は サイズ Y座標を保持し、関連する処理で状態や値を参照するために使う。
        float sizeY = 1.0f;
        /// sizeZ は サイズ Z座標を保持し、関連する処理で状態や値を参照するために使う。
        float sizeZ = 1.0f;
        /// rotationYDegrees は rotation Y座標 Degreesを保持し、関連する処理で状態や値を参照するために使う。
        float rotationYDegrees = 0.0f;
        CollisionBoxRole role = CollisionBoxRole::Solid;
    };

    /**
     * @brief マップ検証時に返すエラー / 警告情報です。
     */
    struct ValidationIssue
    {
        /**
         * @brief 検証メッセージの重大度です。
         */
        enum Severity
        {
            /** @brief 注意扱いの警告です。 */
            Warning = 0,
            /** @brief 実行に影響するエラーです。 */
            Error,
        };

        /** @brief 重大度です。 */
        Severity severity = Warning;

        /** @brief ユーザーへ表示するメッセージです。 */
        std::string message;
    };

    /**
     * @brief 奈落塔用のマップ全体データです。
     */
    struct MapData
    {
        /** @brief 地形レイヤー一覧です。 */
        std::vector<TerrainLayer> terrainLayers;

        /** @brief ロープ一覧です。 */
        std::vector<RopePoint> ropes;

        /** @brief 異なる床レイヤー間の徒歩接続です。 */
        std::vector<FloorWalkConnection> floorWalkConnections;

        /** @brief 採掘ポイント一覧です。 */
        std::vector<MiningPoint> miningPoints;

        /** @brief 釣り地点一覧です。 */
        std::vector<FishingPoint> fishingPoints;

        /** @brief 別エリアとの昇降に使う層間口一覧です。 */
        std::vector<LayerGatePoint> layerGates;

        /** @brief 編集ピースの拠点属性から生成した拠点一覧です。 */
        std::vector<BasePoint> bases;

        /** @brief 小ステージから統合された環境オブジェクト一覧です。 */
        std::vector<EnvironmentObject> environmentObjects;
        /// collisionBoxes は 衝突判定 Boxesの一覧。対応する要素を取り出すときや順番に処理するときに使う。
        std::vector<CollisionBox> collisionBoxes;

        /** @brief プレイヤー開始地点です。 */
        LayerPoint playerStartPoint;

        /** @brief 帰還地点です。 */
        LayerPoint returnPoint;

        /** @brief 歩行中にこの下り落差以上を踏み越えたら落下状態へ移る閾値です。 */
        float autoFallStartHeight = 0.90f;

        /** @brief 3x3マップなどに連結配置された小ステージ(ピース)の名前一覧です。 */
        std::vector<std::string> pieceNames;
    };

    /** @brief プロジェクトルート基準の既定マップ JSON 相対パスを返します。 */
    const wchar_t* GetDefaultMapPath();

    /** @brief 現在の編集対象 / 実行対象として使うマップ JSON 相対パスを返します。 */
    const wchar_t* GetCurrentMapPath();

    /**
     * @brief 現在の編集対象 / 実行対象として使うマップ JSON 相対パスを更新します。
     * @details
     * 絶対パスや危険な相対パスが渡された場合でも、ファイル名だけを利用して
     * Assets/Maps 配下の相対パスへ正規化します。
     */
    void SetCurrentMapPath(const wchar_t* path);

    /**
     * @brief マップ相対パスを実ファイルアクセス用の絶対パスへ解決します。
     * @param path プロジェクトルート基準の相対パス、または外部から渡された候補パスです。
     * @return 実際の保存/読込に使う絶対パスを返します。
     */
    std::wstring ResolveMapPathForFileSystem(const wchar_t* path);

    /** @brief エディタ起動時に使う既定マップデータを作成します。 */
    MapData CreateDefaultMap();

    /** @brief レイヤーの高さ配列サイズを gridWidth * gridHeight に揃えます。 */
    void EnsureLayerHeights(TerrainLayer& layer);

    /** @brief レイヤーの頂点有効配列サイズを gridWidth * gridHeight に揃えます。 */
    void EnsureLayerVertexEnabled(TerrainLayer& layer);

    /** @brief レイヤーのセル属性配列サイズを (gridWidth - 1) * (gridHeight - 1) に揃えます。 */
    void EnsureLayerCellAttributes(TerrainLayer& layer);

    /** @brief レイヤーのセル別地面テクスチャ配列をグリッドへ揃えます。 */
    void EnsureLayerCellGroundTextures(TerrainLayer& layer);

    /** @brief 指定頂点の高さを返します。範囲外なら 0 を返します。 */
    float GetVertexHeight(const TerrainLayer& layer, int gridX, int gridZ);

    /** @brief 指定頂点の高さを設定します。 */
    void SetVertexHeight(TerrainLayer& layer, int gridX, int gridZ, float height);

    /** @brief 指定頂点が有効なら true を返します。範囲外なら false を返します。 */
    bool IsVertexEnabled(const TerrainLayer& layer, int gridX, int gridZ);

    /** @brief 指定頂点の有効 / 無効状態を設定します。 */
    void SetVertexEnabled(TerrainLayer& layer, int gridX, int gridZ, bool enabled);

    /** @brief 指定セルの属性フラグを返します。範囲外なら CellAttributeNone を返します。 */
    std::uint32_t GetCellAttributeFlags(const TerrainLayer& layer, int cellX, int cellZ);

    /** @brief 指定セルの属性フラグを設定します。 */
    void SetCellAttributeFlags(TerrainLayer& layer, int cellX, int cellZ, std::uint32_t flags);

    /** @brief 指定セルの地面テクスチャIDを返します。未設定時はレイヤー共通IDを返します。 */
    int GetCellGroundTextureId(const TerrainLayer& layer, int cellX, int cellZ);

    /** @brief 指定セルの地面テクスチャIDを設定します。 */
    void SetCellGroundTextureId(TerrainLayer& layer, int cellX, int cellZ, int textureId);

    /** @brief 指定セルが特定属性を持つかどうかを返します。 */
    bool HasCellAttributeFlag(const TerrainLayer& layer, int cellX, int cellZ, std::uint32_t flag);

    /** @brief 4 頂点の高さからセルの最大斜度（度）を返します。 */
    float CalculateMaximumSlopeDegrees(float h00, float h10, float h01, float h11, float cellSize);

    /** @brief 指定セルの最大斜度（度）を返します。 */
    float GetCellMaximumSlopeDegrees(const TerrainLayer& layer, int cellX, int cellZ);

    /** @brief 属性と斜度の両方から指定セルが歩行可能かを返します。 */
    bool IsCellWalkable(const TerrainLayer& layer, int cellX, int cellZ);

    /** @brief 指定したレイヤー ID の配列インデックスを返します。見つからない場合は -1 を返します。 */
    int FindLayerIndexById(const MapData& mapData, int layerId);

    /** @brief マップデータの整合性を検証し、エラー / 警告一覧を返します。 */
    std::vector<ValidationIssue> ValidateMapData(const MapData& mapData);

    /** @brief JSON 形式でマップを保存します。 */
    bool SaveMap(const wchar_t* path, const MapData& mapData, std::string* errorMessage = nullptr);

    /** @brief JSON 形式のマップを読込します。 */
    bool LoadMap(const wchar_t* path, MapData& outMapData, std::string* errorMessage = nullptr);
}
