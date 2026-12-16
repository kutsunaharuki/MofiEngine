/**
 * @file LightParameter.h
 * @brief 明かりの調整パラメーター
 */
#pragma once
#include "Source/Util/ParameterManager.h"


namespace app
{
	namespace stage
	{
		/**
		 * @brief 明かりの調整パラメーター
		 */
		struct LightParameter
		{
			/** ディレクションライトの色 */
			Vector3 directionColor;
			/** 環境光の色(下げるほど影がはっきりする) */
			Vector3 ambient;
			/** ディレクションライトの向き */
			Vector3 directionDir;
			/** 影を落とす光の向き(傾けるほど、影が横に伸びる) */
			Vector3 shadowDir;
			/** 影のふちのやわらかさ(体から 1 離れるごとに、ぼかす長さ。0 = 全部くっきり) */
			float shadowSoftness;
			/** 影のふちをぼかす長さの上限 */
			float shadowMaxBlur;
			/** 影の濃さ(0 = 影なし、1 = 直接光が全部消える) */
			float shadowStrength;


			LightParameter()
				: directionColor(Vector3(1.0f,0.9f,0.9f))
				, ambient(Vector3(0.2f, 0.2f, 0.2f))
				, directionDir(Vector3(0.1f,-1.0f,0.1f))
				, shadowDir(Vector3(-0.3f, -1.0f, 0.25f))
				, shadowSoftness(0.025f)
				, shadowMaxBlur(5.0f)
				, shadowStrength(1.0f)
			{}


			/**
			 * @brief JSON から読む
			 * @param file パラメーターファイル
			 */
			void Read(const util::ParameterFile& file)
			{
				directionColor = file.GetVector3("directionColor", directionColor);
				ambient = file.GetVector3("ambient", ambient);
				directionDir = file.GetVector3("directionDir", directionDir);
				shadowDir = file.GetVector3("shadowDir", shadowDir);
				shadowSoftness = file.GetFloat("shadowSoftness", shadowSoftness);
				shadowMaxBlur = file.GetFloat("shadowMaxBlur", shadowMaxBlur);
				shadowStrength = file.GetFloat("shadowStrength", shadowStrength);
			}
		};
	}
}