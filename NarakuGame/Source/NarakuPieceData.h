#pragma once

#include <string>
#include <vector>

namespace NarakuPiece
{
    /** @brief 小ステージのグリッドサイズプリセットです。 */
    enum class SizePreset
    {
        /** @brief 地上区画用の8x8グリッドです。 */
        Size8x8,

        /** @brief 16x16グリッドです。 */
        Size16x16,

        /** @brief 24x24グリッドです。 */
        Size24x24,

        /** @brief 32x32グリッドです。 */
        Size32x32,
    };

    /** @brief 小ステージが生成マップ内で担う役割です。 */
    enum class StageRole
    {
        /** @brief 通常の小ステージです。 */
        Normal,

        /** @brief プレイヤーの開始・帰還地点候補を持つ小ステージです。 */
        StartReturn,

        /** @brief 拠点として使う小ステージです。 */
        Base,

        /** @brief 中継地点として使う小ステージです。 */
        Relay,
    };

    /** @brief 小ステージ本体および接続辺の地形カテゴリです。 */
    enum class StageCategory
    {
        /** @brief 高い平地です。 */
        PlainHigh,

        /** @brief 低い平地です。 */
        PlainLow,

        /** @brief 崖地形です。 */
        Cliff,

        /** @brief 高低差の高い側です。 */
        HeightHigh,

        /** @brief 高低差の低い側です。 */
        HeightLow,

        /** @brief 水場です。 */
        Water,

        /** @brief 接続不可の壁です。 */
        Blocked,
    };

    /** @brief 多重床内で各床が担う役割です。 */
    enum class FloorCategory
    {
        Unspecified,
        Normal,
        Bridge,
        Platform,
    };

    /** @brief 異なる床レイヤー間の移動方法です。 */
    enum class FloorConnectionType
    {
        Walk,
        Rope,
    };

    /** @brief セル単位の水場深度です。 */
    enum class WaterDepth
    {
        None,
        Puddle,
        Pond,
        Lake,
    };

    /** @brief 小ステージが層間移動で担う役割です。 */
    enum class LayerTransitionRole
    {
        /** @brief 層間移動には使用しません。 */
        None,

        /** @brief 上層から到着し、上層へ戻る層入口です。 */
        Entry,

        /** @brief 下層の生成および下降を開始する層出口です。 */
        Exit,
    };

    /** @brief 小ステージを優先して使用する上中下層タグです。 */
    enum class SublayerTag
    {
        None,
        Upper,
        Middle,
        Lower,
    };

    /** @brief 小ステージ全体が持つ拠点種別です。 */
    enum class BaseType
    {
        None,
        SecondBase,
        ForwardBase,
    };

    /** @brief 地上小ステージに配置する施設です。 */
    enum class SurfaceFacilityType
    {
        None,
        Home,
        Shop,
        Armory,
        RestaurantQuestDesk,
        AbyssEntrance,
    };

    /** @brief 小ステージ上で使用する方角です。 */
    enum class Direction
    {
        /** @brief 北です。 */
        North,

        /** @brief 南です。 */
        South,

        /** @brief 東です。 */
        East,

        /** @brief 西です。 */
        West,
    };

    /** @brief グリッド上のセル座標です。 */
    struct GridPoint
    {
        /** @brief X方向のセル座標です。 */
        int x = 0;

        /** @brief Z方向のセル座標です。 */
        int z = 0;
    };

    /** @brief 地上施設の2x2配置と表示モデル設定です。 */
    struct SurfaceFacilityData
    {
        SurfaceFacilityType type = SurfaceFacilityType::None;
        /// cell は セルを保持し、関連する処理で状態や値を参照するために使う。
        GridPoint cell;
        Direction facing = Direction::South;
        /// modelPath は モデル パスを保持し、関連する処理で状態や値を参照するために使う。
        std::string modelPath;
        /// offsetX は オフセット X座標を保持し、関連する処理で状態や値を参照するために使う。
        float offsetX = 0.0f;
        /// offsetY は オフセット Y座標を保持し、関連する処理で状態や値を参照するために使う。
        float offsetY = 0.0f;
        /// offsetZ は オフセット Z座標を保持し、関連する処理で状態や値を参照するために使う。
        float offsetZ = 0.0f;
        /// scaleX は 倍率 X座標を保持し、関連する処理で状態や値を参照するために使う。
        float scaleX = 1.0f;
        /// scaleY は 倍率 Y座標を保持し、関連する処理で状態や値を参照するために使う。
        float scaleY = 1.0f;
        /// scaleZ は 倍率 Z座標を保持し、関連する処理で状態や値を参照するために使う。
        float scaleZ = 1.0f;
        int rotationQuarterTurns = 0;
    };

    /** @brief 小ステージの四辺に設定された接続カテゴリです。 */
    struct EdgeCategories
    {
        /** @brief 北辺の接続カテゴリです。 */
        StageCategory north = StageCategory::PlainLow;

        /** @brief 南辺の接続カテゴリです。 */
        StageCategory south = StageCategory::PlainLow;

        /** @brief 東辺の接続カテゴリです。 */
        StageCategory east = StageCategory::PlainLow;

        /** @brief 西辺の接続カテゴリです。 */
        StageCategory west = StageCategory::PlainLow;
    };

    /** @brief 小ステージの四辺を編集できるかどうかを保持します。 */
    struct LockedEdges
    {
        /** @brief 北辺をロックする場合はtrueです。 */
        bool north = true;

        /** @brief 南辺をロックする場合はtrueです。 */
        bool south = true;

        /** @brief 東辺をロックする場合はtrueです。 */
        bool east = true;

        /** @brief 西辺をロックする場合はtrueです。 */
        bool west = true;
    };

    /** @brief 層内の高低差移動に使うロープ配置です。 */
    struct RopeData
    {
        /** @brief ロープを使用する場合はtrueです。 */
        bool enabled = false;

        /** @brief ロープ上端のセル座標です。 */
        GridPoint top;

        /** @brief ロープ下端のセル座標です。 */
        GridPoint bottom;
    };

    /** @brief 層間口として使うロープ端点とロード地点です。 */
    struct LayerTransitionData
    {
        /** @brief この小ステージの層間移動上の役割です。 */
        LayerTransitionRole role = LayerTransitionRole::None;

        /** @brief 層間ロープ端点が設定されている場合はtrueです。 */
        bool ropePointEnabled = false;

        /** @brief 層間ロープ端点のセル座標です。 */
        GridPoint ropePoint;

        /** @brief 層出口のロード地点が設定されている場合はtrueです。 */
        bool loadPointEnabled = false;

        /** @brief 下層生成を開始するロード地点のセル座標です。 */
        GridPoint loadPoint;
    };

    /** @brief セル単位の編集属性です。 */
    struct CellData
    {
        /** @brief セルが削除されている場合はtrueです。 */
        bool deleted = false;

        /** @brief プレイヤーが歩行できる場合はtrueです。 */
        bool walkable = true;

        /** @brief 次の上中下段階へ通じる穴として扱う場合はtrueです。 */
        bool hole = false;

        /** @brief ロープ端点を配置できる場合はtrueです。 */
        bool ropeAllowed = true;

        /** @brief 採掘ポイントを配置できる場合はtrueです。 */
        bool miningAllowed = true;

        /** @brief 敵の出現候補にできる場合はtrueです。 */
        bool enemySpawnAllowed = true;

        /** @brief 地面描画に使用するテクスチャIDです。 */
        int groundTextureId = 0;

        /** @brief このセルに設定された水場の深度区分です。 */
        WaterDepth waterDepth = WaterDepth::None;
    };

    /** @brief 主床の上または下へ重ねる追加床レイヤーです。 */
    struct FloorLayerData
    {
        /** @brief 小ステージ内で床を識別するIDです。 */
        int id = 1;

        /** @brief この床レイヤーが担う役割です。 */
        FloorCategory category = FloorCategory::Unspecified;

        /** @brief 主床を0としたワールドY方向の基準位置です。 */
        float baseHeight = 0.0f;

        /** @brief 各グリッド頂点の相対高さです。 */
        std::vector<float> heights;

        /** @brief 各セルの属性です。deletedは床面欠損を表します。 */
        std::vector<CellData> cells;
    };

    /** @brief 異なる床レイヤー上のセル同士を結ぶ接続です。 */
    struct FloorConnectionData
    {
        /// fromFloorLayerId は from 床 レイヤー IDを保持し、関連する処理で状態や値を参照するために使う。
        int fromFloorLayerId = 0;
        /// fromCell は from セルを保持し、関連する処理で状態や値を参照するために使う。
        GridPoint fromCell;
        /// toFloorLayerId は to 床 レイヤー IDを保持し、関連する処理で状態や値を参照するために使う。
        int toFloorLayerId = 0;
        /// toCell は to セルを保持し、関連する処理で状態や値を参照するために使う。
        GridPoint toCell;
        FloorConnectionType type = FloorConnectionType::Walk;
    };

    /** @brief 上側の通常セルから隣接する段階穴へ垂らすロープ設備です。 */
    struct HoleRopeData
    {
        /// enabled は 有効のフラグ。対象の状態を表すために使う。
        bool enabled = false;
        /// supportCell は 支持 セルを保持し、関連する処理で状態や値を参照するために使う。
        GridPoint supportCell;
        /// holeCell は hole セルを保持し、関連する処理で状態や値を参照するために使う。
        GridPoint holeCell;
        /// floorLayerId は 床 レイヤー IDを保持し、関連する処理で状態や値を参照するために使う。
        int floorLayerId = 0;
    };

    /** @brief 小ステージ内の採掘ポイント配置です。 */
    struct MiningPointData
    {
        /** @brief 採掘ポイントを識別するIDです。 */
        std::string id;

        /** @brief 配置先のセル座標です。 */
        GridPoint cell;

        /** @brief 表示へ使用する種類番号です。 */
        int visualType = 0;

        /** @brief 探索開始時から地図へ記録する場合はtrueです。 */
        bool initiallyRecorded = false;

        /// floorLayerId は 床 レイヤー IDを保持し、関連する処理で状態や値を参照するために使う。
        int floorLayerId = 0;
    };

    /** @brief 歩行可能な陸地・溜りから、隣接する池・湖を対象にする釣り地点です。 */
    struct FishingPointData
    {
        /// id は IDを保持し、関連する処理で状態や値を参照するために使う。
        std::string id;
        /// shoreCell は shore セルを保持し、関連する処理で状態や値を参照するために使う。
        GridPoint shoreCell;
        /// waterCell は water セルを保持し、関連する処理で状態や値を参照するために使う。
        GridPoint waterCell;
        /// floorLayerId は 床 レイヤー IDを保持し、関連する処理で状態や値を参照するために使う。
        int floorLayerId = 0;
    };

    /** @brief 小ステージ内に配置する環境モデルです。 */
    struct EnvironmentObjectData
    {
        /** @brief Assetsウィンドウへ登録されたモデルIDです。 */
        std::string modelId;

        /** @brief 配置先のセル座標です。 */
        GridPoint cell;

        /** @brief モデルへ適用するX方向の倍率です。 */
        float scaleX = 1.0f;

        /** @brief モデルへ適用するY方向の倍率です。 */
        float scaleY = 1.0f;

        /** @brief モデルへ適用するZ方向の倍率です。 */
        float scaleZ = 1.0f;

        /** @brief Y軸回りの90度単位の回転数です。 */
        int rotationQuarterTurns = 0;

        /// floorLayerId は 床 レイヤー IDを保持し、関連する処理で状態や値を参照するために使う。
        int floorLayerId = 0;

        /** @brief 配置モデルを中心とする固定点光源を有効にします。 */
        bool pointLightEnabled = false;

        /** @brief モデル設置面から点光源までの高さです。 */
        float pointLightOffsetY = 1.0f;

        /** @brief 点光源の色です。 */
        float pointLightColorR = 1.0f;
        /// pointLightColorG は 地点 光 色 Gを保持し、関連する処理で状態や値を参照するために使う。
        float pointLightColorG = 0.55f;
        /// pointLightColorB は 地点 光 色 Bを保持し、関連する処理で状態や値を参照するために使う。
        float pointLightColorB = 0.20f;

        /** @brief 点光源の強度と到達距離です。 */
        float pointLightIntensity = 1.0f;
        /// pointLightRange は 地点 光 範囲を保持し、関連する処理で状態や値を参照するために使う。
        float pointLightRange = 8.0f;
    };

    /** @brief 開始・帰還地点として使用できる候補です。 */
    struct StartReturnCandidate
    {
        /** @brief 候補を有効にする場合はtrueです。 */
        bool enabled = false;

        /** @brief 開始・帰還地点のセル座標です。 */
        GridPoint cell;

        /** @brief 開始時にプレイヤーが向く方角です。 */
        Direction facing = Direction::South;
    };

    /** @brief 小ステージデータの検証結果です。 */
    struct ValidationIssue
    {
        /** @brief 検証結果の重要度です。 */
        enum class Severity
        {
            /** @brief 補足情報です。 */
            Info,

            /** @brief 保存は可能ですが確認が必要な警告です。 */
            Warning,

            /** @brief 完成版として保存できないエラーです。 */
            Error,
        };

        /** @brief 検証結果の重要度です。 */
        Severity severity = Severity::Info;

        /** @brief 検証結果の説明文です。 */
        std::string message;
    };

    /** @brief 小ステージJSONで保存する全データです。 */
    struct PieceData
    {
        /** @brief 保存形式のバージョンです。 */
        int version = 1;

        /** @brief 小ステージを識別するIDです。 */
        std::string id;

        /** @brief Editorに表示する名前です。 */
        std::string displayName;

        /** @brief 最後に保存した日時です。 */
        std::string lastModified;

        /** @brief 優先して使用する奈落階層です。0は指定なしです。 */
        int abyssLayer = 0;

        /** @brief 優先して使用する上中下層です。 */
        SublayerTag sublayerTag = SublayerTag::None;

        /** @brief 奈落ではなく固定地上マップ用の小ステージならtrueです。 */
        bool isSurface = false;

        /** @brief グリッドサイズのプリセットです。 */
        SizePreset sizePreset = SizePreset::Size16x16;

        /** @brief グリッド頂点数のX方向サイズです。 */
        int gridWidth = 16;

        /** @brief グリッド頂点数のZ方向サイズです。 */
        int gridDepth = 16;

        /** @brief 1セルのワールド座標上の大きさです。 */
        float cellSize = 2.0f;

        /** @brief 生成マップ内で担う役割です。 */
        StageRole stageRole = StageRole::Normal;

        /** @brief 小ステージ全体の地形カテゴリです。 */
        StageCategory stageCategory = StageCategory::PlainLow;

        /** @brief 四辺の接続カテゴリです。 */
        EdgeCategories edgeCategories;

        /** @brief 四辺の編集ロック状態です。 */
        LockedEdges lockedEdges;

        /** @brief 各グリッド頂点の高さです。 */
        std::vector<float> heights;

        /** @brief 各セルの編集属性です。 */
        std::vector<CellData> cells;

        /** @brief 主床が担う役割です。 */
        FloorCategory mainFloorCategory = FloorCategory::Normal;

        /** @brief 主床以外の追加床レイヤー一覧です。主床のIDは常に0です。 */
        std::vector<FloorLayerData> additionalFloorLayers;

        /** @brief 異なる床レイヤー間の接続一覧です。 */
        std::vector<FloorConnectionData> floorConnections;

        /** @brief 層内移動用のロープ配置です。 */
        RopeData rope;

        /** @brief 段階穴から一段階下へ接続する固定ロープ設備です。 */
        HoleRopeData holeRope;

        /** @brief 層入口または層出口として使う配置情報です。 */
        LayerTransitionData layerTransition;

        /** @brief この小ステージが拠点として使われる場合の種別です。 */
        BaseType baseType = BaseType::None;

        /** @brief 拠点モデルの描画位置を小ステージ中心からずらす量です。 */
        float baseModelOffsetX = 0.0f;
        /// baseModelOffsetY は base モデル オフセット Y座標を保持し、関連する処理で状態や値を参照するために使う。
        float baseModelOffsetY = 0.0f;
        /// baseModelOffsetZ は base モデル オフセット Z座標を保持し、関連する処理で状態や値を参照するために使う。
        float baseModelOffsetZ = 0.0f;

        /** @brief 採掘ポイント一覧です。 */
        std::vector<MiningPointData> miningPoints;

        /** @brief 釣り地点一覧です。 */
        std::vector<FishingPointData> fishingPoints;

        /** @brief 配置済みの環境オブジェクト一覧です。 */
        std::vector<EnvironmentObjectData> environmentObjects;

        /** @brief 開始・帰還地点候補です。 */
        StartReturnCandidate startReturnCandidate;

        /** @brief 地上小ステージ内の施設です。 */
        SurfaceFacilityData surfaceFacility;
    };

    /** @brief サイズプリセットをJSON用文字列へ変換します。 */
    const char* ToString(SizePreset value);

    /** @brief ステージ役割をJSON用文字列へ変換します。 */
    const char* ToString(StageRole value);

    /** @brief ステージカテゴリをJSON用文字列へ変換します。 */
    const char* ToString(StageCategory value);

    const char* ToString(FloorCategory value);

    const char* ToString(FloorConnectionType value);

    /** @brief 水場深度をJSON用文字列へ変換します。 */
    const char* ToString(WaterDepth value);

    /** @brief 層間口役割をJSON用文字列へ変換します。 */
    const char* ToString(LayerTransitionRole value);

    /** @brief 上中下層タグをJSON用文字列へ変換します。 */
    const char* ToString(SublayerTag value);

    /** @brief 拠点種別をJSON用文字列へ変換します。 */
    const char* ToString(BaseType value);

    const char* ToString(SurfaceFacilityType value);

    /** @brief 方角をJSON用文字列へ変換します。 */
    const char* ToString(Direction value);

    /** @brief JSON文字列からサイズプリセットを読み取ります。 */
    bool TryParseSizePreset(const std::string& text, SizePreset& out);

    /** @brief JSON文字列からステージ役割を読み取ります。 */
    bool TryParseStageRole(const std::string& text, StageRole& out);

    /** @brief JSON文字列からステージカテゴリを読み取ります。 */
    bool TryParseStageCategory(const std::string& text, StageCategory& out);

    /// @brief Parse 床 Categoryの条件を満たす場合に処理する。
    bool TryParseFloorCategory(const std::string& text, FloorCategory& out);

    /// @brief Parse 床 Connection Typeの条件を満たす場合に処理する。
    bool TryParseFloorConnectionType(const std::string& text, FloorConnectionType& out);

    /** @brief JSON文字列から水場深度を読み取ります。 */
    bool TryParseWaterDepth(const std::string& text, WaterDepth& out);

    /** @brief JSON文字列から層間口役割を読み取ります。 */
    bool TryParseLayerTransitionRole(const std::string& text, LayerTransitionRole& out);

    /** @brief JSON文字列から上中下層タグを読み取ります。 */
    bool TryParseSublayerTag(const std::string& text, SublayerTag& out);

    /** @brief JSON文字列から拠点種別を読み取ります。 */
    bool TryParseBaseType(const std::string& text, BaseType& out);

    /// @brief Parse 地表 Facility Typeの条件を満たす場合に処理する。
    bool TryParseSurfaceFacilityType(const std::string& text, SurfaceFacilityType& out);

    /** @brief JSON文字列から方角を読み取ります。 */
    bool TryParseDirection(const std::string& text, Direction& out);

    /** @brief サイズプリセットに対応するグリッドサイズを返します。 */
    int GetGridSize(SizePreset preset);

    /** @brief 指定サイズの初期小ステージデータを作成します。 */
    PieceData CreateDefaultPiece(SizePreset preset = SizePreset::Size16x16);

    /** @brief 境界セルと境界頂点から四辺のカテゴリを自動算出します。 */
    EdgeCategories CalculateEdgeCategories(const PieceData& data);

    /** @brief 指定辺の境界頂点における最大高さと最小高さの差を返します。 */
    float GetEdgeHeightRange(const PieceData& data, Direction edge);

    /** @brief 接続辺の許容高低差と、歩行できる境界セルの有無を検査します。 */
    bool AreOpposingEdgeHeightsCompatible(
        const PieceData& first, Direction firstEdge,
        const PieceData& second, Direction secondEdge);

    /** @brief 小ステージデータを検証し、問題一覧を返します。 */
    std::vector<ValidationIssue> ValidatePieceData(const PieceData& data);

    /** @brief 検証結果にエラーが含まれる場合はtrueを返します。 */
    bool HasValidationError(const std::vector<ValidationIssue>& issues);

    /** @brief 指定階層のDraftsフォルダへの相対パスを返します。 */
    std::wstring GetDraftsDirectoryRelativePath(int abyssLayer);

    /** @brief 指定階層のCompletedフォルダへの相対パスを返します。 */
    std::wstring GetCompletedDirectoryRelativePath(int abyssLayer);

    /// @brief 地表 Drafts Directory Relative パスを取得する。
    std::wstring GetSurfaceDraftsDirectoryRelativePath();
    /// @brief 地表 Completed Directory Relative パスを取得する。
    std::wstring GetSurfaceCompletedDirectoryRelativePath();

    /** @brief 小ステージのファイル名を正規化し、json拡張子を付与します。 */
    std::wstring NormalizePieceFileName(std::wstring fileName);

    /** @brief Draftsフォルダ内の小ステージパスを作成します。 */
    std::wstring MakeDraftPiecePath(int abyssLayer, const std::wstring& fileName);

    /** @brief Completedフォルダ内の小ステージパスを作成します。 */
    std::wstring MakeCompletedPiecePath(int abyssLayer, const std::wstring& fileName);

    /// @brief 地表 Draft 小ステージ パスを生成する。
    std::wstring MakeSurfaceDraftPiecePath(const std::wstring& fileName);
    /// @brief 地表 Completed 小ステージ パスを生成する。
    std::wstring MakeSurfaceCompletedPiecePath(const std::wstring& fileName);

    /** @brief 相対パスを実際のファイルシステム上のパスへ解決します。 */
    std::wstring ResolvePiecePathForFileSystem(const std::wstring& relativeOrAbsolutePath);

    /** @brief 小ステージデータをJSONファイルへ保存します。 */
    bool SavePieceData(const PieceData& data, const std::wstring& relativeOrAbsolutePath, std::string* outError = nullptr);

    /** @brief JSONファイルから小ステージデータを読み込みます。 */
    bool LoadPieceData(const std::wstring& relativeOrAbsolutePath, PieceData& outData, std::string* outError = nullptr);
}
