/**
 * @file OutlineParameter.h
 * @brief キャラクターの輪郭線(アウトライン)のパラメーター
 */
#pragma once
#include "Source/Util/ParameterManager.h"
#include "Source/Util/JsonConverter.h"
#include <array>
#include <string>


namespace app
{
	namespace stage
	{
		/**
		 * @brief 輪郭線の種類(キャラクターの種類ごとに、線の色と太さを変える)
		 * @details 番号は、そのままエンジンの輪郭線の種類の番号(ModelRender::SetOutlineType)になる
		 *          SceneLight::MAX_OUTLINE_TYPES(8)まで増やせる
		 */
		enum class OutlineType : int
		{
			Guard,      // 警備員
			Boy,        // 少年
			Villain,    // 悪党(ねずみ男・大男)
			Visitor,    // 一般客
			Num,
		};


		/**
		 * @brief 輪郭線の 1 種類ぶんのパラメーター
		 */
		struct OutlineTypeParameter
		{
			/** 線を付けるか */
			bool isEnable;
			/** 線の色(0〜1。JSON は "#RRGGBB" か [r, g, b]) */
			Vector3 color;
			/** true = color の単色、false = キャラのテクスチャの色 × darkRate */
			bool isSolid;
			/** テクスチャの色を暗くする割合(0.3 なら 3 割の明るさ) */
			float darkRate;
			/** 太さの倍率(基本の太さ baseWidth × これ。プレイヤー = 1.0) */
			float widthRate;
			/** 遠くで細くする強さ(0 = 細くしない、0.7 なら一番遠いと 3 割の太さ) */
			float distanceFade;


			OutlineTypeParameter()
				: isEnable(true)
				, color(Vector3(0.0f, 0.0f, 0.0f))
				, isSolid(true)
				, darkRate(0.3f)
				, widthRate(1.0f)
				, distanceFade(0.0f)
			{}


			/**
			 * @brief JSON のオブジェクトから読む
			 * @param item 種類ごとのオブジェクト
			 */
			void Read(const nlohmann::json& item)
			{
				isEnable = util::JsonConverter::ToBool(item, "enable", isEnable);
				color = ReadColor(item, "color", color);
				isSolid = util::JsonConverter::ToBool(item, "solid", isSolid);
				darkRate = util::JsonConverter::ToFloat(item, "darkRate", darkRate);
				widthRate = util::JsonConverter::ToFloat(item, "widthRate", widthRate);
				distanceFade = util::JsonConverter::ToFloat(item, "distanceFade", distanceFade);
			}


			/**
			 * @brief エンジンに渡す形にする
			 * @param isMasterEnable 全体の「線を付けるか」
			 * @return エンジンの輪郭線の設定(付けない時は太さの倍率 0)
			 */
			SceneLight::OutlineParam ToEngineParam(const bool isMasterEnable) const
			{
				SceneLight::OutlineParam param;
				param.color = color;
				param.widthRate = (isMasterEnable && isEnable) ? widthRate : 0.0f;
				param.solid = isSolid ? 1.0f : 0.0f;
				param.darkRate = darkRate;
				param.distanceFade = distanceFade;
				return param;
			}


			/**
			 * @brief 色を読む("#RRGGBB" の文字列か、[r, g, b] の 0〜1 の配列)
			 * @param item JSON のオブジェクト
			 * @param key キー
			 * @param defaultValue 無い・読めない時の値
			 * @return 色(0〜1)
			 * @details このエンジンは最後にガンマ補正をしないので、"#RRGGBB" の値を 255 で割ってそのまま使う
			 *          (リニアに変換すると、画面では指定より暗く見える)
			 */
			static Vector3 ReadColor(const nlohmann::json& item, const char* key, const Vector3& defaultValue)
			{
				const auto it = item.find(key);
				if (it == item.end() || !it->is_string())
				{
					return util::JsonConverter::ToVector3(item, key, defaultValue);
				}

				const std::string text = it->get<std::string>();
				// "#" を外して 6 けたの 16 進数として読む
				const size_t start = (!text.empty() && text[0] == '#') ? 1 : 0;
				if (text.size() != start + 6)
				{
					return defaultValue;
				}
				unsigned int value = 0;
				for (size_t i = start; i < text.size(); i++)
				{
					const char c = text[i];
					unsigned int digit = 0;
					if (c >= '0' && c <= '9') digit = c - '0';
					else if (c >= 'a' && c <= 'f') digit = c - 'a' + 10;
					else if (c >= 'A' && c <= 'F') digit = c - 'A' + 10;
					else return defaultValue;
					value = value * 16 + digit;
				}
				constexpr float BYTE_MAX = 255.0f;
				return Vector3(
					static_cast<float>((value >> 16) & 0xFF) / BYTE_MAX,
					static_cast<float>((value >> 8) & 0xFF) / BYTE_MAX,
					static_cast<float>(value & 0xFF) / BYTE_MAX
				);
			}
		};


		/**
		 * @brief キャラクターの輪郭線のパラメーター
		 * @details JSON : Assets/parameter/Light/Outline.json(書き換えると、ホットリロードですぐ反映する)
		 *          キャラクターの種類は CharacterBase::Init で ModelRender::SetOutlineType に渡している
		 */
		struct OutlineParameter
		{
			/** 線を付けるか(全部まとめて消すとき false) */
			bool isEnable;
			/** true = 種類ごとに色分け、false = 全員同じ線(uniform の設定。比較・デバッグ用) */
			bool isColorByType;
			/** 基本の太さ(ピクセル。太さの倍率 1.0 の太さ) */
			float baseWidth;
			/** 手前と奥のキャラの間にも線を引く、カメラからの距離の差(全種類共通。小さいほど、近いキャラ同士の間にも線が出る) */
			float depthThreshold;
			/** この距離から細くなり始める(distanceFade が 0 より大きい種類だけ) */
			float fadeStartDistance;
			/** この距離で一番細くなる */
			float fadeEndDistance;
			/** 全員同じ線にする時の設定 */
			OutlineTypeParameter uniform;
			/** 種類ごとの線の設定(OutlineType の順) */
			std::array<OutlineTypeParameter, static_cast<int>(OutlineType::Num)> typeList;


			OutlineParameter()
				: isEnable(true)
				, isColorByType(true)
				, baseWidth(2.0f)
				, depthThreshold(50.0f)
				, fadeStartDistance(380.0f)
				, fadeEndDistance(1100.0f)
				, uniform()
				, typeList()
			{}


			/**
			 * @brief JSON から読む
			 * @param file パラメーターファイル
			 */
			void Read(const util::ParameterFile& file)
			{
				isEnable = file.GetBool("enable", isEnable);
				isColorByType = file.GetBool("colorByType", isColorByType);
				baseWidth = file.GetFloat("baseWidth", baseWidth);
				depthThreshold = file.GetFloat("depthThreshold", depthThreshold);
				fadeStartDistance = file.GetFloat("fadeStartDistance", fadeStartDistance);
				fadeEndDistance = file.GetFloat("fadeEndDistance", fadeEndDistance);

				const nlohmann::json& json = file.GetJson();
				ReadType(json, "uniform", uniform);

				// 種類ごとの JSON のキー(OutlineType の順)
				static const char* const TYPE_KEY_LIST[static_cast<int>(OutlineType::Num)] =
				{
					"guard",
					"boy",
					"villain",
					"visitor",
				};
				for (int i = 0; i < static_cast<int>(OutlineType::Num); i++)
				{
					ReadType(json, TYPE_KEY_LIST[i], typeList[i]);
				}
			}


			/**
			 * @brief 種類ごとの線の設定を取得(全員同じ線の時は uniform)
			 * @param type 輪郭線の種類
			 * @return 線の設定
			 */
			const OutlineTypeParameter& GetType(const OutlineType type) const
			{
				return isColorByType ? typeList[static_cast<int>(type)] : uniform;
			}


		private:
			/**
			 * @brief 種類ごとのオブジェクトを読む(無ければそのまま)
			 */
			static void ReadType(const nlohmann::json& json, const char* key, OutlineTypeParameter& out)
			{
				const auto it = json.find(key);
				if (it != json.end() && it->is_object())
				{
					out.Read(*it);
				}
			}
		};
	}
}
