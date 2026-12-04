
#pragma once
;
class Scene
{
public:
	/// @brief RootUpdateを処理する。
	void RootUpdate();
	/// @brief Root 描画を処理する。
	void RootDraw();

	/// @brief Scene のインスタンスを初期化する。
	Scene();
	/// @brief Scene が破棄されるときに保持している状態を終了する。
	virtual ~Scene();
	/// @brief Updateを処理する。
	virtual void Update() = 0;
	/// @brief 描画を処理する。
	virtual void Draw() = 0;


//protected:
//	Fade* m_pFade;  // フェード処理クラス 
//	int  m_next;  // 切り替え先のシーン 
public:
	// シーンで実行するフェードクラスを設定 
	//void SetFade(Fade* fade) { m_pFade = fade; }

	//// 基本クラスでは、フェードアウトの終了を検知してシーンの切り替えを有効にする 
	//virtual bool IsChangeScene();

	//// 次の切り替え先シーンを取得 
	//int GetNext() { return m_next; }

	//// 切り替え先のシーンを設定 
	//void SetNext(int next);
};;

