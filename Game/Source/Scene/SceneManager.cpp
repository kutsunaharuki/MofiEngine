/**
 * @file SceneManager.cpp
 * @brief シーンを一元管理するクラス
 */
#include "stdafx.h"
#include "SceneManager.h"
#include "DebugScene.h"
#include "InGameScene.h"
#include "ResultScene.h"
#include "TitleScene.h"
#include "Source/UI/LoadingMenu/LoadingMenu.h"


namespace app
{
    /** シングルトンインスタンス */
    SceneManager* SceneManager::m_instance = nullptr;

    namespace
    {
        /** タイトルシーンのスプライトパス */
        constexpr const char* TITLE_SCENE_FILE_PATH = "Assets/spriteData/Scene/TitleScene.DDS";
        /** タイトルシーンの幅 */
        constexpr float TITLE_SCENE_WIDTH = 1920.0f;
        /** タイトルシーンの高さ */
        constexpr float TITLE_SCENE_HEIGHT = 1080.0f;
        /** ロード画面のレイアウトのパス */
        constexpr const char* LOADING_LAYOUT_PATH = "Assets/parameter/UI/Loading/Loading.json";

#ifdef APP_ENABLE_PARAMETER_HOTRELOAD
        /**
         * 起動したら、タイトルを通らずにすぐ DebugScene を出すか(Debug / Preview だけ)
         * ※ 素材の確認が終わったら false に戻す(Release は、いつもタイトルから始まる)
         */
        constexpr bool IS_START_DEBUG_SCENE = true;
#endif
    }


    SceneManager::SceneManager()
        : m_currentScene(nullptr)
    {
        // ここでシーンを追加
        AddSceneMap<app::InGameScene>();
        AddSceneMap<app::ResultScene>();
        AddSceneMap<app::TitleScene>();
#ifdef APP_ENABLE_PARAMETER_HOTRELOAD
        // 素材を確かめるためのシーン(Debug / Preview だけ)
        AddSceneMap<app::DebugScene>();
#endif

        // フェード用のスプライトレンダーを作成して初期化
        m_fadeSpriteRender = std::make_unique<SpriteRender>();
        m_fadeSpriteRender->Init(
            nullptr,
            TITLE_SCENE_FILE_PATH,
            TITLE_SCENE_WIDTH, TITLE_SCENE_HEIGHT
        );

        // ロード画面の UI を作る(シーンを読み込む前の、暗い画面の時だけ出す)
        m_loadingLayout.Initialize<ui::LoadingMenu>(LOADING_LAYOUT_PATH);
        m_loadingMenu = m_loadingLayout.GetMenu<ui::LoadingMenu>();

        // 最初のシーンを作成
        uint32_t firstSceneId = TitleScene::ID();
#ifdef APP_ENABLE_PARAMETER_HOTRELOAD
        if (IS_START_DEBUG_SCENE) firstSceneId = DebugScene::ID();
#endif
        CreateScene(firstSceneId);
    }

    
    SceneManager::~SceneManager()
    {
        // m_currentScene は unique_ptrなので自動的に解放される
    }


    void SceneManager::Update()
    {
        switch (m_transitionState)
        {
        // 通常のゲームプレイ
        case TransitionState::Idle:
        {
            // シーンが無ければ何もしない
            if (!m_currentScene) return;

            // 通常のゲームプレイのシーンを更新
            m_currentScene->Update();

            // シーン遷移の要求があれば、フェードアウトを開始
            if (m_currentScene->RequestScene(m_nextSceneId, m_fadeDuration))
            {
                m_fadeElapsedTimer = 0.0f;
                m_transitionState = TransitionState::FadingOut;
            }
            break;
        }

        // フェードアウト
        case TransitionState::FadingOut:
        {
            // 画面が暗くなっている間はこのシーンの更新を止める
            m_fadeAlpha = 0.0f;
            
            if (UpdateFadeTimer())
            {
                // 真っ暗になったので古いシーンを破棄
                m_currentScene.reset();
                // ロード画面に遷移(ロード画面の動きを最初から)
                m_transitionState = TransitionState::Loading;
                if (m_loadingMenu) m_loadingMenu->Restart();
            }
            break;
        }

        // シーンのロード中
        case TransitionState::Loading:
        {
            // ロード画面の動き(読み込みの段階の合間に進む)
            m_loadingLayout.Update();

            // 画面が真っ暗な状態で次のシーンを作成する
            // ※ 時間では決めない。シーンが要る物を全部作り終わる(IsLoaded が true になる)まで、ロード画面のまま
            if (!m_currentScene && m_nextSceneId != INVALID_SCENE_ID)
            {
                // 次のシーンを作成
                CreateScene(m_nextSceneId);
                // 作成した後は次のシーンIDを無効値にする
                m_nextSceneId = INVALID_SCENE_ID;
            }
            
            if (m_currentScene)
            {
                // 今のシーンを更新
                m_currentScene->Update();

                // シーンのロードに失敗したら、行き先(タイトルなど)を聞いて、ロード画面のままそのシーンを作り直す
                // ※ 作りかけのシーンは描画できないので、フェードは通さない
                if (m_currentScene->IsLoadFailed())
                {
                    if (m_currentScene->RequestScene(m_nextSceneId, m_fadeDuration))
                    {
                        m_currentScene.reset();
                        if (m_loadingMenu) m_loadingMenu->Restart();
                    }
                    break;
                }

                // シーンのロードが完了したら
                if (m_currentScene->IsLoaded())
                {
                    // フェードインを開始
                    m_fadeElapsedTimer = 0.0f;
                    m_transitionState = TransitionState::FadingIn;
                }
            }
            break;
        }
        
        // フェードイン
        case TransitionState::FadingIn:
        {
            if (m_currentScene)
            {
                // フェードイン中はこのシーンを更新
                m_currentScene->Update();
            }

            if (UpdateFadeTimer())
            {
                // フェードインが完了したので通常のゲームプレイに戻る
                m_fadeDuration = 0.0f;
                m_transitionState = TransitionState::Idle;
            }
            break;
        }
        }
    }


    void SceneManager::Render(RenderContext & rc)
    {
        // ロード中以外は、シーンを描画する
        if (m_currentScene && m_transitionState != TransitionState::Loading)
        {
            m_currentScene->Render(rc);
        }

        // フェードの黒い絵を重ねる
        RenderFade(rc);

        // ロード画面(次のシーンを読み込む前の、真っ暗な時だけ)
        if (m_transitionState == TransitionState::Loading)
        {
            m_loadingLayout.Render(rc);
        }
    }
    
    
    void SceneManager::CreateScene(const uint32_t id)
    {
        // シーンIDを探す
        auto it = m_sceneMap.find(id);

        // m_sceneMapにシーンが追加されていなければ警告
        if (it == m_sceneMap.end())
        {
            K2_ASSERT(false, "新規シーンが追加されていません。");
            return;
        }

        // シーンを生成して、Start()を呼ぶ
        m_currentScene = it->second();
        m_currentScene->Start();
    }


    bool SceneManager::UpdateFadeTimer()
    {
        m_fadeElapsedTimer += g_gameTime->GetFrameDeltaTime();

        // 持続時間が0以下なら、すぐに完了とみなす
        float rate = 1.0f;
        if (m_fadeDuration > 0.0f)
        {
            rate = m_fadeElapsedTimer / m_fadeDuration;
            if (rate > 1.0f)
            {
                rate = 1.0f;
            }
        }

        // フェードアウト中は 0->1、フェードイン中は 1->0になる
        m_fadeAlpha = (m_transitionState == TransitionState::FadingOut) ? rate : 1.0f - rate;
        
        return rate >= 1.0f;
    }


	void SceneManager::RenderFade(RenderContext& rc)
	{
        // 完全に透明なら描画しない
        if (m_fadeAlpha <= 0.0f) return;

		// フェードの黒い絵を描画する
		if (m_fadeAlpha > 0.0f && m_fadeSpriteRender)
		{
			m_fadeSpriteRender->SetMulColor(Vector4(0.0f, 0.0f, 0.0f, m_fadeAlpha));
            m_fadeSpriteRender->Update();
            m_fadeSpriteRender->Draw(rc);
		}
	}
}