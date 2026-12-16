#include <windows.h>
#include "Defines.h"
#include "Main.h"
#include <stdio.h>
#include <crtdbg.h>

#include"imgui_impl_win32.h"
#include "DirectX.h"
#include "Input.h"
#include "SceneManager.h"
#include "SceneNarakuEditor.h"
#include "SceneNarakuPieceEditor.h"
#include "SceneNaraku.h"
#include "SceneAttackEditor.h"
#include "SceneWebTerrainEditor.h"
#include "RelicCatalogEditor.h"
#include <cstring>
#include <fstream>
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(
	HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

// timeGetTimeを使用するためのライブラリ。
#pragma comment(lib, "winmm.lib")

// ウィンドウプロシージャの宣言。
LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam);

namespace
{
	// MenuShowNarakuOverview は MenuShowNarakuOverviewを保持し、条件を満たすか判定するために使う。
	constexpr UINT MenuShowNarakuOverview = 49001;
	// MenuShowNarakuPieceEditor は Menu Show Naraku 小ステージ Editorを保持し、条件を満たすか判定するために使う。
	constexpr UINT MenuShowNarakuPieceEditor = 49002;
	// MenuRestartNarakuPreview は MenuRestartNarakuPreviewを保持し、条件を満たすか判定するために使う。
	constexpr UINT MenuRestartNarakuPreview = 49003;
	// MenuShowGeneratedPreviewFromPieceEditor は Menu Show Generated Preview From 小ステージ Editorを保持し、条件を満たすか判定するために使う。
	constexpr UINT MenuShowGeneratedPreviewFromPieceEditor = 49004;
	// MenuShowAttackEditor は Menu Show 攻撃 Editorを保持し、条件を満たすか判定するために使う。
	constexpr UINT MenuShowAttackEditor = 49005;
	// MenuShowWebTerrainEditor は Menu Show Web 地形 Editorを保持し、条件を満たすか判定するために使う。
	constexpr UINT MenuShowWebTerrainEditor = 49006;
	constexpr UINT MenuShowRelicCatalog = 49007;
	// g_isFullscreen は g_isFullscreenのフラグ。条件分岐の切り替えに使う。
	bool g_isFullscreen = false;
	// g_mainWindow は main ウィンドウを保持し、SetWindowFullscreen に渡すときに使う。
	HWND g_mainWindow = nullptr;
	// g_editorMenuBar は g_editorMenuBarを保持し、条件を満たすか判定するために使う。
	HMENU g_editorMenuBar = nullptr;
	// g_pieceEditorMenuBar は 小ステージ Editor Menu Barを保持し、条件を満たすか判定するために使う。
	HMENU g_pieceEditorMenuBar = nullptr;
	// g_attackEditorMenuBar は 攻撃 Editor Menu Barを保持し、条件を満たすか判定するために使う。
	HMENU g_attackEditorMenuBar = nullptr;
	// g_windowPlacement は ウィンドウ Placementを保持し、GetWindowPlacement に渡すときに使う。
	WINDOWPLACEMENT g_windowPlacement = { sizeof(WINDOWPLACEMENT) };
	// g_windowStyle は ウィンドウ Styleを保持し、SetWindowLongPtr に渡すときに使う。
	DWORD g_windowStyle = 0;
	// g_windowExStyle は ウィンドウ Ex Styleを保持し、SetWindowLongPtr に渡すときに使う。
	DWORD g_windowExStyle = 0;

	// Naraku エディタ Native メニューを作成する。
	HMENU CreateNarakuEditorNativeMenu()
	{
		// menuBar は CreateMenu から取得した menuBar。処理結果として呼び出し元に返す。
		HMENU menuBar = CreateMenu();
		// fileMenu は CreatePopupMenu から取得した ファイル Menu。AppendMenuW に渡すときに使う。
		HMENU fileMenu = CreatePopupMenu();
		// settingsMenu は CreatePopupMenu から取得した settingsMenu。AppendMenuW に渡すときに使う。
		HMENU settingsMenu = CreatePopupMenu();
		// alphaMenu は CreatePopupMenu から取得した alphaMenu。AppendMenuW に渡すときに使う。
		HMENU alphaMenu = CreatePopupMenu();
		// detailedLimitMenu は CreatePopupMenu から取得した detailed 上限 Menu。AppendMenuW に渡すときに使う。
		HMENU detailedLimitMenu = CreatePopupMenu();
		// viewMenu は CreatePopupMenu から取得した ビュー Menu。AppendMenuW に渡すときに使う。
		HMENU viewMenu = CreatePopupMenu();

		// メニュー Wを末尾に追加する。
		AppendMenuW(fileMenu, MF_STRING, SceneNarakuEditor::MenuSaveMap, L"\x4FDD\x5B58");
		AppendMenuW(fileMenu, MF_STRING, SceneNarakuEditor::MenuSaveMapAs, L"\x5225\x540D\x4FDD\x5B58...");
		AppendMenuW(fileMenu, MF_SEPARATOR, 0, nullptr);
		AppendMenuW(fileMenu, MF_STRING, SceneNarakuEditor::MenuOpenMap, L"\x958B\x304F...");
		AppendMenuW(fileMenu, MF_STRING, SceneNarakuEditor::MenuCreateNewMap, L"\x65B0\x898F");
		AppendMenuW(fileMenu, MF_SEPARATOR, 0, nullptr);
		AppendMenuW(fileMenu, MF_STRING, SceneNarakuEditor::MenuPublishMaps, L"Publish Maps to Game");
		AppendMenuW(fileMenu, MF_STRING, SceneNarakuEditor::MenuRestorePublishedMaps, L"Restore Last Published Maps");

		// メニュー Wを末尾に追加する。
		AppendMenuW(alphaMenu, MF_STRING, SceneNarakuEditor::MenuFrontAlpha015, L"0.15");
		AppendMenuW(alphaMenu, MF_STRING, SceneNarakuEditor::MenuFrontAlpha030, L"0.30");
		AppendMenuW(alphaMenu, MF_STRING, SceneNarakuEditor::MenuFrontAlpha050, L"0.50");
		AppendMenuW(alphaMenu, MF_STRING, SceneNarakuEditor::MenuFrontAlpha075, L"0.75");
		AppendMenuW(alphaMenu, MF_STRING, SceneNarakuEditor::MenuFrontAlpha100, L"1.00");

		// メニュー Wを末尾に追加する。
		AppendMenuW(detailedLimitMenu, MF_STRING, SceneNarakuEditor::MenuDetailedLimit128, L"128");
		AppendMenuW(detailedLimitMenu, MF_STRING, SceneNarakuEditor::MenuDetailedLimit256, L"256");
		AppendMenuW(detailedLimitMenu, MF_STRING, SceneNarakuEditor::MenuDetailedLimit512, L"512");
		AppendMenuW(detailedLimitMenu, MF_STRING, SceneNarakuEditor::MenuDetailedLimit1024, L"1024");
		AppendMenuW(detailedLimitMenu, MF_STRING, SceneNarakuEditor::MenuDetailedLimit2048, L"2048");
		AppendMenuW(detailedLimitMenu, MF_STRING, SceneNarakuEditor::MenuDetailedLimit4096, L"4096");

		// メニュー Wを末尾に追加する。
		AppendMenuW(settingsMenu, MF_STRING, SceneNarakuEditor::MenuToggleAutoFocus, L"\x81EA\x52D5\x30D5\x30A9\x30FC\x30AB\x30B9\x540C\x671F");
		AppendMenuW(settingsMenu, MF_STRING, SceneNarakuEditor::MenuToggleDisplaySettingsWindow, L"\x8868\x793A\x8A2D\x5B9A\x30A6\x30A3\x30F3\x30C9\x30A6");
		AppendMenuW(settingsMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(alphaMenu), L"\x524D\x666F\x5730\x5F62\x30A2\x30EB\x30D5\x30A1");
		AppendMenuW(settingsMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(detailedLimitMenu), L"\x9AD8\x7CBE\x7D30\x30BB\x30EB\x4E0A\x9650");
		AppendMenuW(settingsMenu, MF_SEPARATOR, 0, nullptr);
		AppendMenuW(settingsMenu, MF_STRING, SceneNarakuEditor::MenuToggleFloorPreview, L"\x5E8A\x30D7\x30EC\x30D3\x30E5\x30FC");
		AppendMenuW(settingsMenu, MF_STRING, SceneNarakuEditor::MenuToggleGridLines, L"\x30B0\x30EA\x30C3\x30C9\x7DDA");
		AppendMenuW(settingsMenu, MF_STRING, SceneNarakuEditor::MenuToggleFullGridLines, L"\x5168\x30B0\x30EA\x30C3\x30C9\x7DDA");
		AppendMenuW(settingsMenu, MF_STRING, SceneNarakuEditor::MenuToggleDetailedFloorPreview, L"\x9AD8\x7CBE\x7D30\x5E8A\x30D7\x30EC\x30D3\x30E5\x30FC");
		AppendMenuW(settingsMenu, MF_STRING, SceneNarakuEditor::MenuToggleRopePreview, L"\x30ED\x30FC\x30D7\x8868\x793A");
		AppendMenuW(settingsMenu, MF_STRING, SceneNarakuEditor::MenuToggleMiningPreview, L"\x63A1\x6398\x30DD\x30A4\x30F3\x30C8\x8868\x793A");
		AppendMenuW(settingsMenu, MF_STRING, SceneNarakuEditor::MenuToggleStartReturnPreview, L"\x958B\x59CB/\x5E30\x9084\x5730\x70B9\x8868\x793A");
		AppendMenuW(settingsMenu, MF_STRING, SceneNarakuEditor::MenuToggleBoundaryPreview, L"\x5883\x754C\x8868\x793A");
		AppendMenuW(settingsMenu, MF_STRING, SceneNarakuEditor::MenuToggleHoveredVertexPreview, L"\x30DB\x30D0\x30FC\x9802\x70B9\x8868\x793A");
		AppendMenuW(settingsMenu, MF_SEPARATOR, 0, nullptr);
		AppendMenuW(settingsMenu, MF_STRING, SceneNarakuEditor::MenuTogglePositionSnap, L"\x4F4D\x7F6E\x30B9\x30CA\x30C3\x30D7\x6709\x52B9");
		AppendMenuW(settingsMenu, MF_STRING, SceneNarakuEditor::MenuToggleCellCenterSnap, L"\x30BB\x30EB\x4E2D\x5FC3\x30B9\x30CA\x30C3\x30D7");
		AppendMenuW(settingsMenu, MF_STRING, SceneNarakuEditor::MenuToggleInvertOrbitY, L"Alt+\x5DE6\x30C9\x30E9\x30C3\x30B0Y\x53CD\x8EE2");

		// メニュー Wを末尾に追加する。
		AppendMenuW(viewMenu, MF_STRING, SceneNarakuEditor::MenuToggleMapWindow, L"\x5730\x5F62\x30A8\x30C7\x30A3\x30BF\x672C\x4F53");
		AppendMenuW(viewMenu, MF_STRING, SceneNarakuEditor::MenuToggleLayerWindow, L"\x30EC\x30A4\x30E4\x30FC");
		AppendMenuW(viewMenu, MF_STRING, SceneNarakuEditor::MenuToggleRopeWindow, L"\x30ED\x30FC\x30D7");
		AppendMenuW(viewMenu, MF_STRING, SceneNarakuEditor::MenuToggleMiningWindow, L"\x63A1\x6398\x30DD\x30A4\x30F3\x30C8");
		AppendMenuW(viewMenu, MF_STRING, SceneNarakuEditor::MenuToggleInspectorWindow, L"\x30A4\x30F3\x30B9\x30DA\x30AF\x30BF");
		AppendMenuW(viewMenu, MF_STRING, SceneNarakuEditor::MenuToggleFeatureWindow, L"\x6A5F\x80FD\x7D39\x4ECB");
		AppendMenuW(viewMenu, MF_STRING, SceneNarakuEditor::MenuToggleOperationLogWindow, L"\x64CD\x4F5C\x30ED\x30B0");
		AppendMenuW(viewMenu, MF_STRING, SceneNarakuEditor::MenuToggleHelpWindow, L"\x64CD\x4F5C\x8AAC\x660E");
		AppendMenuW(viewMenu, MF_SEPARATOR, 0, nullptr);
		AppendMenuW(viewMenu, MF_STRING, SceneNarakuEditor::MenuToggleGeneratedPreview, L"Generated Preview");
		AppendMenuW(viewMenu, MF_STRING, MenuShowNarakuOverview, L"Overview");
		AppendMenuW(viewMenu, MF_STRING, SceneNarakuEditor::MenuStartGeneratedWalkPreview, L"Walk");
		AppendMenuW(viewMenu, MF_STRING, SceneNarakuEditor::MenuToggleGeneratedPreview, L"Generation Settings");
		AppendMenuW(viewMenu, MF_STRING, MenuRestartNarakuPreview, L"Return to Start");
		AppendMenuW(viewMenu, MF_SEPARATOR, 0, nullptr);
		AppendMenuW(viewMenu, MF_STRING, MenuShowNarakuPieceEditor, L"Piece Editor");
		AppendMenuW(viewMenu, MF_STRING, MenuShowAttackEditor, L"Attack Editor");
		AppendMenuW(viewMenu, MF_STRING, MenuShowWebTerrainEditor, L"Web地形編集");
		AppendMenuW(viewMenu, MF_STRING, MenuShowRelicCatalog, L"旧器設定");
		AppendMenuW(viewMenu, MF_SEPARATOR, 0, nullptr);
		AppendMenuW(viewMenu, MF_STRING, SceneNarakuEditor::MenuSnapTopView, L"\x771F\x4E0A\x30D3\x30E5\x30FC");
		AppendMenuW(viewMenu, MF_STRING, SceneNarakuEditor::MenuFocusSelection, L"\x9078\x629E\x5BFE\x8C61\x3078\x30D5\x30A9\x30FC\x30AB\x30B9");

		// メニュー Wを末尾に追加する。
		AppendMenuW(menuBar, MF_POPUP, reinterpret_cast<UINT_PTR>(fileMenu), L"File");
		AppendMenuW(menuBar, MF_POPUP, reinterpret_cast<UINT_PTR>(settingsMenu), L"Settings");
		AppendMenuW(menuBar, MF_POPUP, reinterpret_cast<UINT_PTR>(viewMenu), L"View");
		return menuBar;
	}

	// Naraku 小ステージ エディタ Native メニューを作成する。
	HMENU CreateNarakuPieceEditorNativeMenu()
	{
		// menuBar は CreateMenu から取得した menuBar。処理結果として呼び出し元に返す。
		HMENU menuBar = CreateMenu();
		// fileMenu は CreatePopupMenu から取得した ファイル Menu。AppendMenuW に渡すときに使う。
		HMENU fileMenu = CreatePopupMenu();
		// viewMenu は CreatePopupMenu から取得した ビュー Menu。AppendMenuW に渡すときに使う。
		HMENU viewMenu = CreatePopupMenu();
		// modelsMenu は CreatePopupMenu から取得した modelsMenu。AppendMenuW に渡すときに使う。
		HMENU modelsMenu = CreatePopupMenu();

		// メニュー Wを末尾に追加する。
		AppendMenuW(fileMenu, MF_STRING, SceneNarakuPieceEditor::MenuNewPiece, L"New File...");
		AppendMenuW(fileMenu, MF_STRING, SceneNarakuPieceEditor::MenuDeletePiece, L"Delete...");
		AppendMenuW(fileMenu, MF_SEPARATOR, 0, nullptr);
		AppendMenuW(fileMenu, MF_STRING, SceneNarakuPieceEditor::MenuLoadPiece, L"Load...");
		AppendMenuW(fileMenu, MF_STRING, SceneNarakuPieceEditor::MenuSavePiece, L"Save...");
		AppendMenuW(fileMenu, MF_SEPARATOR, 0, nullptr);
		AppendMenuW(fileMenu, MF_STRING, SceneNarakuPieceEditor::MenuRenamePiece, L"Rename...");
		AppendMenuW(fileMenu, MF_SEPARATOR, 0, nullptr);
		AppendMenuW(fileMenu, MF_STRING, SceneNarakuPieceEditor::MenuPublishPieces, L"Publish Pieces to Game");
		AppendMenuW(fileMenu, MF_STRING, SceneNarakuPieceEditor::MenuRestorePublishedPieces, L"Restore Published Pieces");

		// メニュー Wを末尾に追加する。
		AppendMenuW(viewMenu, MF_STRING, SceneNarakuPieceEditor::MenuTogglePieceBasicWindow, L"\x57FA\x672C\x60C5\x5831");
		AppendMenuW(viewMenu, MF_STRING, SceneNarakuPieceEditor::MenuTogglePieceConnectionWindow, L"\x63A5\x7D9A\x8A2D\x5B9A");
		AppendMenuW(viewMenu, MF_SEPARATOR, 0, nullptr);
		AppendMenuW(viewMenu, MF_STRING, SceneNarakuPieceEditor::MenuToggleTerrainEditWindow, L"\x5730\x5F62\x7DE8\x96C6");
		AppendMenuW(viewMenu, MF_STRING, SceneNarakuPieceEditor::MenuToggleGridObjectPlacementWindow, L"\x914D\x7F6E\x30C4\x30FC\x30EB");
		AppendMenuW(viewMenu, MF_STRING, SceneNarakuPieceEditor::MenuToggleGridObjectSelectionWindow, L"\x9078\x629E\x30AA\x30D6\x30B8\x30A7\x30AF\x30C8");
		AppendMenuW(viewMenu, MF_STRING, SceneNarakuPieceEditor::MenuToggleEnvironmentAssetsWindow, L"Assets");
		AppendMenuW(viewMenu, MF_SEPARATOR, 0, nullptr);
		AppendMenuW(viewMenu, MF_STRING, SceneNarakuPieceEditor::MenuTogglePieceFileAndValidationWindow, L"\x4FDD\x5B58\x30FB\x691C\x8A3C");
		AppendMenuW(viewMenu, MF_STRING, SceneNarakuPieceEditor::MenuTogglePreviewWindow, L"3D\x30D7\x30EC\x30D3\x30E5\x30FC");
		AppendMenuW(viewMenu, MF_STRING, SceneNarakuPieceEditor::MenuToggleHeightGridWindow, L"\x9AD8\x3055\x30B0\x30EA\x30C3\x30C9");
		AppendMenuW(viewMenu, MF_STRING, SceneNarakuPieceEditor::MenuToggleGroundTextures, L"\x5730\x5F62\x30C6\x30AF\x30B9\x30C1\x30E3\x8868\x793A");
		AppendMenuW(viewMenu, MF_STRING, SceneNarakuPieceEditor::MenuToggleAllFloorLayers, L"\x5168\x3066\x306E\x5E8A\x3092\x8868\x793A");
		AppendMenuW(viewMenu, MF_STRING, SceneNarakuPieceEditor::MenuToggleFloorPaths, L"\x5E8A\x9593\x63A5\x7D9A\x30FB\x5230\x9054\x7D4C\x8DEF\x3092\x8868\x793A");
		AppendMenuW(viewMenu, MF_SEPARATOR, 0, nullptr);
		AppendMenuW(viewMenu, MF_STRING, SceneNarakuPieceEditor::MenuTogglePieceHierarchyWindow, L"\x5C0F\x30B9\x30C6\x30FC\x30B8Hierarchy");
		AppendMenuW(viewMenu, MF_SEPARATOR, 0, nullptr);
		AppendMenuW(viewMenu, MF_STRING, MenuShowNarakuOverview, L"Stage Editor");
		AppendMenuW(viewMenu, MF_STRING, MenuShowGeneratedPreviewFromPieceEditor, L"Generated Preview");
		AppendMenuW(viewMenu, MF_STRING, MenuShowAttackEditor, L"Attack Editor");
		AppendMenuW(viewMenu, MF_STRING, MenuShowWebTerrainEditor, L"Web地形編集");
		AppendMenuW(viewMenu, MF_STRING, MenuShowRelicCatalog, L"旧器設定");

		// メニュー Wを末尾に追加する。
		AppendMenuW(modelsMenu, MF_STRING, SceneNarakuPieceEditor::MenuNewEnvironmentModel, L"New Model...");
		AppendMenuW(modelsMenu, MF_STRING, SceneNarakuPieceEditor::MenuDeleteEnvironmentModel, L"Delete...");
		AppendMenuW(modelsMenu, MF_SEPARATOR, 0, nullptr);
		AppendMenuW(modelsMenu, MF_STRING, SceneNarakuPieceEditor::MenuEnvironmentModelSetting, L"Model Setting...");

		// メニュー Wを末尾に追加する。
		AppendMenuW(menuBar, MF_POPUP, reinterpret_cast<UINT_PTR>(fileMenu), L"File");
		AppendMenuW(menuBar, MF_POPUP, reinterpret_cast<UINT_PTR>(modelsMenu), L"Models");
		AppendMenuW(menuBar, MF_POPUP, reinterpret_cast<UINT_PTR>(viewMenu), L"View");
		AppendMenuW(menuBar, MF_STRING | MF_GRAYED, SceneNarakuPieceEditor::MenuFileStatus, L"\x7DE8\x96C6\x4E2D: piece_0001.json [\x4E0B\x66F8\x304D]");
		return menuBar;
	}

	// 攻撃 エディタ Native メニューを作成する。
	HMENU CreateAttackEditorNativeMenu()
	{
		// menuBar は CreateMenu から取得した menuBar。処理結果として呼び出し元に返す。
		HMENU menuBar = CreateMenu();
		// fileMenu は CreatePopupMenu から取得した ファイル Menu。AppendMenuW に渡すときに使う。
		HMENU fileMenu = CreatePopupMenu();
		// viewMenu は CreatePopupMenu から取得した ビュー Menu。AppendMenuW に渡すときに使う。
		HMENU viewMenu = CreatePopupMenu();

		// メニュー Wを末尾に追加する。
		AppendMenuW(fileMenu, MF_STRING, SceneAttackEditor::MenuNewAttack, L"\x65B0\x898F\x4F5C\x6210");
		AppendMenuW(fileMenu, MF_STRING, SceneAttackEditor::MenuReload, L"\x518D\x8AAD\x307F\x8FBC\x307F");
		AppendMenuW(fileMenu, MF_SEPARATOR, 0, nullptr);
		AppendMenuW(fileMenu, MF_STRING, SceneAttackEditor::MenuSave, L"\x9078\x629E\x4E2D\x3092\x4FDD\x5B58");
		AppendMenuW(fileMenu, MF_STRING, SceneAttackEditor::MenuPublish, L"\x3059\x3079\x3066\x30B2\x30FC\x30E0\x3078\x767A\x884C");

		// メニュー Wを末尾に追加する。
		AppendMenuW(viewMenu, MF_STRING, SceneAttackEditor::MenuToggleDataWindow, L"設定");
		AppendMenuW(viewMenu, MF_STRING, SceneAttackEditor::MenuToggleTimelineWindow, L"フレームメータ");
		AppendMenuW(viewMenu, MF_STRING, SceneAttackEditor::MenuToggleHitboxWindow, L"フレーム設定");
		AppendMenuW(viewMenu, MF_STRING, SceneAttackEditor::MenuTogglePreviewWindow, L"ビュー");
		AppendMenuW(viewMenu, MF_STRING, MenuShowRelicCatalog, L"旧器設定");
		AppendMenuW(viewMenu, MF_SEPARATOR, 0, nullptr);
		AppendMenuW(viewMenu, MF_STRING, SceneAttackEditor::MenuShowStageEditor, L"\x30B9\x30C6\x30FC\x30B8\x30A8\x30C7\x30A3\x30BF");
		AppendMenuW(viewMenu, MF_STRING, SceneAttackEditor::MenuShowPieceEditor, L"\x5C0F\x30B9\x30C6\x30FC\x30B8\x30A8\x30C7\x30A3\x30BF");

		// メニュー Wを末尾に追加する。
		AppendMenuW(menuBar, MF_POPUP, reinterpret_cast<UINT_PTR>(fileMenu), L"\x30D5\x30A1\x30A4\x30EB");
		AppendMenuW(menuBar, MF_POPUP, reinterpret_cast<UINT_PTR>(viewMenu), L"表示");
		return menuBar;
	}

	// Naraku エディタ シーンを取得する。
	SceneNarakuEditor* GetNarakuEditorScene()
	{
		if (SceneManager::GetCurrent() != SceneManager::SCENE_NARAKU_EDITOR)
		{
			return nullptr;
		}

		// dynamic_cast<SceneNarakuEditor*>(SceneManager::GetScene())を返す。
		return dynamic_cast<SceneNarakuEditor*>(SceneManager::GetScene());
	}

	// Naraku 小ステージ エディタ シーンを取得する。
	SceneNarakuPieceEditor* GetNarakuPieceEditorScene()
	{
		if (SceneManager::GetCurrent() != SceneManager::SCENE_NARAKU_PIECE_EDITOR)
		{
			return nullptr;
		}

		// dynamic_cast<SceneNarakuPieceEditor*>(SceneManager::GetScene())を返す。
		return dynamic_cast<SceneNarakuPieceEditor*>(SceneManager::GetScene());
	}

	// 攻撃 エディタ シーンを取得する。
	SceneAttackEditor* GetAttackEditorScene()
	{
		if (SceneManager::GetCurrent() != SceneManager::SCENE_ATTACK_EDITOR)
		{
			return nullptr;
		}

		// dynamic_cast<SceneAttackEditor*>(SceneManager::GetScene())を返す。
		return dynamic_cast<SceneAttackEditor*>(SceneManager::GetScene());
	}

	// Native エディタ メニューの状態を進める。
	void UpdateNativeEditorMenu(HWND hWnd)
	{
		if (hWnd == nullptr)
		{
			return;
		}

		// * editorを用意する。
		// editor は GetNarakuEditorScene から取得した editor。後続処理を続けられるか判定するために使う。
		SceneNarakuEditor* editor = GetNarakuEditorScene();
		// pieceEditor は GetNarakuPieceEditorScene から取得した 小ステージ Editor。後続処理を続けられるか判定するために使う。
		SceneNarakuPieceEditor* pieceEditor = GetNarakuPieceEditorScene();
		// attackEditor は GetAttackEditorScene から取得した 攻撃 Editor。後続処理を続けられるか判定するために使う。
		SceneAttackEditor* attackEditor = GetAttackEditorScene();
		// targetMenu は 対象 Menuを保持し、条件を満たすか判定するために使う。
		HMENU targetMenu = nullptr;

		if (editor != nullptr)
		{
			targetMenu = g_editorMenuBar;
		}
		else if (pieceEditor != nullptr)
		{
			targetMenu = g_pieceEditorMenuBar;
		}
		else if (attackEditor != nullptr)
		{
			targetMenu = g_attackEditorMenuBar;
			SetWindowTextW(hWnd, L"奈落塔 - 攻撃エディタ");
		}
		else if (SceneManager::GetCurrent() == SceneManager::SCENE_NARAKU)
		{
			targetMenu = g_editorMenuBar;
		}

		// 条件 (GetMenu(hWnd) != targetMenu) を確認する。
		if (GetMenu(hWnd) != targetMenu)
		{
			SetMenu(hWnd, targetMenu);
			DrawMenuBar(hWnd);
		}

		// 条件 (editor != nullptr && g_editorMenuBar != nullptr) を確認する。
		if (editor != nullptr && g_editorMenuBar != nullptr)
		{
			editor->SyncNativeMenuState(g_editorMenuBar);
		}
		else if (pieceEditor != nullptr && g_pieceEditorMenuBar != nullptr)
		{
			pieceEditor->SyncNativeMenuState(g_pieceEditorMenuBar);
		}
		else if (attackEditor != nullptr && g_attackEditorMenuBar != nullptr)
		{
			attackEditor->SyncNativeMenuState(g_attackEditorMenuBar);
		}
	}

	// DispatchNativeEditorMenu の条件を判定して結果を返す。
	bool DispatchNativeEditorMenu(HWND hWnd, UINT commandId)
	{
		if (commandId == MenuShowRelicCatalog)
		{
			RelicCatalogEditor::IsOpen() = !RelicCatalogEditor::IsOpen();
			return true;
		}

		if (commandId == MenuShowWebTerrainEditor)
		{
			SceneManager::ChangeScene(SceneManager::SCENE_WEB_TERRAIN_EDITOR);
			return true;
		}

		if (commandId == MenuShowAttackEditor)
		{
			SceneManager::ChangeScene(SceneManager::SCENE_ATTACK_EDITOR);
			return true;
		}

		if (SceneAttackEditor* attackEditor = GetAttackEditorScene())
		{
			if (!attackEditor->HandleNativeMenuCommand(commandId))
			{
				return false;
			}

			UpdateNativeEditorMenu(hWnd);
			return true;
		}

		if (commandId == MenuShowGeneratedPreviewFromPieceEditor)
		{
			// pieceEditor は GetNarakuPieceEditorScene から取得した 小ステージ Editor。後続処理を続けられるか判定するために使う。
			SceneNarakuPieceEditor* pieceEditor = GetNarakuPieceEditorScene();

			if (pieceEditor == nullptr)
			{
				return false;
			}

			if (!pieceEditor->PrepareToOpenGeneratedPreview())
			{
				return true;
			}

			SceneManager::ChangeToNarakuEditorGeneratedPreview();
			return true;
		}

		if (commandId == MenuShowNarakuOverview)
		{
			if (SceneManager::GetCurrent() == SceneManager::SCENE_NARAKU)
			{
				if (auto* preview = dynamic_cast<SceneNaraku*>(SceneManager::GetScene()))
				{
					preview->SetEditorPreviewOverview(true);
				}

				return true;
			}

			SceneManager::ChangeScene(SceneManager::SCENE_NARAKU_EDITOR);
			return true;
		}

		if (commandId == SceneNarakuEditor::MenuStartGeneratedWalkPreview &&
			SceneManager::GetCurrent() == SceneManager::SCENE_NARAKU)
		{
			if (auto* preview = dynamic_cast<SceneNaraku*>(SceneManager::GetScene()))
			{
				preview->SetEditorPreviewOverview(false);
			}

			return true;
		}

		if (commandId == MenuShowNarakuPieceEditor)
		{
			SceneManager::ChangeScene(SceneManager::SCENE_NARAKU_PIECE_EDITOR);
			return true;
		}

		if (commandId == MenuRestartNarakuPreview &&
			SceneManager::GetCurrent() == SceneManager::SCENE_NARAKU)
		{
			if (auto* preview = dynamic_cast<SceneNaraku*>(SceneManager::GetScene()))
			{
				preview->ReturnEditorPreviewToStart();
			}

			return true;
		}

		// editor は GetNarakuEditorScene から取得した editor。後続処理を続けられるか判定するために使う。
		SceneNarakuEditor* editor = GetNarakuEditorScene();

		if (editor != nullptr)
		{
			if (!editor->HandleNativeMenuCommand(commandId))
			{
				return false;
			}

			// Native エディタ メニューの状態を進める。
			UpdateNativeEditorMenu(hWnd);
			return true;
		}

		// * pieceEditorを用意する。
		// pieceEditor は GetNarakuPieceEditorScene から取得した 小ステージ Editor。後続処理を続けられるか判定するために使う。
		SceneNarakuPieceEditor* pieceEditor = GetNarakuPieceEditorScene();

		if (pieceEditor == nullptr)
		{
			return false;
		}

		// 条件 (!pieceEditor->HandleNativeMenuCommand(commandId)) を確認する。
		if (!pieceEditor->HandleNativeMenuCommand(commandId))
		{
			return false;
		}

		// Native エディタ メニューの状態を進める。
		UpdateNativeEditorMenu(hWnd);
		return true;
	}

	// ウィンドウ Fullscreenを設定する。
	void SetWindowFullscreen(HWND hWnd, bool fullscreen)
	{
		if (!hWnd || (g_isFullscreen == fullscreen))
			return;

		// 条件 (fullscreen) を確認する。
		if (fullscreen)
		{
			g_windowStyle = static_cast<DWORD>(GetWindowLongPtr(hWnd, GWL_STYLE));
			g_windowExStyle = static_cast<DWORD>(GetWindowLongPtr(hWnd, GWL_EXSTYLE));
			g_windowPlacement.length = sizeof(WINDOWPLACEMENT);
			GetWindowPlacement(hWnd, &g_windowPlacement);

			// monitorを用意する。
			// monitor は MonitorFromWindow から取得した monitor。GetMonitorInfo に渡すときに使う。
			HMONITOR monitor = MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST);
			// monitorInfo は monitorInfoを保持し、GetMonitorInfo に渡すときに使う。
			MONITORINFO monitorInfo = {};
			monitorInfo.cbSize = sizeof(MONITORINFO);
			GetMonitorInfo(monitor, &monitorInfo);

			// ウィンドウ Long Ptrを設定する。
			SetWindowLongPtr(hWnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
			SetWindowLongPtr(hWnd, GWL_EXSTYLE, WS_EX_APPWINDOW);
			SetWindowPos(
				hWnd,
				HWND_TOP,
				monitorInfo.rcMonitor.left,
				monitorInfo.rcMonitor.top,
				monitorInfo.rcMonitor.right - monitorInfo.rcMonitor.left,
				monitorInfo.rcMonitor.bottom - monitorInfo.rcMonitor.top,
				SWP_NOOWNERZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
		}
		else
		{
			SetWindowLongPtr(hWnd, GWL_STYLE, g_windowStyle);
			SetWindowLongPtr(hWnd, GWL_EXSTYLE, g_windowExStyle);
			SetWindowPlacement(hWnd, &g_windowPlacement);
			SetWindowPos(
				hWnd,
				nullptr,
				0, 0, 0, 0,
				SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
		}

		// g_isFullscreenを更新する。
		g_isFullscreen = fullscreen;
	}
}

// App_Fullscreenを設定する。
void SetAppFullscreen(bool fullscreen)
{
	SetWindowFullscreen(g_mainWindow, fullscreen);
}

// App_Fullscreenを切り替える。
void ToggleAppFullscreen()
{
	SetWindowFullscreen(g_mainWindow, !g_isFullscreen);
}

// App_Fullscreenに該当するか判定する。
bool IsAppFullscreen()
{
	return g_isFullscreen;
}


// エントリーポイント。
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
	// verifyTerrainEditor は verify 地形 Editorのフラグ。条件分岐の切り替えに使う。
	const bool verifyTerrainEditor = lpCmdLine && std::strstr(lpCmdLine, "--verify-web-terrain-editor");
#ifdef _DEBUG
	_CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
#endif

	// ウィンドウ生成に使用する変数。
	WNDCLASSEX wcex;
	// hWnd は hWndを保持し、条件を満たすか判定するために使う。
	HWND hWnd;
	// message は messageを保持し、条件を満たすか判定するために使う。
	MSG message;

	// ウィンドウクラスを設定する。
	ZeroMemory(&wcex, sizeof(wcex));
	wcex.hInstance = hInstance;
	wcex.lpszClassName = "Class Name";
	wcex.lpfnWndProc = WndProc;
	wcex.style = CS_CLASSDC | CS_DBLCLKS;
	wcex.cbSize = sizeof(WNDCLASSEX);
	wcex.hIcon = LoadIcon(NULL, IDI_APPLICATION);
	wcex.hIconSm = wcex.hIcon;
	wcex.hCursor = LoadCursor(NULL, IDC_ARROW);
	wcex.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH);

	// ウィンドウクラスを登録する。
	if (!RegisterClassEx(&wcex))
	{
		MessageBox(NULL, "Failed to RegisterClassEx", "Error", MB_OK);
		return 0;
	}

	// ウィンドウを生成する。
	RECT rect = {0, 0, SCREEN_WIDTH, SCREEN_HEIGHT};
	// style は styleを保持し、AdjustWindowRectEx に渡すときに使う。
	DWORD style = WS_CAPTION | WS_SYSMENU;
	// exStyle は exStyleを保持し、AdjustWindowRectEx に渡すときに使う。
	DWORD exStyle = WS_EX_OVERLAPPEDWINDOW;
	AdjustWindowRectEx(&rect, style, false, exStyle);
	hWnd = CreateWindowEx(
		exStyle, wcex.lpszClassName,
		"NarakuEditor", style,
		CW_USEDEFAULT,CW_USEDEFAULT,
		rect.right - rect.left, rect.bottom - rect.top,
		HWND_DESKTOP,
		NULL, hInstance, NULL
	);
	g_mainWindow = hWnd;

	// ウィンドウを表示する。
	if (!verifyTerrainEditor) ShowWindow(hWnd, nCmdShow);
	UpdateWindow(hWnd);

	// clientRectを用意する。
	// clientRect は clientRectを保持し、GetClientRect に渡すときに使う。
	RECT clientRect = {};
	GetClientRect(hWnd, &clientRect);
	// clientWidth は client 幅を保持し、条件を満たすか判定するために使う。
	UINT clientWidth = static_cast<UINT>(clientRect.right - clientRect.left);
	// clientHeight は client 高さを保持し、条件を満たすか判定するために使う。
	UINT clientHeight = static_cast<UINT>(clientRect.bottom - clientRect.top);

	if (clientWidth == 0) clientWidth = SCREEN_WIDTH;
	if (clientHeight == 0) clientHeight = SCREEN_HEIGHT;

	// 描画とシーンを初期化する。
	if (FAILED(Init(hWnd, clientWidth, clientHeight)))
	{
		Uninit();
		UnregisterClass(wcex.lpszClassName, hInstance);
		return verifyTerrainEditor ? 2 : 0;
	}

	// 条件 (verifyTerrainEditor) を確認する。
	if (verifyTerrainEditor)
	{
		// verified は verifiedのフラグ。条件分岐の切り替えに使う。
		const bool verified = SceneWebTerrainEditor::Verify();
		Uninit();
		UnregisterClass(wcex.lpszClassName, hInstance);
		return verified ? 0 : 2;
	}

	if (lpCmdLine != nullptr && std::strstr(lpCmdLine, "--verify-generation") != nullptr)
	{
		// verifyError は verify エラーを保持し、VerifyPreviewGenerationDeterminism に渡すときに使う。
		std::string verifyError;
		// verified は verifiedのフラグ。条件分岐の切り替えに使う。
		const bool verified = SceneNaraku::VerifyPreviewGenerationDeterminism(verifyError);

		if (!verified)
		{
			OutputDebugStringA(verifyError.c_str());
		}

		CreateDirectoryW(L"Assets/Temp", nullptr);
		// resultFile は 結果 ファイルを保持し、関連する処理で状態や値を参照するために使う。
		std::ofstream resultFile("Assets/Temp/generation_parity_result.txt", std::ios::trunc);
		resultFile << (verified ? "OK" : "ERROR\n" + verifyError);
		resultFile.close();
		DeleteFileW(L"Assets/Config/naraku_editor_preview.cfg");
		Uninit();
		UnregisterClass(wcex.lpszClassName, hInstance);
		return verified ? 0 : 2;
	}

	// エディタ メニュー Barを更新する。
	g_editorMenuBar = CreateNarakuEditorNativeMenu();
	g_pieceEditorMenuBar = CreateNarakuPieceEditorNativeMenu();
	g_attackEditorMenuBar = CreateAttackEditorNativeMenu();
	UpdateNativeEditorMenu(hWnd);

	// フレームレートを制御する。
	timeBeginPeriod(1);
	// countStartTime は timeGetTime から取得した 件数 開始 時間。後続の計算や参照に使う。
	DWORD countStartTime = timeGetTime();
	// preExecTime は pre Exec 時間を作業値として保持し、処理中に更新する。
	DWORD preExecTime = countStartTime;

	// メッセージ処理と更新・描画を繰り返す。
	while (1)
	{
		if (PeekMessage(&message, NULL, 0, 0, PM_NOREMOVE))
		{
			if (!GetMessage(&message, NULL, 0, 0))
			{
				break;
			}
			else
			{
				TranslateMessage(&message);
				DispatchMessage(&message);
			}
		}
		else
		{
			// nowTime は timeGetTime から取得した now 時間。後続の計算や参照に使う。
			DWORD nowTime = timeGetTime();
			// diff は diffを保持し、条件を満たすか判定するために使う。
			float diff = static_cast<float>(nowTime - preExecTime);

			if (diff >= 1000.0f / fFPS)
			{
				Update();
				UpdateNativeEditorMenu(hWnd);
				Draw();
				preExecTime = nowTime;
			}
		}
	}


	// 終了処理。
	timeEndPeriod(1);

	if (g_editorMenuBar != nullptr)
	{
		SetMenu(hWnd, nullptr);
		DestroyMenu(g_editorMenuBar);
		g_editorMenuBar = nullptr;
	}

	if (g_pieceEditorMenuBar != nullptr)
	{
		DestroyMenu(g_pieceEditorMenuBar);
		g_pieceEditorMenuBar = nullptr;
	}

	if (g_attackEditorMenuBar != nullptr)
	{
		DestroyMenu(g_attackEditorMenuBar);
		g_attackEditorMenuBar = nullptr;
	}

	Uninit();
	DeleteFileW(L"Assets/Config/naraku_editor_preview.cfg");
	UnregisterClass(wcex.lpszClassName, hInstance);

	// 0を返す。
	return 0;
}

// ウィンドウプロシージャ。
LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	// isRepeatKey は is Repeat キーのフラグ。条件分岐の切り替えに使う。
	const bool isRepeatKey = (lParam & 0x40000000) != 0;
	// isF11 は isF11のフラグ。条件分岐の切り替えに使う。
	const bool isF11 = (message == WM_KEYDOWN) && (wParam == VK_F11);

	if (!isRepeatKey && isF11)
	{
		SetWindowFullscreen(hWnd, !g_isFullscreen);
		return 0;
	}

	// 条件 (message == WM_MOUSEWHEEL) を確認する。
	if (message == WM_MOUSEWHEEL)
	{
		PushMouseWheelDelta(static_cast<float>(GET_WHEEL_DELTA_WPARAM(wParam)) /
			static_cast<float>(WHEEL_DELTA));
	}

	// 条件 (ImGui_ImplWin32_WndProcHandler(hWnd, message, wParam, lParam)) を確認する。
	if (ImGui_ImplWin32_WndProcHandler(hWnd, message, wParam, lParam))
		return true;
	// (message) に応じて WM コマンド と WM サイズ と WM_DESTROY などの処理を振り分ける。
	switch (message)
	{
	case WM_COMMAND:
		if (DispatchNativeEditorMenu(hWnd, LOWORD(wParam)))
		{
			return 0;
		}

		break;
	case WM_SIZE:
		// 最小化中は描画領域を更新しない。
		if (wParam != SIZE_MINIMIZED)
		{
			// width は LOWORD から取得した 幅。OnResizeDirectX に渡すときに使う。
			UINT width = LOWORD(lParam);
			// height は HIWORD から取得した 高さ。OnResizeDirectX に渡すときに使う。
			UINT height = HIWORD(lParam);
			OnResizeDirectX(width, height);
		}

		return 0;
	case WM_DESTROY:
		PostQuitMessage(0);
		break;
	}

	return DefWindowProc(hWnd, message, wParam, lParam);
}
