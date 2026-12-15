/**
 * @file EnemyBase.cpp
 * @brief 敵の親となるクラス
 */
#include "stdafx.h"
#include "EnemyBase.h"
#include "EnemyStateMachine.h"
#include "EnemyState.h"
#include "EnemyDestinationMode.h"
#include "EnemyAlertMode.h"
#include "Source/AI/Navigation/PathFollower.h"
#include "Source/Mission/ShotMeasure.h"
#include "Source/Actor/StageObject/StageObject.h"
#include "Source/Util/JsonConverter.h"
#include <algorithm>
#include <cmath>
#include <algorithm>
#include <random>


namespace app
{
	namespace actor
	{
		namespace
		{
			/** 悪党の 1 歩の長さ(足音を鳴らす間かく) */
			constexpr float ENEMY_FOOTSTEP_STRIDE = 90.0f;
			/** 捕まった悪党を隠す深さ(床の下へ。当たり判定の体を館の中に残さないため) */
			constexpr float ARREST_HIDE_DEPTH = 1000.0f;
			/** 主人公とこの長さより近い時だけ、悪党の足音を鳴らす */
			constexpr float ENEMY_FOOTSTEP_HEAR_DISTANCE = 1200.0f;
			/** 連れていかれる時に、非常口に着いたとみなす距離(横の距離) */
			constexpr float ESCORT_ARRIVE_DISTANCE = 40.0f;
			/** 連れていかれる時に、道順が無くなったら求め直すまでの時間(秒) */
			constexpr float ESCORT_REPATH_INTERVAL = 0.5f;
			/** 連れていかれる時に、ひざをついた形から立ち上がるまで、歩き始めるのを待つ時間(秒) */
			constexpr float ESCORT_STAND_UP_TIME = 0.5f;
			/** 壁から手へ動かす開始値 */
			constexpr float START_VALUE = 0.0f;
			/** 壁から手へ動かす終了値 */
			constexpr float END_VALUE = 1.0f;
			/** 顔の向きを水平にした時、これより短ければ向きが決まらないとみなす長さ(の 2 乗) */
			constexpr float MIN_HEAD_FORWARD_LENGTH_SQ = 0.0001f;
			/** 悪党が出てくる非常口の一覧 */
			constexpr const char* ENEMY_EXIT_PATH = "Assets/parameter/Actor/Character/Enemy/EnemyExit.json";


			/**
			 * @brief 非常口の一覧を読む(最初に 1 回だけ読んで、覚えておく)
			 * @return 非常口の位置の一覧(読めなければ空)
			 */
			const std::vector<Vector3>& GetExitList()
			{
				static std::vector<Vector3> exitList;
				static bool isLoaded = false;
				if (isLoaded) return exitList;
				isLoaded = true;

				nlohmann::json json;
				if (!util::JsonConverter::LoadFile(ENEMY_EXIT_PATH, json)) return exitList;
				if (!json.contains("exits") || !json["exits"].is_array()) return exitList;
				for (const nlohmann::json& item : json["exits"])
				{
					exitList.push_back(util::JsonConverter::ToVector3(item, "position"));
				}
				return exitList;
			}


			/**
			 * @brief しまう間の、ある区間の進み具合を求める
			 * @param timer しまい始めてからの時間(秒)
			 * @param startTime 区間の始まり(秒)
			 * @param endTime 区間の終わり(秒)
			 * @return 0(始まりより前) ~ 1(終わりより後)
			 */
			float CalcStowRate(const float timer, const float startTime, const float endTime)
			{
				if (endTime <= startTime) return (timer >= endTime) ? 1.0f : 0.0f;
				return std::clamp((timer - startTime) / (endTime - startTime), 0.0f, 1.0f);
			}


			/**
			 * @brief 出てくる場所を決める
			 * @param parameter 悪党のパラメーター
			 * @return spawnAtRandomExit なら非常口からランダムに 1 つ。そうでなければ(一覧が空の時も) initialPosition
			 */
			Vector3 PickSpawnPosition(const EnemyParameter& parameter)
			{
				if (!parameter.spawnAtRandomExit) return parameter.initialPosition;

				const std::vector<Vector3>& exitList = GetExitList();
				if (exitList.empty()) return parameter.initialPosition;

				static std::mt19937 random{ std::random_device{}() };
				std::uniform_int_distribution<int> range(0, static_cast<int>(exitList.size()) - 1);
				return exitList[range(random)];
			}

			// 大男のアニメーションデータ
			const AnimationData BIG_MAN_ANIMATION_DATA[] =
			{
					{"Assets/animData/Enemy/BigMan/Idle.tka",  true} // 待機
				,	{"Assets/animData/Enemy/BigMan/Walk.tka",  true} // 歩行
				,	{"Assets/animData/Enemy/BigMan/Alert.tka", true} // 警戒
				,   {"Assets/animData/Enemy/BigMan/Steal.tka", true} // 盗む
				,   {"Assets/animData/Enemy/BigMan/Point.tka", false} // 指さす(1 回だけ。最後の形で止まる)
				,   {"Assets/animData/Enemy/BigMan/Pocket.tka", false} // 盗んだ絵をポケットにしまう(1 回だけ)
				,   {"Assets/animData/Enemy/BigMan/Alert.tka", false} // 盗んだ後にキョロキョロする(警戒と同じ動きを 1 回だけ。最後は正面を向いて止まる)
				,   {"Assets/animData/Enemy/BigMan/Arrested.tka", false} // 警備員に捕まる(1 回だけ。最後はひざをついた形で止まる)
				,   {"Assets/animData/Enemy/BigMan/Arrested_Idle.tka", true} // 捕まった形のまま立つ(足は待機、腰から上は Arrested の最後の形)
				,   {"Assets/animData/Enemy/BigMan/Arrested_Walk.tka", true} // 捕まった形のまま歩く(足は歩行、腰から上は Arrested の最後の形)
			};

			// BIG_MAN_ANIMATION_DATA の数と、EnemyAnimation の数があっているかをコンパイル時にチェック
			static_assert(sizeof(BIG_MAN_ANIMATION_DATA) / sizeof(BIG_MAN_ANIMATION_DATA[0]) == static_cast<size_t>(EnemyBase::EnemyAnimation::Max),
				"BIG_MAN_ANIMATION_DATA と EnemyAnimation の数が合っていません。");

			// 大男のモデルデータ
			const ModelData BIG_MAN_MODEL_DATA =
			{
				"Assets/modelData/Enemy/BigMan/BigMan.tkm",
				BIG_MAN_ANIMATION_DATA,
				enModelUpAxisZ,
				static_cast<uint8_t>(EnemyBase::EnemyAnimation::Max)
			};


			/** ねずみ男のアニメーションデータ */
			const AnimationData RAT_MAN_ANIMATION_DATA[] =
			{
					{"Assets/animData/Enemy/RatMan/Idle.tka",  true} // 待機
				,	{"Assets/animData/Enemy/RatMan/Walk.tka",  true} // 歩行
				,	{"Assets/animData/Enemy/RatMan/Alert.tka", true} // 警戒
				,	{"Assets/animData/Enemy/RatMan/Steal.tka", true} // 盗む
				,	{"Assets/animData/Enemy/RatMan/Point.tka", false} // 指さす(1 回だけ。最後の形で止まる)
				,	{"Assets/animData/Enemy/RatMan/Pocket.tka", false} // 盗んだ絵をポケットにしまう(1 回だけ)
				,	{"Assets/animData/Enemy/RatMan/Alert.tka", false} // 盗んだ後にキョロキョロする(警戒と同じ動きを 1 回だけ。最後は正面を向いて止まる)
				,	{"Assets/animData/Enemy/RatMan/Arrested.tka", false} // 警備員に捕まる(1 回だけ。最後はひざをついた形で止まる)
				,	{"Assets/animData/Enemy/RatMan/Arrested_Idle.tka", true} // 捕まった形のまま立つ(足は待機、腰から上は Arrested の最後の形)
				,	{"Assets/animData/Enemy/RatMan/Arrested_Walk.tka", true} // 捕まった形のまま歩く(足は歩行、腰から上は Arrested の最後の形)
			};

			// RAT_MAN_ANIMATION_DATA の数と、EnemyAnimation の数があっているかをコンパイル時にチェック
			static_assert(sizeof(RAT_MAN_ANIMATION_DATA) / sizeof(RAT_MAN_ANIMATION_DATA[0]) == static_cast<size_t>(EnemyBase::EnemyAnimation::Max),
				"RAT_MAN_ANIMATION_DATA と EnemyAnimation の数が合っていません。");

			/** ねずみ男のモデルデータ */
			const ModelData RAT_MAN_MODEL_DATA =
			{
				"Assets/modelData/Enemy/RatMan/RatMan.tkm",
				RAT_MAN_ANIMATION_DATA,
				enModelUpAxisZ,
				static_cast<uint8_t>(EnemyBase::EnemyAnimation::Max)
			};


			/** 敵の種類ごとのモデルデータのリスト */
			const ModelData* ENEMY_MODEL_DATA_LIST[] = { &BIG_MAN_MODEL_DATA, &RAT_MAN_MODEL_DATA};

			// ENEMY_MODEL_DATA_LIST の数と、EnemyType の数があっているかをコンパイル時にチェック
			static_assert(sizeof(ENEMY_MODEL_DATA_LIST) / sizeof(ENEMY_MODEL_DATA_LIST[0]) == static_cast<size_t>(EnemyBase::EnemyType::Max),
				"ENEMY_MODEL_DATA_LIST と EnemyType の数が合っていません。");


			/** 大男のパラメーターのJSONファイルパス */
			constexpr const char* BIG_MAN_PARAMETER_JSON = "Assets/parameter/Actor/Character/Enemy/BigMan/BigManParameter.json";
			/** ねずみ男のパラメーターのJSONファイルパス */
			constexpr const char* RAT_MAN_PARAMETER_JSON = "Assets/parameter/Actor/Character/Enemy/RatMan/RatManParameter.json";

			/** 敵の種類ごとのパラメーターのJSONリスト(項目は同じ EnemyParameter で、値だけ種類ごとに違う) */
			const char* PARAMETER_JSON_LIST[] = { BIG_MAN_PARAMETER_JSON, RAT_MAN_PARAMETER_JSON };


			// PARAMETER_JSON_LIST の数と、EnemyType の数が合っているかをコンパイル時にチェック
			static_assert(sizeof(PARAMETER_JSON_LIST) / sizeof(PARAMETER_JSON_LIST[0]) == static_cast<size_t>(EnemyBase::EnemyType::Max),
				"PARAMETER_JSON_LIST と EnemyType の数が合っていません。");
		}


		EnemyBase::EnemyBase(EnemyType type)
			: m_enemyType(type)
			, m_focusHeight(0.0f)
			, m_pathfinder(nullptr)
			, m_navGrid(nullptr)
			, m_player(nullptr)
			, m_headBoneNo(-1)
			, m_wasReaching(false)
			, m_holdStartCenter(Vector3::Zero)
			, m_holdBodyRotation(Quaternion::Identity)
			, m_heldCenter(Vector3::Zero)
			, m_heldScale(1.0f)
			, m_holdTurn(Matrix::Identity)
			, m_isFound(false)
			, m_isPlayerMarked(false)
			, m_lostTimer(0.0f)
			, m_lastSeenPosition(Vector3::Zero)
			, m_chaseRepathTimer(0.0f)
			, m_prevLostPosition(Vector3::Zero)
			, m_hasLostBefore(false)
			, m_waryTimer(0.0f)
			, m_isAlarm(false)
			, m_giveUpTimer(0.0f)
			, m_isWanted(false)
			, m_isArrested(false)
			, m_isCaptured(false)
			, m_escortExit(Vector3::Zero)
			, m_isEscortArrived(false)
			, m_escortRepathTimer(0.0f)
			, m_isStealAllowed(true)
			, m_spawnPosition(Vector3::Zero)
		{}



		EnemyBase::~EnemyBase()
		{}


		bool EnemyBase::Start()
		{
			// 敵の種類をリスト番号に変換
			const int type = static_cast<int>(m_enemyType);

			// 敵のパラメーターを読み込む(種類ごとの JSON)
			m_enemyParameter.Initialize(PARAMETER_JSON_LIST[type]);
			// Get() を呼ぶと、JSONが変わっていれば読み直す(ホットリロード)
			const EnemyParameter& parameter = m_enemyParameter.Get();

			/** 初期位置と初期スケールを設定 */
			// ※ spawnAtRandomExit なら、非常口からランダムに選ぶ(館の外に置いて落ちないように)
			m_spawnPosition = PickSpawnPosition(parameter);
			SetPosition(m_spawnPosition);
			SetScale(parameter.initialScale);

			// モデルとアニメーションを読み込む
			Init(*ENEMY_MODEL_DATA_LIST[type], stage::OutlineType::Villain);


			// 頭のボーンの番号を探す(1回だけ見る)
			const std::wstring headBoneName(parameter.headBone.begin(), parameter.headBone.end());
			m_headBoneNo = m_modelRender.FindBoneID(headBoneName.c_str());

			// 腕のIK
			m_leftArmIK.Init(m_modelRender, parameter.leftUpperArmBone, parameter.leftLowerArmBone, parameter.leftHandBone,
				parameter.leftIndexBone, parameter.leftPinkyBone);
			m_rightArmIK.Init(m_modelRender, parameter.rightUpperArmBone, parameter.rightLowerArmBone, parameter.rightHandBone,
				parameter.rightIndexBone, parameter.rightPinkyBone);


			// 敵のステートマシンを作成
			m_characterStateMachine = std::make_unique<EnemyStateMachine>(this);
			// 預かっていた経路探索を作ったステートマシンに渡す
			GetEnemyStateMachine()->SetNavigation(m_pathfinder, m_navGrid);

			// 目的地モードを作って、預かっていた美術品の一覧を渡す
			m_destinationMode = std::make_unique<EnemyDestinationMode>(GetEnemyStateMachine());
			m_destinationMode->SetTargetList(m_targetList);
			m_destinationMode->SetStealAllowed(m_isStealAllowed);

			// 警戒モードを作って、預かっていた隠れ場所の一覧を渡す
			m_alertMode = std::make_unique<EnemyAlertMode>(GetEnemyStateMachine());
			m_alertMode->SetHidePointList(m_hidePointList);

			return CharacterBase::Start();
		}
		

		void EnemyBase::Update()
		{
			// 捕まった後は何もしない(床の下で落ちていかないように)
			if (m_isArrested) return;

			// 警備員に追いつかれた後は、主人公も絵も見ないで、警備員に連れていかれるだけ
			if (m_isCaptured)
			{
				UpdateCaptured(util::WorldTime::GetDeltaTime());
				return;
			}

			const EnemyParameter& parameter = m_enemyParameter.Get();

			// ピントの高さを覚えておく
			// ※ GetFocusPosition は const なので、Get()(JSON が変わっていれば読み直す)を呼べない。ここで読んでおく
			m_focusHeight = parameter.focusHeight;
			
			// 世界の時間で進める(スローモーションで遅くなる)
			const float deltaTime = util::WorldTime::GetDeltaTime();

			// 気を付けている時間を減らす
			if (m_waryTimer > 0.0f) m_waryTimer -= deltaTime;
			// 追いかけるのをあきらめた後の、主人公を見ない時間を減らす
			if (m_giveUpTimer > 0.0f) m_giveUpTimer -= deltaTime;


			// 主人公を見つけた後は、目的地・警戒は使わず、見つけたステートが主人公の方へ走らせる
			// (道順は主人公までのものを求めて、ベンチなどをよける)
			if (m_isFound)
			{
				UpdateChase(parameter, deltaTime);
				if (m_isFound)
				{
					// ステートが走る前に、道順から移動方向を決めておく
					GetEnemyStateMachine()->UpdatePathFollow();
					CharacterBase::Update();
					// 持っている絵を体の前に置いてから、両手をその左右の端へ伸ばす
					// ※ 走っている間は、壁の絵へは手を伸ばさない(UpdateArmIK の中で見る)
					UpdateHeldArt(parameter, deltaTime);
					UpdateArmIK(parameter, deltaTime);
					return;
				}
				// 見失った時は、このフレームからいつもの動き(最後に見た所を調べに行く)に戻る
			}

			// SetSetting は値をコピーしているだけなので目的地モードをやり直したりはしない
			// ※ 非常口からランダムに出てきた悪党は、出てきた非常口へ逃げる
			DestinationModeSetting destinationSetting = parameter.destinationMode;
			if (parameter.spawnAtRandomExit) destinationSetting.escapePosition = m_spawnPosition;
			m_destinationMode->SetSetting(destinationSetting);
			// SetSetting は値をコピーしているだけなので警戒モードをやり直さない
			m_alertMode->SetSetting(parameter.alertMode);
			
			// 主人公が見えたら警戒モードに入る
			// 警戒モードの更新よりも先に呼ぶ
			UpdateVision(parameter.vision, deltaTime);
			
			
			// 行き先を決める(頭) → 道順をたどる(運転手) → ステートを選んで動く、の順番
			// 警戒モードが先。警戒が終わった後に目的地モードがすぐ続きを始められるため
			m_alertMode->Update(deltaTime);
			m_destinationMode->Update(deltaTime);

			// ステートマシンが Walk / Idle を選ぶ前に道順から移動方向と移動量を決めておく
			// ※ 順番を逆にすると、待機中は移動量が 0 のまま → 歩行に切り替わらない
			GetEnemyStateMachine()->UpdatePathFollow();

			CharacterBase::Update();
			// 持っている絵を体の前に置く(体の位置・向きだけで決めるので、手より先に置ける)
			UpdateHeldArt(parameter, deltaTime);
			// アニメーションが骨を入れた後に腕を曲げ直す(壁の絵・持っている絵の左右の端へ)
			UpdateArmIK(parameter, deltaTime);
		}


		EnemyStateMachine* EnemyBase::GetEnemyStateMachine()
		{
			// Start() で m_characterStateMachine に EnemyStateMachine を作っているのでそのままキャストして返す
			return static_cast<EnemyStateMachine*>(m_characterStateMachine.get());
		}


		void EnemyBase::SetNavigation(const ai::Pathfinder* pathfinder, const ai::NavGrid* navGrid)
		{
			// ステートマシンができるまで預かっておく
			m_pathfinder = pathfinder;
			m_navGrid = navGrid;


			// すでにステートマシンができてればすぐ渡す
			if (m_characterStateMachine)
			{
				GetEnemyStateMachine()->SetNavigation(m_pathfinder, m_navGrid);
			}
		}


		void EnemyBase::SetTargetList(const std::vector<StealTarget>& targetList)
		{
			// 目的地モードができるまで預かっておく
			m_targetList = targetList;

			// すでに目的地モードがあれば(Start の後に呼ばれた時)、すぐ渡す
			if (m_destinationMode)
			{
				m_destinationMode->SetTargetList(targetList);
			}
		}


		void EnemyBase::SetGuardPositionList(const std::vector<Vector3>& guardPositionList)
		{
			if (m_destinationMode) m_destinationMode->SetGuardPositionList(guardPositionList);
		}


		void EnemyBase::SetStealAllowed(const bool isAllowed)
		{
			// 目的地モードができるまで預かっておく(出直した時にも渡す)
			m_isStealAllowed = isAllowed;
			if (m_destinationMode) m_destinationMode->SetStealAllowed(isAllowed);
		}


		void EnemyBase::SetWanted()
		{
			if (m_isWanted || m_characterStateMachine == nullptr) return;
			m_isWanted = true;

			// 主人公を追いかける・警戒・盗む・逃げるを全部やめる
			GiveUpChase();
			EndAlert();
			EnemyStateMachine* stateMachine = GetEnemyStateMachine();
			stateMachine->SetStealing(false);
			stateMachine->SetFleeing(false);
			// 盗んではいけない間と同じで、館の中をうろうろする
			SetStealAllowed(false);
		}


		void EnemyBase::SetCaptured()
		{
			if (m_isCaptured || m_characterStateMachine == nullptr) return;
			m_isCaptured = true;

			StopAllAction();
			DisableCharacterCollision();
			EnemyStateMachine* stateMachine = GetEnemyStateMachine();
			// 連れていかれる時は、ふらつかずにまっすぐ歩く
			stateMachine->SetWanderSetting(ai::WanderSetting());
			stateMachine->SetArrestAction(EnemyStateMachine::ArrestAction::Wait);
		}


		void EnemyBase::SetArrestDirection(const Vector3& direction)
		{
			if (m_characterStateMachine) GetEnemyStateMachine()->SetArrestDirection(direction);
		}


		void EnemyBase::StartCuff()
		{
			if (m_characterStateMachine) GetEnemyStateMachine()->SetArrestAction(EnemyStateMachine::ArrestAction::Cuff);
		}


		void EnemyBase::StartEscort(const Vector3& exitPosition)
		{
			if (!m_characterStateMachine) return;

			m_escortExit = exitPosition;
			m_isEscortArrived = false;
			// 立ち上がってから歩き始める
			m_escortRepathTimer = ESCORT_STAND_UP_TIME;
			GetEnemyStateMachine()->SetArrestAction(EnemyStateMachine::ArrestAction::Escort);
		}


		void EnemyBase::UpdateCaptured(const float deltaTime)
		{
			EnemyStateMachine* stateMachine = GetEnemyStateMachine();
			if (stateMachine->GetArrestAction() == EnemyStateMachine::ArrestAction::Escort && !m_isEscortArrived)
			{
				Vector3 toExit = m_escortExit - m_transform.GetWorldPosition();
				toExit.y = 0.0f;
				if (toExit.LengthSq() <= ESCORT_ARRIVE_DISTANCE * ESCORT_ARRIVE_DISTANCE)
				{
					// 着いた: 止まって待つ(この後、警備員と一緒にうっすら消える)
					m_isEscortArrived = true;
					stateMachine->StopPathFollow();
				}
				else
				{
					// 歩き始め・詰まってあきらめた時は、道順を求め直す
					m_escortRepathTimer -= deltaTime;
					if ((!stateMachine->IsFollowingPath() || stateMachine->IsArrived()) && m_escortRepathTimer <= 0.0f)
					{
						stateMachine->MoveTo(m_escortExit);
						m_escortRepathTimer = ESCORT_REPATH_INTERVAL;
					}
					stateMachine->UpdatePathFollow();
				}
			}
			CharacterBase::Update();
		}


		void EnemyBase::SetArrested()
		{
			m_isArrested = true;
			Warp(m_transform.GetWorldPosition() - Vector3(0.0f, ARREST_HIDE_DEPTH, 0.0f));
		}


		bool EnemyBase::StolenTarget(Vector3& outPosition)
		{
			// 目的地モードが無い(Start の前)なら、まだ盗んでいない
			if (!m_destinationMode) return false;

			return m_destinationMode->StolenTarget(outPosition);
		}


		void EnemyBase::RemoveTarget(const Vector3& position)
		{
			// 預かっている一覧からも消す(Start の前に呼ばれた時のため)
			for (auto it = m_targetList.begin(); it != m_targetList.end(); ++it)
			{
				// 位置はコピーなので、ほぼ同じ値なら同じ美術品
				if ((it->position - position).LengthSq() < 1.0f)
				{
					m_targetList.erase(it);
					break;
				}
			}
			// 目的地モードの一覧からも外す(向かっていた絵なら、選び直す)
			if (m_destinationMode) m_destinationMode->RemoveTarget(position);
		}


		int EnemyBase::EscapedWithArt()
		{
			if (!m_destinationMode) return 0;
			return m_destinationMode->EscapedWithArt();
		}


		bool EnemyBase::GetHeldTarget(StealTarget& outTarget) const
		{
			if (!m_destinationMode) return false;
			return m_destinationMode->GetHeldTarget(outTarget);
		}


		void EnemyBase::AddTarget(const StealTarget& target)
		{
			// 預かっている一覧にも足す(Start の前に呼ばれた時のため)
			m_targetList.push_back(target);
			if (m_destinationMode) m_destinationMode->AddTarget(target);
		}


		void EnemyBase::Respawn()
		{
			// Start の前は何もしない(まだ何もしていない)
			if (!m_characterStateMachine) return;

			StopAllAction();

			// 出てくる場所(非常口の前)へワープ(spawnAtRandomExit なら、非常口を選び直す)
			m_spawnPosition = PickSpawnPosition(m_enemyParameter.Get());
			Warp(m_spawnPosition);
		}


		void EnemyBase::StopAllAction()
		{
			// 持っている絵を手から離す(壁に戻すのは EnemyController)
			for (HeldPart& part : m_heldPartList)
			{
				part.object->ClearHeld();
			}
			m_heldPartList.clear();
			m_wasReaching = false;

			// 主人公のことは全部忘れる(出直す時は、新しい悪党なので)
			m_isFound = false;
			m_isPlayerMarked = false;
			m_lostTimer = 0.0f;
			m_hasLostBefore = false;
			m_waryTimer = 0.0f;
			m_giveUpTimer = 0.0f;
			m_vision.Reset();

			// 盗む・警戒・追いかける・道順を全部やめる
			EnemyStateMachine* stateMachine = GetEnemyStateMachine();
			if (m_alertMode) m_alertMode->EndAlert();
			stateMachine->SetStealing(false);
			stateMachine->SetFleeing(false);
			stateMachine->EndFound();
			stateMachine->StopPathFollow();

			// 頭(目的地モード・警戒モード)は作り直す(途中の段階・覚えていた絵を全部忘れる)
			// ※ 美術品の一覧は、この後に EnemyController が渡し直す
			m_destinationMode = std::make_unique<EnemyDestinationMode>(stateMachine);
			m_destinationMode->SetTargetList(m_targetList);
			m_destinationMode->SetStealAllowed(m_isStealAllowed);
			m_alertMode = std::make_unique<EnemyAlertMode>(stateMachine);
			m_alertMode->SetHidePointList(m_hidePointList);
		}


		void EnemyBase::HoldArt(const std::vector<StageObject*>& partList, const Vector3& center)
		{
			// 美術品がないなら何もしない
			if (partList.empty()) return;

			// つかんだ時の置物ごとの行列を覚える(ここから手へ動かし、体と一緒に回す)
			// ※ まだ持たれていないので、壁に掛かっている行列を使う
			m_heldPartList.clear();
			for (StageObject* part : partList)
			{
				if (part == nullptr) continue;
				m_heldPartList.push_back({ part, part->GetWorldMatrix() });
			}

			// 壁から手へ動かすためのカーブを初期化
			const EnemyParameter& parameter = m_enemyParameter.Get();
			m_holdCurve.Initialize(START_VALUE, END_VALUE, parameter.holdMoveTime, util::EasingType::EaseInOut);
			m_holdCurve.Play();

			// モデルの原点が端にある絵もあるので、原点ではなく、まとまりの真ん中を手に合わせる
			m_holdStartCenter = center;
			m_holdBodyRotation = GetTransform().GetWorldRotation();
			// 持ち始めは、まだ壁の所にあって、回ってもいない・小さくもなっていない
			m_heldCenter = center;
			m_heldScale = 1.0f;
			m_holdTurn = Matrix::Identity;
		}


		void EnemyBase::UpdateHeldArt(const EnemyParameter& parameter, const float deltaTime)
		{
			// 持っている美術品がなければ何もしない
			if (m_heldPartList.empty()) return;

			// 目的地モードが持つのをやめたら(見せ終わった・警戒した)手から消す
			// ※ 盗まれた印は付いたままなので描かれない
			if (!m_destinationMode || !m_destinationMode->IsHolding())
			{
				for (HeldPart& part : m_heldPartList)
				{
					part.object->ClearHeld();
				}
				m_heldPartList.clear();
				return;
			}

			// カーブの更新(0 → 1 で壁から体の前へ動く)
			m_holdCurve.Update(deltaTime);


			// 体が掴んだ時からどれだけ回ったか(行ベクトルなので掴んだ時の向きに戻す → 今の向きへ)
			const Quaternion& start = m_holdBodyRotation;
			const Quaternion inverseStart(-start.x, -start.y, -start.z, start.w);
			Matrix undoRotation;
			undoRotation.MakeRotationFromQuaternion(inverseStart);
			Matrix nowRotation;
			nowRotation.MakeRotationFromQuaternion(m_transform.GetWorldRotation());
			// 掴んだ時の向きから今の向きへの回転(UpdateArmIK でも、手を開く向きを回すのに使う)
			m_holdTurn = undoRotation * nowRotation;

			// 絵の真ん中の置きたい所 : 足元から、体の向きでずらした所
			// ※ 手の位置からは決めない(手は IK でこの絵へ伸ばすので、手から決めると、お互いを追いかけてしまう)
			Vector3 offset = parameter.holdPosition;
			m_transform.GetWorldRotation().Apply(offset);
			const Vector3 holdTarget = m_transform.GetWorldPosition() + offset;

			// カーブの現在の値を取得
			const float ease = m_holdCurve.GetCurrentValue();
			Vector3 center;
			center.Lerp(ease, m_holdStartCenter, holdTarget);
			center.y += std::sin(ease * Math::PI) * parameter.holdLiftHeight;
			// 手を合わせるために覚えておく
			m_heldCenter = center;

			// 絵の表を部屋の方へ向けるため、壁から体の前へ動かす間に、縦の軸で 180 度回す
			// ※ 体と一緒に回すだけだと、振り向いた後は表が悪党の方を向いて、部屋(カメラ)からは裏が見える
			Matrix flip;
			flip.MakeRotationY(ease * Math::PI);

			// 振り向く間に、絵を小さくする(大きい絵だと、振り向いた悪党の顔が隠れて、決定的瞬間が撮れない)
			// ※ 真ん中を原点に寄せた後にかけるので、真ん中の位置は変わらない
			m_heldScale = 1.0f + (parameter.holdScale - 1.0f) * ease;

			// ポケットにしまっている間(Pocket のアニメーション)は、絵を右手へ寄せて、右手についていかせる
			// ※ 手が腰へ下りる間(PocketStart → PocketIn)に小さくなって、ポケットに入った所で消える(消すのは目的地モード)
			if (m_destinationMode->IsStowing() && m_rightArmIK.IsValid())
			{
				const DestinationModeSetting& stow = parameter.destinationMode;
				const float stowTimer = m_destinationMode->GetStowTimer();

				// 両手で持っていた所から、右手へ寄せる(腕の IK を外し終わる Show までに)
				const float toHandRate = CalcStowRate(stowTimer, 0.0f, stow.stowShowTime);
				const Vector3 holdCenter = center;
				center.Lerp(toHandRate, holdCenter, m_rightArmIK.GetHandWorldPosition());
				m_heldCenter = center;

				// 手が腰へ下りる間に小さくする
				const float shrinkRate = CalcStowRate(stowTimer, stow.stowPocketStartTime, stow.stowPocketInTime);
				m_heldScale *= 1.0f - shrinkRate;
			}
			Matrix shrink;
			shrink.MakeScaling(Vector3(m_heldScale, m_heldScale, m_heldScale));

			// 壁の時からの動き: 掴んだ時の真ん中を原点へ寄せる → 小さくする → 裏返す → 体が回った分だけ回す → 今の真ん中へ
			// ※ 絵も額縁も同じ動きをかけるので、ずれずに一緒に動く
			Matrix toOrigin;
			toOrigin.MakeTranslation(Vector3(-m_holdStartCenter.x, -m_holdStartCenter.y, -m_holdStartCenter.z));
			Matrix toCenter;
			toCenter.MakeTranslation(center);
			const Matrix move = toOrigin * shrink * flip * m_holdTurn * toCenter;

			// 置物ごとに、壁の時の行列に動きをかける(行ベクトルなので「壁の時 → 動き」の順)
			for (HeldPart& part : m_heldPartList)
			{
				part.object->SetHeldMatrix(part.startMatrix * move);
			}
		}


		void EnemyBase::UpdateArmIK(const EnemyParameter& parameter, const float deltaTime)
		{
			// 美術品へ手を伸ばしている間(壁の絵)と、持っている間(体の前の絵)だけ IK を使う
			// ※ 持っている絵は、逃げている間は一覧から消えているので、つかんだ時に覚えた物を使う
			// ※ 主人公を追いかけている間は、壁の絵へは手を伸ばさない(持っている絵だけ)
			StealTarget art;
			const bool isHolding = m_destinationMode && m_destinationMode->GetHeldTarget(art);
			const bool isReaching = !isHolding && m_destinationMode && !m_isFound
				&& m_destinationMode->IsReaching() && m_destinationMode->GetTarget(art);

			// ポケットにしまっている間は IK を使わない(腕は Pocket のアニメーションのまま動かす)
			// ※ IK を残すと、絵をつかむ形のまま腕が止まって、しまうアニメーションが見えない
			const bool isStowing = m_destinationMode && m_destinationMode->IsStowing();
			if ((!isReaching && !isHolding) || isStowing)
			{
				m_wasReaching = false;
				return;
			}

			// 伸ばし始めた時に強さを 0 → 1 へ動かし始める
			// ※ 手を伸ばす → 持つ、と続く間は 1 のまま(強さが途中で戻らない)
			if (!m_wasReaching)
			{
				m_reachCurve.Initialize(0.0f, 1.0f, parameter.armReachTime, util::EasingType::EaseInOut);
				m_reachCurve.Play();
				m_wasReaching = true;
			}

			m_reachCurve.Update(deltaTime);
			const float weight = m_reachCurve.GetCurrentValue();

			// 体の右・前の向き(ひじを向ける向きに使う)
			Vector3 right = Vector3::AxisX;
			m_transform.GetWorldRotation().Apply(right);
			Vector3 forward = Vector3::AxisZ;
			m_transform.GetWorldRotation().Apply(forward);
			const Vector3 bodyPosition = m_transform.GetWorldPosition();

			// 絵の正面の向き(壁から部屋の方へ)。立つ所を決めた時に、地図から求めてある
			// ※ 地図が無くて分からない時は、絵 → 体 の向き
			Vector3 front = isHolding ? m_destinationMode->GetHeldFrontDirection() : m_destinationMode->GetFrontDirection();
			if (front.LengthSq() < 0.5f)
			{
				front = bodyPosition - art.position;
				front.y = 0.0f;
				if (front.LengthSq() > 0.0f) front.Normalize();
			}

			// 壁に沿った向き(左右の手を開く向き)。体の右と同じ側を向ける
			// ※ 体が少し斜めに立っていても、手は壁に沿って開く
			Vector3 side = Cross(Vector3::AxisY, front);
			if (side.Dot(right) < 0.0f) side = side * -1.0f;

			// 手を開く幅: 美術品の箱を、壁に沿った向きで見た時の幅の半分(額縁の左右の端)
			// ※ 箱はワールドの x・z にそろっているので、向きの x・z の分だけ足し合わせる
			//    壁の向きで測るので、体が斜めでも、持って回っても、幅は変わらない
			//    大きさが分からない物(デバッグで足した物)は、決まった幅
			float artHalfWidth = std::fabs(side.x) * art.halfSize.x + std::fabs(side.z) * art.halfSize.z;
			// 持っている間は、絵を小さくした分だけ、手を閉じる(絵の左右の端をつかんだまま)
			if (isHolding && !m_heldPartList.empty()) artHalfWidth *= m_heldScale;
			const float spread = (artHalfWidth > 0.0f)
				? artHalfWidth + parameter.armGripEdgeOffset
				: parameter.armGripSpread;

			// 絵の真ん中: 手を伸ばす間は壁の絵、持っている間は体の前の絵
			// 持っている間は、絵と一緒に「正面」と「手を開く向き」も体が回った分だけ回す
			// ※ 持ち始めの 1 フレーム(まだ置物を受け取っていない)は、壁の絵のまま
			Vector3 artCenter = art.position;
			if (isHolding && !m_heldPartList.empty())
			{
				artCenter = m_heldCenter;
				m_holdTurn.Apply3x3(front);
				m_holdTurn.Apply3x3(side);
			}

			// 掴むところを絵の面より少し手前にする
			const Vector3 gripCenter = artCenter + front * parameter.armGripFront;

			// 腕ごとに、肩が手を開く向きの側にあれば +1、反対なら -1
			// ※ モデルを変換する時に左右が反転していることがあるので、骨の名前ではなく、実際の位置で決める
			auto calcSide = [&](const TwoBoneIK& ik)
			{
				return (ik.GetShoulderWorldPosition() - bodyPosition).Dot(side) >= 0.0f ? 1.0f : -1.0f;
			};

			// ワールド → モデルの空間へ直す逆行列(両腕で使い回すので、1 回だけ作る)
			Matrix inverseWorld;
			inverseWorld.Inverse(m_modelRender.GetModel().GetWorldMatrix());

			// 肩がある側へ手を開き、ひじも同じ側の外へ向ける
			auto applyArm = [&](TwoBoneIK& ik)
			{
				if (!ik.IsValid()) return;
				const float sign = calcSide(ik);
				// ひじを向けたい向き(ポール): 体の向きで見た向きをワールドへ直す
				const Vector3& pole = parameter.armPole;
				const Vector3 worldPole = right * (pole.x * sign) + Vector3::AxisY * pole.y + forward * pole.z;
				ik.Apply(inverseWorld, gripCenter + side * (spread * sign), worldPole, weight);

				// 手首の向き: 指先は絵の正面の逆(壁の方)、親指側は上
				// → 手のひらが額縁の横の面に当たって、両側からはさんでつかむ形になる
				ik.ApplyHandRotation(inverseWorld, front * -1.0f, Vector3::AxisY, weight);
			};

			// 絵の左右へ伸ばす
			applyArm(m_leftArmIK);
			applyArm(m_rightArmIK);
		}


		void EnemyBase::SetHidePointList(const std::vector<stage::HidePoint>& hidePointList)
		{
			// 警戒モードが出来るまで保持
			m_hidePointList = hidePointList;

			// すでに警戒モードがあれば(Start の後に呼ばれた時)、すぐ渡す
			if (m_alertMode)
			{
				m_alertMode->SetHidePointList(hidePointList);
			}
		}


		void EnemyBase::StartAlert()
		{
			if (m_alertMode == nullptr) return;

			m_alertMode->StartAlert();
		}


		void EnemyBase::EndAlert()
		{
			if (m_alertMode == nullptr) return;

			m_alertMode->EndAlert();
		}


		void EnemyBase::HearShutterSound(const Vector3& soundPosition, const bool isPhotographed)
		{
			// 見つけた後は、主人公を追いかけるだけ。警備員に追われている時は、見に行かない
			if (m_isFound || m_isWanted || m_alertMode == nullptr) return;

			// 遠くの音は聞こえない
			const Vector3 toSound = soundPosition - m_transform.GetWorldPosition();
			const float hearDistance = m_enemyParameter.Get().hearDistance;
			if (toSound.LengthSq() > hearDistance * hearDistance) return;

			// 自分を撮ったらしき主人公を覚えておく(画面には出さない)
			if (isPhotographed) m_isPlayerMarked = true;
			// 音がした所へ、歩いて見に行く
			m_alertMode->StartInvestigate(soundPosition);
		}


		void EnemyBase::UpdateChase(const EnemyParameter& parameter, const float deltaTime)
		{
			if (m_player == nullptr) return;

			EnemyStateMachine* stateMachine = GetEnemyStateMachine();
			const Vector3& playerPosition = m_player->GetTransform().GetWorldPosition();

			// 追いかけている間は、主人公がカメラを構えていなくても見える(物陰に隠れると見えない)
			LookAtPlayer(parameter.vision, deltaTime);
			if (m_vision.IsSeeing())
			{
				m_lostTimer = 0.0f;
				m_lastSeenPosition = playerPosition;
			}
			else
			{
				m_lostTimer += deltaTime;
			}

			// 見えなくなってすぐは、まだ主人公の方へ向かう(角を曲がった直後なども、だいたいの見当で追う)
			stateMachine->SetFoundTarget(playerPosition);

			// つかまえた後は、そのまま(ゲームオーバーになる)
			if (stateMachine->IsCaught()) return;

			// 主人公までの道順を、決まった間かくで求め直す(主人公は動くので。毎フレームは重いので求めない)
			m_chaseRepathTimer -= deltaTime;
			if (m_chaseRepathTimer <= 0.0f)
			{
				m_chaseRepathTimer = parameter.foundRepathInterval;
				stateMachine->MoveTo(playerPosition);
			}

			// しばらく見えなかったら、見失う(見えている間は、ずっと追いかける)
			if (m_lostTimer >= parameter.loseSightTime)
			{
				LoseSight();
			}
		}


		void EnemyBase::LoseSight()
		{
			if (!m_isFound) return;

			m_isFound = false;
			m_vision.Reset();
			GetEnemyStateMachine()->EndFound();

			// 前に見失った所の近くで、また見失ったか
			const float sameLostDistance = m_enemyParameter.Get().sameLostDistance;
			const Vector3 toPrevLost = m_lastSeenPosition - m_prevLostPosition;
			const bool isSameArea = m_hasLostBefore && toPrevLost.LengthSq() <= sameLostDistance * sameLostDistance;
			m_prevLostPosition = m_lastSeenPosition;
			m_hasLostBefore = true;

			// ※ マークはそのまま(またカメラを構えた所が見えたら、すぐ見つける)
			if (m_alertMode == nullptr) return;
			if (isSameArea)
			{
				// 同じ所でまた見失った: このあたりに隠れているはずなので、近くの隠れ場所を探し回る
				m_alertMode->StartSearchAround(m_lastSeenPosition);
			}
			else
			{
				// 最後に見た所へ歩いて行って、見回す(見回し終わったら、いつもの動きに戻る)
				m_alertMode->StartInvestigate(m_lastSeenPosition);
			}
		}


		void EnemyBase::GiveUpChase()
		{
			if (!m_isFound || m_characterStateMachine == nullptr) return;

			// 見つけたステートをやめる(見失った時と違って、調べには行かない)
			m_isFound = false;
			m_lostTimer = 0.0f;
			m_vision.Reset();
			EnemyStateMachine* stateMachine = GetEnemyStateMachine();
			stateMachine->EndFound();
			stateMachine->StopPathFollow();

			// しばらく主人公を見ない(マークしていると、見えた瞬間にまた見つけてしまうので)
			m_giveUpTimer = m_enemyParameter.Get().giveUpTime;

			// 盗みの続きに戻る(盗んでいた美術品へ向かい直す。手に持っていた絵はしまう)
			if (m_destinationMode) m_destinationMode->Resume();
		}


		void EnemyBase::NotifyLeanShot(const Vector3& pillarPosition)
		{
			// 柱から遠ければ気にしない
			const EnemyParameter& parameter = m_enemyParameter.Get();
			const Vector3 toPillar = pillarPosition - m_transform.GetWorldPosition();
			if (toPillar.LengthSq() > parameter.pillarWaryDistance * parameter.pillarWaryDistance) return;

			// しばらく気を付ける(主人公に早く気づく)
			m_waryTimer = parameter.waryTime;
		}


		void EnemyBase::StartFound()
		{
			if (m_isFound || m_characterStateMachine == nullptr) return;

			m_isFound = true;
			// 追いかけ始め(今は見えているので、ここが最後に見た所)
			m_lostTimer = 0.0f;
			// すぐに主人公までの道順を求める
			m_chaseRepathTimer = 0.0f;
			if (m_player) m_lastSeenPosition = m_player->GetTransform().GetWorldPosition();
			// 警戒・盗み・今の道順は全部やめる(この後は、主人公までの道順で動かす)
			EndAlert();
			EnemyStateMachine* stateMachine = GetEnemyStateMachine();
			stateMachine->SetStealing(false);
			stateMachine->StopPathFollow();
			// 追いかける時はふらつかずに、まっすぐ道順をたどる
			stateMachine->SetWanderSetting(ai::WanderSetting());
			if (m_player) stateMachine->SetFoundTarget(m_player->GetTransform().GetWorldPosition());
			stateMachine->StartFound();
		}


		bool EnemyBase::IsCaught()
		{
			if (!m_isFound || m_characterStateMachine == nullptr) return false;
			return GetEnemyStateMachine()->IsCaught();
		}


		bool EnemyBase::GetHead(Vector3& outPosition, Vector3& outForward)
		{
			return mission::CalcHead(m_modelRender, m_headBoneNo, GetParameter().headForwardLocal, outPosition, outForward);
		}


		const ModelData& EnemyBase::GetModelData(const EnemyType type)
		{
			return *ENEMY_MODEL_DATA_LIST[static_cast<int>(type)];
		}


		const char* EnemyBase::GetParameterPath(const EnemyType type)
		{
			return PARAMETER_JSON_LIST[static_cast<int>(type)];
		}


		void EnemyBase::UpdateVision(const ai::VisionSetting& setting, const float deltaTime)
		{
			// 主人公が nullptr なら処理しない
			if (m_player == nullptr) return;

			// 主人公がカメラを構えていない時と、警備員に守られて追いかけるのをあきらめた後しばらくは、見つからない
			// (見えていた時間も 0 に戻す)
			// 証拠写真が警備員に渡った後も、逃げ場を探してうろうろするだけで、主人公は見ない
			if (!m_player->CanBeFound() || m_giveUpTimer > 0.0f || m_isWanted)
			{
				m_vision.Reset();
				return;
			}

			// 調べに来ている間(音がした所・見失った所)と、気を付けている間(柱からのぞいて撮られた)は、早く気づく
			const EnemyParameter& parameter = m_enemyParameter.Get();
			ai::VisionSetting lookSetting = setting;
			if (GetEnemyStateMachine()->IsInvestigating() || m_waryTimer > 0.0f)
			{
				lookSetting.noticeTime *= parameter.investigateNoticeRate;
			}
			// 警報が鳴っている間は、警戒度が上がる(早く・遠くから気づく)
			if (m_isAlarm)
			{
				lookSetting.noticeTime *= parameter.alarmNoticeRate;
				lookSetting.viewDistance *= parameter.alarmViewDistanceRate;
			}

			const bool isNoticed = LookAtPlayer(lookSetting, deltaTime);

			// 見えている時間が気づく時間を超えたら、見つけた(追いかける)
			// マークしている主人公(前に撮った)なら、見えたらすぐ見つける
			if (isNoticed || (m_isPlayerMarked && m_vision.IsSeeing()))
			{
				StartFound();
			}
		}


		Vector3 EnemyBase::GetVisionForward()
		{
			// 体の向き(回転は Y 軸だけで、回転 0 の時 Z+ が正面)
			Vector3 forward = Vector3::Front;
			m_transform.GetWorldRotation().Apply(forward);

			// 周りを見回している間だけ、顔の向きを使う(見つけて追いかけている間は、体の向き)
			if (m_isFound || m_characterStateMachine == nullptr) return forward;
			EnemyStateMachine* stateMachine = GetEnemyStateMachine();

			// 警戒中に、立ち止まって見回しているか(隠れ場所などへ歩いている間は、見回さないので体の向き)
			const bool isAlertLooking = stateMachine->IsEqualState(EnemyAlertState::ID());
			// 盗んだ後に、キョロキョロしているか
			// ※ 警戒した時は、目的地モードの段階が止まったまま残るので、今も盗んでいる途中かも見る
			const bool isStealLooking = m_destinationMode && m_destinationMode->IsLookingAround()
				&& !stateMachine->IsAlert() && stateMachine->IsStealing();
			if (!isAlertLooking && !isStealLooking) return forward;

			// ※ 骨の行列は前のフレームの物(アニメーションの更新は、視線の判定より後)。1 フレームのずれなので気にしない
			Vector3 headPosition;
			Vector3 headForward;
			if (!GetHead(headPosition, headForward)) return forward;

			// 左右の向きだけ使う(真上・真下を向いて向きが決まらない時は、体の向き)
			headForward.y = 0.0f;
			if (headForward.LengthSq() < MIN_HEAD_FORWARD_LENGTH_SQ) return forward;
			headForward.Normalize();
			return headForward;
		}


		bool EnemyBase::LookAtPlayer(const ai::VisionSetting& setting, const float deltaTime)
		{
			if (m_player == nullptr) return false;

			m_vision.SetSetting(setting);

			// 目の位置
			Vector3 eyePosition = m_transform.GetWorldPosition();
			eyePosition.y += setting.eyeHeight;

			// 前の向き(ふだんは体の向き。周りを見回している間は顔の向き)
			const Vector3 forward = GetVisionForward();

			// 主人公の足元と、どの高さを見るか(頭・胸・ひざは、この高さから決める)
			// ※ 主人公がしゃがむと低くなる(低い物の陰に入ると、線がさえぎられて見えなくなる)
			const Vector3& targetFootPosition = m_player->GetTransform().GetWorldPosition();
			const float targetHeight = m_player->GetVisionTargetHeight(setting.targetHeight);

			return m_vision.Update(deltaTime, eyePosition, forward, targetFootPosition, targetHeight,
				GetCollisionObject(), m_player->GetCollisionObject(), m_player->GetNoticeScale());
		}


		Vector3 EnemyBase::GetFocusPosition() const
		{
			// ワールド座標を取得して、Y座標にピントの高さを足す
			const Vector3& worldPos = m_transform.GetWorldPosition();

			// ピントを合わせる位置を返す
			return Vector3(worldPos.x, worldPos.y + m_focusHeight, worldPos.z);
		}


		float EnemyBase::GetFootstepStride() const
		{
			return ENEMY_FOOTSTEP_STRIDE;
		}


		bool EnemyBase::CanPlayFootstep() const
		{
			if (m_player == nullptr) return false;

			const Vector3 diff = m_player->GetTransform().GetWorldPosition() - m_transform.GetWorldPosition();
			return diff.LengthSq() < ENEMY_FOOTSTEP_HEAR_DISTANCE * ENEMY_FOOTSTEP_HEAR_DISTANCE;
		}
	}
}
