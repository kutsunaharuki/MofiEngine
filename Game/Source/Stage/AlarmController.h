/**
 * @file AlarmController.h
 * @brief 警報(天井の赤いランプが光って回る・部屋を少し赤くする)
 */
#pragma once
#include "nlohmann/json.hpp"
#include <memory>
#include <string>
#include <vector>


namespace app
{
	namespace stage
	{
		/**
		 * @brief 警報
		 * @details 天井に赤いランプを置き、鳴っている間だけ、
		 *          1. ランプから赤い光を出して Y 軸で回す(エンジンのスポットライト。SceneLight の ptLights。最大 4 つ)
		 *          2. 部屋全体を少しだけ赤くする(環境光とディレクションライトの色に、赤みを掛ける。ゆっくり明滅する)
		 *          鳴らすか止めるかはシーンが決める(警備員が非常ベルを鳴らした後、ずっと鳴らす。ringTime は今は使っていない)。
		 *          JSON : Assets/parameter/Alarm/Alarm.json(デバッグウィンドウから保存できる)
		 */
		class AlarmController : public Noncopyable
		{
		public:
			/**
			 * @brief 設定(Alarm.json)
			 */
			struct Setting
			{
				/** ランプのモデルのパス */
				std::string lampModel = "Assets/modelData/Alarm/AlarmLamp.tkm";
				/** ランプの大きさ(球の半径) */
				float lampScale = 15.0f;
				/** 光の色(明るさも入る) */
				Vector3 lightColor = Vector3(4.0f, 0.0f, 0.0f);
				/** 光が届く距離 */
				float lightRange = 2000.0f;
				/** 光の広がり(度) */
				float lightAngle = 30.0f;
				/** 光を下へ向ける角度(度。0 で真横、90 で真下) */
				float lightPitch = 45.0f;
				/** 光が回る速さ(度 / 秒) */
				float rotateSpeed = 360.0f;
				/** 光を出す位置(ランプの中心から下へ) */
				float lightDrop = 20.0f;
				/** 部屋に掛ける色(1 で元のまま。緑と青を下げると赤く見える) */
				Vector3 tintColor = Vector3(1.0f, 0.45f, 0.45f);
				/** 部屋を赤くする強さ(0 で赤くしない、1 で tintColor そのもの) */
				float tintStrength = 0.35f;
				/** 明滅の深さ(0 で明滅しない、1 で強さが 0 まで下がる) */
				float pulseAmount = 0.4f;
				/** 明滅の速さ(1 秒に何回) */
				float pulseSpeed = 1.0f;
				/** 赤くなる・元に戻るまでの時間(秒。急に変わると目が痛いので) */
				float fadeTime = 0.6f;
				/** 絵が盗まれてから鳴っている時間(秒。盗まれるたびに数え直す) */
				float ringTime = 20.0f;
			};


		public:
			AlarmController();
			~AlarmController();

			/**
			 * @brief 初期化(JSON を読んで、ランプのモデルを作る)
			 */
			void Initialize();
			/**
			 * @brief 鳴らすか止めるかを設定
			 * @param isActive 鳴らすなら true
			 */
			void SetActive(const bool isActive);
			/**
			 * @brief 鳴っているか
			 * @return 鳴っていれば true
			 */
			bool IsActive() const { return m_isActive; }
			/**
			 * @brief 更新(鳴っている間は光を回して、部屋を赤くする)
			 * @details 明かりの更新(LightController::Update)の後に、1 フレーム 1 回だけ呼ぶ。
			 *          LightController が毎フレーム入れ直した色に、赤みを掛けるため(2 回呼ぶと 2 回掛かる)
			 */
			void Update();
			/**
			 * @brief 描画(ランプのモデル。止まっている時も、天井に付いたまま見える)
			 * @param rc レンダーコンテキスト
			 */
			void Render(RenderContext& rc);


		public:
			/**
			 * @brief 設定を取得(デバッグウィンドウで書き換える)
			 * @return 設定
			 */
			Setting& GetSetting() { return m_setting; }
			/**
			 * @brief 設定を JSON に保存する(ランプの場所はそのまま)
			 * @return 保存できたら true
			 */
			bool SaveSetting();
			/**
			 * @brief 悪党がいなくても鳴らすか(デバッグ用。見た目を調整する時に使う)
			 * @param isForced 鳴らすなら true
			 */
			void SetForced(const bool isForced) { m_isForced = isForced; }
			/**
			 * @brief 悪党がいなくても鳴らすか
			 * @return 鳴らすなら true
			 */
			bool IsForced() const { return m_isForced; }
			/**
			 * @brief 今の赤さ(0 ~ 1。明滅とフェードを入れた後)
			 * @return 今の赤さ
			 */
			float GetCurrentTint() const { return m_currentTint; }


		private:
			/**
			 * @brief ランプ 1 つ
			 */
			struct Lamp
			{
				/** ランプの中心 */
				Vector3 position;
				/** 見た目 */
				std::unique_ptr<ModelRender> modelRender;
			};


		private:
			/**
			 * @brief JSON から設定を読む
			 * @param json 読んだ JSON
			 */
			void ReadSetting(const nlohmann::json& json);
			/**
			 * @brief 光を SceneLight に渡す(鳴っていない時は 0 個にする)
			 */
			void ApplyLights();
			/**
			 * @brief 部屋を赤くする(環境光とディレクションライトの色に、赤みを掛ける)
			 * @param deltaTime 1フレームの経過時間(秒)
			 */
			void ApplyTint(const float deltaTime);


		private:
			/** 設定 */
			Setting m_setting;
			/** ランプ */
			std::vector<Lamp> m_lampList;
			/** 鳴っているか */
			bool m_isActive;
			/** 悪党がいなくても鳴らすか(デバッグ用) */
			bool m_isForced;
			/** 光の今の向き(Y 軸の角度。度) */
			float m_yawDeg;
			/** 赤くなっている割合(0 ~ 1。fadeTime かけて変わる) */
			float m_fadeRate;
			/** 明滅の時間(秒) */
			float m_pulseTime;
			/** 今の赤さ(デバッグ表示用) */
			float m_currentTint;
		};
	}
}
