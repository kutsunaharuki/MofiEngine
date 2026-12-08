/**
 * @file TwoBoneIK.cpp
 * @brief 2本のボーンでIKを計算するクラス
 */
#include "stdafx.h"
#include "TwoBoneIK.h"
#include <cmath>
#include <algorithm>


namespace app
{
	namespace actor
	{
		namespace
		{
			/** これより短い長さは 0とみなす */
			constexpr float MIN_LENGTH = 0.001f;
			/** 伸ばしきる時の割合 */
			constexpr float MAX_REACH_RATE = 0.999f;
			/** ポールが目標の向きとほぼ重なったとみなす割合(目標の向きを除いた後の長さが、元の長さのこれ未満) */
			constexpr float POLE_PARALLEL_RATE = 0.2f;
			/** 回転の軸が決まらないとみなす長さ(2 つの向きがほぼ同じか、真逆) */
			constexpr float MIN_AXIS_LENGTH = 1e-6f;
			/** 真逆の時に、軸を作るための向きを選ぶ境目 */
			constexpr float AXIS_CHOICE_LIMIT = 0.9f;


			/**
			 * @brief from の向きを to の向きに重ねる回転を作る
			 * @param from 回す前の向き
			 * @param to 回した後の向き
			 * @return 回転
			 * @details エンジンの Quaternion::SetRotation(from, to) は、約 3.6 度未満の回転を 0 にしてしまう。
			 *          IK では小さな回転も大事なので(切り捨てると、ひじと前腕がずれる)、切り捨てない版を使う
			 */
			Quaternion FromTo(Vector3 from, Vector3 to)
			{
				from.Normalize();
				to.Normalize();
				Vector3 axis = Cross(from, to);
				// sin(角度) と cos(角度)
				const float s = axis.Length();
				const float c = from.Dot(to);

				Quaternion rotation;
				if (s < MIN_AXIS_LENGTH)
				{
					// 同じ向きなら回さない
					if (c > 0.0f) return Quaternion::Identity;
					// 真逆なら、from に垂直な軸で 180 度回す
					axis = Cross(std::fabs(from.x) < AXIS_CHOICE_LIMIT ? Vector3::AxisX : Vector3::AxisY, from);
					axis.Normalize();
					rotation.SetRotation(axis, Math::PI);
					return rotation;
				}
				axis.Scale(1.0f / s);
				// 角度は atan2 で出す(acos より、小さな角度も正確)
				rotation.SetRotation(axis, std::atan2(s, c));
				return rotation;
			}
		}


		TwoBoneIK::TwoBoneIK()
			: m_modelRender(nullptr)
			, m_upperBone(nullptr)
			, m_lowerBone(nullptr)
			, m_handBone(nullptr)
			, m_indexBone(nullptr)
			, m_pinkyBone(nullptr)
		{}


		bool TwoBoneIK::Init(ModelRender & modelRender, const std::string & upperBoneName, const std::string & lowerBoneName, const std::string & handBoneName,
			const std::string& indexBoneName, const std::string& pinkyBoneName)
		{
			m_modelRender = &modelRender;
			m_upperBone = FindBone(upperBoneName);
			m_lowerBone = FindBone(lowerBoneName);
			m_handBone = FindBone(handBoneName);
			m_indexBone = FindBone(indexBoneName);
			m_pinkyBone = FindBone(pinkyBoneName);
			return IsValid();
		}


		void TwoBoneIK::Apply(const Matrix& inverseWorld, const Vector3& worldTarget, const Vector3& worldPole, const float weight)
		{
			if (!IsValid() || weight <= 0.0f) return;
			const float rate = (std::min)(weight, 1.0f);

			// 目標をモデルの空間へ戻す
			Vector3 modelTarget = worldTarget;
			inverseWorld.Apply(modelTarget);

			// アニメーションで決まった今の肩・ひじ・手の位置
			const Vector3 shoulder = GetPosition(*m_upperBone);
			const Vector3 elbow = GetPosition(*m_lowerBone);
			const Vector3 hand = GetPosition(*m_handBone);

			// 強さの分だけ今の手から目標へ寄せる
			Vector3 target;
			target.Lerp(rate, hand, modelTarget);

			// 腕の長さと肩から目標までの長さ
			const float upperLength = (elbow - shoulder).Length();
			const float lowerLength = (hand - elbow).Length();
			Vector3 toTarget = target - shoulder;
			float distance = toTarget.Length();

			// 長さがほぼ 0 なら、向きが決まらないので何もしない
			if (upperLength < MIN_LENGTH || lowerLength < MIN_LENGTH || distance < MIN_LENGTH) return;

			toTarget.Normalize();

			// 届かない所は伸ばし切った所まで。近すぎる所は、たためる所だけ
			const float maxDistance = (upperLength + lowerLength) * MAX_REACH_RATE;
			const float minDistance = std::fabs(upperLength - lowerLength) + MIN_LENGTH;
			distance = TClamp<float>::Clamp(distance, minDistance, maxDistance);
			const Vector3 newHand = shoulder + toTarget * distance;

			// ひじの曲がる向き: アニメーションのひじの向きから、ポールの向きへ、強さの分だけ寄せる
			// ※ 強さ 0 の時はアニメーションの形のまま(最初のフレームで、ひじがポールの側へ跳ばない)
			// ※ どちらも、目標の方向の分を除いて、目標の方向に垂直な向きにしてから使う
			const Vector3 toElbow = elbow - shoulder;
			Vector3 animationBend = toElbow - toTarget * toElbow.Dot(toTarget);
			Vector3 pole = worldPole;
			// 向きなので、位置は動かさず回転だけモデルの空間へ直す
			inverseWorld.Apply3x3(pole);
			Vector3 poleBend = pole - toTarget * pole.Dot(toTarget);

			const bool hasAnimation = animationBend.Length() >= MIN_LENGTH;
			// ポールが目標の向きとほぼ重なったら、ポールは使わない(フレームごとに向きがばたつくため)
			const bool hasPole = pole.Length() >= MIN_LENGTH && poleBend.Length() >= pole.Length() * POLE_PARALLEL_RATE;
			if (!hasAnimation && !hasPole) return;
			if (hasAnimation) animationBend.Normalize();
			if (hasPole) poleBend.Normalize();

			Vector3 bendDirection = hasPole ? poleBend : animationBend;
			if (hasAnimation && hasPole)
			{
				bendDirection.Lerp(rate, animationBend, poleBend);
				// 2 つが真逆で、混ぜると長さが 0 になる時は、ポールを使う
				if (bendDirection.Length() < MIN_LENGTH) bendDirection = poleBend;
			}
			bendDirection.Normalize();

			// 余弦定理で肩の角度を出して新しいひじの位置を決める
			// cos(肩の角度) =(a^2 + d^2 - b^2) / (2・a・d)
			const float cosShoulder = TClamp<float>::Clamp(
				(upperLength * upperLength + distance * distance - lowerLength * lowerLength) / (2.0f * upperLength * distance),
				-1.0f, 1.0f);

			const float sinShoulder = std::sqrt(1.0f - cosShoulder * cosShoulder);
			const Vector3 newElbow = shoulder + toTarget * (upperLength * cosShoulder) + bendDirection * (upperLength * sinShoulder);

			// 肩を中心に上の腕を回す(今のひじ → 新しいひじ)。先の骨も全部一緒に回す
			RotateTreeAround(*m_upperBone, shoulder, FromTo(elbow - shoulder, newElbow - shoulder));

			// 実際に動いた後のひじを中心に、下の腕を回す(動いた後の手 → 新しい手)
			// ※ 計算上の newElbow ではなく、実際の位置を使う(少しでもずれると、前腕がひじから外れるため)
			const Vector3 movedElbow = GetPosition(*m_lowerBone);
			const Vector3 movedHand = GetPosition(*m_handBone);
			RotateTreeAround(*m_lowerBone, movedElbow, FromTo(movedHand - movedElbow, newHand - movedElbow));
		}


		void TwoBoneIK::ApplyHandRotation(const Matrix& inverseWorld, const Vector3& worldFingerDirection, const Vector3& worldThumbSideDirection, const float weight)
		{
			if (!IsValid() || m_indexBone == nullptr || m_pinkyBone == nullptr || weight <= 0.0f) return;

			// 1. 向きをモデルの空間へ直す(向きなので回転だけ)
			Vector3 wantFinger = worldFingerDirection;
			inverseWorld.Apply3x3(wantFinger);
			Vector3 wantThumbSide = worldThumbSideDirection;
			inverseWorld.Apply3x3(wantThumbSide);
			if (wantFinger.Length() < MIN_LENGTH || wantThumbSide.Length() < MIN_LENGTH) return;
			wantFinger.Normalize();

			// 2. 今の手の向き: 手首 → 指の付け根の真ん中(指先の向き)と、小指 → 人さし指(親指側の向き)
			const Vector3 hand = GetPosition(*m_handBone);
			const Vector3 index = GetPosition(*m_indexBone);
			const Vector3 pinky = GetPosition(*m_pinkyBone);
			const Vector3 finger = (index + pinky) * 0.5f - hand;
			Vector3 thumbSide = index - pinky;
			if (finger.Length() < MIN_LENGTH || thumbSide.Length() < MIN_LENGTH) return;

			// 3. まず指先の向きをそろえる(親指側の向きも一緒に回しておく)
			const Quaternion fingerRotation = FromTo(finger, wantFinger);
			fingerRotation.Apply(thumbSide);

			// 4. 次に、指先の向きを軸にひねって、親指側の向きをそろえる
			//    (軸に垂直な成分どうしの角度。180 度近くでも軸がずれないように atan2 で出す)
			Vector3 from = thumbSide - wantFinger * thumbSide.Dot(wantFinger);
			Vector3 to = wantThumbSide - wantFinger * wantThumbSide.Dot(wantFinger);
			Quaternion twistRotation = Quaternion::Identity;
			if (from.Length() >= MIN_LENGTH && to.Length() >= MIN_LENGTH)
			{
				from.Normalize();
				to.Normalize();
				const float angle = std::atan2(Cross(from, to).Dot(wantFinger), from.Dot(to));
				twistRotation.SetRotation(wantFinger, angle);
			}

			// 5. 2 つを合わせた回転を先に作って、強さの分だけ 1 回で寄せる
			//    (別々に寄せると、強さが途中の時に、まだそろっていない指先の向きを軸にひねってしまう)
			//    行ベクトルなので「指先をそろえる → ひねる」の順にかける
			Matrix fingerMatrix;
			fingerMatrix.MakeRotationFromQuaternion(fingerRotation);
			Matrix twistMatrix;
			twistMatrix.MakeRotationFromQuaternion(twistRotation);
			Quaternion fullRotation;
			fullRotation.SetRotation(fingerMatrix * twistMatrix);
			Quaternion rotation;
			rotation.Slerp((std::min)(weight, 1.0f), Quaternion::Identity, fullRotation);

			// 6. 手首を中心に、手と指の骨を回す
			RotateTreeAround(*m_handBone, hand, rotation);
		}


		Vector3 TwoBoneIK::GetPosition(const Bone & bone)
		{
			const Matrix& matrix = bone.GetLocalMatrix();
			return Vector3(matrix.m[3][0], matrix.m[3][1], matrix.m[3][2]);
		}


		void TwoBoneIK::MoveTree(Bone& bone, const Matrix& delta)
		{
			// 行ベクトルなので「今の行列 → 動き」の順にかける
			bone.SetLocalMatrix(bone.GetLocalMatrix() * delta);
			for (Bone* child : bone.GetChildren())
			{
				MoveTree(*child, delta);
			}
		}


		void TwoBoneIK::RotateTreeAround(Bone& bone, const Vector3& pivot, const Quaternion& rotation)
		{
			// 中心を原点へ寄せる → 回す → 元の所へ戻す
			Matrix toOrigin;
			toOrigin.MakeTranslation(Vector3(-pivot.x, -pivot.y, -pivot.z));
			Matrix rotationMatrix;
			rotationMatrix.MakeRotationFromQuaternion(rotation);
			Matrix back;
			back.MakeTranslation(pivot);

			MoveTree(bone, toOrigin * rotationMatrix * back);
		}


		Bone* TwoBoneIK::FindBone(const std::string& name) const
		{
			if (name.empty()) return nullptr;

			const std::wstring wideName(name.begin(), name.end());
			const int boneNo = m_modelRender->FindBoneID(wideName.c_str());

			return (boneNo < 0) ? nullptr : m_modelRender->GetBone(boneNo);
		}
	}
}
