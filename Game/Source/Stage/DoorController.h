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
		 * @details 西の端の壁(穴を開けた所)にはめた、両開きのドア。
		 *          シーンから毎フレーム人の位置をもらい、だれかが近くにいれば開くアニメーション、
		 *          だれもいなくなれば閉まるアニメーションを流す。
		 *          ※ 骨付きのモデル(Door.tkm / Door.tks)なので、ステージの置物(Museum.json)ではなく、ここで出す。
		 *          ※ 当たり判定は扉の板 1 枚ごとの箱。毎フレーム板の骨の位置と向きに合わせて動かす
		 *            (開けば通れる・閉まればふさがる。キャラを押しのけはしない)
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
			 * @brief 出口の位置を取得(悪党がここに着いたら外に出たことにする)
			 * @return ドアの館内側の前(床の高さ)
			 * @details 出口はこのドアだけ。ドアそのものは壁の中なので、館内側へ少しずらした所にする
			 */
			Vector3 GetExitPosition() const;
			/**
			 * @brief 警備員が悪党を足止めする所を取得
			 * @return 出口より、さらに館内側の所(床の高さ)
			 * @details 出口の上に立つと、振りほどかれた後に悪党が出口に着けなくなるので、少し手前に立たせる
			 */
			Vector3 GetBlockPosition() const;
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
			/**
			 * @brief 扉の板の当たり判定を、板の骨の位置と向きに合わせる
			 */
			void UpdateLeafCollision();


		private:
			/** 扉の板の数(左と右) */
			static constexpr int LEAF_NUM = 2;
			/** ドアのモデル */
			ModelRender m_modelRender;
			/** アニメーション(AnimationType の順番) */
			std::unique_ptr<AnimationClip[]> m_animationClipList;
			/** 扉の板の骨の番号(左・右。見つからなければ -1) */
			int m_leafBoneIdList[LEAF_NUM];
			/** 扉の板の当たり判定の形(箱) ※ m_leafBodyList より後に消えるように、先に置く */
			BoxCollider m_leafColliderList[LEAF_NUM];
			/** 扉の板の当たり判定(アニメーションに合わせて、コードで動かす) */
			RigidBody m_leafBodyList[LEAF_NUM];
			/** 人の位置の一覧(シーンが毎フレーム渡す) */
			std::vector<Vector3> m_personPositionList;
			/** 開いているか(開いている途中も含む) */
			bool m_isOpen;
			/** 初期化したか */
			bool m_isInitialized;
		};
	}
}
