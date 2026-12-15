/**
 * @file GuardParameter.h
 * @brief 警備員の調整パラメーター
 */
#pragma once
#include "Source/Util/ParameterManager.h"


namespace app
{
	namespace actor
	{
		/** 警備員のパラメーターの JSON パス */
		constexpr const char* GUARD_PARAMETER_JSON_PATH = "Assets/parameter/Actor/Character/Guard/GuardParameter.json";


		/**
		 * @brief 警備員の基本的なパラメーター
		 */
		struct GuardParameter
		{
			/** スケール */
			Vector3 scale;
			/** 走る速度(泥棒を追いかける・駆けつける時) */
			float runSpeed;
			/** 証拠写真をもらって、悪党を捕まえに行く時の走る速度(歩いている悪党より速くする) */
			float arrestRunSpeed;
			/** 捕まえに行く時間の上限(秒)。過ぎたら捕まえたことにする(引っかかって、ゲームが終わらなくなるのを防ぐ) */
			float arrestTimeLimit;
			/** 向きを変える速さ(大きいほど、すぐ向く) */
			float rotateSpeed;
			/** アニメーションを切り替える時に混ぜる時間(秒) */
			float animationBlendTime;
			/** 主人公が話しかけられる距離(横の距離。ミッションを出す警備員だけが使う) */
			float talkDistance;
			/** 絵を持った悪党がこの距離(横の距離)まで来たら捕まえる */
			float catchDistance;
			/** 大男を捕まえるアニメーションの時の、悪党との距離(警備員の手が、悪党の手首に届く所) */
			float cuffDistanceBigMan;
			/** ねずみ男を捕まえるアニメーションの時の、悪党との距離 */
			float cuffDistanceRatMan;
			/** 捕まえた悪党を連れていく時に、これより近づかない距離(歩いている間は、これより少し後ろをついていく) */
			float escortDistance;
			/** 連れていく時間の上限(秒)。過ぎたら、その場で消える(引っかかって、ゲームが終わらなくなるのを防ぐ) */
			float escortTimeLimit;
			/** 非常口に着いてから、うっすら消えるまでの時間(秒) */
			float escortFadeTime;
			/** 悪党を追いかけている間、道順を求め直す間かく(秒。悪党は動くので、ときどき求め直す) */
			float chaseRepathInterval;
			/** 悪党に追いかけられている主人公が、この距離(横の距離)まで来たら守る(守れる回数が残っている時だけ) */
			float protectDistance;


			GuardParameter()
				: scale(Vector3::One)
				, runSpeed(400.0f)
				, arrestRunSpeed(350.0f)
				, arrestTimeLimit(20.0f)
				, rotateSpeed(8.0f)
				, animationBlendTime(0.2f)
				, talkDistance(200.0f)
				, catchDistance(150.0f)
				, cuffDistanceBigMan(95.0f)
				, cuffDistanceRatMan(70.0f)
				, escortDistance(60.0f)
				, escortTimeLimit(60.0f)
				, escortFadeTime(1.5f)
				, chaseRepathInterval(0.5f)
				, protectDistance(250.0f)
			{}


			/**
			 * @brief JSON からパラメーターを読む
			 * @param file パラメーターファイル
			 */
			void Read(const util::ParameterFile& file)
			{
				scale = file.GetVector3("scale", scale);
				runSpeed = file.GetFloat("runSpeed", runSpeed);
				arrestRunSpeed = file.GetFloat("arrestRunSpeed", arrestRunSpeed);
				arrestTimeLimit = file.GetFloat("arrestTimeLimit", arrestTimeLimit);
				rotateSpeed = file.GetFloat("rotateSpeed", rotateSpeed);
				animationBlendTime = file.GetFloat("animationBlendTime", animationBlendTime);
				talkDistance = file.GetFloat("talkDistance", talkDistance);
				catchDistance = file.GetFloat("catchDistance", catchDistance);
				cuffDistanceBigMan = file.GetFloat("cuffDistanceBigMan", cuffDistanceBigMan);
				cuffDistanceRatMan = file.GetFloat("cuffDistanceRatMan", cuffDistanceRatMan);
				escortDistance = file.GetFloat("escortDistance", escortDistance);
				escortTimeLimit = file.GetFloat("escortTimeLimit", escortTimeLimit);
				escortFadeTime = file.GetFloat("escortFadeTime", escortFadeTime);
				chaseRepathInterval = file.GetFloat("chaseRepathInterval", chaseRepathInterval);
				protectDistance = file.GetFloat("protectDistance", protectDistance);
			}
		};
	}
}
