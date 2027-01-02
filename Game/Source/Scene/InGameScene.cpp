/**
 * @file InGameScene.cpp
 * @brief インゲームシーン
 */
#include "stdafx.h"
#include "SceneManager.h"
#include "InGameScene.h"
#include "ResultScene.h"
#include "TitleScene.h"
#include "Source/Camera/GameCamera.h"
#include "Source/Actor/Character/Enemy/EnemyBase.h"
#include "Source/Actor/Character/Enemy/EnemyStateMachine.h"
#include "Source/Actor/Character/Boy/Boy.h"
#include "Source/Actor/Character/Visitor/VisitorManager.h"
#include "Source/Actor/Character/Guard/Guard.h"
#include "Source/UI/SoundOptionMenu/SoundOptionMenu.h"
#include "Source/UI/MissionMenu/MissionMenu.h"
#include "Source/Sound/SoundManager.h"
#include "Source/Stage/Stage.h"
#include "Source/Actor/StageObject/StageObject.h"
#include "Source/Stage/StageEditor.h"
#include "Source/Stage/StageLayout.h"
#include "Source/Util/ParameterManager.h"
#include "Source/Util/JsonConverter.h"
#include "Source/AI/Navigation/NavGrid.h"
#include "Source/AI/Navigation/Pathfinder.h"
#include "Source/Mission/ShotMeasure.h"
#include "Source/Manager/GameResult.h"
#include "Source/UI/JudgeMenu/JudgeMenu.h"
#include "Source/UI/PauseMenu/PauseMenu.h"
#include "Source/UI/FoundMenu/FoundMenu.h"
#include "Source/UI/BriefingMenu/BriefingMenu.h"
#include "Source/Util/ScreenPosition.h"
#include "Source/Mission/MissionText.h"
#include "imgui.h"
#include <cmath>


namespace app
{
	namespace
	{
		/** サウンドオプションのレイアウトのパス */
		constexpr const char* SOUND_OPTION_LAYOUT_PATH = "Assets/parameter/UI/Sound/SoundOption.json";
		/** ミッションのレイアウトのパス */
		constexpr const char* MISSION_LAYOUT_PATH = "Assets/parameter/UI/Mission/Mission.json";
		/** 照合ジャッジのレイアウトのパス */
		constexpr const char* JUDGE_LAYOUT_PATH = "Assets/parameter/UI/Judge/Judge.json";
		/** ポーズ画面のレイアウトのパス */
		constexpr const char* PAUSE_LAYOUT_PATH = "Assets/parameter/UI/Pause/Pause.json";
		/** 悪党に見つかった時のレイアウトのパス */
		constexpr const char* FOUND_LAYOUT_PATH = "Assets/parameter/UI/Found/Found.json";
		/** 警備員からミッションを受け取る時のレイアウトのパス */
		constexpr const char* BRIEFING_LAYOUT_PATH = "Assets/parameter/UI/Briefing/Briefing.json";
		/** 警備員と同じ階とみなす高さの差(これより離れていたら、話しかけられない) */
		constexpr float BRIEFING_HEIGHT_RANGE = 200.0f;
		/** 「！」を出す高さ(悪党の頭から上へ) */
		constexpr float FOUND_MARK_HEIGHT = 35.0f;
		/** 話しているミッションが無い時の番号 */
		constexpr int NO_MISSION = -1;
		/** ミッションの一覧のパス */
		constexpr const char* MISSION_LIST_PATH = "Assets/parameter/Mission/MissionList.json";
		/** ゲーム全体の進行のパス(パニックの時間・パトカーが着くまでの時間) */
		constexpr const char* GAME_PROGRESS_PATH = "Assets/parameter/Mission/GameProgress.json";
		/** ステージの配置(エディタで保存する JSON) */
		constexpr const char* STAGE_FILE_PATH = "Assets/stage/Museum.json";
		/** ステージの最初の配置(3ds Max で作った tkl。JSON が無い時に使う) */
		constexpr const char* STAGE_TKL_PATH = "Assets/modelData/Stage/Museum.tkl";
		/** ステージのモデルのフォルダ */	
		constexpr const char* STAGE_MODEL_DIRECTORY = "Assets/modelData/Stage/";
		/** ステージの構造(階・区画・階段) */
		constexpr const char* STAGE_LAYOUT_PATH = "Assets/stage/MuseumLayout.json";
		/** 一般客を何組出すか */
		constexpr const char* VISITOR_SPAWN_PATH = "Assets/parameter/Actor/Character/Visitor/VisitorSpawn.json";
		/** 警備員を置く場所 */
		constexpr const char* GUARD_SPAWN_PATH = "Assets/parameter/Actor/Character/Guard/GuardSpawn.json";
		/** 経路探索の地図を保存しておくファイル(1 階) */
		constexpr const char* NAV_GRID_1F_CACHE_PATH = "Assets/stage/Museum1F.navgrid";
	}


	InGameScene::InGameScene()
		: m_spriteRender(nullptr)
		, m_gameCamera(nullptr)
		, m_isLastShotInFocus(false)
		, m_isFinishRequested(false)
		, m_missionMenu(nullptr)
		, m_playMode(PlayMode::Playing)
		, m_briefingMenu(nullptr)
		, m_briefingLineIndex(0)
		, m_talkMissionIndex(NO_MISSION)
		, m_pauseMenu(nullptr)
		, m_pauseSelectIndex(0)
		, m_isTitleRequested(false)
		, m_loadStep(LoadStep::UI)
		, m_isLoadThreadDone(false)
		, m_isLoadThreadFailed(false)
		, m_isLoadFailed(false)
		, m_foundMenu(nullptr)
		, m_foundEnemy(nullptr)
	{}
	
	
	InGameScene::~InGameScene()
	{
		// 読み込みのスレッドが動いていたら、終わるのを待つ(作っている途中の物を、先に消さないように)
		if (m_loadThread.joinable())
		{
			m_loadThread.join();
		}

		if (m_spriteRender != nullptr)
		{
			delete m_spriteRender;
			m_spriteRender = nullptr;
		}

		// ファインダーコントローラーから敵の登録を解除
		for(auto& enemy : m_enemyList)
		{
			m_finderController.UnregisterSubject(enemy.get());
		}

		// PhotoCaptureの登録を外す
		RenderingEngine::GetInstance().SetPhotoCapture(nullptr);
	}
	
	
	bool InGameScene::Start()
	{
		// 読み込み時間を区間ごとに計る(結果は Load Time ウィンドウと出力ウィンドウに出る)
		m_loadTimeWindow.Begin("InGameScene::Start");

		// ここでは作らない。Update で 1 フレームに 1 つずつ作っていき、全部作り終わったら IsLoaded が true になる
		// ※ 1 回で全部作ると、その間ロード画面も止まってしまうため
		m_loadStep = LoadStep::UI;
		return true;
	}


	void InGameScene::UpdateLoading()
	{
		// 失敗した後は、何も作らない(SceneManager がタイトルへ移すのを待つ)
		if (m_isLoadFailed) return;

		switch (m_loadStep)
		{
		case LoadStep::UI:
		{
			// UI とミッション
			// サウンドオプションのUIを作る(最初は閉じている)
			m_soundOption.Initialize(SOUND_OPTION_LAYOUT_PATH);

			// ミッションを読み込んでから、ミッションの UI に渡す(渡した時に行が作られる)
			m_missionManager.Initialize(MISSION_LIST_PATH);
			// ゲーム全体の進行を読み込んでから、次へ進む条件を登録する(Initialize で条件が消えるので、後に登録する)
			m_progress.Initialize(GAME_PROGRESS_PATH);
			SetupProgress();
			// 新しいプレイを始める(前のプレイの結果と写真を空にする。リトライでもここを通る)
			GameResult::GetInstance()->Reset();
			m_missionLayout.Initialize<ui::MissionMenu>(MISSION_LAYOUT_PATH);
			m_missionMenu = m_missionLayout.GetMenu<ui::MissionMenu>();
			// ミッション(Model)から行を作って、ミッションの UI(View)に渡す
			UpdateMissionMenu();
			// ミッションの欄は、警備員から受け取るまで出さない(ボタンの案内は出す)
			if (m_missionMenu) m_missionMenu->SetMissionVisible(false);
			// 警備員からミッションを受け取る時の UI(「A 話す」とセリフの枠)
			m_briefingLayout.Initialize<ui::BriefingMenu>(BRIEFING_LAYOUT_PATH);
			m_briefingMenu = m_briefingLayout.GetMenu<ui::BriefingMenu>();
			// 照合ジャッジの UI(撮った直後に開く)
			m_judgeController.Initialize(JUDGE_LAYOUT_PATH);
			// ポーズ画面の UI(START で開く)
			m_pauseLayout.Initialize<ui::PauseMenu>(PAUSE_LAYOUT_PATH);
			m_pauseMenu = m_pauseLayout.GetMenu<ui::PauseMenu>();
			// 悪党に見つかった時の UI(見つかってから出す)
			m_foundLayout.Initialize<ui::FoundMenu>(FOUND_LAYOUT_PATH);
			m_foundMenu = m_foundLayout.GetMenu<ui::FoundMenu>();

			m_loadTimeWindow.Mark("UI / Mission");
			break;
		}
		case LoadStep::Stage:
		{
			// ステージの置物
			// ステージの置物を作る。エディタで保存した JSON が無ければ、3dsMax の tkl から作る
			m_stage = std::make_unique<stage::Stage>();
			
			stage::StageData stageData;
			const bool isLoaded = m_stage->LoadJsonData(STAGE_FILE_PATH, stageData);
			
			// JSON を読んで数字に直す時間
			m_loadTimeWindow.Mark("Stage Parse");
			
			if (isLoaded) m_stage->Apply(stageData);
			else m_stage->ImportTkl(STAGE_TKL_PATH, STAGE_MODEL_DIRECTORY);

			// 置物(モデル)を作る時間
			m_loadTimeWindow.Mark("Stage Built");
			break;
		}
		case LoadStep::NavGrid:
		{
			// 経路探索の地図を作る
			m_navGrid = std::make_unique<ai::NavGrid>();

			// 保存した地図が合ってステージと設定が変わっていなければ読むだけにする
			// 無いまたはステ―ジを変えた場合は設定を変えた時だけ作り直して次からすぐ読めるように保存する
			const int64_t stageStamp = static_cast<int64_t>(util::JsonConverter::GetFileLastWriteTime(STAGE_FILE_PATH));
			const ai::NavGridSetting navGridSetting;
			if (!m_navGrid->Load(NAV_GRID_1F_CACHE_PATH, stageStamp, navGridSetting))
			{
				m_navGrid->Build(*m_stage, navGridSetting);
				m_navGrid->Save(NAV_GRID_1F_CACHE_PATH, stageStamp);
			}

			// 経路探索の地図ができてから作る
			m_pathfinder = std::make_unique<ai::Pathfinder>(*m_navGrid);
			m_loadTimeWindow.Mark("NavGrid Build");
			break;
		}
		case LoadStep::StageLayout:
		{
			// 敵を作る・ステージの構造・盗みに行く美術品
			// 敵の一覧に大男を追加する
			m_enemyList.push_back(std::make_unique<actor::EnemyBase>(actor::EnemyBase::EnemyType::BigMan));
			// 敵の一覧にねずみ男を追加する
			m_enemyList.push_back(std::make_unique<actor::EnemyBase>(actor::EnemyBase::EnemyType::RatMan));

			// ステージの構造(階・区画・階段)を読み込む
			m_stageLayout = std::make_unique<stage::StageLayout>();
			m_stageLayout->Load(STAGE_LAYOUT_PATH);

			// ステージの置物から、盗みに行く美術品を探しておく(階を決めるので、構造を先に渡す)
			m_enemyController.SetLayout(m_stageLayout.get());
			m_enemyController.CollectArtTargets(*m_stage);
			m_enemyController.CollectHidePoints(*m_stage);
			m_loadTimeWindow.Mark("StageLayout / Targets");
			break;
		}
		case LoadStep::Enemy:
		{
			// 敵の Start
			// 敵の一覧の敵に経路探索の地図を設定して
			for (auto& enemy : m_enemyList)
			{
				enemy->SetNavigation(m_pathfinder.get(), m_navGrid.get());
				// 敵の入力に登録する(美術品の一覧が渡される)
				m_enemyController.RegisterEnemy(enemy.get());
				// その悪党のミッションを受け取るまでは、見て回るだけで盗まない(FinishTalk で盗み始める)
				enemy->SetStealAllowed(false);
				enemy->Start();
			}
			m_loadTimeWindow.Mark("Enemy Start");
			break;
		}
		case LoadStep::Visitor:
		{
			// 一般客(重いので、読み込みのスレッドで作る。作り終わるまで次の段階へ進まない)
			if (!UpdateVisitorLoading()) return;
			m_loadTimeWindow.Mark("Visitor Start");
			break;
		}
		case LoadStep::Boy:
		{
			// ステージエディタ(Debug の時だけ)と主人公
#ifdef APP_ENABLE_PARAMETER_HOTRELOAD
			// ステージエディタは Debug の時だけ
			m_stageEditor = std::make_unique<stage::StageEditor>(m_stage.get(), STAGE_FILE_PATH, STAGE_TKL_PATH, STAGE_MODEL_DIRECTORY);
			m_loadTimeWindow.Mark("StageEditor");
#endif

			// 主人公を作る
			m_boy = std::make_unique<app::actor::Boy>();
			m_boy->Start();
			m_loadTimeWindow.Mark("Boy Start");

			// 警備員を作る(階ごとに JSON の場所へ置く。階を決めるので、ステージの構造の後)
			// 警報が鳴ったら、絵を持った悪党を経路探索で追いかける(止まったら元の場所へ戻る)
			m_guardController.SetNavigation(m_pathfinder.get(), m_navGrid.get());
			m_guardController.Initialize(GUARD_SPAWN_PATH, m_stageLayout.get());
			// 敵の管理が警備員の位置を見る(警備員から遠くへ逃げる・出口の前で止められる)
			m_enemyController.SetGuardController(&m_guardController);
			m_loadTimeWindow.Mark("Guard Start");
			break;
		}
		case LoadStep::Finder:
		{
			// 写真撮影・ファインダー・明かり
			// 大男とねずみ男に見る相手を設定する
			for (auto& enemy : m_enemyList)
			{
				enemy->SetPlayer(m_boy.get());
			}

			// 写真撮影クラスの初期化
			m_photoCapture.Init();

			// RenderingEngineにPhotoCaptureを登録
			RenderingEngine::GetInstance().SetPhotoCapture(&m_photoCapture);
		
			// ファインダーの操作(覗く・ピント・ズーム・撮影)を FinderController に任せる
			m_finderController.Initialize(&m_photoCapture);
			// ピントのレイが主人公に当たらないように設定
			m_finderController.SetPhotographerCollisionObject(m_boy->GetCollisionObject());
			// 明かり(影は階ごとに作るので、ステージの構造を渡す)
			m_lightController.Initialize(m_stageLayout.get());
			// 警報(天井の赤いランプ)
			m_alarmController.Initialize();
			// 西の端のドア(人が近づくと開く)
			m_doorController.Initialize();
			// 出口はこのドアだけ。悪党はここから外に出て、警備員はその少し手前で足止めする
			m_enemyController.SetLeavePosition(m_doorController.GetExitPosition());
			m_guardController.SetBlockPosition(m_doorController.GetBlockPosition());
			// 用のある警備員の方を指す矢印(同時に指すのは、多くてもミッションの数)
			m_guideArrowController.Initialize(static_cast<int>(m_missionManager.GetMissionList().size()));

			// ファインダーコントローラーに敵を登録する
			for (auto& enemy : m_enemyList)
			{
				m_finderController.RegisterSubject(enemy.get());
			}
			m_loadTimeWindow.Mark("PhotoCapture / Finder");
			break;
		}
		case LoadStep::Camera:
		{
			// 最初のフレームとカメラ
			// 行き先は目的地モードが自動で決める
			for (auto& enemy : m_enemyList)
			{
				// 最初のフレームの位置と向きを決めておく(ファインダーが顔の位置を計算するため)
				enemy->Update();
			}

			// 主人公に追従するカメラを作成
			m_gameCamera = std::make_unique<app::camera::GameCamera>();
			m_gameCamera->Start();
			// 主人公と同じ方向を向いて始める
			m_gameCamera->SetYawDeg(m_boy->GetParameter().initialYawDeg);

			// カメラは主人公を追いかけて、主人公はカメラの向きを基準に動く
			m_gameCamera->SetTarget(&m_boy->GetTransform());
			m_boy->SetGameCamera(m_gameCamera.get());
			m_gameCamera->Update();

			// 経路探索のデバッグ表示に、見せるものを渡す(全部作り終わってから渡す)
			debug::NavigationDebugWindow::Target navigationDebugTarget;
			navigationDebugTarget.boy = m_boy.get();
			navigationDebugTarget.enemyList = &m_enemyList;
			navigationDebugTarget.navGrid = m_navGrid.get();
			navigationDebugTarget.stage = m_stage.get();
			navigationDebugTarget.stageLayout = m_stageLayout.get();
			navigationDebugTarget.enemyController = &m_enemyController;
			m_navigationDebugWindow.Initialize(navigationDebugTarget);
			m_loadTimeWindow.Mark("First Update / Camera");
			break;
		}
		default:
			break;
		}

		// 次の段階へ進む
		m_loadStep = static_cast<LoadStep>(static_cast<int>(m_loadStep) + 1);

		// 全部作り終わった
		if (m_loadStep == LoadStep::Done)
		{
			m_loadTimeWindow.End();
			// タイトルのBGMを鳴らす(読み込みが全部終わってから)
			sound::SoundManager::GetInstance()->Play(sound::EnSoundType::BGM, sound::bgm::TITLE);
		}
	}


	bool InGameScene::UpdateVisitorLoading()
	{
		// 1 回目 : 読み込みのスレッドを始める
		if (!m_loadThread.joinable())
		{
			// 一般客(1 人の客とグループ)を、階ごとに JSON の数だけ作って並べる
			// ※ 階ごとに、地図・見に行く美術品・何組出すかが違う。一般客は自分の階の中だけを歩く
			struct FloorVisitorSetting
			{
				const char* spawnFilePath;
				const ai::Pathfinder* pathfinder;
				const ai::NavGrid* navGrid;
				int floorIndex;
			};
			const FloorVisitorSetting floorSettingList[] =
			{
				{ VISITOR_SPAWN_PATH,    m_pathfinder.get(),   m_navGrid.get(),   0 },
			};

			// スレッドに渡す物は、ここ(メインスレッド)で先に用意する
			// ※ 敵の管理(m_enemyController)を、スレッドから触らないようにするため
			struct FloorVisitorJob
			{
				actor::VisitorManager* visitorManager;
				const char* spawnFilePath;
				const ai::Pathfinder* pathfinder;
				const ai::NavGrid* navGrid;
				std::vector<Vector3> targetList;
			};
			std::vector<FloorVisitorJob> jobList;
			m_visitorManagerList.clear();
			for (const FloorVisitorSetting& setting : floorSettingList)
			{
				auto visitorManager = std::make_unique<actor::VisitorManager>();
				// 階で分けて描くのに使う(吹き抜け・階段からは、ほかの階も描く)
				visitorManager->SetLayout(m_stageLayout.get());
				// 主人公のいる階の一般客だけ動かす・描くのに使う
				visitorManager->SetFloorIndex(setting.floorIndex);

				jobList.push_back({
					visitorManager.get(),
					setting.spawnFilePath,
					setting.pathfinder,
					setting.navGrid,
					m_enemyController.MakeFloorTargetList(setting.floorIndex) });
				m_visitorManagerList.push_back(std::move(visitorManager));
			}

			m_isLoadThreadDone = false;
			m_isLoadThreadFailed = false;
			m_loadThreadError.clear();
			m_loadThread = std::thread([this, jobList = std::move(jobList)]()
			{
				// ※ スレッドの外へ例外が漏れると、std::terminate でゲームごと止まるので、ここで全部受け止める
				try
				{
					// モデル・アニメーション・パラメーターを作る(物理の世界への登録はしない)。階ごとに順番に作る
					for (const FloorVisitorJob& job : jobList)
					{
						job.visitorManager->Initialize(job.spawnFilePath, job.pathfinder, job.navGrid, job.targetList);
					}
				}
				catch (const std::exception& e)
				{
					m_loadThreadError = e.what();
					m_isLoadThreadFailed = true;
				}
				catch (...)
				{
					m_loadThreadError = "unknown exception";
					m_isLoadThreadFailed = true;
				}
				// 成功しても失敗しても、必ず立てる(立てないと、メインがずっと待ち続ける)
				m_isLoadThreadDone = true;
			});
			return false;
		}

		// 作っている間は、ロード画面だけ動かす
		if (!m_isLoadThreadDone) return false;

		// 作り終わった : スレッドを片付ける
		m_loadThread.join();

		// 失敗した : エラーを出して、タイトルへ戻る(作りかけの来館者は、シーンと一緒に消える)
		if (m_isLoadThreadFailed)
		{
			const std::string message = "Visitor loading failed: " + m_loadThreadError + "\n";
			OutputDebugStringA(message.c_str());
			MessageBoxA(nullptr, message.c_str(), "Load Error", MB_OK | MB_ICONERROR);
			m_isLoadFailed = true;
			return false;
		}

		// 物理の世界への登録はメインスレッドで行う
		for (auto& visitorManager : m_visitorManagerList)
		{
			visitorManager->InitializePhysics();
		}
		return true;
	}


	void InGameScene::UpdateVisitors()
	{
		for (auto& visitorManager : m_visitorManagerList)
		{
			// ほかの階の人は止める(その場で止まり、戻ってきたら続きから動く)
			if (!IsVisitorFloorActive(*visitorManager)) continue;
			visitorManager->Update();
		}
	}


	void InGameScene::UpdateAlarm()
	{
		// 警備員が非常ベルを鳴らした後(警報・避難の段階)だけ鳴らす
		// ※ 盗まれた時には鳴らさない。写真を渡された警備員がベルを押すから鳴る、という流れにする
		const mission::ProgressPhase phase = m_progress.GetPhase();
		const bool isRung = phase == mission::ProgressPhase::Alarm || phase == mission::ProgressPhase::Evacuate;
		// ※ デバッグウィンドウの「Force On」の時は、段階に関係なく鳴らす(見た目の調整用)
		const bool isAlarm = isRung || m_alarmController.IsForced();
		m_alarmController.SetActive(isAlarm);
		m_alarmController.Update();

		// 鳴っている間は、悪党の警戒度が上がる(主人公に早く・遠くから気づく)
		m_enemyController.SetAlarm(isAlarm);

		// 警備員は悪党を追いかけない(盗んだ絵はしまっていて、証拠が無いので。空の一覧を渡すと元の場所にいる)
		m_guardController.SetChaseTargetList(std::vector<Vector3>());
		// 鳴り始めてから少したつと、増援の警備員が出てくる(止まったら戻って消える)
		m_guardController.SetAlarm(isAlarm);

		// 鳴っている間は、一般客をパニックにする(止まったら元に戻る)
		// ※ 止めている階の人も、戻ってきた時に合うように、全部の階に知らせる
		for (auto& visitorManager : m_visitorManagerList)
		{
			visitorManager->SetPanic(isAlarm);
		}

		// 鳴っていない時だけ、悪党に追いかけられている主人公が警備員の近くに来たら守ってもらえる
		// (警備員 1 人につき protectCount 回まで。鳴っている間は守ってくれない)
		// ※ つかまった後は守らない(ゲームオーバーの演出中なので)
		if (!isAlarm && m_boy != nullptr && !IsCaught() && m_enemyController.FindFoundEnemy() != nullptr)
		{
			if (m_guardController.TryProtect(m_boy->GetTransform().GetWorldPosition()))
			{
				// 追いかけている悪党は、みんなあきらめて盗みの続きに戻る(「！」は次のフレームで消える)
				m_enemyController.GiveUpChase();
			}
		}
	}


	bool InGameScene::IsVisitorFloorActive(const actor::VisitorManager& visitorManager) const
	{
		// 主人公か階の情報が無ければ、分けない(全部動かす)
		if (m_boy == nullptr || m_stageLayout == nullptr || m_stageLayout->GetFloorCount() == 0) return true;

		const Vector3& boyPosition = m_boy->GetTransform().GetWorldPosition();
		// 階段・踊り場・吹き抜けからは、上と下の階が見えるので、全部の階を動かす
		if (m_stageLayout->IsSeeThrough(boyPosition)) return true;

		return visitorManager.GetFloorIndex() == m_stageLayout->FindFloorIndex(boyPosition.y);
	}


	void InGameScene::Update()
	{
		// 読み込みが終わるまでは、作るだけ(ゲームはまだ動かさない)
		if (!IsLoaded())
		{
			UpdateLoading();
			return;
		}

		// ステージの更新と、エディタ(Debug の時だけ)
		// ※ サウンドオプションを開いている間も編集できるように、一番先に呼ぶ
		{
			// 置物の数が多いので、どれくらいかかっているかを計る
			K2_PROFILE_CPU("Stage Update");
			m_stage->Update();
		}
		if (m_stageEditor != nullptr)
		{
			K2_PROFILE_CPU("Stage Editor");
			m_stageEditor->Update();
		}

		// 経路探索のデバッグ表示(Debug の時だけ)
		// 内部でデバッグ時にのみ ImGui を表示する用にしているため
		// InGame 内で Debug と区切らなくてもよい
		m_navigationDebugWindow.Draw();
		// 読み込み時間の表示(Debug / Preview の時だけ)
		m_loadTimeWindow.Draw();
		// 警報の見た目の調整(Debug の時だけ。部屋の赤さ・回る光)
		m_alarmDebugWindow.Draw(m_alarmController);
		// 手に持つカメラの調整(Debug の時だけ。手に埋まらないように位置・向き・大きさを決める)
		m_handCameraDebugWindow.Draw();
		// 警備員の見ている範囲(Debug の時だけ。扇形と、主人公が見えているか)
		m_guardSightDebugWindow.Draw(m_guardController, *m_boy);
		// 選んだ置物の当たり判定(Debug の時だけ。全部描くと重いので、選んだ物だけ)
		if (m_stage) m_collisionDebugWindow.Draw(*m_stage);
		// ゲームループ確認用(Debug の時だけ。撮らずにミッションを進める)
		DrawGameLoopDebug();

		// サウンドオプションの更新(開いているときだけ、中で入力を受け付ける)
		// ※ 更新の前に開いていたかを残す(B で閉じたフレームに、同じ B でポーズまで閉じないようにする)
		const bool wasSoundOptionOpen = m_soundOption.IsOpen();
		m_soundOption.Update();
		// ミッションの UI の更新(入力は使わないので、サウンドオプションを開いていても呼ぶ)
		m_missionLayout.Update();
		// 警備員からミッションを受け取る時の UI の更新(セリフが出てくる動き)
		m_briefingLayout.Update();

		// つかまったら、ゲームオーバーの場面にする(この後は戻らない)
		// ※ 見つかって追いかけられている間は、いつも通り動ける(隠れて見失わせれば、元に戻る)
		if (m_playMode == PlayMode::Playing && IsCaught())
		{
			m_playMode = PlayMode::Caught;
		}

		// 遊んでいる時以外は、ゲームの時間を止めて、その場面の更新だけする
		switch (m_playMode)
		{
		case PlayMode::Judge:
			// 照合ジャッジ(悪党・一般客・主人公・カメラを動かさない)
			// ※ スタートボタンより先に見て、ジャッジの間にサウンドオプションが開かないようにする
			m_judgeController.Update();
			if (!m_judgeController.IsOpen()) m_playMode = PlayMode::Playing;
			return;

		case PlayMode::Caught:
			// ゲームオーバーの演出だけ進める(主人公は動かさない。ポーズも開かない)
			UpdateFound();
			return;

		case PlayMode::Briefing:
			// 警備員と話している(主人公とカメラは動かさない。ポーズも開かない)
			UpdateBriefing();
			return;

		case PlayMode::Pause:
			// ポーズ(サウンドオプションも、ポーズから開く)
			// サウンドオプションを開いている間(と、閉じたフレーム)は、ポーズの入力を受けない
			if (!wasSoundOptionOpen && !m_soundOption.IsOpen())
			{
				UpdatePause();
			}
			m_pauseLayout.Update();
			return;

		default:
			break;
		}

		// スタートボタンで、ポーズを開く
		if (g_pad[0]->IsTrigger(enButtonStart))
		{
			OpenPause();
			return;
		}

		// サウンドオプションを開いている間は、ゲームを止める
		// ※ 止めないと、メニューを開いたまま主人公が動いたり、B(閉じる)で撮影したりしてしまう
		if (m_soundOption.IsOpen())
		{
			return;
		}

		// 用のある警備員の近くで「A 話す」を出す(話しかけたら、このフレームは主人公を動かさない)
		if (UpdateBriefingPrompt())
		{
			return;
		}

		// ファインダーの操作(覗く・十字の上下でピント・RB1/LB1)でズーム・RT で撮影
		// ※ ミッションを受け取るまでは、撮る物が無いので構えられない
		const bool isShot = m_missionManager.IsAnyReceived() ? m_finderController.Update() : false;

		// 主人公の更新(ファインダーを覗いている間は、撮影ステートになる)
		m_boy->SetIsFinderActive(m_photoCapture.IsFinderActive());
		// ステージエディタのパースの画面で、右クリック + WASD でカメラを飛ばしている間は、主人公を動かさない
		// ※ WASD は主人公の移動にも使っているので、止めないと一緒に歩いてしまう
		const bool isEditorCameraFlying = m_stageEditor != nullptr && m_stageEditor->IsCameraFlying();
		if (!isEditorCameraFlying)
		{
			K2_PROFILE_CPU("Boy Update");
			m_boy->Update();
		}

		// ファインダーを覗いている間だけ、1人称にする
		m_gameCamera->SetFirstPeerson(m_photoCapture.IsFinderActive());
		m_gameCamera->SetZoomRatio(m_photoCapture.GetFinderZoomRatio());
		// しゃがむと目が下がる
		m_gameCamera->SetEyeOffset(m_boy->GetEyeOffset());
		m_gameCamera->Update();

		// ファインダー視点のカメラをゲームカメラの位置と向きに合わせる
		Camera& finderCamera = m_photoCapture.GetFinderCamera();
		finderCamera.SetPosition(g_camera3D->GetPosition());
		finderCamera.SetTarget(g_camera3D->GetTarget());
		finderCamera.Update();

		// 敵がいる階が変わっていたら、その階の美術品の一覧を渡し直す(敵の更新より先に呼ぶ)
		m_enemyController.Update();

		for(auto& enemy : m_enemyList)
		{
			K2_PROFILE_CPU("Enemy Update");
			enemy->Update();
		}

		// 一般客の更新(全部の組)
		{
			K2_PROFILE_CPU("Visitor Update");
			UpdateVisitors();
		}

		// ゲーム全体の進行(段階が変わったら、警備員をベルへ走らせる等を頼む)
		UpdateProgress();
		// 警備員の更新(全員)
		m_guardController.Update();

		// 用のある警備員の方を指す矢印(主人公と警備員を動かした後に決める)
		UpdateArrow();

		// ドア(主人公・悪党・警備員のだれかが近くにいれば開く)
		m_doorPersonPositionList.clear();
		m_doorPersonPositionList.push_back(m_boy->GetTransform().GetWorldPosition());
		for (auto& enemy : m_enemyList)
		{
			m_doorPersonPositionList.push_back(enemy->GetTransform().GetWorldPosition());
		}
		m_guardController.AppendPositions(m_doorPersonPositionList);
		m_doorController.SetPersonPositionList(m_doorPersonPositionList);
		m_doorController.Update();

		// 主人公を見つけた悪党がいれば、「！」を出す。見失ったら消す
		CheckFound();
		UpdateFoundMark();


		/** ファインダーのオートフォーカス */

		// オートフォーカスとファインダーの UI
		// ※ ファインダーのカメラと敵の位置が決まった後に呼ぶ(顔の画面の位置を計算するため)
		{
			K2_PROFILE_CPU("Finder LateUpdate");
			m_finderController.LateUpdate();
		}

		// 明かりの色と向き
		m_lightController.Update();
		// 警報(絵を持った悪党がいる間だけ鳴らす)
		UpdateAlarm();

		// オートフォーカスが選んだ被写体(いなければ nullptr)
		const camera::IPhotoSubject* focusSubject = m_finderController.GetFocusSubject();

		// 照合のデバッグ表示(Debug の時だけ。今の写り方と、最後に撮った写真の照合の結果を出す)
		// ※ 悪党とファインダーのカメラを更新した後に呼ぶ(撮った時の判定と同じ値になるように)
		m_photoMatchDebugWindow.Draw(m_enemyController.FindEnemy(focusSubject),m_photoCapture.GetFinderCamera(), m_boy->GetCollisionObject(), m_missionManager);

		// 今のピントが、選んだ被写体に合っているかどうか(被写体がいなければ、合っていない)
		// ※ ここで return すると、被写体がいないときに撮った写真が記録されず、前の結果が残ってしまう
		// ※ 画面でくっきり見えているのに、合っていない扱いにならないように、オートフォーカスの判定をそのまま使う
		const bool isInFocus = m_finderController.IsSubjectInFocus();

		// ファインダーのチェック欄を、今の写り方で入れる(覗いている時だけ)
		UpdateFinderCheck(focusSubject, isInFocus);

		// 撮影できたフレームだけ、この瞬間のピントの判定を記録
		if (isShot)
		{
			m_isLastShotInFocus = isInFocus;
			JudgeMissionShot(focusSubject, isInFocus);
			// 撮った悪党は、シャッター音を聞いて見に来る(照合の画面を閉じた後に歩き出す)
			NotifyShutterSound(focusSubject);
			// 撮った直後に、照合の結果を出す(次のフレームから時間が止まる)
			if (m_judgeController.Open(m_missionManager))
			{
				m_playMode = PlayMode::Judge;
			}
		}
	}
	
	
	void InGameScene::Render(RenderContext& rc)
	{
		// 読み込みが終わるまでは、まだ作っていない物があるので描画しない
		if (!IsLoaded()) return;

		// ファインダーを覗いていない時だけ描画する
		if (!m_photoCapture.IsFinderActive())
		{
			m_boy->Render(rc);
		}

		// ステージの置物
		{
			K2_PROFILE_CPU("Stage Render (register)");
			m_stage->Render(rc);
		}

		// 警報のランプ(天井に付いている。鳴っていない時も見える)
		m_alarmController.Render(rc);

		// ファインダーの UI(構えていない時は、何も描画されない)
		m_finderController.Render(rc);

		// ミッションの UI(ファインダーを覗いている間は、写真の邪魔になるので出さない)
		if (!m_photoCapture.IsFinderActive())
		{
			m_missionLayout.Render(rc);
		}

		// 「A 話す」とセリフの枠(出していない時は、メニューの中で何も描画されない)
		m_briefingLayout.Render(rc);

		// サウンドオプションは毎フレーム描画を呼ぶ(閉じているときは、メニューの中で何も描画されない)
		// ※ IsTrigger の中で呼ぶと、ボタンを押した1フレームしか描画されない
		// ※ ファインダーの UI より後に描画して、手前に出す
		// ポーズ画面(開いている時だけ。サウンドオプションはこの上に出す)
		if (m_playMode == PlayMode::Pause)
		{
			m_pauseLayout.Render(rc);
		}
		m_soundOption.Render(rc);

		// 悪党に見つかった時(「！」と、暗くする板・文字)
		if (m_foundEnemy != nullptr)
		{
			m_foundLayout.Render(rc);
		}

		// 照合ジャッジ(開いている時だけ。一番手前に出す)
		m_judgeController.Render(rc);

		// 敵の描画
		for (auto& enemy : m_enemyList)
		{
			// 捕まった悪党は、もう館の中にいない
			if (enemy->IsArrested()) continue;
			enemy->Render(rc);
		}

		// 警備員の描画(全員)
		m_guardController.Render(rc);

		// 用のある警備員の方を指す矢印(話している間・ジャッジなどの間は出さない)
		if (m_playMode == PlayMode::Playing)
		{
			m_guideArrowController.Render(rc);
		}

		// ドアの描画
		m_doorController.Render(rc);

		// 一般客の描画(主人公と同じ階で、カメラに映っている人だけ)
		{
			K2_PROFILE_CPU("Visitor Render (register)");
			const Vector3& viewerPosition = m_boy->GetTransform().GetWorldPosition();
			int drawCount = 0;
			for (auto& visitorManager : m_visitorManagerList)
			{
				// 止めている階の人は描かない
				if (!IsVisitorFloorActive(*visitorManager)) continue;
				drawCount += visitorManager->Render(rc, viewerPosition);
			}
			// Profiler に、全部の階で描いた人数を出す
			K2_PROFILE_COUNTER("Visitors drawn", drawCount);
		}
	}
	
	
	bool InGameScene::RequestScene(uint32_t& id, float& waitTime)
	{
		// 読み込みに失敗した時は、タイトルへ戻る
		if (m_isLoadFailed)
		{
			id = TitleScene::ID();
			waitTime = 1.0f;
			return true;
		}
		// 読み込みが終わるまでは移らない
		if (!IsLoaded())
		{
			return false;
		}
		// サウンドオプションを開いている間は、Aボタンをメニューが使うので遷移しない
		if (m_soundOption.IsOpen())
		{
			return false;
		}
		// 照合ジャッジを開いている間は移らない(最後の 1 枚で全部達成しても、照合〇 を見せてから移る)
		if (m_playMode == PlayMode::Judge)
		{
			return false;
		}
		// ポーズの「タイトルへ」：リザルトを通らずにタイトルへ
		if (m_isTitleRequested)
		{
			id = TitleScene::ID();
			waitTime = 1.0f;
			return true;
		}
		// ポーズを開いている間は、ほかの理由では移らない
		if (m_playMode == PlayMode::Pause)
		{
			return false;
		}
		// つかまった時：演出が終わるまで待って、ゲームオーバーとしてリザルトへ
		// ※ 追いかけられているだけの時は、まだ逃げられるので移らない
		if (m_playMode == PlayMode::Caught)
		{
			if (m_foundMenu != nullptr && !m_foundMenu->IsFinished()) return false;

			m_missionManager.Finish();
			GameResult::GetInstance()->SetResult(m_missionManager, FinishReason::GameOver);
			id = app::ResultScene::ID();
			waitTime = 1.0f;
			return true;
		}


		// 結果：パトカーが着いたら勝ち、悪党が2人とも外に出たら負け(どちらも進行が決める)
		const bool isFinished = m_progress.GetPhase() == mission::ProgressPhase::Finish;
		if (isFinished || m_isFinishRequested)
		{
			// どう終わったか(デバッグの「Finish -> Result」で終わらせた時は Other)
			FinishReason reason = FinishReason::Other;
			if (isFinished)
			{
				reason = (m_progress.GetResult() == mission::ProgressResult::Win) ? FinishReason::Clear : FinishReason::Escaped;
			}

			// 達成していないミッションを失敗にして、結果をリザルトに渡す(インゲームはこの後に消える)
			m_missionManager.Finish();
			GameResult::GetInstance()->SetResult(m_missionManager, reason);

			id = app::ResultScene::ID();
			waitTime = 1.0f;
			return true;
		}
		return false;
	}


	void InGameScene::JudgeMissionShot(const camera::IPhotoSubject* focusSubject, const bool isInFocus)
	{
		mission::ShotInfo shot = MakeShotInfo(focusSubject, isInFocus);

		// 撮った写真をアルバムにも残す(写真用のRTは次に撮ると上書きされ、インゲームと一緒に消えるため)
		// ※ 撮影は、このフレームの描画(RenderOffscreen)で行われるので、それより前に描き先を渡す
		RenderTarget* saveTarget = GameResult::GetInstance()->GetAlbum().Reserve(shot.photoIndex);
		m_photoCapture.SetSaveTarget(saveTarget);

		// 枚数が増えた時だけ、UI の文と色を変える
		if (m_missionManager.OnShot(shot))
		{
			UpdateMissionMenu();
		}
	}


	void InGameScene::UpdateFinderCheck(const camera::IPhotoSubject* focusSubject, const bool isInFocus)
	{
		// 覗いていない時は、測らない(重いレイを毎フレーム飛ばさない)
		if (m_boy == nullptr || !m_boy->IsFinderActive()) return;

		const mission::ShotInfo shot = MakeShotInfo(focusSubject, isInFocus);
		const mission::MatchResult result = m_missionManager.PreviewShot(shot);
		auto isOk = [&result](const mission::MatchItem item)
			{
				return result.isSuccess[static_cast<size_t>(item)];
			};

		// 顔が見える = こちらを向いている・隠れていない・枠の中
		const bool isFaceVisible = isOk(mission::MatchItem::FaceAngle)
			&& isOk(mission::MatchItem::FaceBlocked)
			&& isOk(mission::MatchItem::FaceInFrame);
		// 盗んでいる = 狙いの悪党が盗んでいる
		const bool isStealing = isOk(mission::MatchItem::Target) && isOk(mission::MatchItem::Stealing);
		m_finderController.SetMatchCheck(isFaceVisible, isStealing, isOk(mission::MatchItem::Focus));
	}


	mission::ShotInfo InGameScene::MakeShotInfo(const camera::IPhotoSubject* focusSubject, const bool isInFocus)
	{
		mission::ShotInfo shot;
		shot.isInFocus = isInFocus;

		// 被写体が敵なら、盗んでいるかと、何回目の盗みかを入れる
		// ※ 被写体は const なので、敵の一覧から同じ敵を探して、ステートマシンを見る
		actor::EnemyBase* enemy = m_enemyController.FindEnemy(focusSubject);
		if (enemy == nullptr) return shot;

		shot.subject = enemy;

		// 悪党の写り方を測る(撮影者の体はレイで無視)
		shot.measure = mission::MeasureShot(*enemy, m_photoCapture.GetFinderCamera(), m_boy->GetCollisionObject());

		const actor::EnemyStateMachine* stateMachine = enemy->GetEnemyStateMachine();
		if (stateMachine)
		{
			shot.isStealing = stateMachine->IsStealing();
			shot.stealCount = stateMachine->GetStealCount();
		}
		return shot;
	}


	void InGameScene::NotifyShutterSound(const camera::IPhotoSubject* focusSubject)
	{
		// 撮った被写体が悪党の時だけ
		actor::EnemyBase* photographedEnemy = m_enemyController.FindEnemy(focusSubject);
		if (photographedEnemy == nullptr) return;

		// 顔か背中(頭)が写っていて、間に物が無い時だけ(撮った写真と同じ測り方で調べる)
		const mission::ShotMeasure measure = mission::MeasureShot(*photographedEnemy, m_photoCapture.GetFinderCamera(), m_boy->GetCollisionObject());
		if (!measure.isMeasured || !measure.isFaceInFront || measure.isFaceBlocked) return;

		// 音は、近くの悪党みんなに聞こえる(遠い悪党には聞こえない。距離は悪党ごとの hearDistance)
		// 撮った時に主人公がいた所へ見に行く。主人公をマークするのは、撮られた悪党だけ
		m_enemyController.NotifyShutterSound(m_boy->GetTransform().GetWorldPosition(), photographedEnemy);
	}


	void InGameScene::DrawGameLoopDebug()
	{
#ifdef APP_ENABLE_PARAMETER_HOTRELOAD
		ImGui::Begin("Game Loop");

		bool isChanged = false;
		// 段階の名前(MissionPhase の順番)
		constexpr const char* PHASE_NAME_LIST[] = { "NotReceived", "Shooting", "Reporting", "Reported" };
		// ゲーム全体の進行の名前(ProgressPhase の順番)
		constexpr const char* PROGRESS_NAME_LIST[] = { "Steal", "Develop", "BellRun", "Alarm", "Evacuate", "Finish" };

		// 足止めの段階の名前(GuardController::BlockStep の順番)
		constexpr const char* BLOCK_NAME_LIST[] = { "None", "Wait", "Hold", "Struggle", "Stunned" };

		// 今の進行と、パトカーがどれくらい近づいたか
		ImGui::Text("Progress : %s  Police %.0f%%", PROGRESS_NAME_LIST[static_cast<int>(m_progress.GetPhase())],
			m_progress.GetPoliceRate() * 100.0f);
		// 外に出た悪党の数と、警備員の足止めの段階
		ImGui::Text("Exited : %d / %d  Block : %s", m_enemyController.GetExitedCount(), m_progress.GetThiefCount(),
			BLOCK_NAME_LIST[static_cast<int>(m_guardController.GetBlockStep())]);
		ImGui::Separator();

		const std::vector<mission::MissionData>& missionList = m_missionManager.GetMissionList();
		for (int i = 0; i < static_cast<int>(missionList.size()); ++i)
		{
			const mission::MissionData& mission = missionList[i];

			// ボタンの名前が同じだと ImGui が区別できないので、番号を ID にする
			ImGui::PushID(i);
			ImGui::Text("Mission %d : %d / %d  %s", i, mission.currentCount, mission.requiredCount,
				PHASE_NAME_LIST[static_cast<int>(mission.phase)]);
			ImGui::SameLine();
			if (ImGui::Button("+1"))
			{
				isChanged |= m_missionManager.DebugAddCount(i);
			}
			// 警備員と話さずに、ミッションを受け取る・証拠写真を渡す(すぐ遊びたい時の近道)
			if (m_playMode == PlayMode::Playing && IsTalkNeeded(mission))
			{
				ImGui::SameLine();
				if (ImGui::Button(mission.phase == mission::MissionPhase::NotReceived ? "Receive" : "Report"))
				{
					m_talkMissionIndex = i;
					FinishTalk();
				}
			}
			// 受け持つ警備員が、右手を差し出す(アニメーションの確認用)
			ImGui::SameLine();
			if (ImGui::Button("Guard Offer"))
			{
				if (actor::Guard* guard = m_guardController.GetMissionGuard(i)) guard->PlayOffer();
			}
			ImGui::PopID();
		}

		// 全部達成にして、証拠写真も渡したことにする(警備員が非常ベルへ走る。パトカーが着いたらリザルトへ)
		if (ImGui::Button("Achieve all -> Report"))
		{
			m_missionManager.DebugAchieveAll();
			isChanged = true;
		}
		// 今のまま終わらせる(達成していないミッションは失敗。失敗のリザルトを確かめる用)
		if (ImGui::Button("Finish -> Result"))
		{
			m_isFinishRequested = true;
		}

		ImGui::End();

		// 枚数が変わったら、ミッションの UI の文と色を変える(撮って数えた時と同じ)
		if (isChanged)
		{
			UpdateMissionMenu();
		}
#endif
	}


	void InGameScene::UpdateMissionMenu()
	{
		if (m_missionMenu == nullptr) return;

		std::vector<ui::MissionRowData> rowList;
		const std::vector<mission::MissionData>& missionList = m_missionManager.GetMissionList();
		for (int i = 0; i < static_cast<int>(missionList.size()); ++i)
		{
			const mission::MissionData& mission = missionList[i];
			// まだ受け取っていないミッションは出さない
			if (mission.phase == mission::MissionPhase::NotReceived) continue;

			ui::MissionRowData row;
			const std::wstring enemyName = mission::GetEnemyName(mission.target);
			switch (mission.phase)
			{
			case mission::MissionPhase::Reporting: row.text = enemyName + L"の証拠写真を警備員に渡せ"; break;
			case mission::MissionPhase::Reported:  row.text = enemyName + L"の証拠写真を渡した"; break;
			default:
				// 撮っている間は、文の後ろに今の枚数を付ける(例: (1/3))
				row.text = mission.GetDisplayText()
					+ L" (" + std::to_wstring(mission.currentCount) + L"/" + std::to_wstring(mission.requiredCount) + L")";
				break;
			}

			switch (mission.state)
			{
			case mission::MissionState::Achievement: row.tone = ui::MissionRowTone::Achievement; break;
			case mission::MissionState::Failed:      row.tone = ui::MissionRowTone::Failed;      break;
			default:                                 row.tone = ui::MissionRowTone::Progress;    break;
			}
			rowList.push_back(row);
		}
		m_missionMenu->SetMissionRows(rowList);
	}


	void InGameScene::CheckFound()
	{
		if (m_foundEnemy != nullptr) return;

		// 最初に見つけた悪党だけを見る(ほかの悪党が後で見つけても、演出は 1 回)
		m_foundEnemy = m_enemyController.FindFoundEnemy();
		if (m_foundEnemy != nullptr && m_foundMenu) m_foundMenu->ShowMark();
	}


	void InGameScene::UpdateFound()
	{
		// つかまった後: 悪党と一般客は動かし続ける
		// ※ 主人公は動かさない(入力でにげられないように)。時間も減らさない
		// ※ カメラも動かさない(更新を呼ぶと、スティックで視点が回ってしまう)。つかまった瞬間の視点のまま止める
		for (auto& enemy : m_enemyList)
		{
			enemy->Update();
		}
		UpdateVisitors();
		m_guardController.Update();
		m_lightController.Update();
		UpdateAlarm();

		if (m_foundMenu)
		{
			ApplyFoundMarkPosition();

			// 画面をうっすら暗くして「見つかってしまった...」を出す
			if (!m_foundMenu->IsGameOverStarted())
			{
				m_foundMenu->StartGameOver();
			}
		}
		m_foundLayout.Update();
	}


	void InGameScene::UpdateFoundMark()
	{
		// 追いかけられている間だけ
		if (m_foundEnemy == nullptr) return;

		// 見失われたら「！」を消して、元に戻る(また見つかったら、もう一度「！」が出る)
		if (!m_foundEnemy->IsFound())
		{
			if (m_foundMenu) m_foundMenu->HideMark();
			m_foundEnemy = nullptr;
			return;
		}

		if (m_foundMenu) ApplyFoundMarkPosition();
		m_foundLayout.Update();
	}


	void InGameScene::ApplyFoundMarkPosition()
	{
		// 「！」を悪党の頭の上に出す(頭のボーンが無ければ、ピントの位置を使う)
		Vector3 headPosition;
		Vector3 headForward;
		if (!m_foundEnemy->GetHead(headPosition, headForward))
		{
			headPosition = m_foundEnemy->GetFocusPosition();
		}
		headPosition.y += FOUND_MARK_HEIGHT;
		Vector2 screenPosition;
		const bool isVisible = util::CalcScreenPosition(*g_camera3D, headPosition, screenPosition);
		m_foundMenu->SetMarkPosition(screenPosition, isVisible);
	}


	void InGameScene::UpdateArrow()
	{
		m_arrowTargetList.clear();

		// 覗いている間は、写真の邪魔になるので出さない
		if (!m_photoCapture.IsFinderActive())
		{
			const Vector3& boyPosition = m_boy->GetTransform().GetWorldPosition();
			const std::vector<mission::MissionData>& missionList = m_missionManager.GetMissionList();
			for (int i = 0; i < static_cast<int>(missionList.size()); ++i)
			{
				if (!IsTalkNeeded(missionList[i])) continue;

				// 警備員がいない・もう話せる近さにいる(「A 話す」が出ている)時は指さない
				actor::Guard* guard = m_guardController.GetMissionGuard(i);
				if (guard == nullptr || IsNearGuard(guard)) continue;

				// ほかの階の警備員は指さない
				const Vector3& guardPosition = guard->GetTransform().GetWorldPosition();
				if (std::fabs(guardPosition.y - boyPosition.y) > BRIEFING_HEIGHT_RANGE) continue;

				m_arrowTargetList.push_back(guardPosition);
			}
		}

		m_guideArrowController.Update(m_boy->GetTransform().GetWorldPosition(), m_arrowTargetList);
	}


	void InGameScene::SetupProgress()
	{
		using mission::ProgressPhase;

		// 盗み → 現像待ち：悪党が2人とも盗み終わった
		m_progress.AddTransition(ProgressPhase::Steal, ProgressPhase::Develop,
			[this]() { return m_enemyController.GetStolenCount() >= m_progress.GetThiefCount(); });
		// 盗み・現像待ち → ベルへ走る：証拠写真を全部渡した(盗み終わる前に渡せた時も進む)
		m_progress.AddTransition(ProgressPhase::Steal, ProgressPhase::BellRun,
			[this]() { return m_missionManager.IsAllReported(); });
		m_progress.AddTransition(ProgressPhase::Develop, ProgressPhase::BellRun,
			[this]() { return m_missionManager.IsAllReported(); });
		// ベルへ走る → 警報：警備員が非常ベルに着いた
		m_progress.AddTransition(ProgressPhase::BellRun, ProgressPhase::Alarm,
			[this]() { return m_guardController.IsBellReached(); });

		// 負け：悪党が2人とも出口(ドア)から外に出た
		m_progress.SetLoseCondition([this]() { return m_enemyController.GetExitedCount() >= m_progress.GetThiefCount(); });
	}


	void InGameScene::UpdateProgress()
	{
		// 外に出た悪党は、もうピントを合わせる相手にしない(外に出た後に撮れないように)
		for (auto& enemy : m_enemyList)
		{
			if (enemy->IsArrested()) m_finderController.UnregisterSubject(enemy.get());
		}

		m_progress.Update(g_gameTime->GetFrameDeltaTime());

		// 段階に入った時に、1 回だけ始めること
		if (!m_progress.IsPhaseStarted()) return;
		switch (m_progress.GetPhase())
		{
		case mission::ProgressPhase::Develop:
			// 悪党は盗み終わったら、それぞれ客のふりで出口へ向かっている(EnemyDestinationMode の Leave)
			break;
		case mission::ProgressPhase::BellRun:
			// 証拠写真を受け取った警備員を、非常ベルへ走らせる(彫像のまわりを歩くのをやめる)
			m_guardController.StartRunToBell();
			break;
		case mission::ProgressPhase::Alarm:
			// 警報は UpdateAlarm が段階を見て鳴らす
			// TODO : ⑪ パトカーのバー(m_progress.GetPoliceRate)を出す
			break;
		case mission::ProgressPhase::Evacuate:
			// 警備員は出口の前で、悪党を足止めする(1 人は止められるが、もう 1 人が加担すると振りほどかれる)
			// TODO : ⑬ 一般客を出口へ避難させる
			m_guardController.StartBlock();
			break;
		default:
			break;
		}
	}


	bool InGameScene::IsTalkNeeded(const mission::MissionData& mission)
	{
		return mission.phase == mission::MissionPhase::NotReceived
			|| mission.phase == mission::MissionPhase::Reporting;
	}


	bool InGameScene::IsNearGuard(actor::Guard* guard)
	{
		if (guard == nullptr || m_boy == nullptr) return false;

		const Vector3 toGuard = guard->GetTransform().GetWorldPosition() - m_boy->GetTransform().GetWorldPosition();
		// ほかの階の警備員には、真上・真下でも話しかけられない
		if (std::fabs(toGuard.y) > BRIEFING_HEIGHT_RANGE) return false;

		const float talkDistance = guard->GetParameter().talkDistance;
		const float distanceSq = toGuard.x * toGuard.x + toGuard.z * toGuard.z;
		return distanceSq <= talkDistance * talkDistance;
	}


	int InGameScene::FindTalkMission()
	{
		const std::vector<mission::MissionData>& missionList = m_missionManager.GetMissionList();
		for (int i = 0; i < static_cast<int>(missionList.size()); ++i)
		{
			if (!IsTalkNeeded(missionList[i])) continue;
			if (IsNearGuard(m_guardController.GetMissionGuard(i))) return i;
		}
		return NO_MISSION;
	}


	const std::vector<std::wstring>& InGameScene::GetTalkLineList() const
	{
		// ※ m_talkMissionIndex は、話している間だけ正しい番号が入っている
		const mission::MissionData& mission = m_missionManager.GetMissionList()[m_talkMissionIndex];
		return mission.phase == mission::MissionPhase::Reporting ? mission.reportLineList : mission.briefingLineList;
	}


	bool InGameScene::UpdateBriefingPrompt()
	{
		// 覗いている間と、追いかけられている間は話せない(話している間は主人公が止まって、逃げられないため)
		const bool canTalk = !m_photoCapture.IsFinderActive() && m_foundEnemy == nullptr;
		const int missionIndex = canTalk ? FindTalkMission() : NO_MISSION;
		if (m_briefingMenu) m_briefingMenu->SetPromptVisible(missionIndex != NO_MISSION);
		if (missionIndex == NO_MISSION || !g_pad[0]->IsTrigger(enButtonA)) return false;

		// 話しかけた: 警備員が主人公の方を向いて、右手を差し出す(ミッションを渡す・証拠写真を受け取る)
		m_talkMissionIndex = missionIndex;
		actor::Guard* guard = m_guardController.GetMissionGuard(missionIndex);
		const Vector3 toBoy = m_boy->GetTransform().GetWorldPosition() - guard->GetTransform().GetWorldPosition();
		// ※ 差し出し終わって待機に戻っても、話し終わるまで主人公の方を向き続ける
		guard->SetFaceDirection(toBoy);
		guard->PlayOffer();
		sound::SoundManager::GetInstance()->Play(sound::EnSoundType::SE, sound::se::DECIDE);
		// 歩いていても走っていても、その場で止める(話し終わるまで、入力を受けない)
		m_boy->SetIsInputLocked(true);

		// セリフが無ければ、すぐ話し終わる
		const std::vector<std::wstring>& lineList = GetTalkLineList();
		if (lineList.empty())
		{
			FinishTalk();
			return true;
		}

		// 1 つ目のセリフから出す
		m_briefingLineIndex = 0;
		if (m_briefingMenu)
		{
			m_briefingMenu->OpenTalk();
			m_briefingMenu->SetLine(lineList[m_briefingLineIndex]);
		}
		m_playMode = PlayMode::Briefing;
		return true;
	}


	void InGameScene::UpdateBriefing()
	{
		// 話している間も、悪党・一般客・警備員は動かし続ける
		// ※ 主人公は入力を止めて更新する(歩き・走りから待機に切り替わる。止めたまま更新しないと、歩く途中の形で固まる)
		// ※ カメラは動かさない(スティックで視点が回らないように)
		// ※ のこり時間は減らさない(話を聞いている間は、時間を止める)
		m_boy->Update();
		m_enemyController.Update();
		for (auto& enemy : m_enemyList)
		{
			enemy->Update();
		}
		UpdateVisitors();
		// 話している間も、ゲーム全体の進行は進める(パトカーも近づいてくる)
		UpdateProgress();
		m_guardController.Update();
		m_lightController.Update();
		UpdateAlarm();

		// A で次のセリフへ。全部読んだら話し終わる
		if (!g_pad[0]->IsTrigger(enButtonA)) return;
		sound::SoundManager::GetInstance()->Play(sound::EnSoundType::SE, sound::se::DECIDE);

		const std::vector<std::wstring>& lineList = GetTalkLineList();
		++m_briefingLineIndex;
		if (m_briefingLineIndex < static_cast<int>(lineList.size()))
		{
			if (m_briefingMenu) m_briefingMenu->SetLine(lineList[m_briefingLineIndex]);
			return;
		}
		FinishTalk();
	}


	void InGameScene::FinishTalk()
	{
		const int missionIndex = m_talkMissionIndex;
		m_talkMissionIndex = NO_MISSION;
		m_playMode = PlayMode::Playing;
		// 主人公の入力を戻す
		if (m_boy) m_boy->SetIsInputLocked(false);
		// 警備員は、今の向きのまま止まる(主人公を追って向き続けない)
		if (actor::Guard* guard = m_guardController.GetMissionGuard(missionIndex)) guard->ClearFaceDirection();

		// セリフの枠と「A 話す」を消す
		if (m_briefingMenu)
		{
			m_briefingMenu->CloseTalk();
			m_briefingMenu->SetPromptVisible(false);
		}

		const mission::MissionData& mission = m_missionManager.GetMissionList()[missionIndex];
		if (mission.phase == mission::MissionPhase::NotReceived)
		{
			// ミッションを受け取った: ミッションの欄を出す
			m_missionManager.SetPhase(missionIndex, mission::MissionPhase::Shooting);
			if (m_missionMenu) m_missionMenu->SetMissionVisible(true);

			// 2 つとも受け取ったら、悪党がみんな盗み始める
			// ※ 片方だけで始めると、もう 1 人が盗まず、「2 人とも盗み終わる」「2 人とも外に出る」が起きないため
			if (m_missionManager.IsAllReceived())
			{
				for (const mission::MissionData& receivedMission : m_missionManager.GetMissionList())
				{
					m_enemyController.SetStealAllowed(receivedMission.target, true);
				}
			}
		}
		else
		{
			// 証拠写真を渡した: 全部渡したら、警備員が非常ベルへ走る(UpdateProgress)
			// ※ 警備員は悪党を捕まえに行かない。悪党は今まで通り動く
			m_missionManager.SetPhase(missionIndex, mission::MissionPhase::Reported);
		}
		UpdateMissionMenu();
	}


	bool InGameScene::IsCaught()
	{
		return m_foundEnemy != nullptr && m_foundEnemy->IsCaught();
	}


	void InGameScene::OpenPause()
	{
		m_playMode = PlayMode::Pause;
		// 開くたびに「つづける」から選ぶ(すぐに戻れるように)
		m_pauseSelectIndex = static_cast<int>(ui::PauseMenu::SelectType::Resume);
		if (m_pauseMenu) m_pauseMenu->SetSelect(ui::PauseMenu::SelectType::Resume);
	}


	void InGameScene::UpdatePause()
	{
		using SelectType = ui::PauseMenu::SelectType;
		constexpr int itemCount = static_cast<int>(SelectType::Max);

		// B か START で閉じる(ゲームに戻る)
		if (g_pad[0]->IsTrigger(enButtonB) || g_pad[0]->IsTrigger(enButtonStart))
		{
			// ゲームに戻る音(戻る用の音が届くまでは、決定の音で代わりにする)
			sound::SoundManager::GetInstance()->Play(sound::EnSoundType::SE, sound::se::DECIDE);
			m_playMode = PlayMode::Playing;
			return;
		}

		// 上と下の入力で選ぶ項目を変える(端まで行ったら反対側に戻る)
		const int prevIndex = m_pauseSelectIndex;
		if (g_pad[0]->IsTrigger(enButtonDown)) m_pauseSelectIndex = (m_pauseSelectIndex + 1) % itemCount;
		if (g_pad[0]->IsTrigger(enButtonUp))   m_pauseSelectIndex = (m_pauseSelectIndex + itemCount - 1) % itemCount;

		// 変わった時だけ、View に選んでいる項目を伝える
		const SelectType selectType = static_cast<SelectType>(m_pauseSelectIndex);
		if (m_pauseSelectIndex != prevIndex && m_pauseMenu)
		{
			m_pauseMenu->SetSelect(selectType);
		}

		// A で決める
		if (!g_pad[0]->IsTrigger(enButtonA)) return;
		// 決めた音(「つづける」を選んだ時は、ゲームに戻る音にもなる)
		sound::SoundManager::GetInstance()->Play(sound::EnSoundType::SE, sound::se::DECIDE);
		// 決めたボタンを押した形にする(見た目は View が変える)
		if (m_pauseMenu) m_pauseMenu->PressSelect();
		switch (selectType)
		{
		case SelectType::Resume: m_playMode = PlayMode::Playing; break;
		case SelectType::Sound:  m_soundOption.Open();      break;
		case SelectType::Title:  m_isTitleRequested = true; break;
		default: break;
		}
	}
}
