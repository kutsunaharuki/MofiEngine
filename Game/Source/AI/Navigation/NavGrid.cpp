/**
 * @file NavGrid.cpp
 * @brief 経路探索用の地図クラス。(通れる / 通れない)
 */
#include "stdafx.h"
#include "NavGrid.h"
#include "Source/Stage/Stage.h"
#include "Source/Actor/StageObject/StageObject.h"
#include "Source/Util/RayCast.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <fstream>
#include <utility>
#include <vector>


namespace app
{
	namespace ai
	{
		namespace
		{
			/** 地図のファイルの目印(違うファイルを読まないようにするため) */
			constexpr char NAV_FILE_MAGIC[4] = { 'N','A','V','G' };
			/**
			 * 地図のファイルの形の番号(古いファイルは作り直す)
			 * 3: 床の調べ方をレイに変えた
			 * 4: 大きい置物(曲がった壁など)は箱で塞がずに、レイを当てて調べるようにした
			 */
			constexpr int32_t NAV_FILE_VERSION = 4;
			/**
			 * 置物の箱(横)がこれより大きければ、箱ごと塞がずに、マスごとにレイを当てて調べる
			 * ※ 曲がった壁のモデルは、壁が細くても箱は部屋 1 つ分より大きくなり、部屋全体が通れなくなっていた
			 */
			constexpr float LARGE_OBJECT_SIZE = 450.0f;

			/** 大きい置物を調べるレイの本数(1 つの向きに、マスの端・真ん中・反対の端の 3 本) */
			constexpr int LARGE_OBJECT_RAY_COUNT = 3;
			/** 床とみなす置物の上の面の、床の高さからの下の許し(床のタイルの上の面が、少し下にあっても床とみなす) */
			constexpr float FLOOR_TOP_TOLERANCE = 30.0f;

			/**
			 * @brief ファイルに値を1つ書く
			 * @tparam T 書き込む値の型
			 * @param file ファイル
			 * @param value 書き込む値
			 */
			template<typename T>
			void WriteValue(std::ofstream& file, const T& value)
			{
				file.write(reinterpret_cast<const char*>(&value), sizeof(T));
			}
			/**
			 * @brief ファイルから値を1つ読む
			 * @tparam T 読み込む値の型
			 * @param file ファイル
			 * @param value 読み込む値
			 * @return 読み込みに成功したかどうか
			 */
			template<typename T>
			bool ReadValue(std::ifstream& file, T& value)
			{
				file.read(reinterpret_cast<char*>(&value), sizeof(T));
				return file.good();
			}
			/**
			 * @brief 設定が同じかどうかを調べる(1つでも違うと作り直し)
			 * @param settingA 古い地図情報
			 * @param settingB 新しい地図情報
			 * @return 同じなら true
			 */
			bool IsSameSetting(const NavGridSetting& settingA, const NavGridSetting& settingB)
			{
				return settingA.cellSize    == settingB.cellSize
					&& settingA.agentRadius == settingB.agentRadius
					&& settingA.agentHeight == settingB.agentHeight
					&& settingA.stepHeight  == settingB.stepHeight
					&& settingA.floorHeight == settingB.floorHeight
					&& settingA.isFloorRequired == settingB.isFloorRequired;
			}
		}


		NavGrid::NavGrid()
			: m_origin(Vector3::Zero)
			, m_width(0)
			, m_height(0)
		{}
		
		
		NavGrid::~NavGrid()
		{}


		void NavGrid::Build(const stage::Stage& stage, const NavGridSetting & setting)
		{
			m_setting = setting;
			m_blocked.clear();

			m_width = 0;
			m_height = 0;

			/** 1.地図の広さを決める */
			Vector3 stageMin(FLT_MAX, FLT_MAX, FLT_MAX);
			Vector3 stageMax(-FLT_MAX, -FLT_MAX, -FLT_MAX);
			bool hasObject = false;


			for (int i = 0; i < stage.GetObjectCount(); ++i)
			{
				// StageObjectのポインタを取得
				const actor::StageObject* obj = stage.GetStageObject(i);

				// StageObjectがnullptrだったりコリジョンがない場合はスキップする
				if (obj == nullptr || !obj->IsCollision()) continue;

				// モデルを囲む箱の小さい角と大きい角を取得
				const Vector3& boxMin = obj->GetWorldAABBMin();
				const Vector3& boxMax = obj->GetWorldAABBMax();

				stageMin.x = (std::min)(stageMin.x, boxMin.x);
				stageMin.y = (std::min)(stageMin.y, boxMin.y);
				stageMin.z = (std::min)(stageMin.z, boxMin.z);
				stageMax.x = (std::max)(stageMax.x, boxMax.x);
				stageMax.y = (std::max)(stageMax.y, boxMax.y);
				stageMax.z = (std::max)(stageMax.z, boxMax.z);

				// 置物が1つでもあれば、地図を作る
				hasObject = true;
			}
			
			// 置物が1つもなければ、地図を作らない
			if (!hasObject) return;

			const float cellSize = m_setting.cellSize;
			m_origin = Vector3(stageMin.x, m_setting.floorHeight, stageMin.z);

			// 端が切れないように切り上げる。最低でも 1 マス
			m_width = (std::max)(1, static_cast<int>(std::ceil( (stageMax.x - stageMin.x) / cellSize)));
			m_height = (std::max)(1, static_cast<int>(std::ceil( (stageMax.z - stageMin.z) / cellSize)));

			// 最初は全部通れるようにする
			m_blocked.assign(static_cast<size_t>(m_width) * static_cast<size_t>(m_height), 0);


			/** 2.敵の体の高さにある置物を塞ぐ */
			const float bandMin = m_setting.floorHeight + m_setting.stepHeight;
			const float bandMax = m_setting.floorHeight + m_setting.agentHeight;
			// 大きい置物の箱(後でマスごとに調べる)
			std::vector<std::pair<Vector3, Vector3>> largeBoxList;

			for (int i = 0; i < stage.GetObjectCount(); ++i)
			{
				const actor::StageObject* obj = stage.GetStageObject(i);
				if (obj == nullptr || !obj->IsCollision()) continue;

				Vector3 boxMin = obj->GetWorldAABBMin();
				Vector3 boxMax = obj->GetWorldAABBMax();

				// 体の高さに重なっていなければ、塞がない
				if (boxMax.y <= bandMin || boxMin.y >= bandMax) continue;
				
				boxMin.x -= m_setting.agentRadius;
				boxMin.z -= m_setting.agentRadius;
				boxMax.x += m_setting.agentRadius;
				boxMax.z += m_setting.agentRadius;

				// 大きい置物は、箱ごと塞ぐと広く塞ぎすぎるので、後でマスごとに調べる
				if (boxMax.x - boxMin.x > LARGE_OBJECT_SIZE || boxMax.z - boxMin.z > LARGE_OBJECT_SIZE)
				{
					largeBoxList.push_back({ boxMin, boxMax });
					continue;
				}

				// 箱に重なるマスを全部塞ぐ
				BlockBox(boxMin, boxMax);
			}

			// 大きい置物の箱に入るマスは、本当の当たりにレイを当てて調べる
			// マスを敵の半径だけ太らせた四角を、横(x)に 3 本・縦(z)に 3 本のレイで横切る。どれかが当たれば塞ぐ
			// ※ レイは体の真ん中の高さを飛ばすので、床と天井には当たらない
			// ※ 球を飛ばすやり方は、始めから壁に重なっていると当たらないので、レイにした(レイは壁の裏からでも当たる)
			if (!largeBoxList.empty())
			{
				const float half = m_setting.cellSize * 0.5f + m_setting.agentRadius;
				const float rayHeight = (bandMin + bandMax) * 0.5f;
				std::vector<uint8_t> isChecked(m_blocked.size(), 0);

				for (const auto& box : largeBoxList)
				{
					const int minX = (std::max)(0, ToCellX(box.first.x));
					const int minZ = (std::max)(0, ToCellZ(box.first.z));
					const int maxX = (std::min)(m_width - 1, ToCellX(box.second.x));
					const int maxZ = (std::min)(m_height - 1, ToCellZ(box.second.z));
					for (int z = minZ; z <= maxZ; ++z)
					{
						for (int x = minX; x <= maxX; ++x)
						{
							const int index = ToIndex(x, z);
							// 塞いだマス・もう調べたマスは調べない(箱が重なっていても 1 回だけ)
							if (m_blocked[index] != 0 || isChecked[index] != 0) continue;
							isChecked[index] = 1;

							const Vector3 center = CellToWorld(x, z);
							for (int i = 0; i < LARGE_OBJECT_RAY_COUNT && m_blocked[index] == 0; ++i)
							{
								// -half, 0, +half の 3 か所
								const float offset = -half + half * static_cast<float>(i);
								// 横(x)に横切るレイ
								const Vector3 startX(center.x - half, rayHeight, center.z + offset);
								const Vector3 endX(center.x + half, rayHeight, center.z + offset);
								// 縦(z)に横切るレイ
								const Vector3 startZ(center.x + offset, rayHeight, center.z - half);
								const Vector3 endZ(center.x + offset, rayHeight, center.z + half);
								if (util::RayCastClosest(startX, endX, nullptr, util::RayFilter::IgnoreCharacter).isHit
									|| util::RayCastClosest(startZ, endZ, nullptr, util::RayFilter::IgnoreCharacter).isHit)
								{
									m_blocked[index] = 1;
								}
							}
						}
					}
				}
			}


			/** 3.床が無い所を塞ぐ(床がある所だけ通れるようにする時だけ) */
			if (!m_setting.isFloorRequired) return;

			// マスの真ん中と、そこから敵の半径だけ離れた 4 点の、全部の真下に床がある時だけ、床があるとする
			// ※ 置物の箱で調べると、穴(吹き抜け)の開いた床も箱の中は全部床になるので、本当の当たりにレイを撃つ
			// ※ 端が穴の上に出ているマスも塞ぐので、穴の縁から少し離れて歩く
			const float rayTop = m_setting.floorHeight + m_setting.stepHeight;
			const float rayBottom = m_setting.floorHeight - FLOOR_TOP_TOLERANCE;
			const float radius = m_setting.agentRadius;
			const Vector3 sampleOffsetList[] = {
				Vector3::Zero,
				Vector3(radius, 0.0f, 0.0f),
				Vector3(-radius, 0.0f, 0.0f),
				Vector3(0.0f, 0.0f, radius),
				Vector3(0.0f, 0.0f, -radius),
			};
			std::vector<uint8_t> hasFloor(m_blocked.size(), 0);

			for (int z = 0; z < m_height; ++z)
			{
				for (int x = 0; x < m_width; ++x)
				{
					// 置物で塞がれているマスは調べなくてよい
					if (m_blocked[ToIndex(x, z)] != 0) continue;

					const Vector3 center = CellToWorld(x, z);
					bool isAllHit = true;
					for (const Vector3& offset : sampleOffsetList)
					{
						const Vector3 start(center.x + offset.x, rayTop, center.z + offset.z);
						const Vector3 end(center.x + offset.x, rayBottom, center.z + offset.z);
						if (!util::RayCastClosest(start, end, nullptr, util::RayFilter::IgnoreCharacter).isHit)
						{
							isAllHit = false;
							break;
						}
					}
					if (isAllHit) hasFloor[ToIndex(x, z)] = 1;
				}
			}

			for (size_t i = 0; i < m_blocked.size(); ++i)
			{
				if (hasFloor[i] == 0) m_blocked[i] = 1;
			}
		}
		
		
		bool NavGrid::WorldToCell(const Vector3 & pos, int& outX, int& outZ) const
		{
			outX = ToCellX(pos.x);
			outZ = ToCellZ(pos.z);
			return IsInside(outX,outZ);
		}
		
		
		Vector3 NavGrid::CellToWorld(const int x, const int z) const
		{
			// マスの角 + 半分のマスでマスの中心になる
			const float cellSize = m_setting.cellSize;

			return Vector3(
				m_origin.x + (static_cast<float>(x) + 0.5f) * cellSize,
				m_origin.y,
				m_origin.z + (static_cast<float>(z) + 0.5f) * cellSize
			);
		}


		bool NavGrid::Save(const char* filePath, const int64_t stageStamp) const
		{
			// まだ作っていない
			if (!IsBuilt()) return false;

			std::ofstream file(filePath, std::ios::binary);
			if (!file) return false;

			// 目印 → 形の番号 → ステージの更新日時 → 設定 → 地図の位置と広さ → 通れないかの一覧の順に書き込む
			file.write(NAV_FILE_MAGIC, sizeof(NAV_FILE_MAGIC));
			WriteValue(file, NAV_FILE_VERSION);
			WriteValue(file, stageStamp);
			WriteValue(file, m_setting);
			WriteValue(file, m_origin);
			WriteValue(file, m_width);
			WriteValue(file, m_height);
			file.write(reinterpret_cast<const char*>(m_blocked.data()), static_cast<std::streamsize>(m_blocked.size()));
			return file.good();
		}


		bool NavGrid::Load(const char* filePath, const int64_t stageStamp, const NavGridSetting& setting)
		{
			std::ifstream file(filePath, std::ios::binary);
			if (!file) return false;

			// 目印と形の番号を確認
			char magic[sizeof(NAV_FILE_MAGIC)] = {};
			file.read(magic, sizeof(magic));

			if (!file.good() || std::memcmp(magic, NAV_FILE_MAGIC, sizeof(magic)) != 0) return false;
			int32_t version = 0;
			// バージョンを確認
			if (!ReadValue(file, version) || version != NAV_FILE_VERSION) return false;

			// ステージと設定が作った時と同じか
			int64_t savedStamp = 0;
			int width = 0;
			int height = 0;
			if (!ReadValue(file, savedStamp) || savedStamp != stageStamp) return false;
			NavGridSetting savedSetting;
			if (!ReadValue(file, savedSetting) || !IsSameSetting(savedSetting, setting)) return false;

			// 地図の位置と広さ
			Vector3 origin;
			int navWidth = 0;
			int navHeight = 0;
			if (!ReadValue(file, origin) || !ReadValue(file, navWidth) || !ReadValue(file, navHeight)) return false;
			if (navWidth <= 0 || navHeight <= 0) return false;

			// 通れないかの一覧
			std::vector<uint8_t> blocked(static_cast<size_t>(navWidth) * static_cast<size_t>(navHeight));
			file.read(reinterpret_cast<char*>(blocked.data()), static_cast<std::streamsize>(blocked.size()));
			if (!file.good()) return false;

			// 全部読めてから入れる
			m_setting = savedSetting;
			m_origin = origin;
			m_width = navWidth;
			m_height = navHeight;
			m_blocked = std::move(blocked);
			return true;
		}


		int NavGrid::ToCellX(const float worldX) const
		{
			// マイナス側でも正しく切り捨てるように floor を使う(int へのキャストは 0 に向かって切り捨てる)
			return static_cast<int>(std::floor((worldX - m_origin.x) / m_setting.cellSize));
		}


		int NavGrid::ToCellZ(const float worldZ) const
		{
			// マイナス側でも正しく切り捨てるように floor を使う(int へのキャストは 0 に向かって切り捨てる)
			return static_cast<int>(std::floor((worldZ - m_origin.z) / m_setting.cellSize));
		}


		void NavGrid::BlockBox(const Vector3& boxMin, const Vector3& boxMax)
		{
			// 箱の角をマス番号にして地図の範囲に収める
			const int minX = (std::max)(0, ToCellX(boxMin.x));
			const int minZ = (std::max)(0, ToCellZ(boxMin.z));
			const int maxX = (std::min)(m_width - 1, ToCellX(boxMax.x));
			const int maxZ = (std::min)(m_height - 1, ToCellZ(boxMax.z));

			for (int z = minZ; z <= maxZ; ++z)
			{
				for (int x = minX; x <= maxX; ++x)
				{
					m_blocked[ToIndex(x, z)] = 1;
				}
			}
		}
	}
}