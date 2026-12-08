/**
 * @file StageObject.cpp
 * @brief ステージオブジェクトの基底クラス
 */
#include "stdafx.h"
#include "StageObject.h"
#include "imgui.h"
#include "ImGuizmo.h"
#include <cfloat>
#include <cmath>


namespace app
{
	namespace actor
	{
		namespace
		{
			/**
			 * sin(Y の回転) がこれより大きいと、Y がほぼ ±90 度とみなす(ジンバルロック)
			 * ※ 小さすぎると、±90 度に近いだけの回転まで Z を 0 にしてしまい、向きがずれる。
			 *    美術館の 1240 個で試して、ずれが一番小さかった値(0.9999 だと最大 0.6 度ずれた)
			 */
			constexpr float GIMBAL_LOCK_THRESHOLD = 0.999999f;


			/**
			 * @brief 2 つの Vector3 が同じか(ぴったり同じ時だけ true)
			 * @param a 1 つ目
			 * @param b 2 つ目
			 * @return 同じなら true
			 */
			bool IsSame(const Vector3& a, const Vector3& b)
			{
				return a.x == b.x && a.y == b.y && a.z == b.z;
			}


			/**
			 * @brief 2 つの Quaternion が同じか(ぴったり同じ時だけ true)
			 * @param a 1 つ目
			 * @param b 2 つ目
			 * @return 同じなら true
			 */
			bool IsSame(const Quaternion& a, const Quaternion& b)
			{
				return a.x == b.x && a.y == b.y && a.z == b.z && a.w == b.w;
			}
		}


		StageObject::StageObject()
			: m_rotationDeg(Vector3::Zero)
			, m_isCollision(false)
			, m_isStolen(false)
			, m_isHeld(false)
			, m_triangleCount(0)
			, m_boundingCenter(Vector3::Zero)
			, m_physicsObject(nullptr)
			, m_boundingRadius(0.0f)
			, m_worldAABBMin(Vector3::Zero)
			, m_worldAABBMax(Vector3::Zero)
			, m_worldMatrix(Matrix::Identity)
			, m_heldMatrix(Matrix::Identity)
			, m_instancedRender(nullptr)
			, m_isInMirroredGroup(false)
			, m_appliedPosition(Vector3::Zero)
			, m_appliedRotation(Quaternion::Identity)
			, m_appliedScale(Vector3::One)
			, m_isTransformApplied(false)
		{}


		StageObject::~StageObject()
		{}


		void StageObject::Initialize(
			const std::string& name,
			const std::string& modelPath,
			const Vector3& position,
			const Vector3& rotationDeg,
			const Vector3& scale,
			const bool isCollision,
			InstancedModelRender& instancedRender)
		{
			m_name = name;
			m_modelPath = modelPath;
			m_isCollision = isCollision;

			SetPosition(position);
			SetRotationDeg(rotationDeg);
			SetScale(scale);

			// 自分では Model を作らず、グループ(同じ tkm × 反転の有無)の Model を使う
			// ※ 前は置物ごとに ModelRender を作っていて、GPU リソースの作成が読み込みの 9割以上を占めていた
			SetInstancedRender(instancedRender, IsMirrored(scale));

			const TkmFile& tkmFile = m_instancedRender->GetModel().GetTkmFile();


			/** 1. ローカルのボックス(AABBB)を作る */
			// モデルを囲むボックスを作る
			// floatの最大値で初期化
			Vector3 vMin(FLT_MAX, FLT_MAX, FLT_MAX);
			// floatの最大値の負で初期化
			Vector3 vMax(-FLT_MAX, -FLT_MAX, -FLT_MAX);

			// モデルメッシュを1つずつ見る
			for (const auto& mesh : tkmFile.GetMeshParts())
			{
				// 頂点バッファの中の頂点を1つずつ見る
				for (const auto& vertex : mesh.vertexBuffer)
				{
					// Windows.h の min/max はマクロで定義されているため括弧で囲む
					vMin.x = (std::min)(vMin.x, vertex.pos.x);
					vMin.y = (std::min)(vMin.y, vertex.pos.y);
					vMin.z = (std::min)(vMin.z, vertex.pos.z);
					vMax.x = (std::max)(vMax.x, vertex.pos.x);
					vMax.y = (std::max)(vMax.y, vertex.pos.y);
					vMax.z = (std::max)(vMax.z, vertex.pos.z);
				}
			}

			// ローカルボックスを初期化する
			// 頂点の座標は「モデルの座標系」なので、置いた場所や向きはまだ入っていないので、
			// 1回作れば、あとは使いまわせる
			m_localAABB.Init(vMax, vMin);


			// ポリゴンの数を数える(インデックス3つで三角形1枚。マテリアルごとにインデックスバッファが分かれている)
			m_triangleCount = 0;
			for (const auto& mesh : tkmFile.GetMeshParts())
			{
				for (const auto& indexBuffer : mesh.indexBuffer16Array)
				{
					m_triangleCount += static_cast<int>(indexBuffer.indices.size() / 3);
				}
				for (const auto& indexBuffer : mesh.indexBuffer32Array)
				{
					m_triangleCount += static_cast<int>(indexBuffer.indices.size() / 3);
				}
			}
		}


		bool StageObject::Start()
		{
			RebuildCollision();
			return true;
		}


		void StageObject::Update()
		{
			// 位置・回転・スケールが前に作った時と同じなら、行列も囲む箱も同じなので何もしない
			// ※ 置物はふだん動かない。動くのはステージエディタで動かした時だけ
			//    (毎フレーム 1279 個の行列を作り直すと重いため)
			if (m_isTransformApplied
				&& IsSame(m_transform.GetLocalPosition(), m_appliedPosition)
				&& IsSame(m_transform.GetLocalRotation(), m_appliedRotation)
				&& IsSame(m_transform.GetLocalScale(), m_appliedScale))
			{
				return;
			}

			ApplyTransform();
		}


		void StageObject::Render(RenderContext& rc)
		{
			// 描画は StageRenderer がグループごとにまとめて行う(インスタンシング描画)
		}


		void StageObject::RebuildCollision()
		{
			// 前のコリジョンを消す(RigidBody のデストラクタで、物理ワールドから外れる)
			m_physicsObject.reset();

			if (!m_isCollision) return;

			// ワールド行列が決まってから作る
			ApplyTransform();

			// グループの Model の tkm を、自分のワールド行列で置いて作る
			// ※ MeshCollider は頂点をコピーして持つので、あとでグループの Model が作り直されても影響しない
			m_physicsObject = std::make_unique<PhysicsStaticObject>();
			m_physicsObject->CreateFromModel(m_instancedRender->GetModel(), m_worldMatrix);
		}


		void StageObject::SetInstancedRender(InstancedModelRender& instancedRender, const bool isMirrored)
		{
			m_instancedRender = &instancedRender;
			m_isInMirroredGroup = isMirrored;
			// 入るグループが変わったので、次の Update で行列を作り直す
			m_isTransformApplied = false;
		}


		void StageObject::SetRotationDeg(const Vector3& rotationDeg)
		{
			m_rotationDeg = rotationDeg;
			SetRotation(ToQuaternion(m_rotationDeg));
		}


		bool StageObject::IsMirrored(const Vector3& scale)
		{
			// マイナスの軸が奇数本なら反転している(2本なら、180度回したのと同じなので反転ではない)
			return scale.x * scale.y * scale.z < 0.0f;
		}


		Quaternion StageObject::ToQuaternion(const Vector3& rotationDeg)
		{
			// 回転だけの行列を作ってから、Quaternion にする
			const float translation[3] = { 0.0f, 0.0f, 0.0f };
			const float scale[3] = { 1.0f, 1.0f, 1.0f };
			Matrix rotationMatrix;
			ImGuizmo::RecomposeMatrixFromComponents(translation, rotationDeg.v, scale, &rotationMatrix.m[0][0]);

			Quaternion rotation;
			rotation.SetRotation(rotationMatrix);
			return rotation;
		}


		Vector3 StageObject::ToRotationDeg(const Quaternion& rotation)
		{
			Matrix rotationMatrix;
			rotationMatrix.MakeRotationFromQuaternion(rotation);
			return RotationMatrixToDeg(rotationMatrix);
		}


		Vector3 StageObject::RotationMatrixToDeg(const Matrix& rotationMatrix)
		{
			// ToQuaternion(ImGuizmo の RecomposeMatrixFromComponents)と同じ「X → Y → Z」の順番の回転として分ける
			// 回転の行列は X(a) × Y(b) × Z(c) で、
			//   m[0][2] = -sin(b)
			//   m[0][0] = cos(b)cos(c),  m[0][1] = cos(b)sin(c)
			//   m[1][2] = sin(a)cos(b),  m[2][2] = cos(a)cos(b)
			// になる
			const auto& m = rotationMatrix.m;
			const float sinB = (std::max)(-1.0f, (std::min)(1.0f, -m[0][2]));

			Vector3 rotationRad;
			rotationRad.y = std::asin(sinB);

			if (std::fabs(sinB) < GIMBAL_LOCK_THRESHOLD)
			{
				rotationRad.x = std::atan2(m[1][2], m[2][2]);
				rotationRad.z = std::atan2(m[0][1], m[0][0]);
			}
			else
			{
				// Y がちょうど ±90 度の時は、cos(b) = 0 になって、上の式では X と Z が求められない(ジンバルロック)
				// この時は X と Z が同じ向きの回転になるので、Z を 0 にして、全部 X の回転として求める
				//   m[1][1] = cos(a),  m[2][1] = -sin(a)
				// ※ ImGuizmo の DecomposeMatrixToComponents は、ここで X と Z を 0 にしてしまうので使わない
				rotationRad.x = std::atan2(-m[2][1], m[1][1]);
				rotationRad.z = 0.0f;
			}

			return Vector3(Math::RadToDeg(rotationRad.x), Math::RadToDeg(rotationRad.y), Math::RadToDeg(rotationRad.z));
		}


		void StageObject::ApplyTransform()
		{
			// ワールド値を更新して、ワールド行列を作る
			m_transform.UpdateTransform();

			// Model::CalcWorldMatrix は、Z-up のモデルを Y-up に起こす回転も入れてくれる(ModelRender と同じ行列になる)
			// ※ この行列が、そのままインスタンシング描画の行列リストに入る
			m_worldMatrix = m_instancedRender->GetModel().CalcWorldMatrix(
				m_transform.GetWorldPosition(),
				m_transform.GetWorldRotation(),
				m_transform.GetWorldScale()
			);

			// ワールド行列が変わったので、囲む球を計算し直す
			UpdateBoundingSphere();

			// 作った時の値を覚えておく(次の Update で、変わったかをくらべる)
			m_appliedPosition = m_transform.GetLocalPosition();
			m_appliedRotation = m_transform.GetLocalRotation();
			m_appliedScale = m_transform.GetLocalScale();
			m_isTransformApplied = true;
		}


		void StageObject::UpdateBoundingSphere()
		{
			// ボックスの8つの角をワールド座標ににする
			// ※ m_worldMatrix には Z-up の回転・スケール・回転・位置が全部入っている
			Vector3 corners[8];
			// 8つの角の座標を計算する
			m_localAABB.CalcVertexPositions(corners, m_worldMatrix);

			// 中心 = 8つの角の平均
			m_boundingCenter = Vector3::Zero;
			for (const Vector3& corner : corners)
			{
				m_boundingCenter.Add(corner);
			}
			// 8つの角の平均なので8で割る(ベクトルをスカラーで拡大)
			m_boundingCenter.Scale(1.0f / 8.0f);

			// 8つの角から、ワールドの箱(AABB)の小さい方と大きい方を求める
			m_worldAABBMin = Vector3(FLT_MAX, FLT_MAX, FLT_MAX);
			m_worldAABBMax = Vector3(-FLT_MAX, -FLT_MAX, -FLT_MAX);

			for (const Vector3& corner : corners)
			{
				m_worldAABBMin.x = (std::min)(m_worldAABBMin.x, corner.x);
				m_worldAABBMin.y = (std::min)(m_worldAABBMin.y, corner.y);
				m_worldAABBMin.z = (std::min)(m_worldAABBMin.z, corner.z);
				m_worldAABBMax.x = (std::max)(m_worldAABBMax.x, corner.x);
				m_worldAABBMax.y = (std::max)(m_worldAABBMax.y, corner.y);
				m_worldAABBMax.z = (std::max)(m_worldAABBMax.z, corner.z);
			}


			// 半径 = 中心から一番遠い角までの距離
			m_boundingRadius = 0.0f;
			for (const Vector3 corner : corners)
			{
				Vector3 toCorner = corner;
				toCorner.Subtract(m_boundingCenter);
				m_boundingRadius = (std::max)(m_boundingRadius, toCorner.Length());
			}
		}
	}
}
