/**
 * @file Curve.h
 * @brief 線形補間のCurve処理群
 */
#pragma once


namespace app
{
	namespace util
	{
		/**
		 * @brief イージングの種類
		 * @brief 線形補間、イーズイン、イーズアウト、イーズインアウト、イーズインアウトサイン、バウンスアウト、バウンスイン
		 */
		enum class EasingType { Linear, EaseIn, EaseOut, EaseInOut, EaseInOutSine, BounceOut, BounceIn };
		/**
		 * @brief ループの種類
		 * @brief 片道、周回(上から下、上から下を繰り返す)、往復(上から下、下から上を繰り返す)
		 */
		enum class LoopMode { Once, Loop, PingPong };


		template<typename T>
		class Curve
		{
		private:
			/** 始める数値 */
			T m_startValue;
			/** 終わる数値 */
			T m_endValue;
			/** 時間の間隔 */
			float m_duration;
			/** 現在の時間 */
			float m_currentTime;
			/** イージングタイプ */
			EasingType m_easingType;
			/** ループモード */
			LoopMode m_loopMode;
			/** 再生するかどうか */
			bool m_isPlaying;
			/** 方向 */
			int m_direction;


		public:
			Curve()
				: m_duration(1.0f)
				, m_currentTime(0.0f)
				, m_isPlaying(false)
				, m_direction(0)
			{}


			/**
			 * @brief 初期化
			 * @param start 始める数値
			 * @param end 終わる数値
			 * @param timeSec 時間
			 * @param EasingType type = EasingType::EaseOut イーズアウト
			 * @param LoopMode loopMode = LoopMode::Once 片道
			 */
			void Initialize(
				const T& start
				, const T& end
				, const float timeSec
				, const EasingType type = EasingType::EaseOut
				, const LoopMode loopMode = LoopMode::Once
			)
			{
				m_startValue = start;
				m_endValue = end;
				m_duration = std::max<float>(MIN_DURATION, timeSec);
				m_easingType = type;
				m_loopMode = loopMode;
				m_currentTime = 0.0f;
				m_direction = 1;
			}


		public:
			/** 再生 */
			void Play()
			{
				m_isPlaying = true;
			}


			/** 停止 */
			void Stop()
			{
				m_isPlaying = false;
			}


			/** 更新 */
			void Update(float deltaTime)
			{
				/** 再生していなければ何もしない */
				if (!m_isPlaying)return;

				/** 時間を進める */
				m_currentTime += m_loopMode == LoopMode::PingPong ? deltaTime * m_direction : deltaTime;

				/** 終了判定とループ判定 */
				if (m_currentTime >= m_duration)
				{
					if (m_loopMode == LoopMode::Once)
					{
						m_currentTime = m_duration;
						m_isPlaying = false;
					}
					else if (m_loopMode == LoopMode::Loop)
					{
						m_currentTime = 0.0f;
					}
					else if (m_loopMode == LoopMode::PingPong)
					{
						m_currentTime = m_duration;
						m_direction = -1;
					}
				}
				else if (m_currentTime <= 0.0f)
				{
					if (m_loopMode == LoopMode::PingPong)
					{
						m_currentTime = 0.0f;
						m_direction = 1;
					}
				}
			}

			/** 現在の値を取得 */
			const T GetCurrentValue() const
			{
				/**
				 * @brief clampを使って0.0f ~ 1.0fの範囲に収める
				 */
				float t = TClamp<float>::Clamp(m_currentTime / m_duration, 0.0f, 1.0f);
				float rete = ApplyEasingInternal(t);
				return m_startValue + (m_endValue - m_startValue) * rete;
			}


			/** 再生中か取得 */
			bool IsPlaying()const { return m_isPlaying; }


		private:
			/** イージング適用 */
			float ApplyEasingInternal(float t) const
			{
				switch (m_easingType)
				{
					/** 等速 */
				case EasingType::Linear:      return t;
					/** 加速 */
				case EasingType::EaseIn:     return t * t;
					/** 加減速 */
				case EasingType::EaseOut:    return t * (2.0f - t);
					/**
					 * @brief 加速した後ゆっくり減速する
					 */
				case EasingType::EaseInOut:
				{
					// 前半は EaseIn、後半は EaseIn を裏返したもの(1 から引く)
					if (t < EASE_IN_OUT_HALF) return 2.0f * t * t;
					const float rest = 1.0f - t;
					return 1.0f - 2.0f * rest * rest;
				}
					/**
					 * @brief サイン関数を使って、加速と減速を滑らかに
					 */
				case EasingType::EaseInOutSine: return -0.5f * (std::cos(Math::PI * t) - 1.0f);
					/**
					 * @brief 終点でバウンド
					 */
				case EasingType::BounceOut:
					return BounceOut(t);
					/**
					 * @brief BounceOutの逆で、開始点でバウンド
					 */
				case EasingType::BounceIn:
					return 1.0f - BounceOut(1.0f - t);
				}
				return t;
			}


			/**
			 * @brief バウンスの補助関数
			 */
			static float BounceOut(float t)
			{
				// t が入っているバウンドを探して、その放物線で値を出す
				for (const BounceStep& step : BOUNCE_STEPS)
				{
					if (t < step.endTime)
					{
						const float fromPeak = t - step.peakTime;
						return BOUNCE_COEF * fromPeak * fromPeak + step.peakValue;
					}
				}
				// t がちょうど 1.0(着地)
				return 1.0f;
			}


		private:
			/** 時間の最小値(0 で割らないため) */
			static constexpr float MIN_DURATION = 0.0001f;
			/** EaseInOut の加速から減速に変わる時間 */
			static constexpr float EASE_IN_OUT_HALF = 0.5f;
			/** バウンス全体の長さ(1回目:1、2回目:1、3回目:0.5、4回目:0.25) */
			static constexpr float BOUNCE_SPAN = 2.75f;
			/**
			 * @brief 放物線の強さ(BOUNCE_SPAN の2乗)
			 * @details std::pow は constexpr にできないので、掛け算で書く
			 */
			static constexpr float BOUNCE_COEF = BOUNCE_SPAN * BOUNCE_SPAN;

			/** バウンス1回分 */
			struct BounceStep
			{
				/** このバウンドが終わる時間 */
				float endTime;
				/** 一番高く跳ねる時間 */
				float peakTime;
				/** 一番高く跳ねた時の値 */
				float peakValue;
			};

			/** バウンドの表 */
			static constexpr BounceStep BOUNCE_STEPS[] =
			{
					{ 1.0f / BOUNCE_SPAN, 0.0f,                 0.0f      } // 1回目
				,	{ 2.0f / BOUNCE_SPAN, 1.5f   / BOUNCE_SPAN, 0.75f     } // 2回目(1/4跳ねる)
				,	{ 2.5f / BOUNCE_SPAN, 2.25f  / BOUNCE_SPAN, 0.9375f   } // 3回目(1/16跳ねる)
				,	{ 1.0f,               2.625f / BOUNCE_SPAN, 0.984375f } // 4回目(1/64跳ねる)
			};
		};

		/**
		 * @brief float型のCurve
		 * @brief Vector2型のCurve
		 * @brief Vector3型のCurve
		 * @brief Vector4型のCurve
		 */
		using FloatCurve = Curve<float>;
		using Vector2Curve = Curve<Vector2>;
		using Vector3Curve = Curve<Vector3>;
		using Vector4Curve = Curve<Vector4>;
	}
}