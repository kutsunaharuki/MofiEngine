/**
 * @file EnemyParameter.h
 * @brief 敵の調整パラメーター
 * @details 項目は大男もねずみ男も同じ。値は種類ごとの JSON に書く
 *          (BigMan/BigManParameter.json, RatMan/RatManParameter.json)
 */
#pragma once
#include "Source/Util/ParameterManager.h"
#include "Source/Actor/Character/Enemy/EnemyDestinationMode.h"
#include "Source/Actor/Character/Enemy/EnemyAlertMode.h"
#include "Source/AI/Vision.h"


namespace app
{
	namespace actor
	{
		/**
		 * @brief 敵の調整パラメーター
		 */
		struct EnemyParameter
		{
			/** 歩く速さ */
			float moveSpeed;
			/** 警戒時の速さ */
			float alertSpeed;
			/** 盗んだ後に、警備員から逃げる速さ */
			float fleeSpeed;
			/** 逃げる時の歩くアニメーションの速さ(倍) */
			float fleeAnimationSpeed;
			/** ピントを合わせる高さ(足元から) */
			float focusHeight;
			/** 初期位置 */
			Vector3 initialPosition;
			/** 出てくる場所を、非常口の一覧(EnemyExit.json)からランダムに選ぶか(逃げる先も、その非常口になる) */
			bool spawnAtRandomExit;
			/** 初期スケール */
			Vector3 initialScale;
			/** 目的地モードの設定 */
			DestinationModeSetting destinationMode;
			/** 警戒モードの設定 */
			AlertModeSetting alertMode;
			/** ビジョン */
			ai::VisionSetting vision;
			/** 頭のボーンの名前 */
			std::string headBone;
			/** 頭のボーンの中で「顔の前」の向き */
			Vector3 headForwardLocal;
			
			std::string leftHandBone;
			std::string rightHandBone;

			/** 上の腕・下の腕の骨の名前(IK で腕を伸ばす) */
			std::string leftUpperArmBone;
			std::string leftLowerArmBone;
			std::string rightUpperArmBone;
			std::string rightLowerArmBone;
			/** 人さし指・小指の付け根の骨の名前(絵をつかむ時に、手首の向きを合わせる) */
			std::string leftIndexBone;
			std::string leftPinkyBone;
			std::string rightIndexBone;
			std::string rightPinkyBone;

			/** 盗むときに手を絵へ伸ばしきるまでの時間(秒) */
			float armReachTime;
			/** 絵を掴む所 : 絵の真ん中から左右の手のをどれだけ開くか */
			float armGripSpread;
			/** 絵を掴む所 : 絵の面からどれだけ手前か(めり込まないように) */
			float armGripFront;
			/** 絵を掴む所 : 額縁の左右の端から、さらに外(+)・内(-)へずらす量 */
			float armGripEdgeOffset;
			/** ひじを向けたい向き(右腕で、体の向きで見た x:外、y:上、z:前。左腕は x を逆にする) */
			Vector3 armPole;


			/** 盗んだ絵を壁から手へ動かす時間(秒) */
			float holdMoveTime;
			/** 壁から手へ動かす途中で持ち上げる高さ */
			float holdLiftHeight;
			/** 持っている間の絵の真ん中の位置(足元から、体の向きで見た x:右、y:上、z:前)。両手はこの絵の左右の端へ IK で伸ばす */
			Vector3 holdPosition;
			/** 持っている間の絵の大きさ(1 で壁の時のまま)。振り向く間に小さくして、悪党の顔が絵で隠れないようにする */
			float holdScale;


			// 主人公を見つけた時
			/** 見つけてから走り出すまでの時間(秒。「！」を出して、びっくりして止まる) */
			float foundReactTime;
			/** 主人公の方へ走る速さ */
			float foundRunSpeed;
			/** 走る時のアニメーションの速さ(倍。走るアニメーションが無いので、歩くアニメーションを速く回す) */
			float foundRunAnimationSpeed;
			/** 主人公にこれより近づいたら止まる(つかまえた) */
			float foundCatchDistance;
			/** 主人公がこの時間(秒)見えなかったら見失う(最後に見た所を調べに行く) */
			float loseSightTime;
			/** 追いかけている間に、主人公までの道順を求め直す間かく(秒。短いほどよく追うが重い) */
			float foundRepathInterval;
			/** 前に見失った所からこの距離の中で、また見失ったら、まわりの隠れ場所を探し回る */
			float sameLostDistance;

			// シャッター音
			/** シャッター音が聞こえる距離(撮った所から、これより遠いと聞こえない) */
			float hearDistance;
			/** 調べに来ている間(音がした所・見失った所)と、気を付けている間の、気づく時間の倍率(小さいほど早く気づく) */
			float investigateNoticeRate;

			// 柱からのぞいて撮られた時
			/** のぞいて撮られた柱から、この距離の中にいる悪党は気を付けるようになる */
			float pillarWaryDistance;
			/** 気を付けている時間(秒) */
			float waryTime;

			// 警報
			/** 警報が鳴っている間の、気づく時間の倍率(小さいほど早く気づく。調べに来ている間の倍率とも掛け合わせる) */
			float alarmNoticeRate;
			/** 警報が鳴っている間の、見える距離の倍率(大きいほど遠くまで見える) */
			float alarmViewDistanceRate;

			// 警備員に守られた時
			/** 警備員に守られて追いかけるのをあきらめた後、主人公を見ない時間(秒。マークしていても、すぐには見つけ直さない) */
			float giveUpTime;


			EnemyParameter()
				: moveSpeed(150.0f)
				, alertSpeed(200.0f)
				, fleeSpeed(250.0f)
				, fleeAnimationSpeed(1.5f)
				, focusHeight(80.0f)
				, initialPosition(Vector3::Zero)
				, spawnAtRandomExit(false)
				, initialScale(Vector3::One)
				, destinationMode(DestinationModeSetting())
				, alertMode(AlertModeSetting())
				, vision(ai::VisionSetting())
				, headForwardLocal(Vector3(0.0f,0.0f,1.0f))
				, armReachTime(0.8f)
				, armGripSpread(20.0f)
				, armGripFront(8.0f)
				, armGripEdgeOffset(0.0f)
				, armPole(Vector3(0.5f, -1.0f, -0.3f))
				, holdMoveTime(0.4f)
				, holdLiftHeight(20.0f)
				, holdPosition(Vector3(0.0f, 110.0f, 45.0f))
				, holdScale(0.5f)
				, foundReactTime(0.8f)
				, foundRunSpeed(450.0f)
				, foundRunAnimationSpeed(1.8f)
				, foundCatchDistance(120.0f)
				, loseSightTime(1.0f)
				, foundRepathInterval(0.5f)
				, sameLostDistance(300.0f)
				, hearDistance(800.0f)
				, investigateNoticeRate(0.4f)
				, pillarWaryDistance(600.0f)
				, waryTime(30.0f)
				, alarmNoticeRate(0.5f)
				, alarmViewDistanceRate(1.3f)
				, giveUpTime(5.0f)
			{}

			/**
			 * @brief JSONからパラメーターを読む
			 * @param file パラメーターファイル
			 * @details JSON に書いていない項目は、今の値(初期値)のまま
			 */
			void Read(const util::ParameterFile& file)
			{
				// 基本パラメーター
				moveSpeed = file.GetFloat("moveSpeed", moveSpeed);
				alertSpeed = file.GetFloat("alertSpeed", alertSpeed);
				fleeSpeed = file.GetFloat("fleeSpeed", fleeSpeed);
				fleeAnimationSpeed = file.GetFloat("fleeAnimationSpeed", fleeAnimationSpeed);
				focusHeight = file.GetFloat("focusHeight", focusHeight);
				initialPosition = file.GetVector3("initialPosition", initialPosition);
				spawnAtRandomExit = file.GetBool("spawnAtRandomExit", spawnAtRandomExit);
				initialScale = file.GetVector3("initialScale", initialScale);
				
				// 目的地モード
				destinationMode.wanderAmplitudeDeg = file.GetFloat("wanderAmplitudeDeg", destinationMode.wanderAmplitudeDeg);
				destinationMode.wanderFrequency = file.GetFloat("wanderFrequency", destinationMode.wanderFrequency);
				destinationMode.stealStandDistance = file.GetFloat("stealStandDistance", destinationMode.stealStandDistance);
				destinationMode.stealApproachTime = file.GetFloat("stealApproachTime", destinationMode.stealApproachTime);
				destinationMode.stealGrabTime = file.GetFloat("stealGrabTime", destinationMode.stealGrabTime);
				destinationMode.stealTurnTime = file.GetFloat("stealTurnTime", destinationMode.stealTurnTime);
				destinationMode.stealShowTime = file.GetFloat("stealShowTime", destinationMode.stealShowTime);
				destinationMode.stealLookAroundSpeed = file.GetFloat("stealLookAroundSpeed", destinationMode.stealLookAroundSpeed);
				destinationMode.lookAroundTime = file.GetFloat("lookAroundTime", destinationMode.lookAroundTime);
				destinationMode.detourCheckInterval = file.GetFloat("detourCheckInterval", destinationMode.detourCheckInterval);
				destinationMode.detourChance = file.GetFloat("detourChance", destinationMode.detourChance);
				destinationMode.detourRadiusCell = file.GetInt("detourRadiusCell", destinationMode.detourRadiusCell);
				destinationMode.maxDetourPerTarget = file.GetInt("maxDetourPerTarget", destinationMode.maxDetourPerTarget);
				destinationMode.retryInterval = file.GetFloat("retryInterval", destinationMode.retryInterval);
				destinationMode.stealStowTime = file.GetFloat("stealStowTime", destinationMode.stealStowTime);
				destinationMode.stowShowTime = file.GetFloat("stowShowTime", destinationMode.stowShowTime);
				destinationMode.stowPocketStartTime = file.GetFloat("stowPocketStartTime", destinationMode.stowPocketStartTime);
				destinationMode.stowPocketInTime = file.GetFloat("stowPocketInTime", destinationMode.stowPocketInTime);
				destinationMode.maxCarryCount = file.GetInt("maxCarryCount", destinationMode.maxCarryCount);
				destinationMode.fleeDistanceMin = file.GetFloat("fleeDistanceMin", destinationMode.fleeDistanceMin);
				destinationMode.fleeDistanceMax = file.GetFloat("fleeDistanceMax", destinationMode.fleeDistanceMax);
				// 逃げる所: JSON に無ければ、最初に出てくる場所(非常口の前)
				destinationMode.escapePosition = file.GetVector3("escapePosition", initialPosition);

				// 警戒モード
				alertMode.lookAroundTime = file.GetFloat("alertLookAroundTime", alertMode.lookAroundTime);
				alertMode.retryInterval = file.GetFloat("alertRetryInterval", alertMode.retryInterval);
				alertMode.searchRadius = file.GetFloat("alertSearchRadius", alertMode.searchRadius);
				alertMode.searchPointCount = static_cast<int>(file.GetFloat("alertSearchPointCount", static_cast<float>(alertMode.searchPointCount)));


				// 敵ビジョン(視線)
				vision.viewDistance = file.GetFloat("visionViewDistance", vision.viewDistance);
				vision.frontAngle = file.GetFloat("visionFrontAngle", vision.frontAngle);
				vision.sideAngle = file.GetFloat("visionSideAngle", vision.sideAngle);
				vision.sideRate = file.GetFloat("visionSideRate", vision.sideRate);
				vision.ringCount = static_cast<int>(file.GetFloat("visionRingCount", static_cast<float>(vision.ringCount)));
				vision.farRate = file.GetFloat("visionFarRate", vision.farRate);
				vision.eyeHeight = file.GetFloat("visionEyeHeight", vision.eyeHeight);
				vision.targetHeight = file.GetFloat("visionTargetHeight", vision.targetHeight);
				vision.noticeTime = file.GetFloat("visionNoticeTime", vision.noticeTime);

				// 頭(顔)のボーンの名前と向き
				headBone = file.GetString("headBone", headBone);
				headForwardLocal = file.GetVector3("headForwardLocal", headForwardLocal);

				// 手のボーンの名前(見本の絵で、絵画を持たせる)
				leftHandBone = file.GetString("leftHandBone", leftHandBone);
				rightHandBone = file.GetString("rightHandBone", rightHandBone);

				// IK で伸ばす腕の骨と伸ばし方
				leftUpperArmBone = file.GetString("leftUpperArmBone", leftUpperArmBone);
				leftLowerArmBone = file.GetString("leftLowerArmBone", leftLowerArmBone);
				rightUpperArmBone = file.GetString("rightUpperArmBone", rightUpperArmBone);
				rightLowerArmBone = file.GetString("rightLowerArmBone", rightLowerArmBone);
				leftIndexBone = file.GetString("leftIndexBone", leftIndexBone);
				leftPinkyBone = file.GetString("leftPinkyBone", leftPinkyBone);
				rightIndexBone = file.GetString("rightIndexBone", rightIndexBone);
				rightPinkyBone = file.GetString("rightPinkyBone", rightPinkyBone);
				armReachTime = file.GetFloat("armReachTime", armReachTime);
				armGripSpread = file.GetFloat("armGripSpread", armGripSpread);
				armGripFront = file.GetFloat("armGripFront", armGripFront);
				armGripEdgeOffset = file.GetFloat("armGripEdgeOffset", armGripEdgeOffset);
				armPole = file.GetVector3("armPole", armPole);


				// 盗んだ絵の持ち方
				holdMoveTime = file.GetFloat("holdMoveTime", holdMoveTime);
				holdLiftHeight = file.GetFloat("holdLiftHeight", holdLiftHeight);
				holdPosition = file.GetVector3("holdPosition", holdPosition);
				holdScale = file.GetFloat("holdScale", holdScale);

				// 主人公を見つけた時
				foundReactTime = file.GetFloat("foundReactTime", foundReactTime);
				foundRunSpeed = file.GetFloat("foundRunSpeed", foundRunSpeed);
				foundRunAnimationSpeed = file.GetFloat("foundRunAnimationSpeed", foundRunAnimationSpeed);
				foundCatchDistance = file.GetFloat("foundCatchDistance", foundCatchDistance);
				loseSightTime = file.GetFloat("loseSightTime", loseSightTime);
				foundRepathInterval = file.GetFloat("foundRepathInterval", foundRepathInterval);
				sameLostDistance = file.GetFloat("sameLostDistance", sameLostDistance);

				// シャッター音
				hearDistance = file.GetFloat("hearDistance", hearDistance);
				investigateNoticeRate = file.GetFloat("investigateNoticeRate", investigateNoticeRate);

				// 柱からのぞいて撮られた時
				pillarWaryDistance = file.GetFloat("pillarWaryDistance", pillarWaryDistance);
				waryTime = file.GetFloat("waryTime", waryTime);

				// 警報
				alarmNoticeRate = file.GetFloat("alarmNoticeRate", alarmNoticeRate);
				alarmViewDistanceRate = file.GetFloat("alarmViewDistanceRate", alarmViewDistanceRate);

				// 警備員に守られた時
				giveUpTime = file.GetFloat("giveUpTime", giveUpTime);
			}
		};
	}
}
