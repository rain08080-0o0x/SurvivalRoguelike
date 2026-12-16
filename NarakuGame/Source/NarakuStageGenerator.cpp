#include "NarakuStageGenerator.h"

#include "NarakuMapData.h"
#include "NarakuPieceData.h"

#include <Windows.h>
#undef max
#undef min

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>
#include <fstream>

namespace
{
    // k3x3GridSize は k3x3 Grid サイズを保持し、処理結果として呼び出し元へ返す。
    constexpr int k3x3GridSize = 3;
    // k4x4GridSize は k4x4 Grid サイズを保持し、処理結果として呼び出し元へ返す。
    constexpr int k4x4GridSize = 4;
    // kPieceVertexSize は k 小ステージ 頂点 サイズの固定値。分岐する境界の判定に使う。
    constexpr int kPieceVertexSize = 16;
    // kDefault3x3OutputMapPath は k Default3x3 Output マップ パスを保持し、処理結果として呼び出し元へ返す。
    const wchar_t* kDefault3x3OutputMapPath = L"Assets\\Maps\\generated_naraku_map.json";
    // kDefault4x4OutputMapPath は k Default4x4 Output マップ パスを保持し、処理結果として呼び出し元へ返す。
    const wchar_t* kDefault4x4OutputMapPath = L"Assets\\Maps\\generated_naraku_map_4x4.json";

    // WideCharToMultiByteを処理する。
    std::string WideToUtf8(const std::wstring& text)
    {
        if (text.empty()) return "";
        // length は WideCharToMultiByte から取得した 長さ。後続処理を続けられるか判定するために使う。
        const int length = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, nullptr, 0, nullptr, nullptr);

        if (length <= 0) return "";
        // result は 処理の途中結果を保持し、呼び出し元へ返す値を組み立てる。
        std::string result(length - 1, '\0');
        WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, &result[0], length, nullptr, nullptr);
        return result;
    }

    // Log To ファイルを書き出す。
    void WriteLogToFile(const std::string& logText)
    {
        // logPath は ResolvePiecePathForFileSystem から取得した ログ パス。後続の計算や参照に使う。
        std::wstring logPath = NarakuPiece::ResolvePiecePathForFileSystem(L"Assets\\Maps\\generation_log.txt");
        std::ofstream ofs(logPath);

        if (ofs.is_open())
        {
            ofs << logText;
            ofs.close();
        }
    }

    // ファイル Name Partを取得する。
    std::wstring GetFileNamePart(const std::wstring& path)
    {
        // slashPos は find_last_of から取得した slash 位置。処理結果として呼び出し元に返す。
        const size_t slashPos = path.find_last_of(L"\\/");
        return (slashPos == std::wstring::npos) ? path : path.substr(slashPos + 1);
    }

    struct LoadedPiece
    {
        /// data は データを保持し、処理結果として呼び出し元へ返す。
        NarakuPiece::PieceData data;
        /// sourcePath は 元 パスを保持し、GetFileNamePart に渡すときに使う。
        std::wstring sourcePath;
    };

    // 小ステージ Eligible For エリアに該当するか判定する。
    bool IsPieceEligibleForArea(
        const LoadedPiece& piece,
        const NarakuStageGenerator::AreaGenerationContext* context)
    {
        if (context == nullptr) return true;
        if (piece.data.abyssLayer != 0 && piece.data.abyssLayer != context->depth) return false;
        if (piece.data.sublayerTag != NarakuPiece::SublayerTag::None &&
            static_cast<int>(piece.data.sublayerTag) - 1 != context->sublayer)
        {
            return false;
        }

        return true;
    }

    // 小ステージ エリア Priorityを取得する。
    int GetPieceAreaPriority(
        const LoadedPiece& piece,
        const NarakuStageGenerator::AreaGenerationContext* context)
    {
        if (context == nullptr) return 0;
        // priority は priorityを保持し、処理結果として呼び出し元へ返す。
        int priority = 0;

        if (piece.data.abyssLayer == context->depth) ++priority;
        if (piece.data.sublayerTag != NarakuPiece::SublayerTag::None &&
            static_cast<int>(piece.data.sublayerTag) - 1 == context->sublayer)
        {
            ++priority;
        }

        return priority;
    }

    // highestPriorityを更新する。eraseを処理する。
    void RetainHighestPriorityPieces(
        std::vector<const LoadedPiece*>& pieces,
        const NarakuStageGenerator::AreaGenerationContext* context)
    {
        if (pieces.empty() || context == nullptr) return;
        // highestPriority は highestPriorityを保持し、処理結果として呼び出し元へ返す。
        int highestPriority = 0;

        // piecesの要素数分を順に処理する。各回で highestPriorityを更新する。
        for (const LoadedPiece* piece : pieces)
            highestPriority = std::max(highestPriority, GetPieceAreaPriority(*piece, context));
        pieces.erase(
            std::remove_if(
                pieces.begin(), pieces.end(),
                [context, highestPriority](const LoadedPiece* piece)
                {
                    return GetPieceAreaPriority(*piece, context) < highestPriority;
                }),
            pieces.end());
    }

    struct GridPlacement
    {
        /// piece は 小ステージを保持し、配列や一覧の参照位置を指定する。
        const LoadedPiece* piece = nullptr;
        /// gridX は grid X座標を保持し、処理結果として呼び出し元へ返す。
        int gridX = 0;
        /// gridZ は grid Z座標を保持し、処理結果として呼び出し元へ返す。
        int gridZ = 0;
        /// usesCentralFallback は usesCentralFallbackのフラグ。条件分岐の切り替えに使う。
        bool usesCentralFallback = false;
        /// isStartReturnPlacement は is 開始 Return Placementのフラグ。条件分岐の切り替えに使う。
        bool isStartReturnPlacement = false;
        /// usesHoleTransition は usesHoleTransitionのフラグ。条件分岐の切り替えに使う。
        bool usesHoleTransition = false;
    };

    struct LayerPointCandidate
    {
        /// point は 地点を保持し、処理結果として呼び出し元へ返す。
        NarakuMap::LayerPoint point = {};
        /// placementIndex は placement インデックスを保持し、配列や一覧の参照位置を指定する。
        size_t placementIndex = 0;
        /// cellX は セル X座標を保持し、配列や一覧の参照位置を指定する。
        int cellX = 0;
        /// cellZ は セル Z座標を保持し、配列や一覧の参照位置を指定する。
        int cellZ = 0;
        /// preferred は preferredのフラグ。条件分岐の切り替えに使う。
        bool preferred = false;
    };

    enum class PlacementCategory
    {
        Central = 0,
        NorthWall,
        EastWall,
        SouthWall,
        WestWall,
        NorthEastCorner,
        SouthEastCorner,
        SouthWestCorner,
        NorthWestCorner,
        Count,
        Invalid,
    };

    struct CandidatePools
    {
        /// pools は poolsを保持し、条件を満たすか判定するために使う。
        std::vector<const LoadedPiece*> pools[static_cast<int>(PlacementCategory::Count)];
        /// exclusionLogs は exclusionLogsの一覧。対応する要素を取り出すときや順番に処理するときに使う。
        std::vector<std::string> exclusionLogs;
    };

    struct CellRequirement
    {
        /// category は categoryを保持し、配列や一覧の参照位置を指定する。
        PlacementCategory category = PlacementCategory::Central;
        /// outerNorth は outerNorthのフラグ。条件分岐の切り替えに使う。
        bool outerNorth = false;
        /// outerSouth は outerSouthのフラグ。条件分岐の切り替えに使う。
        bool outerSouth = false;
        /// outerEast は outerEastのフラグ。条件分岐の切り替えに使う。
        bool outerEast = false;
        /// outerWest は outerWestのフラグ。条件分岐の切り替えに使う。
        bool outerWest = false;
    };

    // Stringへ変換する。
    const char* ToString(PlacementCategory category)
    {
        // (category) に応じて PlacementCategory::Central と PlacementCategory::NorthWall と PlacementCategory::EastWall と PlacementCategory::SouthWall と PlacementCategory::WestWall などの処理を振り分ける。
        switch (category)
        {
        case PlacementCategory::Central: return "Central";
        case PlacementCategory::NorthWall: return "NorthWall";
        case PlacementCategory::EastWall: return "EastWall";
        case PlacementCategory::SouthWall: return "SouthWall";
        case PlacementCategory::WestWall: return "WestWall";
        case PlacementCategory::NorthEastCorner: return "NorthEastCorner";
        case PlacementCategory::SouthEastCorner: return "SouthEastCorner";
        case PlacementCategory::SouthWestCorner: return "SouthWestCorner";
        case PlacementCategory::NorthWestCorner: return "NorthWestCorner";
        default: return "Invalid";
        }
    }

    // blocked 件数を更新する。
    int CountBlockedEdges(const NarakuPiece::EdgeCategories& edges)
    {
        // blockedCount は blocked 件数を保持し、処理結果として呼び出し元へ返す。
        int blockedCount = 0;
        blockedCount += (edges.north == NarakuPiece::StageCategory::Blocked) ? 1 : 0;
        blockedCount += (edges.south == NarakuPiece::StageCategory::Blocked) ? 1 : 0;
        blockedCount += (edges.east == NarakuPiece::StageCategory::Blocked) ? 1 : 0;
        blockedCount += (edges.west == NarakuPiece::StageCategory::Blocked) ? 1 : 0;
        return blockedCount;
    }

    // AreConnectionCategoriesCompatible の条件を判定して結果を返す。
    bool AreConnectionCategoriesCompatible(
        NarakuPiece::StageCategory first,
        NarakuPiece::StageCategory second)
    {
        if (first == second) return true;
        // firstIsPlain は 先頭 Is Plainのフラグ。判定結果として呼び出し元に返す。
        const bool firstIsPlain = first == NarakuPiece::StageCategory::PlainLow ||
            first == NarakuPiece::StageCategory::PlainHigh;
        // secondIsPlain は secondIsPlainのフラグ。判定結果として呼び出し元に返す。
        const bool secondIsPlain = second == NarakuPiece::StageCategory::PlainLow ||
            second == NarakuPiece::StageCategory::PlainHigh;
        return firstIsPlain && secondIsPlain;
    }

    // ClassifyPlacementCategory の条件を判定して結果を返す。
    bool ClassifyPlacementCategory(
        const LoadedPiece& piece,
        PlacementCategory& outCategory,
        std::string& outExclusionReason)
    {
        const NarakuPiece::EdgeCategories& edges = piece.data.edgeCategories;
        // northBlocked は northBlockedのフラグ。条件分岐の切り替えに使う。
        const bool northBlocked = edges.north == NarakuPiece::StageCategory::Blocked;
        // southBlocked は southBlockedのフラグ。条件分岐の切り替えに使う。
        const bool southBlocked = edges.south == NarakuPiece::StageCategory::Blocked;
        // eastBlocked は eastBlockedのフラグ。条件分岐の切り替えに使う。
        const bool eastBlocked = edges.east == NarakuPiece::StageCategory::Blocked;
        // westBlocked は westBlockedのフラグ。条件分岐の切り替えに使う。
        const bool westBlocked = edges.west == NarakuPiece::StageCategory::Blocked;
        // blockedCount は CountBlockedEdges から取得した blocked 件数。後続処理を続けられるか判定するために使う。
        const int blockedCount = CountBlockedEdges(edges);

        // (blockedCount) に応じて 0 と 1 と 2 と 3 と 4 などの処理を振り分ける。
        switch (blockedCount)
        {
        case 0:
            outCategory = PlacementCategory::Central;
            return true;
        case 1:
            if (northBlocked) outCategory = PlacementCategory::NorthWall;
            else if (eastBlocked) outCategory = PlacementCategory::EastWall;
            else if (southBlocked) outCategory = PlacementCategory::SouthWall;
            else outCategory = PlacementCategory::WestWall;
            return true;
        case 2:
            if (northBlocked && eastBlocked)
            {
                outCategory = PlacementCategory::NorthEastCorner;
                return true;
            }

            if (southBlocked && eastBlocked)
            {
                outCategory = PlacementCategory::SouthEastCorner;
                return true;
            }

            if (southBlocked && westBlocked)
            {
                outCategory = PlacementCategory::SouthWestCorner;
                return true;
            }

            if (northBlocked && westBlocked)
            {
                outCategory = PlacementCategory::NorthWestCorner;
                return true;
            }

            outExclusionReason = "Excluded from fixed-grid placement: opposite blocked edges are not supported";
            return false;
        case 3:
            outExclusionReason = "Excluded from fixed-grid placement: three blocked edges are not supported";
            return false;
        case 4:
            outExclusionReason = "Excluded from fixed-grid placement: four blocked edges are not supported";
            return false;
        default:
            outExclusionReason = "Excluded from fixed-grid placement: unsupported blocked edge pattern";
            return false;
        }
    }

    // セル Requirementを取得する。
    CellRequirement GetCellRequirement(int gridX, int gridZ, int gridSize)
    {
        // requirement は requirementを保持し、処理結果として呼び出し元へ返す。
        CellRequirement requirement = {};
        requirement.outerNorth = (gridZ == 0);
        requirement.outerSouth = (gridZ == gridSize - 1);
        requirement.outerWest = (gridX == 0);
        requirement.outerEast = (gridX == gridSize - 1);

        // 条件 (requirement.outerNorth && requirement.outerWest) を確認する。
        if (requirement.outerNorth && requirement.outerWest) requirement.category = PlacementCategory::NorthWestCorner;
        else if (requirement.outerNorth && requirement.outerEast) requirement.category = PlacementCategory::NorthEastCorner;
        else if (requirement.outerSouth && requirement.outerEast) requirement.category = PlacementCategory::SouthEastCorner;
        else if (requirement.outerSouth && requirement.outerWest) requirement.category = PlacementCategory::SouthWestCorner;
        else if (requirement.outerNorth) requirement.category = PlacementCategory::NorthWall;
        else if (requirement.outerEast) requirement.category = PlacementCategory::EastWall;
        else if (requirement.outerSouth) requirement.category = PlacementCategory::SouthWall;
        else if (requirement.outerWest) requirement.category = PlacementCategory::WestWall;
        else requirement.category = PlacementCategory::Central;
        return requirement;
    }

    // 開始 Positionsを組み立てる。
    std::vector<NarakuPiece::GridPoint> BuildStartPositions(int gridSize)
    {
        // positions は positionsを保持し、処理結果として呼び出し元へ返す。
        std::vector<NarakuPiece::GridPoint> positions;

        // offsetがgridSize - 1未満の範囲を順に処理する。各回で push_backを処理する。
        for (int offset = 1; offset < gridSize - 1; ++offset)
        {
            positions.push_back({ offset, 0 });
            positions.push_back({ gridSize - 1, offset });
            positions.push_back({ offset, gridSize - 1 });
            positions.push_back({ 0, offset });
        }

        return positions;
    }

    // Placementを検索する。
    const GridPlacement* FindPlacement(
        const std::vector<GridPlacement>& placements,
        int gridX,
        int gridZ)
    {
        // placementsの要素数分を順に処理する。
        for (const GridPlacement& placement : placements)
        {
            if (placement.gridX == gridX && placement.gridZ == gridZ)
            {
                return &placement;
            }
        }

        return nullptr;
    }

    // マップ Validation Errorが存在するか判定する。
    bool HasMapValidationError(const NarakuMap::MapData& mapData, std::string* outError)
    {
        // issues は ValidateMapData から取得した issues。後続の計算や参照に使う。
        const std::vector<NarakuMap::ValidationIssue> issues = NarakuMap::ValidateMapData(mapData);
        // errorStream は エラー Streamを保持し、関連する処理で状態や値を参照するために使う。
        std::ostringstream errorStream;
        // hasError は has エラーのフラグ。条件分岐の切り替えに使う。
        bool hasError = false;

        // issuesの要素数分を順に処理する。各回で hasErrorを更新する。
        for (const NarakuMap::ValidationIssue& issue : issues)
        {
            if (issue.severity != NarakuMap::ValidationIssue::Error)
            {
                continue;
            }

            // 条件 (hasError) を確認する。
            if (hasError)
            {
                errorStream << '\n';
            }

            errorStream << issue.message;
            hasError = true;
        }

        // 条件 (hasError && outError != nullptr) を確認する。
        if (hasError && outError != nullptr)
        {
            *outError = errorStream.str();
        }

        return hasError;
    }

    // Completed Directory パスを取得する。
    std::wstring GetCompletedDirectoryPath(int abyssLayer)
    {
        // probePath は ResolvePiecePathForFileSystem から取得した probe パス。処理結果として呼び出し元に返す。
        const std::wstring probePath = NarakuPiece::ResolvePiecePathForFileSystem(
            NarakuPiece::GetCompletedDirectoryRelativePath(abyssLayer) + L"\\_probe.json");
        // slashPos は find_last_of から取得した slash 位置。処理結果として呼び出し元に返す。
        const size_t slashPos = probePath.find_last_of(L"\\/");
        return slashPos == std::wstring::npos ? probePath : probePath.substr(0, slashPos);
    }

    // EnumerateCompletedPiecePaths の条件を判定して結果を返す。
    bool EnumerateCompletedPiecePaths(std::vector<std::wstring>& outPaths, std::string* outError)
    {
        outPaths.clear();

        // abyssLayerが7以下の範囲を順に処理する。各回で 探索 Patternを更新する。ファイル パスを更新する。
        // abyssLayer は abyss レイヤーを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int abyssLayer = 1; abyssLayer <= 7; ++abyssLayer)
        {
            // directoryPath は GetCompletedDirectoryPath から取得した directory パス。後続の計算や参照に使う。
            const std::wstring directoryPath = GetCompletedDirectoryPath(abyssLayer);
            // searchPattern は searchPatternを保持し、条件を満たすか判定するために使う。
            std::wstring searchPattern = directoryPath;

            if (!searchPattern.empty() && searchPattern.back() != L'\\' && searchPattern.back() != L'/')
            {
                searchPattern += L'\\';
            }

            searchPattern += L"*.json";

            // find データを用意する。
            // findData は find データを保持し、条件を満たすか判定するために使う。
            WIN32_FIND_DATAW findData = {};
            // findHandle は FindFirstFileW から取得した findHandle。後続処理を続けられるか判定するために使う。
            HANDLE findHandle = FindFirstFileW(searchPattern.c_str(), &findData);

            if (findHandle == INVALID_HANDLE_VALUE) continue;
            // 条件 (FindNextFileW(findHandle, &findData) != 0) を満たす間繰り返す。各回で ファイル パスを更新する。push_backを処理する。
            do
            {
                if ((findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) continue;
                // filePath は ファイル パスを保持し、条件を満たすか判定するために使う。
                std::wstring filePath = directoryPath;

                if (!filePath.empty() && filePath.back() != L'\\' && filePath.back() != L'/') filePath += L'\\';
                filePath += findData.cFileName;
                outPaths.push_back(filePath);
            } while (FindNextFileW(findHandle, &findData) != 0);
            FindClose(findHandle);
        }

        if (outPaths.empty())
        {
            if (outError != nullptr) *outError = "failed to enumerate completed pieces";
            return false;
        }

        std::sort(outPaths.begin(), outPaths.end());
        return true;
    }

    // Candidate_Piecesを読み込む。
    bool LoadCandidatePieces(std::vector<LoadedPiece>& outPieces, CandidatePools& outPools, std::string* outError)
    {
        outPieces.clear();
        outPools = {};

        // 小ステージ Pathsを用意する。
        // piecePaths は 小ステージ Pathsを保持し、条件を満たすか判定するために使う。
        std::vector<std::wstring> piecePaths;

        if (!EnumerateCompletedPiecePaths(piecePaths, outError))
        {
            return false;
        }

        outPieces.reserve(piecePaths.size());

        // 小ステージ Pathsの要素数分を順に処理する。各回で loadedPiece.sourcePathを更新する。push_backを処理する。
        for (const std::wstring& path : piecePaths)
        {
            // loadedPiece は loaded 小ステージを保持し、条件を満たすか判定するために使う。
            LoadedPiece loadedPiece;
            // loadError は load エラーを保持し、条件を満たすか判定するために使う。
            std::string loadError;

            if (!NarakuPiece::LoadPieceData(path, loadedPiece.data, &loadError))
            {
                continue;
            }

            // 条件 (loadedPiece.data.gridWidth != kPieceVertexSize || loadedPiece.data.gridDepth != k など を確認する。
            if (loadedPiece.data.gridWidth != kPieceVertexSize || loadedPiece.data.gridDepth != kPieceVertexSize)
            {
                continue;
            }

            // 条件 (NarakuPiece::HasValidationError(NarakuPiece::ValidatePieceData(loadedPiece.data))) を確認する。
            if (NarakuPiece::HasValidationError(NarakuPiece::ValidatePieceData(loadedPiece.data)))
            {
                continue;
            }

            // loadedPiece.sourcePathを更新する。
            loadedPiece.sourcePath = path;
            outPieces.push_back(loadedPiece);

            // categoryを用意する。
            // category は categoryを保持し、配列や一覧の参照位置を指定する。
            PlacementCategory category = PlacementCategory::Invalid;
            // exclusionReason は exclusionReasonを保持し、条件を満たすか判定するために使う。
            std::string exclusionReason;
            const LoadedPiece& storedPiece = outPieces.back();

            if (!ClassifyPlacementCategory(storedPiece, category, exclusionReason))
            {
                outPools.exclusionLogs.push_back(
                    "Excluded piece \"" + WideToUtf8(GetFileNamePart(storedPiece.sourcePath)) + "\": " + exclusionReason);
                continue;
            }

            // push_backを処理する。
            outPools.pools[static_cast<int>(category)].push_back(&storedPiece);
        }

        // 条件 (outPieces.empty()) を確認する。
        if (outPieces.empty())
        {
            if (outError != nullptr)
            {
                *outError = "no valid 16x16 completed pieces found";
            }

            return false;
        }

        // hasSupportedCandidateを用意する。
        // hasSupportedCandidate は hasSupportedCandidateのフラグ。条件分岐の切り替えに使う。
        bool hasSupportedCandidate = false;

        // indexがstatic_cast<int>(PlacementCategory::Count)未満の範囲を順に処理する。各回で hasSupportedCandidateを更新する。
        // index は インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int index = 0; index < static_cast<int>(PlacementCategory::Count); ++index)
        {
            if (!outPools.pools[index].empty())
            {
                hasSupportedCandidate = true;
                break;
            }
        }

        if (!hasSupportedCandidate)
        {
            if (outError != nullptr)
            {
                *outError = "no candidates matched the fixed-grid blocked-edge categories";
            }

            return false;
        }

        // trueを返す。
        return true;
    }

    // 開始 帰還 Preferredに該当するか判定する。
    bool IsStartReturnPreferred(const NarakuPiece::PieceData& piece)
    {
        return piece.stageRole == NarakuPiece::StageRole::StartReturn || piece.startReturnCandidate.enabled;
    }

    // MatchesGridConstraints の条件を判定して結果を返す。
    bool MatchesGridConstraints(
        int gridX,
        int gridZ,
        int gridSize,
        const GridPlacement* northPlacement,
        const GridPlacement* westPlacement,
        const LoadedPiece& candidate,
        std::string* outMismatchReason)
    {
        const auto setReason = [&](const std::string& msg) {
            if (outMismatchReason != nullptr)
            {
                *outMismatchReason = msg;
            }
        };

        // 1. 北側の判定
        if (gridZ == 0)
        {
            if (candidate.data.edgeCategories.north != NarakuPiece::StageCategory::Blocked)
            {
                setReason("North edge is not Blocked (required at top boundary)");
                return false;
            }
        }
        else
        {
            if (candidate.data.edgeCategories.north == NarakuPiece::StageCategory::Blocked)
            {
                setReason("North edge is Blocked (forbidden for inner connection)");
                return false;
            }

            if (northPlacement != nullptr && !AreConnectionCategoriesCompatible(
                northPlacement->piece->data.edgeCategories.south,
                candidate.data.edgeCategories.north))
            {
                setReason("North edge category (" + std::string(NarakuPiece::ToString(candidate.data.edgeCategories.north)) +
                          ") does not match North neighbor's South edge category (" +
                          std::string(NarakuPiece::ToString(northPlacement->piece->data.edgeCategories.south)) + ")");
                return false;
            }

            if (northPlacement != nullptr && !NarakuPiece::AreOpposingEdgeHeightsCompatible(
                northPlacement->piece->data, NarakuPiece::Direction::South,
                candidate.data, NarakuPiece::Direction::North))
            {
                setReason("North edge vertex height delta is 3 or greater");
                return false;
            }
        }

        // 2. 南側の判定
        if (gridZ == gridSize - 1)
        {
            if (candidate.data.edgeCategories.south != NarakuPiece::StageCategory::Blocked)
            {
                setReason("South edge is not Blocked (required at bottom boundary)");
                return false;
            }
        }
        else
        {
            if (candidate.data.edgeCategories.south == NarakuPiece::StageCategory::Blocked)
            {
                setReason("South edge is Blocked (forbidden for inner connection)");
                return false;
            }
        }

        // 3. 西側の判定
        if (gridX == 0)
        {
            if (candidate.data.edgeCategories.west != NarakuPiece::StageCategory::Blocked)
            {
                setReason("West edge is not Blocked (required at left boundary)");
                return false;
            }
        }
        else
        {
            if (candidate.data.edgeCategories.west == NarakuPiece::StageCategory::Blocked)
            {
                setReason("West edge is Blocked (forbidden for inner connection)");
                return false;
            }

            if (westPlacement != nullptr && !AreConnectionCategoriesCompatible(
                westPlacement->piece->data.edgeCategories.east,
                candidate.data.edgeCategories.west))
            {
                setReason("West edge category (" + std::string(NarakuPiece::ToString(candidate.data.edgeCategories.west)) +
                          ") does not match West neighbor's East edge category (" +
                          std::string(NarakuPiece::ToString(westPlacement->piece->data.edgeCategories.east)) + ")");
                return false;
            }

            if (westPlacement != nullptr && !NarakuPiece::AreOpposingEdgeHeightsCompatible(
                westPlacement->piece->data, NarakuPiece::Direction::East,
                candidate.data, NarakuPiece::Direction::West))
            {
                setReason("West edge vertex height delta is 3 or greater");
                return false;
            }
        }

        // 4. 東側の判定
        if (gridX == gridSize - 1)
        {
            if (candidate.data.edgeCategories.east != NarakuPiece::StageCategory::Blocked)
            {
                setReason("East edge is not Blocked (required at right boundary)");
                return false;
            }
        }
        else
        {
            if (candidate.data.edgeCategories.east == NarakuPiece::StageCategory::Blocked)
            {
                setReason("East edge is Blocked (forbidden for inner connection)");
                return false;
            }
        }

        // trueを返す。
        return true;
    }

    /** @brief 中央ステージを仮壁として使う際に、内側接続だけを検証します。 */
    bool MatchesInnerGridConstraints(
        int gridX,
        int gridZ,
        int gridSize,
        const GridPlacement* northPlacement,
        const GridPlacement* westPlacement,
        const LoadedPiece& candidate,
        std::string* outMismatchReason)
    {
        const auto setReason = [&](const std::string& message) {
            if (outMismatchReason != nullptr)
            {
                *outMismatchReason = message;
            }
        };

        // 条件 (gridZ > 0) を確認する。
        if (gridZ > 0)
        {
            if (candidate.data.edgeCategories.north == NarakuPiece::StageCategory::Blocked)
            {
                setReason("North edge is Blocked (forbidden for inner connection)");
                return false;
            }

            if (northPlacement != nullptr && !AreConnectionCategoriesCompatible(
                northPlacement->piece->data.edgeCategories.south,
                candidate.data.edgeCategories.north))
            {
                setReason("North inner edge category does not match");
                return false;
            }

            if (northPlacement != nullptr && !NarakuPiece::AreOpposingEdgeHeightsCompatible(
                northPlacement->piece->data, NarakuPiece::Direction::South,
                candidate.data, NarakuPiece::Direction::North))
            {
                setReason("North inner edge vertex height delta is 3 or greater");
                return false;
            }
        }

        // 条件 (gridZ < gridSize - 1 && candidate.data.edgeCategories.south == NarakuPiece::Stage など を確認する。
        if (gridZ < gridSize - 1 && candidate.data.edgeCategories.south == NarakuPiece::StageCategory::Blocked)
        {
            setReason("South edge is Blocked (forbidden for inner connection)");
            return false;
        }

        if (gridX > 0)
        {
            if (candidate.data.edgeCategories.west == NarakuPiece::StageCategory::Blocked)
            {
                setReason("West edge is Blocked (forbidden for inner connection)");
                return false;
            }

            if (westPlacement != nullptr && !AreConnectionCategoriesCompatible(
                westPlacement->piece->data.edgeCategories.east,
                candidate.data.edgeCategories.west))
            {
                setReason("West inner edge category does not match");
                return false;
            }

            if (westPlacement != nullptr && !NarakuPiece::AreOpposingEdgeHeightsCompatible(
                westPlacement->piece->data, NarakuPiece::Direction::East,
                candidate.data, NarakuPiece::Direction::West))
            {
                setReason("West inner edge vertex height delta is 3 or greater");
                return false;
            }
        }

        // 条件 (gridX < gridSize - 1 && candidate.data.edgeCategories.east == NarakuPiece::StageC など を確認する。
        if (gridX < gridSize - 1 && candidate.data.edgeCategories.east == NarakuPiece::StageCategory::Blocked)
        {
            setReason("East edge is Blocked (forbidden for inner connection)");
            return false;
        }

        return true;
    }

    // 小ステージ For セルを選択する。
    bool SelectPieceForCell(
        const CandidatePools& candidatePools,
        const std::vector<GridPlacement>& placements,
        int gridX,
        int gridZ,
        int gridSize,
        int startX,
        int startZ,
        bool requireStartReturn,
        bool allowCentralFallback,
        const NarakuStageGenerator::AreaGenerationContext* context,
        GridPlacement& outPlacement,
        std::stringstream& logStream,
        std::string* outError)
    {
        // northPlacement は northPlacementを保持し、条件を満たすか判定するために使う。
        const GridPlacement* northPlacement = nullptr;
        // westPlacement は westPlacementを保持し、条件を満たすか判定するために使う。
        const GridPlacement* westPlacement = nullptr;

        // placementsの要素数分を順に処理する。各回で northPlacementを更新する。westPlacementを更新する。
        for (const GridPlacement& placement : placements)
        {
            if (placement.gridX == gridX && placement.gridZ == gridZ - 1)
            {
                northPlacement = &placement;
            }
            else if (placement.gridX == gridX - 1 && placement.gridZ == gridZ)
            {
                westPlacement = &placement;
            }
        }

        // Print constraints
        logStream << "[Cell (" << gridX << ", " << gridZ << ")] Constraints:\n";

        if (gridZ == 0) logStream << "  - North: Blocked (Top border)\n";
        else if (northPlacement != nullptr) logStream << "  - North: Connect to \"" << WideToUtf8(GetFileNamePart(northPlacement->piece->sourcePath)) << "\" South (" << NarakuPiece::ToString(northPlacement->piece->data.edgeCategories.south) << ")\n";
        else logStream << "  - North: Not Blocked\n";

        // 条件 (gridZ == gridSize - 1) を確認する。
        if (gridZ == gridSize - 1) logStream << "  - South: Blocked (Bottom border)\n";
        else logStream << "  - South: Not Blocked\n";

        // 条件 (gridX == 0) を確認する。
        if (gridX == 0) logStream << "  - West: Blocked (Left border)\n";
        else if (westPlacement != nullptr) logStream << "  - West: Connect to \"" << WideToUtf8(GetFileNamePart(westPlacement->piece->sourcePath)) << "\" East (" << NarakuPiece::ToString(westPlacement->piece->data.edgeCategories.east) << ")\n";
        else logStream << "  - West: Not Blocked\n";

        // 条件 (gridX == gridSize - 1) を確認する。
        if (gridX == gridSize - 1) logStream << "  - East: Blocked (Right border)\n";
        else logStream << "  - East: Not Blocked\n";

        // is 開始 セルを用意する。
        // isStartCell は is 開始 セルのフラグ。条件分岐の切り替えに使う。
        const bool isStartCell = requireStartReturn && (gridX == startX && gridZ == startZ);
        // requirement は requirementを保持し、配列や一覧の参照位置を指定する。
        const CellRequirement requirement = GetCellRequirement(gridX, gridZ, gridSize);
        // pool は poolを保持し、any_of に渡すときに使う。
        const std::vector<const LoadedPiece*>* pool =
            &candidatePools.pools[static_cast<int>(requirement.category)];
        // hasStartCandidate は has 開始 Candidateのフラグ。対象の状態を表すために使う。
        const bool hasStartCandidate = std::any_of(
            pool->begin(),
            pool->end(),
            [context](const LoadedPiece* piece)
            {
                return IsPieceEligibleForArea(*piece, context) && IsStartReturnPreferred(piece->data);
            });
        // usesCentralFallback は usesCentralFallbackのフラグ。条件分岐の切り替えに使う。
        bool usesCentralFallback = allowCentralFallback &&
            (pool->empty() || (isStartCell && !hasStartCandidate));
        if (usesCentralFallback)
        {
            pool = &candidatePools.pools[static_cast<int>(PlacementCategory::Central)];
            logStream << "  - Central fallback enabled for " << ToString(requirement.category) << "\n";
        }

        // Filter compatible candidates
        // matchedCandidates は matchedCandidatesを保持し、条件を満たすか判定するために使う。
        std::vector<const LoadedPiece*> matchedCandidates;
        // mismatchLogs は mismatchLogsの一覧。対応する要素を取り出すときや順番に処理するときに使う。
        std::vector<std::string> mismatchLogs;

        // *poolの要素数分を順に処理する。各回で mismatchReasonを更新する。matchesを更新する。
        for (const LoadedPiece* candidate : *pool)
        {
            // mismatchReason は mismatchReasonを保持し、MatchesInnerGridConstraints に渡すときに使う。
            std::string mismatchReason;
            // matches は matchesのフラグ。条件分岐の切り替えに使う。
            bool matches = IsPieceEligibleForArea(*candidate, context);

            if (!matches) mismatchReason = "area depth/sublayer tag does not match";
            if (matches) matches = usesCentralFallback
                ? MatchesInnerGridConstraints(gridX, gridZ, gridSize, northPlacement, westPlacement, *candidate, &mismatchReason)
                : MatchesGridConstraints(gridX, gridZ, gridSize, northPlacement, westPlacement, *candidate, &mismatchReason);

            // 条件 (matches && candidate->data.layerTransition.role != NarakuPiece::LayerTransitionRo など を確認する。
            if (matches && candidate->data.layerTransition.role != NarakuPiece::LayerTransitionRole::None)
            {
                matches = false;
                mismatchReason = "layer transition piece is reserved for a required gate slot";
            }

            if (matches && candidate->data.baseType != NarakuPiece::BaseType::None)
            {
                matches = false;
                mismatchReason = "base piece is reserved for its guaranteed area";
            }

            // is Candidate 開始を用意する。
            // isCandidateStart は is Candidate 開始のフラグ。条件分岐の切り替えに使う。
            const bool isCandidateStart = IsStartReturnPreferred(candidate->data);

            // 条件 (isStartCell) を確認する。
            if (isStartCell)
            {
                if (matches && !isCandidateStart && !usesCentralFallback)
                {
                    matches = false;
                    mismatchReason = "stageRole is not StartReturn (required for designated start cell)";
                }
            }
            else
            {
                if (matches && isCandidateStart)
                {
                    matches = false;
                    mismatchReason = "stageRole is StartReturn (forbidden for non-start cell)";
                }
            }

            // requireDistinctCentralを用意する。
            // requireDistinctCentral は requireDistinctCentralのフラグ。条件分岐の切り替えに使う。
            const bool requireDistinctCentral = gridSize == k4x4GridSize &&
                requirement.category == PlacementCategory::Central &&
                candidatePools.pools[static_cast<int>(PlacementCategory::Central)].size() >= 4;
            if (matches && requireDistinctCentral)
            {
                // alreadySelected は already 選択のフラグ。条件分岐の切り替えに使う。
                const bool alreadySelected = std::any_of(
                    placements.begin(),
                    placements.end(),
                    [candidate, gridSize](const GridPlacement& placement)
                    {
                        return GetCellRequirement(placement.gridX, placement.gridZ, gridSize).category == PlacementCategory::Central &&
                            placement.piece == candidate;
                    });
                if (alreadySelected)
                {
                    matches = false;
                    mismatchReason = "Central piece is already used in this 4x4 map";
                }
            }

            // ファイル Nameを用意する。
            // fileName は WideToUtf8 から取得した ファイル 名前。後続の計算や参照に使う。
            std::string fileName = WideToUtf8(GetFileNamePart(candidate->sourcePath));

            if (matches)
            {
                matchedCandidates.push_back(candidate);
            }
            else
            {
                mismatchLogs.push_back("  - \"" + fileName + "\": " + mismatchReason);
            }
        }

        // 条件 (matchedCandidates.empty() && allowCentralFallback && !usesCentralFallback && requ など を確認する。
        if (matchedCandidates.empty() && allowCentralFallback && !usesCentralFallback &&
            requirement.category != PlacementCategory::Central)
        {
            logStream << "  - Central fallback enabled because no edge-category-compatible candidate remained.\n";
            usesCentralFallback = true;

            // candidatePools.pools[static_cast<int>(PlacementCategory::Central)]の要素数分を順に処理する。各回で mismatchReasonを更新する。matchesを更新する。
            for (const LoadedPiece* candidate : candidatePools.pools[static_cast<int>(PlacementCategory::Central)])
            {
                // mismatchReason は mismatchReasonを保持し、MatchesInnerGridConstraints に渡すときに使う。
                std::string mismatchReason;
                // matches は matchesのフラグ。条件分岐の切り替えに使う。
                bool matches = IsPieceEligibleForArea(*candidate, context);

                if (!matches) mismatchReason = "area depth/sublayer tag does not match";
                if (matches) matches = MatchesInnerGridConstraints(
                    gridX,
                    gridZ,
                    gridSize,
                    northPlacement,
                    westPlacement,
                    *candidate,
                    &mismatchReason);
                if (matches && candidate->data.layerTransition.role != NarakuPiece::LayerTransitionRole::None)
                {
                    matches = false;
                    mismatchReason = "layer transition piece is reserved for a required gate slot";
                }

                if (matches && candidate->data.baseType != NarakuPiece::BaseType::None)
                {
                    matches = false;
                    mismatchReason = "base piece is reserved for its guaranteed area";
                }

                // isCandidateStart は is Candidate 開始のフラグ。条件分岐の切り替えに使う。
                const bool isCandidateStart = IsStartReturnPreferred(candidate->data);

                if ((isStartCell && !isCandidateStart && !usesCentralFallback) ||
                    (!isStartCell && isCandidateStart))
                {
                    matches = false;
                    mismatchReason = isStartCell
                        ? "stageRole is not StartReturn (required for designated start cell)"
                        : "stageRole is StartReturn (forbidden for non-start cell)";
                }

                // 条件 (matches) を確認する。
                if (matches)
                {
                    matchedCandidates.push_back(candidate);
                }
                else
                {
                    mismatchLogs.push_back(
                        "  - Central fallback \"" + WideToUtf8(GetFileNamePart(candidate->sourcePath)) + "\": " + mismatchReason);
                }
            }
        }

        logStream << "  Compatibility Check Results:\n";

        // mismatchLogsの要素数分を順に処理する。
        for (const std::string& msg : mismatchLogs)
        {
            logStream << "    " << msg << "\n";
        }

        // 条件 (matchedCandidates.empty()) を確認する。
        if (matchedCandidates.empty())
        {
            logStream << "  -> FAILURE: No compatible pieces found under these constraints.\n";

            if (outError != nullptr)
            {
                *outError = logStream.str();
            }

            return false;
        }

        // RetainHighestPriorityPiecesを処理する。
        RetainHighestPriorityPieces(matchedCandidates, context);

        // 条件に一致した候補からランダムに選出する。
        int randomIndex = std::rand() % static_cast<int>(matchedCandidates.size());
        // selectedPiece は 選択 小ステージを保持し、GetFileNamePart に渡すときに使う。
        const LoadedPiece* selectedPiece = matchedCandidates[randomIndex];
        // selectedFileName は WideToUtf8 から取得した 選択 ファイル 名前。後続の計算や参照に使う。
        std::string selectedFileName = WideToUtf8(GetFileNamePart(selectedPiece->sourcePath));

        logStream << "  -> SUCCESS: Found " << matchedCandidates.size() << " compatible pieces. Selected: \"" << selectedFileName << "\"\n";

        // outPlacement.pieceを更新する。
        outPlacement.piece = selectedPiece;
        outPlacement.gridX = gridX;
        outPlacement.gridZ = gridZ;
        outPlacement.usesCentralFallback = usesCentralFallback;
        outPlacement.isStartReturnPlacement = isStartCell;
        return true;
    }

    // レイヤー 中心 Coordを計算する。
    float ComputeLayerCenterCoord(int gridIndex, int gridSize, int cellCount, float cellSize)
    {
        // layerSpan は レイヤー Spanを保持し、処理結果として呼び出し元へ返す。
        const float layerSpan = static_cast<float>(cellCount) * cellSize;
        // wholeSpan は wholeSpanを保持し、処理結果として呼び出し元へ返す。
        const float wholeSpan = static_cast<float>(gridSize * cellCount) * cellSize;
        return -wholeSpan * 0.5f + layerSpan * 0.5f + static_cast<float>(gridIndex) * layerSpan;
    }

    // セル インデックスを取得する。
    int GetCellIndex(const NarakuPiece::PieceData& piece, int cellX, int cellZ)
    {
        return cellZ * (piece.gridWidth - 1) + cellX;
    }

    // 頂点 インデックスを取得する。
    int GetVertexIndex(int gridWidth, int gridX, int gridZ)
    {
        return gridZ * gridWidth + gridX;
    }

    // セル 中心 ワールドを計算する。
    NarakuMap::Vec2 ComputeCellCenterWorld(const NarakuMap::TerrainLayer& layer, int cellX, int cellZ)
    {
        // minX は 最小 X座標を保持し、関連する処理で状態や値を参照するために使う。
        const float minX = layer.center.x - (static_cast<float>(layer.gridWidth - 1) * layer.cellSize * 0.5f);
        // minZ は 最小 Z座標を保持し、関連する処理で状態や値を参照するために使う。
        const float minZ = layer.center.z - (static_cast<float>(layer.gridHeight - 1) * layer.cellSize * 0.5f);

        // 地点を用意する。
        // point は 地点を保持し、処理結果として呼び出し元へ返す。
        NarakuMap::Vec2 point = {};
        point.x = minX + (static_cast<float>(cellX) + 0.5f) * layer.cellSize;
        point.z = minZ + (static_cast<float>(cellZ) + 0.5f) * layer.cellSize;
        return point;
    }

    // Boundary_Closureを反映する。
    void ApplyBoundaryClosure(const GridPlacement& placement, int gridSize, NarakuMap::TerrainLayer& layer)
    {
        // hasNorthNeighbor は hasNorthNeighborのフラグ。条件分岐の切り替えに使う。
        const bool hasNorthNeighbor = placement.gridZ > 0;
        // hasSouthNeighbor は hasSouthNeighborのフラグ。条件分岐の切り替えに使う。
        const bool hasSouthNeighbor = placement.gridZ < (gridSize - 1);
        // hasWestNeighbor は hasWestNeighborのフラグ。条件分岐の切り替えに使う。
        const bool hasWestNeighbor = placement.gridX > 0;
        // hasEastNeighbor は hasEastNeighborのフラグ。条件分岐の切り替えに使う。
        const bool hasEastNeighbor = placement.gridX < (gridSize - 1);
        // cellWidth は セル 幅を保持し、adjustBoundaryCell に渡すときに使う。
        const int cellWidth = layer.gridWidth - 1;
        // cellHeight は セル 高さを保持し、adjustBoundaryCell に渡すときに使う。
        const int cellHeight = layer.gridHeight - 1;
        const std::uint32_t cliffEdge = NarakuMap::CellAttributeCliffEdge;
        // blocked は blockedを保持し、SetCellAttributeFlags に渡すときに使う。
        const std::uint32_t blocked = NarakuMap::CellAttributeBlocked;

        // adjust Boundary セルを用意する。
        // adjustBoundaryCell は adjust Boundary セルを保持し、関連する処理で状態や値を参照するために使う。
        const auto adjustBoundaryCell = [&](const int cellX, const int cellZ)
        {
            /// マップ外移動は既存の床範囲判定で止まるため、外周セルは通行可でも外へは出ない。
            const std::uint32_t flags = NarakuMap::GetCellAttributeFlags(layer, cellX, cellZ);
            NarakuMap::SetCellAttributeFlags(layer, cellX, cellZ, flags & ~blocked);
        };

        // 条件 (!hasNorthNeighbor) を確認する。
        if (!hasNorthNeighbor)
        {
            // cellXがcellWidth未満の範囲を順に処理する。各回で adjust Boundary セルを処理する。
            for (int cellX = 0; cellX < cellWidth; ++cellX)
            {
                adjustBoundaryCell(cellX, 0);
            }
        }

        // 条件 (!hasSouthNeighbor) を確認する。
        if (!hasSouthNeighbor)
        {
            // cellXがcellWidth未満の範囲を順に処理する。各回で adjust Boundary セルを処理する。
            for (int cellX = 0; cellX < cellWidth; ++cellX)
            {
                adjustBoundaryCell(cellX, cellHeight - 1);
            }
        }

        // 条件 (!hasWestNeighbor) を確認する。
        if (!hasWestNeighbor)
        {
            // cellZがcellHeight未満の範囲を順に処理する。各回で adjust Boundary セルを処理する。
            for (int cellZ = 0; cellZ < cellHeight; ++cellZ)
            {
                adjustBoundaryCell(0, cellZ);
            }
        }

        // 条件 (!hasEastNeighbor) を確認する。
        if (!hasEastNeighbor)
        {
            // cellZがcellHeight未満の範囲を順に処理する。各回で adjust Boundary セルを処理する。
            for (int cellZ = 0; cellZ < cellHeight; ++cellZ)
            {
                adjustBoundaryCell(cellWidth - 1, cellZ);
            }
        }
    }

    /** @brief 仮壁にした中央ステージの外周セルだけを通行不可にします。 */
    void ApplyCentralFallbackWalls(const GridPlacement& placement, int gridSize, NarakuMap::TerrainLayer& layer)
    {
        if (!placement.usesCentralFallback)
        {
            return;
        }

        // セル 幅を用意する。
        // cellWidth は セル 幅を保持し、blockCell に渡すときに使う。
        const int cellWidth = layer.gridWidth - 1;
        // cellHeight は セル 高さを保持し、blockCell に渡すときに使う。
        const int cellHeight = layer.gridHeight - 1;
        // blocked は blockedを保持し、SetCellAttributeFlags に渡すときに使う。
        const std::uint32_t blocked = NarakuMap::CellAttributeBlocked;
        // blockCell は block セルを保持し、関連する処理で状態や値を参照するために使う。
        const auto blockCell = [&](int cellX, int cellZ)
        {
            // flags は GetCellAttributeFlags から取得した フラグ。SetCellAttributeFlags に渡すときに使う。
            const std::uint32_t flags = NarakuMap::GetCellAttributeFlags(layer, cellX, cellZ);
            NarakuMap::SetCellAttributeFlags(layer, cellX, cellZ, flags | blocked);
        };

        // 条件 (placement.gridZ == 0) を確認する。
        if (placement.gridZ == 0)
        {
            // cellXがcellWidth未満の範囲を順に処理する。各回で block セルを処理する。
            for (int cellX = 0; cellX < cellWidth; ++cellX) blockCell(cellX, 0);
        }

        if (placement.gridZ == gridSize - 1)
        {
            // cellXがcellWidth未満の範囲を順に処理する。各回で block セルを処理する。
            for (int cellX = 0; cellX < cellWidth; ++cellX) blockCell(cellX, cellHeight - 1);
        }

        if (placement.gridX == 0)
        {
            // cellZがcellHeight未満の範囲を順に処理する。各回で block セルを処理する。
            for (int cellZ = 0; cellZ < cellHeight; ++cellZ) blockCell(0, cellZ);
        }

        if (placement.gridX == gridSize - 1)
        {
            // cellZがcellHeight未満の範囲を順に処理する。各回で block セルを処理する。
            for (int cellZ = 0; cellZ < cellHeight; ++cellZ) blockCell(cellWidth - 1, cellZ);
        }
    }

    // Fallback 開始 セルを検索する。
    NarakuPiece::GridPoint FindFallbackStartCell(const NarakuPiece::PieceData& piece)
    {
        // cellZがpiece.gridDepth - 1未満の範囲を順に処理する。各回で point.xを更新する。point.zを更新する。
        // cellZ は セル Z座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int cellZ = 0; cellZ < piece.gridDepth - 1; ++cellZ)
        {
            // cellXがpiece.gridWidth - 1未満の範囲を順に処理する。各回で point.xを更新する。point.zを更新する。
            // cellX は セル X座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
            for (int cellX = 0; cellX < piece.gridWidth - 1; ++cellX)
            {
                const NarakuPiece::CellData& cell = piece.cells[GetCellIndex(piece, cellX, cellZ)];

                if (!cell.deleted && cell.walkable && cell.waterDepth != NarakuPiece::WaterDepth::Lake)
                {
                    // point は 地点を保持し、処理結果として呼び出し元へ返す。
                    NarakuPiece::GridPoint point = {};
                    point.x = cellX;
                    point.z = cellZ;
                    return point;
                }
            }
        }

        // {}を返す。
        return {};
    }

    // セル Usable For 地点に該当するか判定する。
    bool IsCellUsableForPoint(const NarakuMap::TerrainLayer& layer, int cellX, int cellZ)
    {
        return NarakuMap::IsCellWalkable(layer, cellX, cellZ);
    }

    // 地形 レイヤーを組み立てる。
    NarakuMap::TerrainLayer BuildTerrainLayer(
        const GridPlacement& placement,
        int gridSize,
        int layerId,
        const std::vector<float>* floorHeights = nullptr,
        const std::vector<NarakuPiece::CellData>* floorCells = nullptr,
        float baseWorldY = 0.0f)
    {
        const NarakuPiece::PieceData& piece = placement.piece->data;

        // レイヤーを用意する。
        // layer は レイヤーを保持し、処理結果として呼び出し元へ返す。
        NarakuMap::TerrainLayer layer = {};
        layer.id = layerId;
        layer.gridWidth = piece.gridWidth;
        layer.gridHeight = piece.gridDepth;
        layer.cellSize = piece.cellSize;
        layer.center.x = ComputeLayerCenterCoord(placement.gridX, gridSize, piece.gridWidth - 1, piece.cellSize);
        layer.center.z = ComputeLayerCenterCoord(placement.gridZ, gridSize, piece.gridDepth - 1, piece.cellSize);
        layer.layerDepth = baseWorldY == 0.0f ? 0.0f : -baseWorldY;
        layer.baseWorldY = baseWorldY;
        const std::vector<NarakuPiece::CellData>& cells = floorCells != nullptr ? *floorCells : piece.cells;
        layer.groundTextureId = cells.empty() ? 0 : cells.front().groundTextureId;
        layer.heights = floorHeights != nullptr ? *floorHeights : piece.heights;

        // Ensure レイヤー Heightsを処理する。
        NarakuMap::EnsureLayerHeights(layer);
        NarakuMap::EnsureLayerVertexEnabled(layer);
        NarakuMap::EnsureLayerCellAttributes(layer);
        NarakuMap::EnsureLayerCellGroundTextures(layer);
        std::fill(layer.vertexEnabled.begin(), layer.vertexEnabled.end(), static_cast<std::uint8_t>(1u));

        // cellZがpiece.gridDepth - 1未満の範囲を順に処理する。各回で フラグを更新する。セル Attribute フラグを設定する。
        for (int cellZ = 0; cellZ < piece.gridDepth - 1; ++cellZ)
        {
            // cellXがpiece.gridWidth - 1未満の範囲を順に処理する。各回で フラグを更新する。セル Attribute フラグを設定する。
            for (int cellX = 0; cellX < piece.gridWidth - 1; ++cellX)
            {
                const NarakuPiece::CellData& cell = cells[GetCellIndex(piece, cellX, cellZ)];
                // flags は フラグを保持し、SetCellAttributeFlags に渡すときに使う。
                std::uint32_t flags = NarakuMap::CellAttributeNone;

                if (cell.deleted)
                {
                    flags |= NarakuMap::CellAttributeRemoved;
                }

                if (!cell.walkable)
                {
                    flags |= NarakuMap::CellAttributeBlocked;
                }

                if (cell.hole)
                {
                    flags |= NarakuMap::CellAttributeHole;
                }

                if (!cell.enemySpawnAllowed)
                {
                    flags |= NarakuMap::CellAttributeEnemySpawnBlocked;
                }

                if (cell.ropeAllowed)
                {
                    flags |= NarakuMap::CellAttributeRopeAnchor;
                }

                // (cell.waterDepth) に応じて NarakuPiece::WaterDepth::Puddle と NarakuPiece::WaterDepth::Pond と NarakuPiece::WaterDepth::Lake と 既定値 などの処理を振り分ける。
                switch (cell.waterDepth)
                {
                case NarakuPiece::WaterDepth::Puddle:
                    flags |= NarakuMap::CellAttributeWaterPuddle;
                    break;
                case NarakuPiece::WaterDepth::Pond:
                    flags |= NarakuMap::CellAttributeWaterPond;
                    break;
                case NarakuPiece::WaterDepth::Lake:
                    flags |= NarakuMap::CellAttributeWaterLake | NarakuMap::CellAttributeBlocked;
                    break;
                default:
                    break;
                }

                NarakuMap::SetCellAttributeFlags(layer, cellX, cellZ, flags);
                NarakuMap::SetCellGroundTextureId(layer, cellX, cellZ, cell.groundTextureId);
            }
        }

        // Boundary_Closureを反映する。
        ApplyBoundaryClosure(placement, gridSize, layer);
        ApplyCentralFallbackWalls(placement, gridSize, layer);
        return layer;
    }

    // 採掘 Pointsを末尾に追加する。
    void AppendMiningPoints(
        const GridPlacement& placement,
        const NarakuMap::TerrainLayer& layer,
        int floorLayerId,
        NarakuMap::MapData& mapData)
    {
        const NarakuPiece::PieceData& piece = placement.piece->data;

        // piece.miningPointsの要素数分を順に処理する。各回で mapPoint.xzを更新する。mapPoint.layerIdを更新する。
        // index は インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (size_t index = 0; index < piece.miningPoints.size(); ++index)
        {
            const NarakuPiece::MiningPointData& piecePoint = piece.miningPoints[index];

            if (piecePoint.floorLayerId != floorLayerId) continue;
            // mapPoint は マップ 地点を作業値として保持し、処理中に更新する。
            NarakuMap::MiningPoint mapPoint = {};
            mapPoint.xz = ComputeCellCenterWorld(layer, piecePoint.cell.x, piecePoint.cell.z);
            mapPoint.layerId = layer.id;
            mapPoint.visualType = piecePoint.visualType;
            mapPoint.discovered = piecePoint.initiallyRecorded;
            mapPoint.enabled = true;
            mapPoint.respawnCandidate = false;

            if (!piecePoint.id.empty())
            {
                mapPoint.relicName = piecePoint.id;
            }
            else
            {
                std::ostringstream oss;
                oss << piece.id << "_mining_" << index;
                mapPoint.relicName = oss.str();
            }

            mapData.miningPoints.push_back(mapPoint);
        }
    }

    // Fishing_Pointsを末尾に追加する。
    void AppendFishingPoints(
        const GridPlacement& placement,
        const NarakuMap::TerrainLayer& layer,
        int floorLayerId,
        const std::vector<NarakuPiece::CellData>& floorCells,
        NarakuMap::MapData& mapData)
    {
        const NarakuPiece::PieceData& piece = placement.piece->data;
        // cellWidth は セル 幅を保持し、関連する処理で状態や値を参照するために使う。
        const int cellWidth = piece.gridWidth - 1;

        // piece.fishingPointsの要素数分を順に処理する。各回で mapPoint.xzを更新する。mapPoint.layerIdを更新する。
        // index は インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (size_t index = 0; index < piece.fishingPoints.size(); ++index)
        {
            const NarakuPiece::FishingPointData& piecePoint = piece.fishingPoints[index];

            if (piecePoint.floorLayerId != floorLayerId) continue;
            // mapPoint は マップ 地点を作業値として保持し、処理中に更新する。
            NarakuMap::FishingPoint mapPoint = {};
            mapPoint.xz = ComputeCellCenterWorld(layer, piecePoint.shoreCell.x, piecePoint.shoreCell.z);
            mapPoint.layerId = layer.id;
            // waterIndex は water インデックスを保持し、配列や一覧の参照位置を指定する。
            const int waterIndex = piecePoint.waterCell.z * cellWidth + piecePoint.waterCell.x;
            mapPoint.lake = waterIndex >= 0 && waterIndex < static_cast<int>(floorCells.size()) &&
                floorCells[static_cast<size_t>(waterIndex)].waterDepth == NarakuPiece::WaterDepth::Lake;
            mapPoint.id = piecePoint.id.empty()
                ? piece.id + "_fishing_" + std::to_string(index)
                : piecePoint.id;
            mapData.fishingPoints.push_back(mapPoint);
        }
    }

    // Environment_Objectsを末尾に追加する。
    void AppendEnvironmentObjects(
        const GridPlacement& placement,
        const NarakuMap::TerrainLayer& layer,
        int floorLayerId,
        NarakuMap::MapData& mapData)
    {
        const NarakuPiece::PieceData& piece = placement.piece->data;

        // piece.environmentObjectsの要素数分を順に処理する。各回で mapObject.modelIdを更新する。mapObject.xzを更新する。
        for (const NarakuPiece::EnvironmentObjectData& pieceObject : piece.environmentObjects)
        {
            if (pieceObject.floorLayerId != floorLayerId) continue;
            // mapObject は マップ オブジェクトを作業値として保持し、処理中に更新する。
            NarakuMap::EnvironmentObject mapObject = {};
            mapObject.modelId = pieceObject.modelId;
            mapObject.xz = ComputeCellCenterWorld(layer, pieceObject.cell.x, pieceObject.cell.z);
            mapObject.layerId = layer.id;
            mapObject.scaleX = pieceObject.scaleX;
            mapObject.scaleY = pieceObject.scaleY;
            mapObject.scaleZ = pieceObject.scaleZ;
            mapObject.rotationQuarterTurns = pieceObject.rotationQuarterTurns;
            mapObject.footprintAnchored = true;
            mapObject.pointLightEnabled = pieceObject.pointLightEnabled;
            mapObject.pointLightOffsetY = pieceObject.pointLightOffsetY;
            mapObject.pointLightColorR = pieceObject.pointLightColorR;
            mapObject.pointLightColorG = pieceObject.pointLightColorG;
            mapObject.pointLightColorB = pieceObject.pointLightColorB;
            mapObject.pointLightIntensity = pieceObject.pointLightIntensity;
            mapObject.pointLightRange = pieceObject.pointLightRange;
            mapData.environmentObjects.push_back(mapObject);
        }
    }

    // ロープ 地点を末尾に追加する。
    void AppendRopePoint(
        const GridPlacement& placement,
        const NarakuMap::TerrainLayer& layer,
        NarakuMap::MapData& mapData,
        const NarakuMap::TerrainLayer* upperFloor = nullptr)
    {
        const NarakuPiece::PieceData& piece = placement.piece->data;

        if (!piece.rope.enabled)
        {
            return;
        }

        // ロープを用意する。
        // rope は ロープを保持し、条件を満たすか判定するために使う。
        NarakuMap::RopePoint rope = {};
        const NarakuMap::TerrainLayer& topLayer = upperFloor != nullptr ? *upperFloor : layer;
        rope.topXZ = ComputeCellCenterWorld(topLayer, piece.rope.top.x, piece.rope.top.z);
        rope.bottomXZ = ComputeCellCenterWorld(layer, piece.rope.bottom.x, piece.rope.bottom.z);
        rope.topLayerId = topLayer.id;
        rope.bottomLayerId = layer.id;
        mapData.ropes.push_back(rope);
    }

    // 床 Connectionsを末尾に追加する。
    void AppendFloorConnections(
        const GridPlacement& placement,
        size_t primaryLayerIndex,
        NarakuMap::MapData& mapData)
    {
        const NarakuPiece::PieceData& piece = placement.piece->data;
        // findLayer は find レイヤーを保持し、関連する処理で状態や値を参照するために使う。
        const auto findLayer = [&](int pieceFloorLayerId) -> const NarakuMap::TerrainLayer*
        {
            if (pieceFloorLayerId == 0)
                return primaryLayerIndex < mapData.terrainLayers.size() ? &mapData.terrainLayers[primaryLayerIndex] : nullptr;
            // piece.additionalFloorLayersの要素数分を順に処理する。
            for (size_t index = 0; index < piece.additionalFloorLayers.size(); ++index)
            {
                if (piece.additionalFloorLayers[index].id != pieceFloorLayerId) continue;
                // runtimeIndex は runtime インデックスを保持し、配列や一覧の参照位置を指定する。
                const size_t runtimeIndex = primaryLayerIndex + 1u + index;
                return runtimeIndex < mapData.terrainLayers.size() ? &mapData.terrainLayers[runtimeIndex] : nullptr;
            }

            return nullptr;
        };

        // piece.floorConnectionsの要素数分を順に処理する。各回で push_backを処理する。ロープを更新する。
        for (const NarakuPiece::FloorConnectionData& connection : piece.floorConnections)
        {
            // fromLayer は findLayer から取得した from レイヤー。後続処理を続けられるか判定するために使う。
            const NarakuMap::TerrainLayer* fromLayer = findLayer(connection.fromFloorLayerId);
            // toLayer は findLayer から取得した to レイヤー。後続処理を続けられるか判定するために使う。
            const NarakuMap::TerrainLayer* toLayer = findLayer(connection.toFloorLayerId);

            if (fromLayer == nullptr || toLayer == nullptr) continue;
            // fromXZ は ComputeCellCenterWorld から取得した fromXZ。後続の計算や参照に使う。
            const NarakuMap::Vec2 fromXZ = ComputeCellCenterWorld(*fromLayer, connection.fromCell.x, connection.fromCell.z);
            // toXZ は ComputeCellCenterWorld から取得した toXZ。後続の計算や参照に使う。
            const NarakuMap::Vec2 toXZ = ComputeCellCenterWorld(*toLayer, connection.toCell.x, connection.toCell.z);

            if (connection.type == NarakuPiece::FloorConnectionType::Walk)
            {
                mapData.floorWalkConnections.push_back({ fromXZ, toXZ, fromLayer->id, toLayer->id });
                continue;
            }

            // ロープを用意する。
            // rope は ロープを作業値として保持し、処理中に更新する。
            NarakuMap::RopePoint rope = {};

            if (fromLayer->baseWorldY >= toLayer->baseWorldY)
            {
                rope = { fromXZ, toXZ, fromLayer->id, toLayer->id };
            }
            else
            {
                rope = { toXZ, fromXZ, toLayer->id, fromLayer->id };
            }

            mapData.ropes.push_back(rope);
        }
    }

    // 小ステージ Seam Connectionsを末尾に追加する。
    bool AppendPieceSeamConnections(
        const NarakuMap::TerrainLayer& first,
        const NarakuMap::TerrainLayer& second,
        bool east,
        NarakuMap::MapData& mapData)
    {
        // maximumWalkingSeamStep は 最大 Walking Seam ステップを保持し、条件を満たすか判定するために使う。
        constexpr float maximumWalkingSeamStep = 0.55f;
        // cellCount は セル 件数を保持し、処理対象の数や範囲を決めるために使う。
        const int cellCount = east ? first.gridHeight - 1 : first.gridWidth - 1;
        // connected は connectedのフラグ。判定結果として呼び出し元に返す。
        bool connected = false;

        // offsetがcellCount未満の範囲を順に処理する。各回で push_backを処理する。connectedを更新する。
        // offset は オフセットを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int offset = 0; offset < cellCount; ++offset)
        {
            // firstX は 先頭 X座標を保持し、条件を満たすか判定するために使う。
            const int firstX = east ? first.gridWidth - 2 : offset;
            // firstZ は 先頭 Z座標を保持し、条件を満たすか判定するために使う。
            const int firstZ = east ? offset : first.gridHeight - 2;
            // secondX は second X座標を保持し、条件を満たすか判定するために使う。
            const int secondX = east ? 0 : offset;
            // secondZ は second Z座標を保持し、条件を満たすか判定するために使う。
            const int secondZ = east ? offset : 0;

            if (!NarakuMap::IsCellWalkable(first, firstX, firstZ) ||
                !NarakuMap::IsCellWalkable(second, secondX, secondZ))
            {
                continue;
            }

            // edgeX は edge X座標を保持し、GetVertexHeight に渡すときに使う。
            const int edgeX = firstX + (east ? 1 : 0);
            // edgeZ は edge Z座標を保持し、GetVertexHeight に渡すときに使う。
            const int edgeZ = firstZ + (east ? 0 : 1);
            // dx は dxを保持し、GetVertexHeight に渡すときに使う。
            const int dx = east ? 0 : 1;
            // dz は dzを保持し、GetVertexHeight に渡すときに使う。
            const int dz = east ? 1 : 0;

            if (std::fabs(NarakuMap::GetVertexHeight(first, edgeX, edgeZ) -
                    NarakuMap::GetVertexHeight(second, secondX, secondZ)) > maximumWalkingSeamStep ||
                std::fabs(NarakuMap::GetVertexHeight(first, edgeX + dx, edgeZ + dz) -
                    NarakuMap::GetVertexHeight(second, secondX + dx, secondZ + dz)) > maximumWalkingSeamStep)
            {
                continue;
            }

            mapData.floorWalkConnections.push_back({
                ComputeCellCenterWorld(first, firstX, firstZ),
                ComputeCellCenterWorld(second, secondX, secondZ), first.id, second.id });
            connected = true;
        }

        return connected;
    }

    // レイヤー 出入口 地点を末尾に追加する。
    void AppendLayerGatePoint(const GridPlacement& placement, const NarakuMap::TerrainLayer& layer, NarakuMap::MapData& mapData)
    {
        if (placement.usesHoleTransition && placement.piece->data.holeRope.enabled)
        {
            const NarakuPiece::HoleRopeData& holeRope = placement.piece->data.holeRope;
            // gate は gateを作業値として保持し、処理中に更新する。
            NarakuMap::LayerGatePoint gate = {};
            gate.isEntry = false;
            gate.ropeXZ = ComputeCellCenterWorld(layer, holeRope.holeCell.x, holeRope.holeCell.z);
            gate.loadXZ = ComputeCellCenterWorld(layer, holeRope.supportCell.x, holeRope.supportCell.z);
            gate.layerId = layer.id;
            mapData.layerGates.push_back(gate);
            return;
        }

        const NarakuPiece::LayerTransitionData& transition = placement.piece->data.layerTransition;

        if (transition.role == NarakuPiece::LayerTransitionRole::None || !transition.ropePointEnabled)
        {
            return;
        }

        // 出入口を用意する。
        // gate は gateを作業値として保持し、処理中に更新する。
        NarakuMap::LayerGatePoint gate = {};
        gate.isEntry = transition.role == NarakuPiece::LayerTransitionRole::Entry;
        gate.ropeXZ = ComputeCellCenterWorld(layer, transition.ropePoint.x, transition.ropePoint.z);
        gate.loadXZ = transition.loadPointEnabled
            ? ComputeCellCenterWorld(layer, transition.loadPoint.x, transition.loadPoint.z)
            : gate.ropeXZ;
        gate.layerId = layer.id;
        mapData.layerGates.push_back(gate);
    }

    // Base 地点を末尾に追加する。
    void AppendBasePoint(const GridPlacement& placement, const NarakuMap::TerrainLayer& layer, NarakuMap::MapData& mapData)
    {
        // type は typeを保持し、条件を満たすか判定するために使う。
        const NarakuPiece::BaseType type = placement.piece->data.baseType;

        if (type == NarakuPiece::BaseType::None) return;
        // base は baseを作業値として保持し、処理中に更新する。
        NarakuMap::BasePoint base;
        base.type = type == NarakuPiece::BaseType::ForwardBase
            ? NarakuMap::BaseType::ForwardBase : NarakuMap::BaseType::SecondBase;
        base.xz = layer.center;
        base.layerId = layer.id;
        base.footprintCells = type == NarakuPiece::BaseType::ForwardBase ? 3 : 2;
        base.modelOffsetX = placement.piece->data.baseModelOffsetX;
        base.modelOffsetY = placement.piece->data.baseModelOffsetY;
        base.modelOffsetZ = placement.piece->data.baseModelOffsetZ;
        mapData.bases.push_back(base);
    }

    // Same_Edge_Categoriesが存在するか判定する。
    bool HasSameEdgeCategories(const NarakuPiece::PieceData& lhs, const NarakuPiece::PieceData& rhs)
    {
        return lhs.edgeCategories.north == rhs.edgeCategories.north &&
            lhs.edgeCategories.south == rhs.edgeCategories.south &&
            lhs.edgeCategories.east == rhs.edgeCategories.east &&
            lhs.edgeCategories.west == rhs.edgeCategories.west;
    }

    // Walkable_Replacement_Edgesが存在するか判定する。
    bool HasWalkableReplacementEdges(
        const GridPlacement& placement,
        const LoadedPiece& candidate,
        const std::vector<GridPlacement>& placements)
    {
        using NarakuPiece::Direction;
        // matches は matchesを保持し、処理結果として呼び出し元へ返す。
        const auto matches = [&](int dx, int dz, Direction edge, Direction opposite)
        {
            // neighbor は FindPlacement から取得した neighbor。処理結果として呼び出し元に返す。
            const GridPlacement* neighbor = FindPlacement(
                placements, placement.gridX + dx, placement.gridZ + dz);
            return neighbor == nullptr || NarakuPiece::AreOpposingEdgeHeightsCompatible(
                candidate.data, edge, neighbor->piece->data, opposite);
        };
        return matches(0, -1, Direction::North, Direction::South) &&
            matches(0, 1, Direction::South, Direction::North) &&
            matches(-1, 0, Direction::West, Direction::East) &&
            matches(1, 0, Direction::East, Direction::West);
    }

    // InjectLayerTransitionPieces の条件を判定して結果を返す。
    bool InjectLayerTransitionPieces(
        int entryCount,
        int exitCount,
        int& remainingChoices,
        const std::vector<LoadedPiece>& candidates,
        std::vector<GridPlacement>& placements,
        const NarakuStageGenerator::AreaGenerationContext* context,
        std::stringstream& logStream)
    {
        if (entryCount == 0 && exitCount == 0) return true;
        if (remainingChoices <= 0) return false;
        const auto role = entryCount > 0
            ? NarakuPiece::LayerTransitionRole::Entry : NarakuPiece::LayerTransitionRole::Exit;
        struct Replacement
        {
            /// placementIndex は placement インデックスを保持し、配列や一覧の参照位置を指定する。
            size_t placementIndex = 0;
            /// piece は 小ステージを保持し、処理結果として呼び出し元へ返す。
            const LoadedPiece* piece = nullptr;
        };
        // replacements は replacementsを保持し、条件を満たすか判定するために使う。
        std::vector<Replacement> replacements;

        // candidatesの要素数分を順に処理する。各回で push_backを処理する。
        for (const LoadedPiece& candidate : candidates)
        {
            // regularTransition は regularTransitionのフラグ。条件分岐の切り替えに使う。
            const bool regularTransition = candidate.data.layerTransition.role == role &&
                candidate.data.layerTransition.ropePointEnabled;
            // holeTransition は holeTransitionのフラグ。条件分岐の切り替えに使う。
            const bool holeTransition = role == NarakuPiece::LayerTransitionRole::Exit && candidate.data.holeRope.enabled;

            if ((!regularTransition && !holeTransition) || !IsPieceEligibleForArea(candidate, context))
            {
                continue;
            }

            // placementsの要素数分を順に処理する。各回で push_backを処理する。
            for (size_t index = 0; index < placements.size(); ++index)
            {
                const GridPlacement& placement = placements[index];

                if (placement.isStartReturnPlacement ||
                    placement.piece->data.layerTransition.role != NarakuPiece::LayerTransitionRole::None ||
                    placement.usesHoleTransition ||
                    placement.piece->data.baseType != NarakuPiece::BaseType::None ||
                    !HasSameEdgeCategories(placement.piece->data, candidate.data) ||
                    !HasWalkableReplacementEdges(placement, candidate, placements))
                {
                    continue;
                }

                replacements.push_back({ index, &candidate });
            }
        }

        // 条件 (replacements.empty()) を確認する。
        if (replacements.empty())
        {
            logStream << "No compatible " << (role == NarakuPiece::LayerTransitionRole::Entry ? "entry" : "exit")
                << " transition piece was found.\n";
            return false;
        }

        // rotateを処理する。
        std::rotate(replacements.begin(),
            replacements.begin() + std::rand() % static_cast<int>(replacements.size()), replacements.end());
        std::stable_sort(replacements.begin(), replacements.end(), [context](const Replacement& lhs, const Replacement& rhs)
        {
            return GetPieceAreaPriority(*lhs.piece, context) > GetPieceAreaPriority(*rhs.piece, context);
        });

        // replacementsの要素数分を順に処理する。各回で placement.pieceを更新する。placement.usesHoleTransitionを更新する。
        for (const Replacement& replacement : replacements)
        {
            if (remainingChoices <= 0) break;
            --remainingChoices;
            GridPlacement& placement = placements[replacement.placementIndex];
            // previous は 直前を保持し、関連する処理で状態や値を参照するために使う。
            const GridPlacement previous = placement;
            placement.piece = replacement.piece;
            placement.usesHoleTransition =
                role == NarakuPiece::LayerTransitionRole::Exit && replacement.piece->data.holeRope.enabled;
            if (InjectLayerTransitionPieces(entryCount - (entryCount > 0), exitCount - (entryCount == 0),
                remainingChoices, candidates, placements, context, logStream))
            {
                return true;
            }

            placement = previous;
        }

        return false;
    }

    // InjectBasePiece の条件を判定して結果を返す。
    bool InjectBasePiece(
        NarakuPiece::BaseType type,
        const std::vector<LoadedPiece>& candidates,
        std::vector<GridPlacement>& placements,
        const NarakuStageGenerator::AreaGenerationContext* context,
        std::stringstream& logStream)
    {
        // target は find_if から取得した 対象。後続処理を続けられるか判定するために使う。
        const auto target = std::find_if(placements.begin(), placements.end(), [](const GridPlacement& placement)
        {
            return placement.gridX == 1 && placement.gridZ == 1;
        });

        if (target == placements.end()) return false;

        // matchesを用意する。
        // matches は matchesを保持し、条件を満たすか判定するために使う。
        std::vector<const LoadedPiece*> matches;

        // candidatesの要素数分を順に処理する。各回で push_backを処理する。
        for (const LoadedPiece& candidate : candidates)
        {
            if (candidate.data.baseType == type &&
                candidate.data.layerTransition.role == NarakuPiece::LayerTransitionRole::None &&
                IsPieceEligibleForArea(candidate, context) &&
                HasSameEdgeCategories(target->piece->data, candidate.data) &&
                HasWalkableReplacementEdges(*target, candidate, placements))
            {
                matches.push_back(&candidate);
            }
        }

        if (matches.empty())
        {
            logStream << "No base piece with matching edge categories was found for type "
                << NarakuPiece::ToString(type) << ".\n";
            return false;
        }

        RetainHighestPriorityPieces(matches, context);
        target->piece = matches[std::rand() % static_cast<int>(matches.size())];
        return true;
    }

    // レイヤー 地点を組み立てる。
    NarakuMap::LayerPoint BuildLayerPoint(const NarakuMap::TerrainLayer& layer, const NarakuPiece::GridPoint& cell)
    {
        // point は 地点を保持し、処理結果として呼び出し元へ返す。
        NarakuMap::LayerPoint point = {};
        point.layerId = layer.id;
        point.xz = ComputeCellCenterWorld(layer, cell.x, cell.z);
        return point;
    }

    // Append Candidate From セルの条件を満たす場合に処理する。
    bool TryAppendCandidateFromCell(
        const std::vector<GridPlacement>& placements,
        const std::vector<NarakuMap::TerrainLayer>& layers,
        size_t placementIndex,
        int cellX,
        int cellZ,
        bool preferred,
        std::vector<LayerPointCandidate>& outCandidates)
    {
        if (placementIndex >= placements.size() || placementIndex >= layers.size())
        {
            return false;
        }

        // & layerを用意する。
        const NarakuMap::TerrainLayer& layer = layers[placementIndex];

        if (cellX < 0 || cellZ < 0 || cellX >= layer.gridWidth - 1 || cellZ >= layer.gridHeight - 1)
        {
            return false;
        }

        if (!IsCellUsableForPoint(layer, cellX, cellZ))
        {
            return false;
        }

        // 開始地点と帰還地点を兼ねるため、穴や急斜面を越えずに出入りできる隣接セルが必要。
        if (!IsCellUsableForPoint(layer, cellX - 1, cellZ) &&
            !IsCellUsableForPoint(layer, cellX + 1, cellZ) &&
            !IsCellUsableForPoint(layer, cellX, cellZ - 1) &&
            !IsCellUsableForPoint(layer, cellX, cellZ + 1))
        {
            return false;
        }

        // candidateを用意する。
        // candidate は candidateを作業値として保持し、処理中に更新する。
        LayerPointCandidate candidate = {};
        candidate.point = BuildLayerPoint(layer, { cellX, cellZ });
        candidate.placementIndex = placementIndex;
        candidate.cellX = cellX;
        candidate.cellZ = cellZ;
        candidate.preferred = preferred;
        outCandidates.push_back(candidate);
        return true;
    }

    // 地点 Candidatesを集める。
    std::vector<LayerPointCandidate> CollectPointCandidates(
        const std::vector<GridPlacement>& placements,
        const std::vector<NarakuMap::TerrainLayer>& layers)
    {
        // candidates は candidatesを保持し、処理結果として呼び出し元へ返す。
        std::vector<LayerPointCandidate> candidates;

        // 継続条件 placementIndex < placements.size() && placementIndex < layers.size() を満たす間繰り返す。各回で appendedを更新する。
        // placementIndex は placement インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (size_t placementIndex = 0; placementIndex < placements.size() && placementIndex < layers.size(); ++placementIndex)
        {
            const NarakuPiece::PieceData& piece = placements[placementIndex].piece->data;
            const NarakuPiece::StartReturnCandidate& startReturn = piece.startReturnCandidate;
            // appended は appendedのフラグ。条件分岐の切り替えに使う。
            bool appended = false;

            if (startReturn.enabled)
            {
                // Editorで指定された開始・帰還候補セルを優先候補として追加する。
                appended = TryAppendCandidateFromCell(
                    placements,
                    layers,
                    placementIndex,
                    startReturn.cell.x,
                    startReturn.cell.z,
                    true,
                    candidates);
            }

            if (!appended && placements[placementIndex].isStartReturnPlacement)
            {
                const NarakuMap::TerrainLayer& layer = layers[placementIndex];

                // 継続条件 cellZ < layer.gridHeight - 1 && !appended を満たす間繰り返す。各回で appendedを更新する。
                // cellZ は セル Z座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
                for (int cellZ = 0; cellZ < layer.gridHeight - 1 && !appended; ++cellZ)
                {
                    // cellXがlayer.gridWidth - 1未満の範囲を順に処理する。各回で appendedを更新する。
                    // cellX は セル X座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
                    for (int cellX = 0; cellX < layer.gridWidth - 1; ++cellX)
                    {
                        appended = TryAppendCandidateFromCell(
                            placements,
                            layers,
                            placementIndex,
                            cellX,
                            cellZ,
                            true,
                            candidates);
                        if (appended)
                        {
                            break;
                        }
                    }
                }
            }
        }

        // 継続条件 placementIndex < placements.size() && placementIndex < layers.size() を満たす間繰り返す。各回で Append Candidate From セルの条件を満たす場合に処理する。
        for (size_t placementIndex = 0; placementIndex < placements.size() && placementIndex < layers.size(); ++placementIndex)
        {
            const NarakuPiece::PieceData& piece = placements[placementIndex].piece->data;
            // cellCountZ は セル 件数 Z座標を保持し、処理対象の数や範囲を決めるために使う。
            const int cellCountZ = piece.gridDepth - 1;
            // cellCountX は セル 件数 X座標を保持し、処理対象の数や範囲を決めるために使う。
            const int cellCountX = piece.gridWidth - 1;

            // cellZがcellCountZ未満の範囲を順に処理する。各回で Append Candidate From セルの条件を満たす場合に処理する。
            for (int cellZ = 0; cellZ < cellCountZ; ++cellZ)
            {
                // cellXがcellCountX未満の範囲を順に処理する。各回で Append Candidate From セルの条件を満たす場合に処理する。
                for (int cellX = 0; cellX < cellCountX; ++cellX)
                {
                    TryAppendCandidateFromCell(
                        placements,
                        layers,
                        placementIndex,
                        cellX,
                        cellZ,
                        false,
                        candidates);
                }
            }
        }

        // candidatesを返す。
        return candidates;
    }

    // Select 開始 And 帰還 Pointsの条件を満たす場合に処理する。
    bool TrySelectStartAndReturnPoints(
        const std::vector<GridPlacement>& placements,
        const std::vector<NarakuMap::TerrainLayer>& layers,
        NarakuMap::LayerPoint& outStartPoint,
        NarakuMap::LayerPoint& outReturnPoint,
        std::string* outError)
    {
        // candidates は CollectPointCandidates から取得した candidates。後続処理を続けられるか判定するために使う。
        const std::vector<LayerPointCandidate> candidates = CollectPointCandidates(placements, layers);

        if (candidates.empty())
        {
            if (outError != nullptr)
            {
                *outError = "no usable start/return cells found in generated map";
            }

            return false;
        }

        // 開始 Candidate インデックスを用意する。
        // startCandidateIndex は 開始 Candidate インデックスを保持し、配列や一覧の参照位置を指定する。
        size_t startCandidateIndex = 0;

        // candidatesの要素数分を順に処理する。各回で 開始 Candidate インデックスを更新する。
        // index は インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (size_t index = 0; index < candidates.size(); ++index)
        {
            if (candidates[index].preferred)
            {
                startCandidateIndex = index;
                break;
            }
        }

        // & startCandidateを用意する。
        const LayerPointCandidate& startCandidate = candidates[startCandidateIndex];
        outStartPoint = startCandidate.point;
        outReturnPoint = startCandidate.point;

        // trueを返す。
        return true;
    }
}
namespace NarakuStageGenerator
{
#if defined(NARAKU_EDITOR_BUILD)
    // VerifyPieceAreaTagRules の条件を判定して結果を返す。
    bool VerifyPieceAreaTagRules(std::string& outError)
    {
        // context は コンテキストを保持し、条件を満たすか判定するために使う。
        const AreaGenerationContext context = { 3, 1, 1 };
        // generic は genericを保持し、IsPieceEligibleForArea に渡すときに使う。
        LoadedPiece generic;
        generic.data.abyssLayer = 0;
        generic.data.sublayerTag = NarakuPiece::SublayerTag::None;
        // depthOnly は 深度 Onlyを保持し、IsPieceEligibleForArea に渡すときに使う。
        LoadedPiece depthOnly = generic;
        depthOnly.data.abyssLayer = 3;
        // sublayerOnly は sublayerOnlyを保持し、IsPieceEligibleForArea に渡すときに使う。
        LoadedPiece sublayerOnly = generic;
        sublayerOnly.data.sublayerTag = NarakuPiece::SublayerTag::Middle;
        // exact は exactを保持し、条件を満たすか判定するために使う。
        LoadedPiece exact = depthOnly;
        exact.data.sublayerTag = NarakuPiece::SublayerTag::Middle;
        // wrongDepth は wrong 深度を保持し、条件を満たすか判定するために使う。
        LoadedPiece wrongDepth = exact;
        wrongDepth.data.abyssLayer = 2;
        // wrongSublayer は wrongSublayerを保持し、条件を満たすか判定するために使う。
        LoadedPiece wrongSublayer = exact;
        wrongSublayer.data.sublayerTag = NarakuPiece::SublayerTag::Lower;

        // 条件 (!IsPieceEligibleForArea(generic, &context) || !IsPieceEligibleForArea(depthOnly,  など を確認する。
        if (!IsPieceEligibleForArea(generic, &context) ||
            !IsPieceEligibleForArea(depthOnly, &context) ||
            !IsPieceEligibleForArea(sublayerOnly, &context) ||
            !IsPieceEligibleForArea(exact, &context) ||
            IsPieceEligibleForArea(wrongDepth, &context) ||
            IsPieceEligibleForArea(wrongSublayer, &context))
        {
            outError = "piece area tag eligibility verification failed";
            return false;
        }

        // candidatesを用意する。
        // candidates は candidatesを保持し、条件を満たすか判定するために使う。
        std::vector<const LoadedPiece*> candidates = { &generic, &depthOnly, &sublayerOnly, &exact };
        RetainHighestPriorityPieces(candidates, &context);

        if (candidates.size() != 1 || candidates.front() != &exact)
        {
            outError = "piece area tag priority verification failed";
            return false;
        }

        return true;
    }
#endif

    namespace
    {
    // Fixed Grid マップを生成する。
    bool GenerateFixedGridMap(
        int gridSize,
        const char* gridLabel,
        const wchar_t* defaultOutputMapPath,
        const wchar_t* outputMapPath,
        int layerEntryCount,
        int layerExitCount,
        bool requireStartReturn,
        const NarakuStageGenerator::AreaGenerationContext* context,
        NarakuMap::MapData* outMapData,
        bool persistOutput,
        std::string* outError)
    {
        // logStream は ログ Streamを保持し、処理結果として呼び出し元へ返す。
        std::stringstream logStream;
        logStream << "--- Start Naraku Map Generation (" << gridLabel << ") ---\n";

        // candidatesを用意する。
        // candidates は candidatesを保持し、処理結果として呼び出し元へ返す。
        std::vector<LoadedPiece> candidates;
        // candidatePools は candidatePoolsを保持し、条件を満たすか判定するために使う。
        CandidatePools candidatePools;

        if (!LoadCandidatePieces(candidates, candidatePools, outError))
        {
            return false;
        }

        // placementsを用意する。
        // placements は placementsを保持し、処理結果として呼び出し元へ返す。
        std::vector<GridPlacement> placements;
        // requiredBase は requiredBaseを保持し、条件を満たすか判定するために使う。
        NarakuPiece::BaseType requiredBase = NarakuPiece::BaseType::None;

        if (context != nullptr && context->areaNumber == 2)
        {
            if (context->depth == 2 && context->sublayer == 1)
                requiredBase = NarakuPiece::BaseType::SecondBase;
            else if (context->depth == 5 && context->sublayer == 2)
                requiredBase = NarakuPiece::BaseType::ForwardBase;
        }

        // startPositions は BuildStartPositions から取得した 開始 Positions。後続の計算や参照に使う。
        const std::vector<NarakuPiece::GridPoint> startPositions = BuildStartPositions(gridSize);
        // tryBuildPlacements は tryBuildPlacementsを保持し、条件を満たすか判定するために使う。
        const auto tryBuildPlacements = [&](bool allowCentralFallback, int attemptIndex) -> bool
        {
            placements.clear();
            placements.reserve(gridSize * gridSize);
            const NarakuPiece::GridPoint& startPosition =
                startPositions[std::rand() % static_cast<int>(startPositions.size())];
            logStream << "Attempt " << attemptIndex << ": Start piece location: ("
                      << startPosition.x << ", " << startPosition.z << ")"
                      << (allowCentralFallback ? " [central fallback enabled]\n" : "\n");

            // gridZがgridSize未満の範囲を順に処理する。各回で push_backを処理する。
            for (int gridZ = 0; gridZ < gridSize; ++gridZ)
            {
                // gridXがgridSize未満の範囲を順に処理する。各回で push_backを処理する。
                for (int gridX = 0; gridX < gridSize; ++gridX)
                {
                    // placement は placementを保持し、条件を満たすか判定するために使う。
                    GridPlacement placement = {};

                    if (!SelectPieceForCell(
                        candidatePools,
                        placements,
                        gridX,
                        gridZ,
                        gridSize,
                        startPosition.x,
                        startPosition.z,
                        requireStartReturn,
                        allowCentralFallback,
                        context,
                        placement,
                        logStream,
                        nullptr))
                    {
                        logStream << "Attempt " << attemptIndex << " failed at cell ("
                                  << gridX << ", " << gridZ << ").\n";
                        return false;
                    }

                    placements.push_back(placement);
                }
            }

            if (requiredBase != NarakuPiece::BaseType::None &&
                !InjectBasePiece(requiredBase, candidates, placements, context, logStream))
            {
                return false;
            }

            // remainingGateChoices は remainingGateChoicesを保持し、処理結果として呼び出し元へ返す。
            int remainingGateChoices = 256;
            return InjectLayerTransitionPieces(
                layerEntryCount, layerExitCount, remainingGateChoices, candidates, placements, context, logStream);
        };

        // k Maximum 法線 Attemptsを用意する。
        // kMaximumNormalAttempts は k 最大 法線 Attemptsの固定値。tryBuildPlacements に渡すときの基準にする。
        constexpr int kMaximumNormalAttempts = 100;
        // built は builtのフラグ。条件分岐の切り替えに使う。
        bool built = false;

        // attemptIndexがkMaximumNormalAttempts以下の範囲を順に処理する。各回で builtを更新する。
        // attemptIndex は attempt インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int attemptIndex = 1; attemptIndex <= kMaximumNormalAttempts; ++attemptIndex)
        {
            if (tryBuildPlacements(false, attemptIndex))
            {
                built = true;
                break;
            }
        }

        if (!built)
        {
            logStream << "Normal placement failed after 100 attempts. Trying central fallback.\n";
            built = tryBuildPlacements(true, kMaximumNormalAttempts + 1);
        }

        if (!built)
        {
            // fullLog は str から取得した full ログ。WriteLogToFile に渡すときに使う。
            std::string fullLog = logStream.str();

            if (persistOutput) WriteLogToFile(fullLog);
            OutputDebugStringA(fullLog.c_str());

            if (outError != nullptr)
            {
                *outError = fullLog;
            }

            return false;
        }

        // マップ データを用意する。
        // mapData は マップ データを保持し、処理結果として呼び出し元へ返す。
        NarakuMap::MapData mapData = {};
        mapData.autoFallStartHeight = 0.90f;
        mapData.pieceNames.resize(placements.size());
        // primaryLayers は primaryLayersを保持し、条件を満たすか判定するために使う。
        std::vector<NarakuMap::TerrainLayer> primaryLayers;
        primaryLayers.reserve(placements.size());

        // placementsの要素数分を順に処理する。各回で mapData.pieceNames[index]を更新する。採掘 Pointsを末尾に追加する。
        for (size_t index = 0; index < placements.size(); ++index)
        {
            const GridPlacement& placement = placements[index];
            // primaryLayerIndex は primary レイヤー インデックスを保持し、一覧から対象を特定するために使う。
            const size_t primaryLayerIndex = mapData.terrainLayers.size();
            
            // wpathを用意する。
            std::wstring wpath = placement.piece->sourcePath;
            // lastSlash は find_last_of から取得した 末尾 Slash。substr に渡すときに使う。
            size_t lastSlash = wpath.find_last_of(L"\\/");
            // wfilename は wfilenameを保持し、WideToUtf8 に渡すときに使う。
            std::wstring wfilename = (lastSlash == std::wstring::npos) ? wpath : wpath.substr(lastSlash + 1);
            mapData.pieceNames[index] = WideToUtf8(wfilename);

            // レイヤーを用意する。
            // layer は BuildTerrainLayer から取得した レイヤー。AppendMiningPoints に渡すときに使う。
            NarakuMap::TerrainLayer layer = BuildTerrainLayer(
                placement, gridSize, static_cast<int>(mapData.terrainLayers.size()));
            AppendMiningPoints(placement, layer, 0, mapData);
            AppendFishingPoints(placement, layer, 0, placement.piece->data.cells, mapData);
            AppendEnvironmentObjects(placement, layer, 0, mapData);
            AppendLayerGatePoint(placement, layer, mapData);
            AppendBasePoint(placement, layer, mapData);
            primaryLayers.push_back(layer);
            mapData.terrainLayers.push_back(layer);

            // placement.piece->data.additionalFloorLayersの要素数分を順に処理する。各回で 採掘 Pointsを末尾に追加する。Fishing_Pointsを末尾に追加する。
            for (const NarakuPiece::FloorLayerData& floor : placement.piece->data.additionalFloorLayers)
            {
                // additional は BuildTerrainLayer から取得した additional。AppendMiningPoints に渡すときに使う。
                NarakuMap::TerrainLayer additional = BuildTerrainLayer(
                    placement,
                    gridSize,
                    static_cast<int>(mapData.terrainLayers.size()),
                    &floor.heights,
                    &floor.cells,
                    floor.baseHeight);
                AppendMiningPoints(placement, additional, floor.id, mapData);
                AppendFishingPoints(placement, additional, floor.id, floor.cells, mapData);
                AppendEnvironmentObjects(placement, additional, floor.id, mapData);
                mapData.terrainLayers.push_back(std::move(additional));
            }

            // upperFloor は upper 床を保持し、AppendRopePoint に渡すときに使う。
            const NarakuMap::TerrainLayer* upperFloor = placement.piece->data.additionalFloorLayers.empty()
                ? nullptr : &mapData.terrainLayers.back();
            AppendRopePoint(placement, layer, mapData, upperFloor);
            AppendFloorConnections(placement, primaryLayerIndex, mapData);
        }

        // zがgridSize未満の範囲を順に処理する。各回で *outErrorを更新する。
        // z は Z座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int z = 0; z < gridSize; ++z)
        {
            // xがgridSize未満の範囲を順に処理する。各回で *outErrorを更新する。
            // x は X座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
            for (int x = 0; x < gridSize; ++x)
            {
                // index は インデックスを保持し、配列や一覧の参照位置を指定する。
                const int index = z * gridSize + x;
                const auto& layer = primaryLayers[index];

                if ((x + 1 < gridSize && !AppendPieceSeamConnections(layer, primaryLayers[index + 1], true, mapData)) ||
                    (z + 1 < gridSize && !AppendPieceSeamConnections(layer, primaryLayers[index + gridSize], false, mapData)))
                {
                    if (outError != nullptr) *outError = "no walkable floor connection at piece (" +
                        std::to_string(x) + ", " + std::to_string(z) + ")";
                    return false;
                }
            }
        }

        // 条件 (!TrySelectStartAndReturnPoints( placements, primaryLayers, mapData.playerStartPoi など を確認する。
        if (!TrySelectStartAndReturnPoints(
            placements,
            primaryLayers,
            mapData.playerStartPoint,
            mapData.returnPoint,
            outError))
        {
            return false;
        }

        // 条件 (HasMapValidationError(mapData, outError)) を確認する。
        if (HasMapValidationError(mapData, outError))
        {
            return false;
        }

        logStream << "--- Map Generation Successful! ---\n";
        // fullLog は str から取得した full ログ。WriteLogToFile に渡すときに使う。
        std::string fullLog = logStream.str();

        if (persistOutput) WriteLogToFile(fullLog);
        OutputDebugStringA(fullLog.c_str());

        // 条件 (outMapData != nullptr) を確認する。
        if (outMapData != nullptr)
        {
            *outMapData = mapData;
        }

        if (!persistOutput)
        {
            return true;
        }

        // * savePathを用意する。
        // savePath は 保存 パスを保持し、処理結果として呼び出し元へ返す。
        const wchar_t* savePath = (outputMapPath == nullptr || outputMapPath[0] == L'\0')
            ? defaultOutputMapPath
            : outputMapPath;
        return NarakuMap::SaveMap(savePath, mapData, outError);
    }
    }

    // Fixed3x3 マップを生成する。
    bool GenerateFixed3x3Map(const wchar_t* outputMapPath, std::string* outError)
    {
        return GenerateFixedGridMap(
            k3x3GridSize,
            "3x3",
            kDefault3x3OutputMapPath,
            outputMapPath,
            0,
            0,
            true,
            nullptr,
            nullptr,
            true,
            outError);
    }

    // Fixed4x4 マップを生成する。
    bool GenerateFixed4x4Map(const wchar_t* outputMapPath, std::string* outError)
    {
        return GenerateFixedGridMap(
            k4x4GridSize,
            "4x4",
            kDefault4x4OutputMapPath,
            outputMapPath,
            0,
            0,
            true,
            nullptr,
            nullptr,
            true,
            outError);
    }

    // Fixed4x4 エリア マップを生成する。
    bool GenerateFixed4x4AreaMap(
        const wchar_t* outputMapPath,
        int layerEntryCount,
        int layerExitCount,
        bool requireStartReturn,
        const AreaGenerationContext* context,
        std::string* outError)
    {
        return GenerateFixedGridMap(
            k4x4GridSize,
            "4x4 area",
            kDefault4x4OutputMapPath,
            outputMapPath,
            layerEntryCount,
            layerExitCount,
            requireStartReturn,
            context,
            nullptr,
            true,
            outError);
    }

    // Fixed4x4 エリア マップ データを生成する。
    bool GenerateFixed4x4AreaMapData(
        NarakuMap::MapData& outMapData,
        int layerEntryCount,
        int layerExitCount,
        bool requireStartReturn,
        const AreaGenerationContext* context,
        std::string* outError)
    {
        return GenerateFixedGridMap(
            k4x4GridSize,
            "4x4 area preview",
            nullptr,
            nullptr,
            layerEntryCount,
            layerExitCount,
            requireStartReturn,
            context,
            &outMapData,
            false,
            outError);
    }
}
