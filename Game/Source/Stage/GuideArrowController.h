/**
 * @file GuideArrowController.h
 * @brief 行き先の方を指す矢印(主人公のまわりに浮く 3D のモデル)
 */
#pragma once
#include "Source/Util/ParameterManager.h"
#include <memory>
#include <vector>


namespace app
{
	namespace stage
	{
		/**
		 * @brief 矢印の調整パラメーター
		 */
		struct GuideArrowParameter
		{
			/** 主人公から、どれだけ離して置くか(横の距離) */
			float radius;
			/** 足元からの高さ */
			float height;
			/** 大きさ */
			float scale;
			/** 指している向きに、行ったり来たりする距離 */
			float bobDistance;
			/** 行ったり来たりの速さ(1 秒に何回) */
			float bobSpeed;


			GuideArrowParameter()
				: radius(80.0f)
				, height(25.0f)
				, scale(1.0f)
				, bobDistance(6.0f)
				, bobSpeed(1.5f)
			{}


			/**
			 * @brief JSON からパラメーターを読む
			 * @param file パラメーターファイル
			 */
			void Read(const util::ParameterFile& file)
			{
				radius = file.GetFloat("radius", radius);
				height = file.GetFloat("height", height);
				scale = file.GetFloat("scale", scale);
				bobDistance = file.GetFloat("bobDistance", bobDistance);
				bobSpeed = file.GetFloat("bobSpeed", bobSpeed);
			}
		};




		/***************************************************/


		/**
		 * @brief 行き先の方を指す矢印
		 * @details 主人公のまわりに、行き先 1 つにつき 1 本の矢印を浮かせて、行き先の方へ向ける。
		 *          どこを指すか(どの警備員に用があるか)は知らない。シーンが毎フレーム位置を渡す。
		 *          JSON : Assets/parameter/UI/Arrow/GuideArrow.json
		 */
		class GuideArrowController : public Noncopyable
		{
		public:
			GuideArrowController();
			~GuideArrowController();

			/**
			 * @brief 初期化(モデルを読み込む)
			 * @param arrowCount 用意する矢印の数(同時に指す行き先の、一番多い数)
			 */
			void Initialize(const int arrowCount);
			/**
			 * @brief 更新(行き先の方へ、矢印を置き直す)
			 * @param centerPosition 真ん中の位置(主人公の足元)
			 * @param targetList 行き先の一覧(空なら、矢印を出さない。用意した数より多い分は出さない)
			 */
			void Update(const Vector3& centerPosition, const std::vector<Vector3>& targetList);
			/**
			 * @brief 描画
			 * @param rc レンダリングコンテキスト
			 */
			void Render(RenderContext& rc);


		private:
			/** 調整パラメーター */
			util::Parameter<GuideArrowParameter> m_parameter;
			/** 矢印のモデル(行き先 1 つにつき 1 つ) */
			std::vector<std::unique_ptr<ModelRender>> m_arrowList;
			/** 今出している矢印の数(m_arrowList の前からこの数だけ描く) */
			int m_visibleCount;
			/** 行ったり来たりの時間(秒) */
			float m_timer;
		};
	}
}
