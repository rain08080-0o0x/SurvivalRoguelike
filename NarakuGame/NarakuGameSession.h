#pragma once

class SceneNaraku;

class NarakuGameSession
{
public:
    static NarakuGameSession& Instance();

    SceneNaraku& GetRuntime();
    /// @brief 保存が存在するか判定する。
    bool HasSave() const;
    /// @brief Loadingを開始する。
    void BeginLoading(bool loadExisting, bool webTerrainTrial = false);
    enum class LoadingResult { Pending, Ready, Failed };
    /// @brief AdvanceLoadingを処理する。
    LoadingResult AdvanceLoading();
    /// @brief Loading 進行状況を取得する。
    float GetLoadingProgress() const;
    /// @brief Shutdownを処理する。
    void Shutdown();

private:
    /// @brief NarakuGameSession のインスタンスを初期化する。
    NarakuGameSession() = default;
    /// @brief NarakuGameSession が破棄されるときに保持している状態を終了する。
    ~NarakuGameSession();
    /// @brief NarakuGameSession のインスタンスを初期化する。
    NarakuGameSession(const NarakuGameSession&) = delete;
    /// @brief & operator=(const NarakuGameSession&)を処理する。
    NarakuGameSession& operator=(const NarakuGameSession&) = delete;

    /// 現在プレイ中のシーン。準備が完了したシーンと入れ替え、終了時に解放する。
    SceneNaraku* m_runtime = nullptr;
    /// ロード中の新しいシーン。準備が終わったらプレイ中のシーンへ引き継ぐ。
    SceneNaraku* m_loadingRuntime = nullptr;
    /// ロード工程の番号。次に実行する処理を選び、進捗表示にも使う。
    int m_loadingStage = 0;
/// 既存セーブから再開するかを保持する。ワールド読み込みと新規データ作成の分岐に使う。
bool m_loadExisting = false;
    /// m_webTerrainTrial は Web地形試作を実行中かどうか。移動、描画、保存の試作用処理を選ぶために使う。
    bool m_webTerrainTrial = false;
};
