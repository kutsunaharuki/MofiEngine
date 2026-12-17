/**
 * @file BoyParameter.h
 * @brief 主人公の調整パラメータ
 */
#pragma once
#include "Source/Util/ParameterManager.h"


namespace app
{
	namespace actor
	{
		/**
		 * @brief 主人公の調整パラメーター
		 */
		struct BoyParameter
		{
			/** 歩く速さ */
			float walkSpeed;
			/** 走る速さ */
			float runSpeed;
			/** 向きを変える速さ(大きいほど早く向く) */
			float rotateSpeed;
			/** 重力 */
			float gravity;
			/** ファインダーを覗いている時の歩行速度 */
			float photoWalkSpeed;
			/** しゃがんで歩く速さ */
			float crouchWalkSpeed;
			/** しゃがんだ時に、目(カメラ)を下げる長さ */
			float crouchEyeDrop;
			/** しゃがんだ時に、悪党が見る高さ(足元から。低い物の陰に入ると見えなくなる) */
			float crouchVisionHeight;
			/** 目(カメラ)を、しゃがんだ位置まで動かす速さ(大きいほど早い) */
			float eyeMoveSpeed;
			/** 初期位置 */
			Vector3 initialPosition;
			/** 最初に向く方向(度。0 で +Z、-90 で -X。カメラも同じ方向を向く) */
			float initialYawDeg;
			/** 更新されるスケール */
			Vector3 updateScale;
			/** 走っている時の目立ちやすさの倍率 */
			float runNoticeScale;
			/** 手に持つカメラをつける右手のボーンの名前(手首) */
			std::string cameraHandBone;
			/** 手のひらの先の方のボーンの名前(手首とこのボーンの真ん中を、手のひらの真ん中にする) */
			std::string cameraPalmBone;
			/** 左手のボーンの名前(手首。カメラを両手の真ん中に置く。空なら右手だけに合わせる) */
			std::string cameraLeftHandBone;
			/** 左の手のひらの先の方のボーンの名前 */
			std::string cameraLeftPalmBone;
			/**
			 * 立っている時の両手の向き(度。主人公の向きで見る。x → y → z の順に回す)
			 * ※ この向きからどれだけ手が回ったかを、手に持つカメラにも足す(しゃがんでも、立っている時と同じ持ち方になる)
			 */
			Vector3 cameraStandHandRotation;
			/** 手に持つカメラの、両手の真ん中からのずれ(立っている時の主人公の向きで見る。x = 横、y = 上、z = 前) */
			Vector3 cameraOffset;
			/** 手に持つカメラの回転(度。主人公の向きに足す。x → y → z の順に回す) */
			Vector3 cameraRotation;
			/** 手に持つカメラの大きさ */
			float cameraScale;


			BoyParameter()
				: walkSpeed(150.0f)
				, runSpeed(400.0f)
				, rotateSpeed(15.0f)
				, gravity(1500.0f)
				, photoWalkSpeed(100.0f)
				, crouchWalkSpeed(80.0f)
				, crouchEyeDrop(50.0f)
				, crouchVisionHeight(35.0f)
				, eyeMoveSpeed(8.0f)
				, initialPosition(Vector3::Zero)
				, initialYawDeg(0.0f)
				, updateScale(Vector3::One)
				, runNoticeScale(1.0f)
				, cameraHandBone("mixamorig:RightHand")
				, cameraPalmBone("mixamorig:RightHandMiddle1")
				, cameraLeftHandBone("mixamorig:LeftHand")
				, cameraLeftPalmBone("mixamorig:LeftHandMiddle1")
				, cameraStandHandRotation(Vector3::Zero)
				, cameraOffset(Vector3::Zero)
				, cameraRotation(Vector3::Zero)
				, cameraScale(1.0f)
			{}


			/**
			 * @brief JSON から読む
			 * @param file パラメーターファイル
			 */
			void Read(const util::ParameterFile& file)
			{
				walkSpeed = file.GetFloat("walkSpeed", walkSpeed);
				runSpeed = file.GetFloat("runSpeed", runSpeed);
				rotateSpeed = file.GetFloat("rotateSpeed", rotateSpeed);
				gravity = file.GetFloat("gravity", gravity);
				photoWalkSpeed = file.GetFloat("photoWalkSpeed", photoWalkSpeed);
				crouchWalkSpeed = file.GetFloat("crouchWalkSpeed", crouchWalkSpeed);
				crouchEyeDrop = file.GetFloat("crouchEyeDrop", crouchEyeDrop);
				crouchVisionHeight = file.GetFloat("crouchVisionHeight", crouchVisionHeight);
				eyeMoveSpeed = file.GetFloat("eyeMoveSpeed", eyeMoveSpeed);
				initialPosition = file.GetVector3("initialPosition", initialPosition);
				initialYawDeg = file.GetFloat("initialYawDeg", initialYawDeg);
				updateScale = file.GetVector3("updateScale", updateScale);
				runNoticeScale = file.GetFloat("runNoticeScale", runNoticeScale);
				cameraHandBone = file.GetString("cameraHandBone", cameraHandBone);
				cameraPalmBone = file.GetString("cameraPalmBone", cameraPalmBone);
				cameraLeftHandBone = file.GetString("cameraLeftHandBone", cameraLeftHandBone);
				cameraLeftPalmBone = file.GetString("cameraLeftPalmBone", cameraLeftPalmBone);
				cameraStandHandRotation = file.GetVector3("cameraStandHandRotation", cameraStandHandRotation);
				cameraOffset = file.GetVector3("cameraOffset", cameraOffset);
				cameraRotation = file.GetVector3("cameraRotation", cameraRotation);
				cameraScale = file.GetFloat("cameraScale", cameraScale);
			}
		};
	}
}