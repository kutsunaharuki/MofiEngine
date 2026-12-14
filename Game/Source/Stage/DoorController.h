/**
 * @file DoorController.h
 * @brief 美術館のドア(人が近づくと開いて、離れると閉まる)
 */
#pragma once
#include <memory>
#include <vector>


namespace app
{
	namespace stage
	{
		/**
		 * @brief 美術館のドア
		 * @details 西の端の壁(穴を開けた壁 SM_WallDoorway01)にはめた、両開きのドア。
		 *          シーンから毎フレーム人の位置をもらい、だれかが近くにいれば開くアニメーション、
		 *          だれもいなくなれば閉まるアニメーションを流す。
		 *          ※ 骨付きのモデル(Door.tkm / Door.tks)なので、ステージの置物(Museum.json)ではなく、ここで出す。
		 *          ※ 当たり判定は閉まった形のまま(ドアの先はまだ何も無いので、通り抜けられないようにする)
		 */
		class DoorController : public Noncopyable
		{
		public:
			DoorController();
			~DoorController();

			/**
			 * @brief 初期化(モデルとアニメーションを読み込み、当たり判定を作る)
			 */
			void Initialize();
			/**
			 * @brief 近くにいる人の位置の一覧を設定(シーンが毎フレーム渡す)
			 * @param positionList 人の位置(主人公・悪党・警備員など)
			 */
			void SetPersonPositionList(const std::vector<Vector3>& positionList) { m_personPositionList = positionList; }
			/**
			 * @brief 更新(近くに人がいるかで、開く / 閉まるを決めてアニメーションを進める)
			 */
			void Update();
			/**
			 * @brief 描画
			 * @param rc レンダリングコンテキスト
			 */
			void Render(RenderContext& rc);


		private:
			/** アニメーションの番号(m_animationClipList の順番) */
			enum class AnimationType : int
			{
				Closed,	// 閉まったまま
				Open,	// 開く
				Close,	// 閉まる
				Max
			};

			/**
			 * @brief 近くに人がいるか
			 * @param distance この距離(横方向)より近ければ「いる」
			 * @return いれば true
			 */
			bool IsPersonNear(const float distance) const;


		private:
			/** ドアのモデル */
			ModelRender m_modelRender;
			/** アニメーション(AnimationType の順番) */
			std::unique_ptr<AnimationClip[]> m_animationClipList;
			/** 当たり判定(閉まった形) */
			std::unique_ptr<PhysicsStaticObject> m_physicsObject;
			/** 人の位置の一覧(シーンが毎フレーム渡す) */
			std::vector<Vector3> m_personPositionList;
			/** 開いているか(開いている途中も含む) */
			bool m_isOpen;
			/** 初期化したか */
			bool m_isInitialized;
		};
	}
}
