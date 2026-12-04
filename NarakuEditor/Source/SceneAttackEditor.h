#pragma once

#include "Scene.h"
#include "../../NarakuGame/Source/NarakuCombatData.h"
#include <DirectXMath.h>

class Model;
class RenderTarget;
class DepthStencil;

class SceneAttackEditor : public Scene
{
public:
    enum MenuCommand : unsigned int
    {
        MenuReload = 49500,
        MenuSave,
        MenuPublish,
        MenuNewAttack,
        MenuShowStageEditor,
        MenuShowPieceEditor,
        MenuToggleDataWindow,
        MenuToggleBasicWindow,
        MenuToggleTimelineWindow,
        MenuToggleCombatWindow,
        MenuToggleHitboxWindow,
        MenuToggleTransformWindow,
        MenuTogglePreviewWindow
    };

    /// @brief SceneAttackEditor のインスタンスを初期化する。
    SceneAttackEditor();
    /// @brief SceneAttackEditor が破棄されるときに保持している状態を終了する。
    ~SceneAttackEditor() override;
    /// @brief Updateを処理する。
    void Update() override;
    /// @brief 描画を処理する。
    void Draw() override;
    /// @brief Native メニュー コマンドに対応する入力やイベントを処理する。
    bool HandleNativeMenuCommand(unsigned int commandId);
    /// @brief Native メニュー 状態を同期する。
    void SyncNativeMenuState(void* menuHandle) const;

private:
    /// @brief Reloadを処理する。
    void Reload();
    /// @brief 選択済みを保存する。
    void SaveSelected();
    /// @brief Publishを処理する。
    void Publish();
    /// @brief 攻撃を作成する。
    void CreateAttack();
    /// @brief 設定 ウィンドウを描画する。
    void DrawSettingsWindow();
    /// @brief Timeline ウィンドウを描画する。
    void DrawTimelineWindow();
    /// @brief フレーム ウィンドウを描画する。
    void DrawFrameWindow();
    /// @brief 保存 Confirmationを描画する。
    void DrawSaveConfirmation();
    /// @brief Nowを保存する。
    void SaveNow(bool publish);
    /// @brief ChangeSelectionを処理する。
    void ChangeSelection(int index);
    /// @brief PlaybackFramesを処理する。
    int PlaybackFrames() const;
    /// @brief Edit プレビュー ボックスを処理する。
    void EditPreviewBox(const DirectX::XMFLOAT2& origin, const DirectX::XMFLOAT2& size);
    /// @brief プレビューを描画する。
    void DrawPreview();
    /// @brief EnsurePreviewRenderTarget の条件を判定して結果を返す。
    bool EnsurePreviewRenderTarget(unsigned int width, unsigned int height);
    /// @brief Ensure プレビュー モデルを処理する。
    void EnsurePreviewModel(const NarakuCombat::AttackDefinition& attack);
    /// @brief Preview3_Dを描画する。
    void RenderPreview3D(const NarakuCombat::AttackDefinition& attack,
        unsigned int width, unsigned int height);
    /// @brief プレビュー カメラを初期状態に戻す。
    void ResetPreviewCamera();
    /// @brief プレビュー モデルのリソースを解放する。
    void ReleasePreviewModel();
    /// @brief プレビュー Resourcesのリソースを解放する。
    void ReleasePreviewResources();
    NarakuCombat::AttackDefinition* GetSelectedAttack();

    NarakuCombat::Catalog m_catalog;
    /// m_selected は 選択を保持し、関連する処理で状態や値を参照するために使う。
    int m_selected = -1;
    /// m_previewFrame は preview フレームを保持し、関連する処理で状態や値を参照するために使う。
    float m_previewFrame = 0.0f;
    /// m_playing は m_playingのフラグ。対象の状態を表すために使う。
    bool m_playing = true;
    /// m_loopPlayback は m_loopPlaybackのフラグ。対象の状態を表すために使う。
    bool m_loopPlayback = true;
    /// m_playbackSpeed は playback 速度を保持し、関連する処理で状態や値を参照するために使う。
    float m_playbackSpeed = 1.0f;
    /// m_selectedPhase は 選択 Phaseを保持し、関連する処理で状態や値を参照するために使う。
    int m_selectedPhase = -1;
    /// m_editAttackBox は edit 攻撃 Boxのフラグ。対象の状態を表すために使う。
    bool m_editAttackBox = false;
    /// m_editDefaultBox は edit 既定 Boxのフラグ。対象の状態を表すために使う。
    bool m_editDefaultBox = false;
    /// m_dragFace は drag 面を保持し、関連する処理で状態や値を参照するために使う。
    int m_dragFace = -1;
    /// m_dragStartMouse は drag 開始 Mouseを保持し、関連する処理で状態や値を参照するために使う。
    DirectX::XMFLOAT2 m_dragStartMouse = {};
    /// m_dragScreenAxis は drag Screen 軸を保持し、関連する処理で状態や値を参照するために使う。
    DirectX::XMFLOAT2 m_dragScreenAxis = {};
    /// m_dragStartHalfSize は drag 開始 Half サイズを保持し、処理対象の数や範囲を決めるために使う。
    float m_dragStartHalfSize = 0.0f;
    /// m_pendingSave は pending 保存を保持し、関連する処理で状態や値を参照するために使う。
    int m_pendingSave = 0;
    /// m_openSaveConfirmation は 開く 保存 Confirmationのフラグ。対象の状態を表すために使う。
    bool m_openSaveConfirmation = false;
    /// m_saveWarnings は 保存 Warningsの一覧。対応する要素を取り出すときや順番に処理するときに使う。
    std::vector<std::string> m_saveWarnings;
    float m_animationSeconds = 0.0f;
    int m_previewAnimation = -1;
    /// m_viewMatrix は ビュー Matrixを保持し、関連する処理で状態や値を参照するために使う。
    DirectX::XMFLOAT4X4 m_viewMatrix = {};
    DirectX::XMFLOAT4X4 m_projectionMatrix = {};
    /// m_showDataWindow は show データ ウィンドウのフラグ。対象の状態を表すために使う。
    bool m_showDataWindow = true;
    /// m_showTimelineWindow は show Timeline ウィンドウのフラグ。対象の状態を表すために使う。
    bool m_showTimelineWindow = true;
    /// m_showHitboxWindow は show Hitbox ウィンドウのフラグ。対象の状態を表すために使う。
    bool m_showHitboxWindow = true;
    /// m_showPreviewWindow は show Preview ウィンドウのフラグ。対象の状態を表すために使う。
    bool m_showPreviewWindow = true;
    /// m_previewRenderTarget は preview Render 対象を保持し、関連する処理で状態や値を参照するために使う。
    RenderTarget* m_previewRenderTarget = nullptr;
    /// m_previewDepthStencil は preview 深度 Stencilを保持し、関連する処理で状態や値を参照するために使う。
    DepthStencil* m_previewDepthStencil = nullptr;
    /// m_previewModel は preview モデルを保持し、関連する処理で状態や値を参照するために使う。
    Model* m_previewModel = nullptr;
    /// m_previewWidth は preview 幅を保持し、関連する処理で状態や値を参照するために使う。
    unsigned int m_previewWidth = 0;
    /// m_previewHeight は preview 高さを保持し、関連する処理で状態や値を参照するために使う。
    unsigned int m_previewHeight = 0;
    /// m_previewModelAttempted は preview モデル Attemptedのフラグ。対象の状態を表すために使う。
    bool m_previewModelAttempted = false;
    /// m_previewModelId は preview モデル IDを保持し、関連する処理で状態や値を参照するために使う。
    std::string m_previewModelId;
    /// m_previewModelCenter は preview モデル 中心を保持し、関連する処理で状態や値を参照するために使う。
    DirectX::XMFLOAT3 m_previewModelCenter = {};
    /// m_previewModelLongestSize は preview モデル Longest サイズを保持し、処理対象の数や範囲を決めるために使う。
    float m_previewModelLongestSize = 1.0f;
    /// m_previewCameraYaw は preview カメラ 水平角を保持し、関連する処理で状態や値を参照するために使う。
    float m_previewCameraYaw = 0.0f;
    /// m_previewCameraPitch は preview カメラ 上下角を保持し、関連する処理で状態や値を参照するために使う。
    float m_previewCameraPitch = 0.0f;
    /// m_previewCameraZoom は preview カメラ Zoomを保持し、関連する処理で状態や値を参照するために使う。
    float m_previewCameraZoom = 4.8f;
    /// m_previewCameraTarget は preview カメラ 対象を保持し、関連する処理で状態や値を参照するために使う。
    DirectX::XMFLOAT3 m_previewCameraTarget = { 0.0f, 0.65f, 0.45f };
    std::string m_message;
};
