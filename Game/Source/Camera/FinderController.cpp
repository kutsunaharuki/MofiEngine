/**
 * @file FinderController.cpp
 * @brief ファインダー(写真撮影)の操作
 */
#include "stdafx.h"
#include "FinderController.h"
#include "Source/UI/FinderMenu/FinderMenu.h"
#include "Source/Util/ScreenPosition.h"
#include "Source/Util/RayCast.h"
#include "Source/Sound/SoundManager.h"
#include <algorithm>
#include <cmath>


namespace app
{
	namespace camera
	{
		namespace
		{
			/** 調整用パラメーターの JSON */
			constexpr const char* FINDER_PARAMETER_PATH = "Assets/parameter/Camera/Finder.json";
			/**
			 * 被写体の顔のまわりに丸を出すか
			 * ※ 見えづらいので出さない(オートフォーカスはそのまま動く)。また出したくなったら true にする
			 */
			constexpr bool IS_SUBJECT_CIRCLE_VISIBLE = false;
			/** ファインダーの UI のレイアウトの JSON */
			constexpr const char* FINDER_LAYOUT_PATH = "Assets/parameter/UI/Finder/Finder.json";
		}


		FinderController::FinderController()
			: m_photoCapture(nullptr)
			, m_photographerCollisionObject(nullptr)
			, m_finderMenu(nullptr)
			, m_focusSubject(nullptr)
			, m_isSubjectInRange(false)
			, m_coolTimer(0.0f)
		{}


		FinderController::~FinderController()
		{
			// 世界の時間の倍率は全体で 1 つなので、遅いまま次のシーンに残さない
			m_slowMotion.Reset();
		}


		void FinderController::Initialize(PhotoCapture* photoCapture)
		{
			m_photoCapture = photoCapture;
			m_parameter.Initialize(FINDER_PARAMETER_PATH);
			m_coolTimer = 0.0f;

			// ファインダーの UI を作る(最初は閉じている)
			m_finderLayout.Initialize<ui::FinderMenu>(FINDER_LAYOUT_PATH);
			m_finderMenu = m_finderLayout.GetMenu<ui::FinderMenu>();

			// スローモーション(ゲージ満タン・普通の速さから始める)
			m_slowMotion.Initialize();
		}


		bool FinderController::Update()
		{
			if (m_photoCapture == nullptr) return false;

			// クールタイムは、覗いていなくても進める
			m_coolTimer -= g_gameTime->GetFrameDeltaTime();
			if (m_coolTimer < 0.0f) m_coolTimer = 0.0f;

			// LB2 を押すたびに 覗く / やめる を切り替える
			if (g_pad[0]->IsTrigger(enButtonLB2))
			{
				m_photoCapture->SetFinderActive(!m_photoCapture->IsFinderActive());
			}

			// 覗いている間だけ、悪党と客を遅くする(ゲージがある間だけ。悪党の更新より先なので、このフレームから効く)
			m_slowMotion.Update(m_photoCapture->IsFinderActive());

			if (!m_photoCapture->IsFinderActive())
			{
				// 覗いていないときは、ピントを合わせている被写体はいない
				m_focusSubject = nullptr;
				m_isSubjectInRange = false;
				return false;
			}

			// 調整パラメーターを取得
			const FinderParameter& parameter = m_parameter.Get();

			// ※ オートフォーカスは、ファインダーのカメラを合わせた後の LateUpdate で行う

			// ズーム(RB1 で寄る、LB1 で引く)
			if (g_pad[0]->IsPress(enButtonRB1))
			{
				m_photoCapture->FinderZoom(parameter.zoomSpeed);
			}
			if (g_pad[0]->IsPress(enButtonLB1))
			{
				m_photoCapture->FinderZoom(-parameter.zoomSpeed);
			}

			// 撮影(RT で撮る。クールタイム中は撮れない)
			if (g_pad[0]->IsTrigger(enButtonRB2) && CanShot())
			{
				m_photoCapture->Shot();
				sound::SoundManager::GetInstance()->Play(sound::EnSoundType::SE, sound::se::SHUTTER);
				if (m_finderMenu) m_finderMenu->PlayShotFlash();
				m_coolTimer = parameter.shotCoolTime;
				return true;
			}
			return false;
		}


		void FinderController::SetMatchCheck(const bool isFaceVisible, const bool isStealing, const bool isInFocus)
		{
			if (m_finderMenu == nullptr) return;
			m_finderMenu->SetCheck(ui::FinderMenu::CheckItem::FaceVisible, isFaceVisible);
			m_finderMenu->SetCheck(ui::FinderMenu::CheckItem::Stealing, isStealing);
			m_finderMenu->SetCheck(ui::FinderMenu::CheckItem::InFocus, isInFocus);
		}


		void FinderController::LateUpdate()
		{
			if (m_photoCapture == nullptr) return;

			// 構えている間だけ、ファインダーの UI を出す
			SyncMenuOpen();

			if (m_photoCapture->IsFinderActive())
			{
				// ピントを合わせる被写体を選んで、丸を出す
				AutoFocus();

				// つまみに、今のピントとズームの量を渡す
				if (m_finderMenu)
				{
					m_finderMenu->SetFocusRate(m_photoCapture->GetFocusDistanceRate());
					m_finderMenu->SetZoomRate(m_photoCapture->GetFinderZoomRate());
					// スローモーションのゲージ
					m_finderMenu->SetSlowGauge(m_slowMotion.GetGaugeRate(), m_slowMotion.CanStart());
				}
			}

			// UI の更新(閉じている時は、メニューの中で何もしない。JSON のホットリロードもここで確認される)
			m_finderLayout.Update();
		}


		void FinderController::Render(RenderContext& rc)
		{
			// 閉じている時は、メニューの中で何も描画されない
			m_finderLayout.Render(rc);
		}


		void FinderController::SyncMenuOpen()
		{
			if (m_finderMenu == nullptr) return;

			const bool isFinderActive = m_photoCapture->IsFinderActive();
			if (isFinderActive && !m_finderMenu->IsOpen())
			{
				m_finderMenu->Open();
			}
			else if (!isFinderActive && m_finderMenu->IsOpen())
			{
				m_finderMenu->Close();
			}
		}


		void FinderController::RegisterSubject(const IPhotoSubject* subject)
		{
			// 被写体が nullptr なら登録しない
			if (subject == nullptr) return;

			// 同じ被写体は2回登録しない
			// 2回入っていると、被写体を解除した時に1つしか消えず、消えた敵のポインタが残ってしまうため
			auto it = std::find(m_subjectList.begin(), m_subjectList.end(), subject);

			// 2回目の登録なら登録しない
			if (it != m_subjectList.end()) return;

			m_subjectList.push_back(subject);
		}
		
		
		void FinderController::UnregisterSubject(const IPhotoSubject * subject)
		{
			// 解除する被写体がリストにあるか探す
			auto it = std::find(m_subjectList.begin(), m_subjectList.end(), subject);

			// 見つかったらリストから削除する
			if (it != m_subjectList.end())
			{
				m_subjectList.erase(it);
			}
		}


		bool FinderController::FindFocusSubject(SubjectOnScreen& out)
		{
			// 調整用パラメーターを取得
			const FinderParameter& parameter = m_parameter.Get();

			// 写真を撮る媒体からファインダーのカメラを取得
			Camera& camera = m_photoCapture->GetFinderCamera();
			// ファインダーのカメラから位置を取得
			const Vector3 eye = camera.GetPosition();

			// 真ん中のグリッドの大きさの半分(この中に顔がある被写体だけが候補)
			const Vector2 gridHalfSize = m_finderMenu ? m_finderMenu->GetGridHalfSize() : Vector2(0.0f, 0.0f);

			// ズームした分だけ、ピントを合わせられる距離を延ばす
			// ※ ZoomRatio は ズームなし = 1 寄るほど小さくなる(画角の比)
			const float maxDistance = parameter.autoFocusMaxDistance / m_photoCapture->GetFinderZoomRatio();

			bool isFound = false;

			// 被写体のリストを全部見て計算する
			for (const IPhotoSubject* subject : m_subjectList)
			{
				// 被写体の顔の位置を取得
				const Vector3 facePosition = subject->GetFocusPosition();

				// 被写体までの距離
				const float distance = (facePosition - eye).Length();
				// 遠すぎる被写体と、カメラと同じ位置にいる被写体は選ばない
				if (distance > maxDistance || distance < 0.001f) continue;

				// 顔を画面の位置に変える(カメラの後ろにいる被写体は選ばない)
				Vector2 screenPosition;
				if (!util::CalcScreenPosition(camera, facePosition, screenPosition)) continue;

				// 顔が真ん中のグリッドの外なら選ばない
				if (std::fabs(screenPosition.x) > gridHalfSize.x || std::fabs(screenPosition.y) > gridHalfSize.y) continue;

				// 画面の真ん中(十字)から顔までの距離(ピクセル)
				const float screenDistance = std::sqrt(screenPosition.x * screenPosition.x + screenPosition.y * screenPosition.y);

				// 今までで一番真ん中に近ければ覚えておく
				if (isFound && screenDistance >= out.screenDistance) continue;

				// 間に物があれば選ばない(柱・壁・他のキャラクターの陰にいる被写体は撮れない)
				const util::RayHit hit = util::RayCastClosest(eye, facePosition, m_photographerCollisionObject);

				if (hit.isHit && hit.hitObject != subject->GetSubjectCollisionObject()) continue;

				// 顔のまわりの丸の半径 = 顔の半径(3D)を画面に写した大きさ
				// ※ 顔の位置と、そこから顔の半径だけ上の位置を画面に写して、その差を半径にする。遠い・ズームで自動で変わる
				float circleRadius = parameter.subjectCircleMinRadius;
				Vector2 faceTopScreenPosition;
				const Vector3 faceTop(facePosition.x, facePosition.y + parameter.subjectFaceRadius, facePosition.z);
				
				if (util::CalcScreenPosition(camera, faceTop, faceTopScreenPosition))
				{
					const float dx = faceTopScreenPosition.x - screenPosition.x;
					const float dy = faceTopScreenPosition.y - screenPosition.y;
					circleRadius = std::sqrt(dx * dx + dy * dy);
				}
				
				circleRadius = TClamp<float>::Clamp(circleRadius, parameter.subjectCircleMinRadius, parameter.subjectCircleMaxRadius);

				out.subject = subject;
				out.screenPosition = screenPosition;
				out.circleRadius = circleRadius;
				out.distance = distance;
				out.screenDistance = screenDistance;
				isFound = true;
			}
			return isFound;
		}


		bool FinderController::IsCenterOnSubject(const IPhotoSubject& subject)
		{
			// 画面の真ん中 = ファインダーのカメラの正面
			Camera& camera = m_photoCapture->GetFinderCamera();
			const Vector3 eye = camera.GetPosition();
			Vector3 forward = camera.GetForward();
			forward.Normalize();

			// ピントを合わせられる距離まで、まっすぐレイを飛ばす(ズームした分だけ延ばす)
			const float maxDistance = m_parameter.Get().autoFocusMaxDistance / m_photoCapture->GetFinderZoomRatio();
			const util::RayHit hit = util::RayCastClosest(eye, eye + forward * maxDistance, m_photographerCollisionObject);

			// 最初に当たったのが被写体の体なら、十字は輪郭線の中(柱や他の人に当たったら外)
			return hit.isHit && hit.hitObject == subject.GetSubjectCollisionObject();
		}


		void FinderController::AutoFocus()
		{
			// 現在のピント距離を取得
			const float current = m_photoCapture->GetFocusDistance();
			// 目標の距離
			float target = current;
			// パラメーターを取得
			const FinderParameter& parameter = m_parameter.Get();
			// 1フレームの経過時間を取得
			const float deltaTime = g_gameTime->GetFrameDeltaTime();

			// 顔が真ん中のグリッドの中にある、一番真ん中に近い被写体を探す
			SubjectOnScreen focus;
			const bool isFound = FindFocusSubject(focus);

			if (isFound)
			{
				// ピントの目標は、その被写体の顔までの距離(エンジンの範囲の外には出さない)
				target = TClamp<float>::Clamp(focus.distance, m_photoCapture->GetFocusDistanceMin(), m_photoCapture->GetFocusDistanceMax());

				// 真ん中の十字が、被写体の輪郭線(体)の中に入っていれば「範囲内」
				// ※ 前は顔のまわりの丸で決めていたが、丸は出さなくなったので、見えている輪郭線で決める
				m_isSubjectInRange = IsCenterOnSubject(*focus.subject);

				// 顔のまわりに丸を出す(範囲内なら細い丸、範囲外なら太い丸)
				// ※ 今は出さない(IS_SUBJECT_CIRCLE_VISIBLE)
				if (IS_SUBJECT_CIRCLE_VISIBLE && m_finderMenu) m_finderMenu->ShowSubjectCircle(focus.screenPosition, focus.circleRadius, m_isSubjectInRange);
			}
			else
			{
				// 候補の被写体がいなければ、丸を出さない
				m_isSubjectInRange = false;
				if (m_finderMenu) m_finderMenu->HideSubjectCircle();

				// 被写体を見失ったら、すぐにピンボケにする(少しずつではなく、その瞬間に外す)
				// ※ 今のままにすると、一度合ったピントが、構えている間ずっと残ってしまう
				// ※ 外す先は、覗いた瞬間と同じ「一番近い距離」(PhotoCapture::ToggleFinderActive と同じ)
				//    次に被写体が見つかったら、そこから少しずつ合っていく
				m_focusSubject = nullptr;
				m_photoCapture->SetFocusDistance(m_photoCapture->GetFocusDistanceMin());
				// ※ この後の「少しずつ近づける」処理を通ると補間されて、すぐに外れなくなるので、ここで終わる
				return;
			}

			// 選んだ被写体を覚えておく(InGameSceneが撮影の判定に使う)
			m_focusSubject = focus.subject;

			// 今のピントを目標に少しずつ近づける
			// ※ マイナスを付けないと t がマイナスになり、ピントが目標から離れていく
			const float t = 1.0f - std::exp(-parameter.autoFocusSpeed * deltaTime);
			// 今のピントと目標のピントを線形補間して、ピントを設定する
			m_photoCapture->SetFocusDistance(current + (target - current) * t);
		}
	}
}
