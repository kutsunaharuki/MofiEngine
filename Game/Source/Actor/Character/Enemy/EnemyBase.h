/**
 * @file EnemyBase.h
 * @brief 敵の親となるクラス
 */
#pragma once
#include "Source/Core/TransformNode.h"
#include "Source/Camera/PhotoSubject.h"
#include "Source/Actor/Character/CharacterBase.h"
#include <cstdint>
#include <memory>
#include <vector>
#include "Source/Stage/HidePoint.h"
#include "Source/Util/ParameterManager.h"
#include "Source/Util/WorldTime.h"
#include "Object/EnemyParameter.h"
#include "Source/AI/Vision.h"
#include "Source/Util/Curve.h"
#include "Source/Actor/Character/IK/TwoBoneIK.h"


namespace app
{
	namespace ai
	{
		/** 前方宣言 */
		class NavGrid;
		class Pathfinder;
	}


	namespace actor
	{
		/** 前方宣言 */
		class EnemyStateMachine;
		class EnemyDestinationMode;
		class EnemyAlertMode;
		class StageObject;


		/**
		 * @brief 敵の親となるクラス
		 * @details 敵の種類でモデルとパラメーターを切り替える
		 * @details 今回は多重継承でCharacterBase と IPhotoSubject を継承している(IPhotoSubjectがインターフェースなので安全)
		 */
		class EnemyBase : public CharacterBase, public camera::IPhotoSubject
		{
		public:
			// 敵の種類
			enum class EnemyType : uint8_t
			{
				BigMan,   // 大男
				RatMan,   // ねずみ男
				Max       // 最大数
			};


			// 敵のアニメーション
			enum class EnemyAnimation : uint8_t
			{
				Idle,      // 待機
				Walk,      // 歩く
				Alert,     // 警戒
				Steal,     // 盗む
				Point,     // 主人公を指さす(見つけた時)
				Pocket,    // 盗んだ絵をポケットにしまう(1 回だけ)
				LookAround,// 盗んで振り向いた後に、周りをキョロキョロする(1 回だけ)
				Arrested,  // 警備員に捕まる(手を上げて、ひざをつき、手錠をかけられる。1 回だけ)
				ArrestedIdle, // 捕まった形(手は背中)のまま立つ
				ArrestedWalk, // 捕まった形(手は背中)のまま歩く
				Max        // 最大数
			};


		public:
			explicit EnemyBase(EnemyType type);
			~EnemyBase() override;

			/** 初期化処理 */
			bool Start() override;
			/** 更新処理 */
			void Update() override;
			/** 時間の倍率(スローモーションで遅くなる) */
			float GetTimeScale() const override { return util::WorldTime::GetScale(); }


		protected:
			/** 足音を 1 回鳴らすまでに歩く長さ */
			float GetFootstepStride() const override;
			/** 主人公の近くにいる時だけ、足音を鳴らす(遠くの悪党の足音まで聞こえるとうるさいので) */
			bool CanPlayFootstep() const override;


		public:
			/**
			 * @brief 敵の種類を取得
			 * @return 敵の種類
			 */
			EnemyType GetEnemyType() const { return m_enemyType; }
			
			/**
			 * @brief 敵に被写体のピントを合わせる位置を取得
			 * @return 被写体のピントを合わせる位置(定義した場所で体の中心や顔のあたりの位置が変わる)
			 */
			Vector3 GetFocusPosition() const override;
			/**
			 * @brief 敵の当たり判定を取得(レイが敵のキャラクターコントローラーに当たったかを比べる)
			 * @return キャラクターコントローラーの当たり判定
			 */
			const btCollisionObject* GetSubjectCollisionObject() const override { return GetCollisionObject(); }

			/**
			 * @brief 敵のステートマシンを取得
			 * @return 敵のステートマシン
			 * @detalis 敵のステートマシンは CharacterStateMachine が所持しているので変換して返す
			 */
			EnemyStateMachine* GetEnemyStateMachine();

			/**
			 * @brief 調整パラメーターを取得
			 * @return 調整パラメーター(JSON が変わっていれば、読み直してから返す)
			 * @details Get() が読み直しで中身を書き換えるので、const 関数にはできない
			 */
			const EnemyParameter& GetParameter() { return m_enemyParameter.Get(); }

			/**
			 * @brief 経路探索に使うものを設定
			 * @param pathfinder 道順を求める
			 * @parma navGrid 地図
			 */
			void SetNavigation(const ai::Pathfinder* pathfinder, const ai::NavGrid* navGrid);
			/**
			 * @brief 盗みに行く美術品の一覧を設定
			 * @param targetList 美術品の一覧(位置と大きさ)
			 * @details Start より前に呼んでも、後に呼んでもよい(目的地モードは Start で作られるので、それまでは預かっておく)
			 */
			void SetTargetList(const std::vector<StealTarget>& targetList);
			/**
			 * @brief 盗んだ絵の位置を受け取る
			 * @param outPosition 盗んだ絵の位置
			 * @return 盗んだばかりなら true
			 * @details 1 回受け取ると消える。EnemyController が毎フレーム聞く
			 */
			bool StolenTarget(Vector3& outPosition);
			/**
			 * @brief 美術品を1つ一覧から外す(ほかの悪党が盗んだ時)
			 * @param position 外す美術品の位置
			 */
			void RemoveTarget(const Vector3& position);
			/**
			 * @brief 美術品を1つ一覧に足す(捕まった悪党から取り戻した絵が、壁に戻った時)
			 * @param target 足す美術品
			 * @details 今の動きはそのまま
			 */
			void AddTarget(const StealTarget& target);
			/**
			 * @brief 持ち出した絵の枚数を受け取る
			 * @return 非常口に着いたばかりなら、運び出した枚数(それ以外は 0)
			 * @details 1 回受け取ると 0 に戻る。EnemyController が毎フレーム聞く
			 */
			int EscapedWithArt();
			/**
			 * @brief 盗んだ絵を手に持っているか(壁から取ってから、ポンとしまい終わるまで)
			 * @return 持っていれば true
			 */
			bool IsHoldingArt() const { return m_destinationMode && m_destinationMode->IsHolding(); }
			/**
			 * @brief 盗み終わって、客のふりで出口へ歩いているか
			 * @return 歩いていれば true(警備員に止められている間も true)
			 */
			bool IsLeaving() const { return m_destinationMode && m_destinationMode->IsLeaving(); }
			/**
			 * @brief 出口に着いて、外に出たか
			 * @return 外に出ていれば true
			 */
			bool IsExited() const { return m_destinationMode && m_destinationMode->IsExited(); }
			/**
			 * @brief 警備員に止められているかを設定(出口へ向かっている間だけ効く)
			 * @param isHeld 止められているなら true
			 */
			void SetHeld(const bool isHeld) { if (m_destinationMode) m_destinationMode->SetHeld(isHeld); }
			/**
			 * @brief 出ていく出口の位置を設定
			 * @param position 出口(ドア)の館内側の前
			 * @details Start より前に呼んでもよい(目的地モードを作った時に渡す)
			 */
			void SetLeavePosition(const Vector3& position);
			/**
			 * @brief しまった絵を持っているか(しまってから、非常口に着くまで)
			 * @return 1 枚でもしまっていれば true
			 */
			bool IsStowedArt() const { return m_destinationMode && m_destinationMode->IsStowed(); }
			/**
			 * @brief 警報が鳴っているかを設定(鳴っている間は、主人公に早く・遠くから気づく)
			 * @param isAlarm 鳴っていれば true
			 */
			void SetAlarm(const bool isAlarm) { m_isAlarm = isAlarm; }
			/**
			 * @brief 警備員の位置の一覧を設定(盗んだ後に、警備員から遠い所へ逃げるのに使う)
			 * @param guardPositionList 出ている警備員の足の位置
			 * @details EnemyController が毎フレーム渡す(Start 前は何もしない)
			 */
			void SetGuardPositionList(const std::vector<Vector3>& guardPositionList);
			/**
			 * @brief 警備員に守られて、主人公を追いかけるのをあきらめる
			 * @details 見つけたステートをやめて、盗みの続きに戻る(見失った時と違って、調べには行かない)。
			 *          giveUpTime の間は主人公を見ない(マークしていても、すぐには見つけ直さない)。
			 *          追いかけていない時・Start 前に呼ばれた時は何もしない
			 */
			void GiveUpChase();
			/**
			 * @brief 証拠写真が警備員に渡って、追われる身になる
			 * @details 盗み・警戒・主人公を追いかけるのを全部やめて、館の中をうろうろする(主人公のことはもう見ない)。
			 *          Start 前・もう追われている時は何もしない
			 */
			void SetWanted();
			/**
			 * @brief 警備員に追いつかれた(その場で止まる。盗み・道順・持っている絵は全部やめる)
			 * @details 主人公や警報にも反応しなくなる。この後 StartCuff → StartEscort → SetArrested の順に呼ぶ
			 */
			void SetCaptured();
			/**
			 * @brief 警備員に追いつかれたか(非常口で消えた後も true)
			 * @return 追いつかれていれば true
			 */
			bool IsCaptured() const { return m_isCaptured; }
			/**
			 * @brief 捕まった時に向く方向を設定
			 * @param direction 向く方向(警備員に背中を向ける)
			 */
			void SetArrestDirection(const Vector3& direction);
			/**
			 * @brief 捕まるアニメーションを始める(警備員の捕まえるアニメーションと同時に呼ぶ)
			 */
			void StartCuff();
			/**
			 * @brief 警備員と一緒に、非常口へ歩き始める
			 * @param exitPosition 非常口の前の位置
			 */
			void StartEscort(const Vector3& exitPosition);
			/**
			 * @brief 非常口に着いたか
			 * @return 着いていれば true
			 */
			bool IsEscortArrived() const { return m_isEscortArrived; }
			/**
			 * @brief 警備員に捕まった(館の中からいなくなる。この後は更新も描画もしない)
			 * @details 持っている絵を壁に戻すのは EnemyController(EnemyController::Arrest から呼ぶ)
			 */
			void SetArrested();
			/**
			 * @brief 警備員に捕まったか
			 * @return 捕まっていれば true
			 */
			bool IsArrested() const { return m_isArrested; }
			/**
			 * @brief 盗んでよいかを設定
			 * @param isAllowed 盗んでよいなら true
			 * @details Start より前に呼んでもよい(目的地モードを作った時に渡す)
			 */
			void SetStealAllowed(const bool isAllowed);
			/**
			 * @brief 持っている絵(盗んだ時の位置と大きさ)を取得
			 * @param outTarget 持っている絵
			 * @return 持っていれば true
			 */
			bool GetHeldTarget(StealTarget& outTarget) const;
			/**
			 * @brief 捕まった悪党の代わりに、新しい悪党として出直す(同じ種類が、最初に出てくる場所から)
			 * @details 持っている絵は手から離す(壁に戻すのは EnemyController)。盗み・警戒・追いかけるのをやめて、
			 *          主人公をマークしたことも忘れる。美術品の一覧は、呼んだ後に EnemyController が渡し直す
			 */
			void Respawn();
			/**
			 * @brief 出てきた場所を取得
			 * @return 出てきた場所(spawnAtRandomExit なら、選ばれた非常口)
			 */
			const Vector3& GetSpawnPosition() const { return m_spawnPosition; }
			/**
			 * @brief 盗んだ絵を両手で持ち始める(壁から手の所へ動かす)
			 * @param partList 盗んだ絵の置物のまとまり(絵と額縁など。空なら何もしない)
			 * @param center まとまりの真ん中(ここを体の前の持つ所 holdPosition へ動かす)
			 */
			void HoldArt(const std::vector<StageObject*>& partList, const Vector3& center);
			/**
			 * @brief 隠れ場所の一覧を設定
			 * @param hidePointList 隠れ場所の一覧
			 * @details 警戒モードができるまで預かっておく。警戒モードができたらすぐ渡す
			 */
			void SetHidePointList(const std::vector<stage::HidePoint>& hidePointList);
			/**
			 * @brief 隠れ場所の一覧を取得
			 * @return 隠れ場所の一覧
			 */
			const std::vector<stage::HidePoint>& GetHidePointList() const { return m_hidePointList; }

			/**
			 * @brief 目的地モードを取得(デバッグ表示用)
			 * @return 目的地モード(Start 前は nullptr)
			 */
			const EnemyDestinationMode* GetDestinationMode() const { return m_destinationMode.get(); }
			/**
			 * @brief 警戒モードを取得(デバッグ表示用)
			 * @return 警戒モード(Start 前は nullptr)
			 */
			const EnemyAlertMode* GetAlertMode() const { return m_alertMode.get(); }
			/**
			 * @brief 警戒を開始
			 * @details Start 前に呼ばれた時は何もしない
			 */
			void StartAlert();
			/**
			 * @brief 警戒をやめる
			 * @details 警戒していない時・Start 前に呼ばれた時は何もしない
			 */
			void EndAlert();
			/**
			 * @brief シャッター音を聞いて、音がした所へ見に行く
			 * @param soundPosition 音がした所(撮った時の主人公の位置)
			 * @param isPhotographed 自分が撮られたか(撮られた時だけ、主人公をマークする)
			 * @details 音がした所が hearDistance より遠ければ、聞こえない(何もしない)。
			 *          マークすると、次にカメラを構えた所が見えたら、すぐ見つける。
			 *          歩いて向かい、着いたら少し見回して、いつもの動きに戻る。見つけた後・Start 前に呼ばれた時は何もしない
			 */
			void HearShutterSound(const Vector3& soundPosition, const bool isPhotographed);
			/**
			 * @brief 主人公をマークしているか(撮られたことがあるか。画面には出さない)
			 * @return マークしていれば true
			 */
			bool IsPlayerMarked() const { return m_isPlayerMarked; }
			/**
			 * @brief 主人公を見つけた(見つけたステートになり、主人公の方へ走っていく)
			 * @details 警戒・盗み・道順はやめる。一度見つけたら、もどらない。Start 前に呼ばれた時は何もしない
			 */
			void StartFound();
			/**
			 * @brief 主人公を見つけたか
			 * @return 見つけたなら true
			 */
			bool IsFound() const { return m_isFound; }
			/**
			 * @brief 主人公のところまで走り終わったか
			 * @return 走り終わったなら true
			 */
			bool IsCaught();
			/**
			 * @brief 見る相手(主人公)を設定
			 * @param player 主人公
			 */
			void SetPlayer(const CharacterBase* player) { m_player = player; }
			/**
			 * @brief 視線(デバッグ表示用)
			 * @return ビジョン
			 */
			const ai::Vision& GetVision() const { return m_vision; }
			/**
			 * @brief 視線の前の向きを取得(見えるかの判定と、デバッグ表示の両方で使う)
			 * @return 前の向き(水平。長さ 1)
			 * @details ふだんは体の向き。周りを見回している間(盗んだ後のキョロキョロ・警戒中に立ち止まっている時)だけ、
			 *          顔の向き(頭の骨)に合わせて動く
			 */
			Vector3 GetVisionForward();


		public:
			/**
			 * @brief 頭の位置と顔の前の向きを取得
			 * @param outPosition 頭の位置(ワールド)
			 * @param outForward 顔の前の向き(長さ 1)
			 * @return 頭のボーンが見つかっていれば true
			 */
			bool GetHead(Vector3& outPosition, Vector3& outForward);
			/**
			 * @brief 悪党の種類のモデルデータを取得
			 * @param type 悪党の種類
			 * @return モデルデータ
			 */
			static const ModelData& GetModelData(const EnemyType type);
			/**
			 * @brief悪党の種類のパラメーターの JSON パスを取得
			 * @param type 悪党の種類
			 * @return JSON のパス
			 */
			static const char* GetParameterPath(const EnemyType type);


		private:
			/**
			 * @brief 今していることを全部やめる(盗み・警戒・追いかける・道順。持っている絵は手から離す)
			 * @details 主人公をマークしたことや、覚えていた絵も忘れる
			 */
			void StopAllAction();
			/**
			 * @brief 捕まった後の処理(連れていかれる間は、非常口まで歩く)
			 * @param deltaTime 経過時間
			 */
			void UpdateCaptured(const float deltaTime);
			/**
			 * @brief 視線の更新
			 * @param setting ビジョンの構造体
			 * @param deltaTime 計測時間(秒)
			 */
			void UpdateVision(const ai::VisionSetting& setting, const float deltaTime);
			/**
			 * @brief 主人公の方を見る(目から主人公へ線を引いて、見えているかを調べる)
			 * @param setting 目の設定
			 * @param deltaTime 経過時間
			 * @return 気づいたフレームだけ true(見えているかは m_vision.IsSeeing())
			 * @details カメラを構えているかは見ない(呼ぶ前に決める)
			 */
			bool LookAtPlayer(const ai::VisionSetting& setting, const float deltaTime);
			/**
			 * @brief 主人公を追いかけている間の処理(見えなくなったら見失う)
			 * @param parameter 敵のパラメーター
			 * @param deltaTime 経過時間
			 */
			void UpdateChase(const EnemyParameter& parameter, const float deltaTime);
			/**
			 * @brief 主人公を見失った(見つけたステートをやめて、最後に見た所を調べに行く)
			 */
			void LoseSight();
			/**
			 * @brief 持っている絵を体の前(holdPosition)に置く
			 * @param parameter パラメーター
			 * @param deltaTime 経過時間
			 * @details 体の位置と向きだけで決める(手の位置は見ない)。UpdateArmIK より先に呼ぶ
			 */
			void UpdateHeldArt(const EnemyParameter& parameter, const float deltaTime);
			/**
			 * @brief 腕のIKを更新(手を伸ばす間は壁の絵、持っている間は持っている絵の左右の端へ両手を向ける)
			 * @param parameter パラメーター
			 * @param deltaTime 経過時間
			 * @details ModelRender の更新と UpdateHeldArt の後に呼ぶ(アニメーションが骨を入れた後に、上から曲げ直す)
			 */
			void UpdateArmIK(const EnemyParameter& parameter, const float deltaTime);


		private:
			/** 敵の種類 */
			EnemyType m_enemyType;
			/** 敵のパラメーター情報 */
			util::Parameter<EnemyParameter> m_enemyParameter;
			/** ピントを合わせる高さ */
			float m_focusHeight;

			/** 道順を求める */
			const ai::Pathfinder* m_pathfinder;
			/** 地図 */
			const ai::NavGrid* m_navGrid;

			/** 視線 */
			ai::Vision m_vision;
			/** 見る相手(主人公) */
			const CharacterBase* m_player;

			/**
			 * 目的地モード(美術品を盗みに行く頭)
			 * ※ ステートマシンを借りるので、ステートマシン(CharacterBase が持つ)より先に消える必要がある。
			 *    派生クラスのメンバーは基底クラスより先に消えるので大丈夫
			 */
			std::unique_ptr<EnemyDestinationMode> m_destinationMode;
			/** 盗んでよいか(目的地モードを作る前に設定された時のために持っておく) */
			bool m_isStealAllowed;
			/** 出ていく出口の位置(目的地モードを作る前に設定された時のために持っておく) */
			Vector3 m_leavePosition;
			/** 出ていく出口の位置が設定されているか */
			bool m_hasLeavePosition;
			/** 出てきた場所(spawnAtRandomExit なら、選ばれた非常口。逃げる先にもなる) */
			Vector3 m_spawnPosition;
			/**
			 * 警戒モード(隠れていそうな位置や以前隠れていた場所などを見て回る頭)
			 * ※ 目的地モードと同様にステートマシンより先に消える必要がある
			 */
			std::unique_ptr<EnemyAlertMode> m_alertMode;
			
			/** 美術品の位置の一覧(目的地モードができるまで預かる) */
			std::vector<StealTarget> m_targetList;
			/** 隠れ場所の一覧(警戒モードができるまで預かる) */
			std::vector<stage::HidePoint> m_hidePointList;

			/** 頭のボーンの番号(それ以外は -1) */
			int m_headBoneNo;
			
			
			/** 持っている絵の置物 1 つ分(ステージの物を借りる) */
			struct HeldPart
			{
				/** 置物 */
				StageObject* object;
				/** 掴んだ時の行列(壁に掛かっていた所) */
				Matrix startMatrix;
			};
			/** 持っている絵の置物のまとまり(絵と額縁など。持っていなければ空) */
			std::vector<HeldPart> m_heldPartList;
			/** 左腕・右腕のIK */
			TwoBoneIK m_leftArmIK;
			TwoBoneIK m_rightArmIK;
			/** 手を絵に伸ばす強さ */
			util::FloatCurve m_reachCurve;
			/** 壁から手へ動かす割合(0 → 1。初めと終わりをゆっくり) */
			util::FloatCurve m_holdCurve;
			/** 前のフレームで手を伸ばしていたか */
			bool m_wasReaching;

			/** 掴んだ時の絵(まとまり)の中心位置 */
			Vector3 m_holdStartCenter;
			/** 掴んだ時の体の回転(場合によっては絵も回す) */
			Quaternion m_holdBodyRotation;
			/** 今の絵(まとまり)の真ん中の位置(UpdateHeldArt で決めて、UpdateArmIK で手を合わせる) */
			Vector3 m_heldCenter;
			/** 今の絵の大きさ(1 で壁の時のまま。UpdateHeldArt で決めて、UpdateArmIK で手を開く幅に使う) */
			float m_heldScale;
			/** 掴んだ時の向きから今の向きへの回転(絵と一緒に、手を開く向き・指先の向きも回す) */
			Matrix m_holdTurn;

			/** 主人公を見つけたか */
			bool m_isFound;
			/** 主人公をマークしているか(撮られたことがある。次にカメラを構えた所が見えたら、すぐ見つける) */
			bool m_isPlayerMarked;
			/** 追いかけている主人公が見えなくなってからの時間(秒) */
			float m_lostTimer;
			/** 最後に主人公が見えた位置(見失ったら、ここを調べに行く) */
			Vector3 m_lastSeenPosition;
			/** 追いかけている間に、主人公までの道順を次に求め直すまでの時間(秒) */
			float m_chaseRepathTimer;
			/** 前に主人公を見失った所(同じ所でまた見失ったら、まわりを探し回る) */
			Vector3 m_prevLostPosition;
			/** 前に主人公を見失ったことがあるか */
			bool m_hasLostBefore;
			/** 警報が鳴っているか(鳴っている間は、主人公に早く・遠くから気づく) */
			bool m_isAlarm;
			/** 追いかけるのをあきらめてから、主人公を見ない残りの時間(秒。警備員に守られた時) */
			float m_giveUpTimer;
			/** 証拠写真が警備員に渡って、追われているか(主人公を見ない) */
			bool m_isWanted;
			/** 警備員に捕まったか(更新も描画もしない) */
			bool m_isArrested;
			/** 警備員に追いつかれたか(自分では動かず、警備員に連れていかれる) */
			bool m_isCaptured;
			/** 連れていかれる非常口の位置 */
			Vector3 m_escortExit;
			/** 非常口に着いたか */
			bool m_isEscortArrived;
			/** 非常口までの道順を、次に求め直すまでの時間(秒。道順が無くなった時だけ使う) */
			float m_escortRepathTimer;
		};
	}
}