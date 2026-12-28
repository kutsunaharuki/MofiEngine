/**
 * @file InGameScene.h
 * @brief インゲームシーン
 */
#pragma once
#include "Source/Core/TransformNode.h"
#include "IScene.h"
#include "Source/UI/UILayout.h"
#include "Source/UI/SoundOptionMenu/SoundOptionMenu.h"
#include "Source/Camera/FinderController.h"
#include "Source/Actor/Character/Enemy/EnemyController.h"
#include "Source/Actor/Character/Guard/GuardController.h"
#include "Source/Mission/MissionManager.h"
#include "Source/DebugTool/NavigationDebugWindow.h"
#include "Source/DebugTool/LoadTimeWindow.h"
#include "Source/DebugTool/PhotoMatchDebugWindow.h"
#include "Source/DebugTool/AlarmDebugWindow.h"
#include "Source/DebugTool/HandCameraDebugWindow.h"
#include "Source/DebugTool/GuardSightDebugWindow.h"
#include "Source/DebugTool/CollisionDebugWindow.h"
#include "Source/Stage/LightController.h"
#include "Source/Stage/AlarmController.h"
#include "Source/Stage/GuideArrowController.h"
#include "Source/Stage/DoorController.h"
#include "Source/UI/JudgeMenu/JudgeMenu.h"
#include <atomic>
#include <memory>
#include <string>
#include <thread>
#include <vector>


namespace app
{
	namespace ai
	{
		/** 経路探索の地図 */
		class NavGrid;
		/** 経路探索の道順 */
		class Pathfinder;
	}

	namespace ui
	{
		/** UI の大元 */
		class UILayout;
		/** ミッションの表示 */
		class MissionMenu;
	}

	namespace camera
	{
		/** プレイヤーに追従するカメラ */
		class GameCamera;
		/** ファインダー入力 */
		class FinderController;
		/** 写真の被写体 */
		class IPhotoSubject;
	}

	namespace core
	{
		/** 親子付けのトランスフォームノード */
		class TransformNode;
	}

	namespace actor
	{
		/** プレイヤー(少年) */
		class Boy;
		/** 敵の基盤 */
		class EnemyBase;
		/** 一般客の管理場所 */
		class VisitorManager;
	}

	namespace stage
	{
		/** ステージ */
		class Stage;
		/** ステージエディタ(ポリゴン数とリスト化) */
		class StageEditor;
		/** ステージレイアウト */
		class StageLayout;
	}

	namespace mission
	{
		/** ミッション管理 */
		class MissionManager;
	}

	namespace ui
	{
		/** 制限時間の表示 */
		class TimerMenu;
		/** ポーズ画面の表示 */
		class PauseMenu;
		/** 悪党に見つかった時の表示 */
		class FoundMenu;
		/** 警備員からミッションを受け取る時の表示 */
		class BriefingMenu;
	}


	/**
	 * @brief インゲームシーン
	 */
	class InGameScene : public IScene
	{
		appScene(InGameScene);


	public:
		InGameScene();
		~InGameScene() override;

		bool Start() override;
		void Update() override;
		void Render(RenderContext& rc) override;
		/**
		 * @brief ゲームに要る物を全部作り終わったか
		 * @return 作り終わったら true(SceneManager はそれまでロード画面を出す)
		 */
		bool IsLoaded() const override { return m_loadStep == LoadStep::Done; }
		/**
		 * @brief 読み込みに失敗したか(読み込みのスレッドで例外が出た時)
		 * @return 失敗したら true(RequestScene がタイトルを返す)
		 */
		bool IsLoadFailed() const override { return m_isLoadFailed; }

		/**
		 * @brief シーンの移行を要求する
		 * @param id シーンID
		 * @param waitTime シーン遷移するまでの時間
		 * @return true:移行する, false:移行しない
		 */
		bool RequestScene(uint32_t& id, float& waitTime) override;


	private:
		/**
		 * @brief 撮影した写真を、ミッションに数えてもらう
		 * @param focusSubject オートフォーカスが選んだ被写体(いなければ nullptr)
		 * @param isInFocus ピントが合っているか
		 */
		void JudgeMissionShot(const camera::IPhotoSubject* focusSubject, const bool isInFocus);
		/**
		 * @brief 今の写り方の情報を作る(撮った時と、ファインダーのチェック欄で同じ物を使う)
		 * @param focusSubject オートフォーカスが選んだ被写体(いなければ nullptr)
		 * @param isInFocus ピントが合っているか
		 * @return 写り方の情報(アルバムの番号はまだ入れない)
		 */
		mission::ShotInfo MakeShotInfo(const camera::IPhotoSubject* focusSubject, const bool isInFocus);
		/**
		 * @brief ファインダーのチェック欄(顔が見える・盗んでいる・ピント)を、今の写り方で入れる
		 * @param focusSubject オートフォーカスが選んだ被写体(いなければ nullptr)
		 * @param isInFocus ピントが合っているか
		 */
		void UpdateFinderCheck(const camera::IPhotoSubject* focusSubject, const bool isInFocus);
		/**
		 * @brief ゲームループ確認用のデバッグ窓(Debug の時だけ)
		 * @details 撮らずにミッションを進めて、インゲーム → リザルト → タイトル を流して確かめる
		 */
		void DrawGameLoopDebug();
		/**
		 * @brief 近くの悪党に、シャッター音を聞かせる(音がした所へ見に来る)
		 * @param focusSubject 撮った時のピントの被写体
		 * @details 悪党の顔か背中(頭)が写っていて、間に物が無い時だけ音が出る。
		 *          音がとどく距離の中の悪党みんなが見に来て、撮られた悪党だけが主人公をマークする
		 */
		void NotifyShutterSound(const camera::IPhotoSubject* focusSubject);
		/**
		 * @brief 追いかけられている間の「！」を動かす(見失われたら消して、元に戻る)
		 */
		void UpdateFoundMark();
		/**
		 * @brief 「！」を、見つけた悪党の頭の上に置く
		 */
		void ApplyFoundMarkPosition();
		/**
		 * @brief 見つけた悪党につかまったか
		 * @return つかまったら true(ゲームオーバーになる)
		 */
		bool IsCaught();
		/**
		 * @brief ミッション(Model)から行の値を作って、ミッションの UI(View)に渡す
		 * @details MVP の Presenter の役目。枚数や状態が変わった時に呼ぶ
		 */
		void UpdateMissionMenu();
		/**
		 * @brief のこり時間を減らして、UI に渡す(0 になったら、次の RequestScene でリザルトへ)
		 * @details MVP の Presenter の役目。ゲームの時間が動いている時だけ呼ぶ(ジャッジ・ポーズ・サウンドオプション・警備員と話している間は止まる)
		 */
		void UpdateTimeLimit();
		/**
		 * @brief ポーズ画面を開く(時間が止まる)
		 */
		void OpenPause();
		/**
		 * @brief ポーズ画面の入力を受ける(上下で選ぶ・A で決める・B / START で閉じる)
		 * @details MVP の Presenter の役目
		 */
		void UpdatePause();
		/**
		 * @brief 読み込みを 1 段階だけ進める(1 フレームに 1 つずつ作る)
		 */
		void UpdateLoading();
		/**
		 * @brief 一般客の読み込みを進める(読み込みのスレッドで作り、その間もロード画面を動かす)
		 * @return 作り終わったら true(false の間は、次の段階へ進まない)
		 * @details 1 回目でスレッドを始める。スレッドが終わったら、メインスレッドで物理の世界に登録する
		 */
		bool UpdateVisitorLoading();
		/**
		 * @brief 一般客の更新(主人公がいる階の分だけ)
		 */
		void UpdateVisitors();
		/**
		 * @brief 警報の更新(絵が盗まれたら、しばらく鳴らす。鳴っている間は悪党の警戒度が上がり、一般客はパニックになる)
		 * @details 明かりの更新(m_lightController.Update)の後に呼ぶ。
		 *          鳴っていない時は、悪党に追いかけられている主人公を、近くの警備員が守る(1 人 1 回まで)
		 */
		void UpdateAlarm();
		/**
		 * @brief その階の一般客を、動かす・描くか
		 * @param visitorManager 一般客(階ごと)
		 * @return 動かす・描くなら true
		 * @details 主人公がいる階の一般客だけ動かす・描く(ほかの階の人は止めて描かない。一般客が多いので軽くするため)
		 *          主人公が階段・踊り場・吹き抜けにいる時は、ほかの階も見えるので、全部の階を動かす・描く
		 */
		bool IsVisitorFloorActive(const actor::VisitorManager& visitorManager) const;
		/**
		 * @brief 主人公を見つけた悪党を探す(見つけていたら「！」を出す)
		 * @details 悪党の更新の後に呼ぶ
		 */
		void CheckFound();
		/**
		 * @brief つかまった後の更新(画面を暗くして、ゲームオーバーにする)
		 * @details MVP の Presenter の役目。主人公は動かさない。ポーズも開かない
		 *          (見つかって追いかけられている間は、いつも通り動ける。UpdateFoundMark を見る)
		 */
		void UpdateFound();
		/**
		 * @brief 用のある警備員の近くで「A 話す」を出す
		 * @return A で話しかけたら true(このフレームは、主人公を動かさない)
		 * @details MVP の Presenter の役目。ミッションを受け取る時と、証拠写真を渡す時の両方で使う。
		 *          その警備員の近く(同じ階・talkDistance の中)にいる時だけ出す。
		 *          ファインダーを覗いている間と、悪党に追いかけられている間は話せない
		 */
		bool UpdateBriefingPrompt();
		/**
		 * @brief 警備員と話している間の更新(A でセリフを進めて、全部読んだら FinishTalk)
		 * @details MVP の Presenter の役目。主人公は入力を止めて待機させる。カメラは動かさない。悪党・一般客・警備員は動かし続ける
		 */
		void UpdateBriefing();
		/**
		 * @brief 警備員と話し終わった時の処理(m_talkMissionIndex のミッションを 1 段階進める)
		 * @details 受け取る前なら、ミッションを受け取る(その悪党が盗み始める)。
		 *          写真がそろっていれば、証拠写真を渡す(警備員がその悪党を捕まえに行く)
		 */
		void FinishTalk();
		/**
		 * @brief 今話している警備員のセリフを取得
		 * @return セリフの一覧(受け取る時と、写真を渡す時で違う)
		 */
		const std::vector<std::wstring>& GetTalkLineList() const;
		/**
		 * @brief 近くにいる、用のある警備員を探す(ミッションを受け取る前か、写真がそろった時)
		 * @return その警備員が受け持つミッションの番号(いなければ NO_MISSION)
		 */
		int FindTalkMission();
		/**
		 * @brief 警備員に用があるか(ミッションを受け取る前か、証拠写真がそろった時)
		 * @param mission ミッション
		 * @return 用があれば true
		 */
		static bool IsTalkNeeded(const mission::MissionData& mission);
		/**
		 * @brief 主人公が、警備員の近くにいるか
		 * @param guard 警備員(nullptr なら false)
		 * @return 同じ階で、横の距離が talkDistance の中なら true
		 */
		bool IsNearGuard(actor::Guard* guard);
		/**
		 * @brief 証拠写真を渡した警備員に、悪党を捕まえさせる(全員捕まったら、リザルトまでの時間を数える)
		 * @details 悪党の更新の後、警備員の更新の前に呼ぶ
		 */
		void UpdateArrest();
		/**
		 * @brief 捕まえる段階を進める(追いかける → 捕まえる → 非常口へ連れていく → 2 人ともうっすら消える)
		 * @param missionIndex ミッションの番号
		 * @param enemy 捕まえる悪党
		 * @return 非常口で消え終わったら true
		 * @details 警備員と悪党は、お互いを知らないので、ここで 2 人の動きを合わせる
		 */
		bool UpdateArrestStep(const int missionIndex, actor::EnemyBase& enemy);
		/**
		 * @brief 用のある警備員の方を指す矢印(主人公のまわりに浮く 3D のモデル)を更新する
		 * @details 話せる近さにいる時と、ファインダーを覗いている間は出さない
		 */
		void UpdateArrow();


	private:
		/**
		 * @brief 読み込みの段階(上から順に作る)
		 */
		enum class LoadStep : uint8_t
		{
			UI,				// UI とミッション
			Stage,			// ステージの置物
			NavGrid,		// 経路探索の地図
			StageLayout,	// 敵を作る・ステージの構造・盗みに行く美術品
			Enemy,			// 敵の Start
			Visitor,		// 一般客
			Boy,			// ステージエディタと主人公
			Finder,			// 写真撮影・ファインダー・明かり
			Camera,			// 最初のフレームとカメラ
			Done			// 全部作り終わった
		};

		/**
		 * @brief ゲームの今の場面(読み込みが終わった後。どれか 1 つだけになる)
		 */
		enum class PlayMode : uint8_t
		{
			Playing,		// ふつうに遊んでいる(見つかって追いかけられている間もこれ)
			Briefing,		// 警備員と話している(ミッションを受け取る・証拠写真を渡す。主人公は止まる)
			Judge,			// 照合ジャッジを開いている(時間が止まる)
			Pause,			// ポーズ画面を開いている(時間が止まる)
			Caught			// 悪党につかまった(ゲームオーバーの演出だけ進める)
		};


	private:
		/** 写真撮影クラス */
		nsK2EngineLow::PhotoCapture m_photoCapture;
		/** 主人公 */
		std::unique_ptr<app::actor::Boy> m_boy;
		/** ステージ(置物) */
		std::unique_ptr<app::stage::Stage> m_stage;
		/** ステージエディタ(Debug の時だけ作る。Release では nullptr) */
		std::unique_ptr<app::stage::StageEditor> m_stageEditor;
		/** ステージの構造(階・区画・階段) */
		std::unique_ptr<app::stage::StageLayout> m_stageLayout;

		/** 敵の一覧 */
		std::vector<std::unique_ptr<actor::EnemyBase>> m_enemyList;
		/** 一般客の管理場所(階ごとに 1 つ。今は 1 階だけ。1 人の客とグループを、何組も持つ) */
		std::vector<std::unique_ptr<actor::VisitorManager>> m_visitorManagerList;
		/** 経路探索のデバッグ表示 */
		debug::NavigationDebugWindow m_navigationDebugWindow;
		/** 読み込み時間の計測と表示 */
		debug::LoadTimeWindow m_loadTimeWindow;
		/** 照合のデバッグ表示(今の写り方と、最後に撮った写真の照合の結果を出す。Debug の時だけ) */
		debug::PhotoMatchDebugWindow m_photoMatchDebugWindow;

		/** 経路探索の地図(悪党と一般客が使う) */
		std::unique_ptr<app::ai::NavGrid> m_navGrid;
		/** 道順を求める */
		std::unique_ptr<app::ai::Pathfinder> m_pathfinder;

		/** ゲームカメラ */
		std::unique_ptr<app::camera::GameCamera> m_gameCamera;
		/** スプライトレンダー */
		SpriteRender* m_spriteRender;
		/** 地面の回転 */
		Quaternion m_gRotation;
		/** ピントの判定を記録 */
		bool m_isLastShotInFocus;
		/** ミッションを終わらせてリザルトへ移るか(デバッグの「Finish -> Result」で立てる) */
		bool m_isFinishRequested;
		
		/** ファインダーコントローラー */
		camera::FinderController m_finderController;
		
		/** ステージの明かり(ライトの設定と影の範囲) */
		stage::LightController m_lightController;
		/** 警報(天井の赤いランプ。絵が盗まれてから、しばらく光って回る) */
		stage::AlarmController m_alarmController;
		/** 警報が鳴っている残りの時間(秒。絵が盗まれるたびに ringTime から数え直す) */
		float m_alarmTimer;
		/** 前のフレームまでに盗まれた絵の数(増えたら、絵が盗まれたので警報を鳴らす) */
		int m_lastStolenCount;
		/** 用のある警備員の方を指す矢印(主人公のまわりに浮く 3D のモデル) */
		stage::GuideArrowController m_guideArrowController;
		/** 矢印で指す警備員の位置(毎フレーム作り直す。メモリを取り直さないように持っておく) */
		std::vector<Vector3> m_arrowTargetList;
		/** 西の端のドア(人が近づくと開く。当たり判定も扉の板と一緒に動く) */
		stage::DoorController m_doorController;
		/** ドアに渡す人の位置(毎フレーム作り直す。メモリを取り直さないように持っておく) */
		std::vector<Vector3> m_doorPersonPositionList;
		/** 警報の見た目の調整ウィンドウ(Debug の時だけ) */
		debug::AlarmDebugWindow m_alarmDebugWindow;
		/** 手に持つカメラの調整ウィンドウ(Debug の時だけ) */
		debug::HandCameraDebugWindow m_handCameraDebugWindow;
		/** 警備員の見ている範囲の表示(Debug の時だけ) */
		debug::GuardSightDebugWindow m_guardSightDebugWindow;
		/** 選んだ置物の当たり判定の表示(Debug の時だけ) */
		debug::CollisionDebugWindow m_collisionDebugWindow;

		// UI関連
		/** サウンドオプション(入力と音量の受け渡し。メニューの UI も持っている) */
		ui::SoundOptionController m_soundOption;
		/** ミッションのUIレイアウト */
		ui::UILayout m_missionLayout;
		/** ミッションメニュー */
		ui::MissionMenu* m_missionMenu;
		/** 照合ジャッジ(値を作って開く・閉じる入力を受ける) */
		ui::JudgeController m_judgeController;
		/** 今の場面(ジャッジ・ポーズ・つかまった間は、ゲームの時間を止める) */
		PlayMode m_playMode;
		/** 制限時間のUIレイアウト */
		ui::UILayout m_timerLayout;
		/** 制限時間のメニュー */
		ui::TimerMenu* m_timerMenu;
		/** のこり時間(秒) */
		float m_remainTime;
		/** 時間切れになったか */
		bool m_isTimeUp;
		/** 警備員からミッションを受け取る時のUIレイアウト */
		ui::UILayout m_briefingLayout;
		/** 警備員からミッションを受け取る時のメニュー */
		ui::BriefingMenu* m_briefingMenu;
		/** 今出している警備員のセリフの番号 */
		int m_briefingLineIndex;
		/** 今話している警備員が受け持つミッションの番号(話していなければ NO_MISSION) */
		int m_talkMissionIndex;
		/** 悪党が全員捕まってからの時間(秒。CLEAR_WAIT_TIME になったらリザルトへ) */
		float m_clearTimer;
		/** ポーズ画面のUIレイアウト */
		ui::UILayout m_pauseLayout;
		/** ポーズ画面のメニュー */
		ui::PauseMenu* m_pauseMenu;
		/** ポーズ画面で選んでいる項目の番号 */
		int m_pauseSelectIndex;
		/** ポーズの「タイトルへ」を選んだか */
		bool m_isTitleRequested;
		/** 今の読み込みの段階 */
		LoadStep m_loadStep;
		/** 読み込みのスレッド(重い段階を、ロード画面を止めずに作る) */
		std::thread m_loadThread;
		/** 読み込みのスレッドが作り終わったか(スレッドが書いて、メインスレッドが読む。失敗しても true になる) */
		std::atomic<bool> m_isLoadThreadDone;
		/** 読み込みのスレッドで例外が出たか(スレッドが書いて、メインスレッドが読む) */
		std::atomic<bool> m_isLoadThreadFailed;
		/**
		 * @brief 読み込みのスレッドで出た例外の内容
		 * @details スレッドは m_isLoadThreadDone を立てる前に書き、メインは m_isLoadThreadDone を見た後に読むので、ロックは要らない
		 */
		std::string m_loadThreadError;
		/** 読み込みに失敗したか(メインスレッドだけが触る。true になったら、それ以上読み込みを進めずにタイトルへ戻る) */
		bool m_isLoadFailed;
		/** 悪党に見つかった時のUIレイアウト */
		ui::UILayout m_foundLayout;
		/** 悪党に見つかった時のメニュー */
		ui::FoundMenu* m_foundMenu;
		/** 主人公を見つけた悪党(見つかっていなければ nullptr。見つかったら、ゲームオーバーの演出になる) */
		actor::EnemyBase* m_foundEnemy;

		/** 敵の入力(ステージから美術品を探して、盗みに行く一覧を敵に渡す) */
		actor::EnemyController m_enemyController;
		/** 警備員(階ごとに置く。ミッションを受け持つ人もこの中) */
		actor::GuardController m_guardController;

		/** ミッションの管理(シーンと同じ寿命。リトライで作り直される) */
		mission::MissionManager m_missionManager;
	};
}