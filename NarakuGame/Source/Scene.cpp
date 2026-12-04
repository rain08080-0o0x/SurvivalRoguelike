#include "Scene.h"

// Scene のインスタンスを初期化する。
Scene::Scene()
{
}
// Scene が破棄されるときに保持している状態を終了する。
Scene::~Scene()
{
}
//bool Scene::IsChangeScene()
//{
//	if (m_pFade)
//		return m_pFade->IsFinish() && m_pFade->IsFadeOut();
//	return false;
//}
//
//void Scene::SetNext(int next)
//{
//	m_next = next;
//	// 切り替え先が発生した際にフェードも実行 
//	if (m_pFade)
//		m_pFade->Start(1, false);
//}

// Updateを処理する。
void Scene::RootUpdate()
{
	Update();
}
// 描画を処理する。
void Scene::RootDraw()
{
	Draw();
}