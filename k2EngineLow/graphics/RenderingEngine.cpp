/**
 * @file RenderingEngine.cpp
 * @brief レンダリングエンジン
 */
#include "k2EngineLowPreCompile.h"


namespace nsK2EngineLow
{
	namespace
	{
		/** シャドウマップの解像度(縦・横。影を落とすモデルの数で、マスに分けて使う) */
		constexpr int SHADOW_MAP_RESOLUTION = 4096;
		/** 写す範囲の余白(骨から、服・帽子・指先などがはみ出す分) */
		constexpr float SHADOW_AREA_MARGIN = 30.0f;
		/** 写す範囲の大きさをそろえる単位(体が動くたびに影の細かさが変わって、ちらつかないように) */
		constexpr float SHADOW_AREA_SIZE_STEP = 8.0f;
		/** どの範囲(階)にもいないモデルの影が、足元からどれだけ下まで届くか */
		constexpr float SHADOW_DEFAULT_REACH = 800.0f;
	}


	void RenderingEngine::Execute(RenderContext& rc)
	{
		// 処理時間の計測(パスごとに CPU と GPU の時間を計る。Release では何もしない)
		// 描いた数も記録する(リストは毎フレーム空にするので、空にする前に記録する)
		K2_PROFILE_COUNTER("Shadow casters", static_cast<int>(m_shadowCasters.size()));
		K2_PROFILE_COUNTER("G-Buffer models", static_cast<int>(m_models.size()));
		K2_PROFILE_COUNTER("Finder models", static_cast<int>(m_finderModels.size()));
		K2_PROFILE_COUNTER("2D renders", static_cast<int>(m_render2DList.size()));

		//=====================================================
		// パス1: シャドウマップパス
		//=====================================================
		K2_PROFILE_BEGIN("Shadow");
		RenderShadowMap(rc);
		K2_PROFILE_END();

		// =============================================
		// パス2: G-Buffer パス(ディファードレンダリング)
		// モデルを、アルベド・法線・ワールド座標の3枚に同時に描く(ライティングはまだしない)
		// =============================================

		K2_PROFILE_BEGIN("G-Buffer");

		RenderTarget* gBuffers[] = { &m_gAlbedoRT, &m_gNormalRT, &m_gDepthRT };
		const int gBufferCount = static_cast<int>(sizeof(gBuffers) / sizeof(gBuffers[0]));

		rc.WaitUntilToPossibleSetRenderTargets(gBufferCount, gBuffers);
		rc.SetRenderTargetsAndViewport(gBufferCount, gBuffers);
		rc.ClearRenderTargetViews(gBufferCount, gBuffers);

		for (auto* model : m_models)
		{
			// カメラ視点で描画(renderToGBuffer.fx)
			// ※ インスタンシング描画のモデルは、インスタンスの数だけまとめて描かれる(普通のモデルは 1)
			model->Draw(rc, model->GetNumInstance());
		}
		// 描き終わるまで待つ → 以後テクスチャとして読める
		rc.WaitUntilFinishDrawingToRenderTargets(gBufferCount, gBuffers);
		K2_PROFILE_END();

		// =============================================
		// パス3: ディファードライティングパス
		// G-Buffer とシャドウマップを読んで、ライティングと影を計算し、メインレンダーターゲットに描く
		// =============================================

		// 視点の位置を、今のカメラの位置にする(スペキュラと、DoF 用の距離の計算に使う)
		SceneLight::GetInstance().GetLightCB().light.eyePos = g_camera3D->GetPosition();

		K2_PROFILE_BEGIN("Deferred Lighting");

		rc.WaitUntilToPossibleSetRenderTarget(m_mainRenderTarget);
		rc.SetRenderTargetAndViewport(m_mainRenderTarget);
		// 空の色でクリアする(モデルが無いピクセルは、ライティングのシェーダーが discard するので、この色が残る)
		rc.ClearRenderTargetView(m_mainRenderTarget);

		m_deferredLightingSprite.Update(Vector3::Zero, Quaternion::Identity, Vector3::One);
		m_deferredLightingSprite.Draw(rc);

		// 書き込める状態になるまで待つ → 以後テクスチャとして読める
		rc.WaitUntilFinishDrawingToRenderTarget(m_mainRenderTarget);
		K2_PROFILE_END();

		// PhotoCaptureがあるならオフスクリーンレンダリングを行う
		if (m_photoCapture != nullptr)
		{
			// ファインダーを覗いている時は、ファインダーのカメラでもう一度全部描くので、その分を計る
			K2_PROFILE("Finder (offscreen)");
			// ※前まではm_modelsのリストを渡していたが、m_modelsは毎フレーム空になるので、
			// m_finderModelsのリストを渡すように変更
			// オフスクリーンに渡すリストをファインダー用のリストに移す
			m_photoCapture->RenderOffscreen(rc, m_finderModels);
		}

		// ============================================
		// サブビューパス : 別のカメラで、別の描き先に描く(ステージエディタの真上・正面・横など)
		// ※ 描き先が変わるので、下のコピーパスでフレームバッファとビューポートに戻す
		// ============================================
		RenderSubViews(rc);

		// ============================================
		// 1 回だけ描くパス : 頼まれた物を、それぞれの描き先に 1 回だけ描く(ミッションの見本の絵など)
		// ※ 描き先が変わるので、下のコピーパスでフレームバッファとビューポートに戻す
		// ============================================
		RenderSnapshot(rc);

		// ============================================
		// コピーパス : 加工が終わった絵を画面に出す
		// ============================================

		K2_PROFILE_BEGIN("Copy + 2D");

		// 原因 : ビューポートが、ファインダー用の640x360のままになっていて戻っていない
		g_graphicsEngine->ChangeRenderTargetToFrameBuffer(rc);
		// ビューポートをフレームバッファのサイズに戻す
		// ※これをしないと、ビューポートが小さいままになっていて、画面の左上に小さく表示されてしまうため
		rc.SetViewportAndScissor(g_graphicsEngine->GetFrameBufferViewport());

		m_copyToFrameBufferSprite.Update(Vector3::Zero, Quaternion::Identity, Vector3::One);
		m_copyToFrameBufferSprite.Draw(rc);

		// ===========================================
		// 2Dパス(スプライト・フォント・imguiはこの後 = 加工の影響を受けない)
		// ===========================================

		// PhotoCaptureがあるならオンスクリーンレンダリングを行う
		if (m_photoCapture != nullptr)
		{
			m_photoCapture->RenderOnscreen(rc);
		}

		// 登録されたスプライト・文字を、コピーパスの後に、登録した順番で描画する
		for (auto* render2D : m_render2DList)
		{
			render2D->OnRender2D(rc);
		}
		K2_PROFILE_END();

		// 毎フレームリストを空にする
		m_models.clear();
		// ファインダー用のリストを空にする
		m_finderModels.clear();
		// 2Dパスのリストを空にする
		m_render2DList.clear();
	}

	void RenderingEngine::RenderSnapshot(RenderContext& rc)
	{
		for (const Snapshot& snapshot : m_snapshotList)
		{
			RenderTarget& renderTarget = *snapshot.renderTarget;
			// 書き込める状態になるまで待つ
			rc.WaitUntilToPossibleSetRenderTarget(renderTarget);
			// 描き先を切り替えて前の絵を消す
			// ※ SetRenderTarget だけだとビューポートが前の描き先(サブビューなど)の大きさのままになる
			rc.SetRenderTargetAndViewport(renderTarget);
			rc.ClearRenderTargetView(renderTarget);
			// リクエストされたカメラで描く
			for (Model* model : snapshot.modelList)
			{
				model->Draw(rc, *snapshot.camera);
			}
			//描き終えるまで待つ → 以後テクスチャとして読める
			rc.WaitUntilFinishDrawingToRenderTarget(renderTarget);
		}

		// リクエストは1回だけ
		m_snapshotList.clear();
	}


	RenderingEngine::RenderingEngine()
		: m_screenBlurPower(0.0f)
		, m_isEnableBloom(true)
		, m_isEnableDoF(false)
		, m_bloomThreshold(1.0f)
		, m_bloomIntensity(1.0f)
		, m_photoCapture(nullptr)
	{
		// サブビューは使うまで作らない
		for (int i = 0; i < MAX_SUB_VIEW; i++)
		{
			m_isSubViewCreated[i] = false;
			m_isSubViewEnabled[i] = false;
		}

		// クリアカラー
		float mainClearColor[4] = { 0.5f,0.7f,1.0f,1.0f };

		// メインレンダリングターゲットの初期化
		m_mainRenderTarget.Create(
			FRAME_BUFFER_W, FRAME_BUFFER_H,
			1, 1,
			DXGI_FORMAT_R16G16B16A16_FLOAT, // HDR フォーマット
			DXGI_FORMAT_D32_FLOAT,
			mainClearColor
		);


		// 輝度抽出のレンダリングターゲットの初期化
		m_luminanceRT.Create(
			FRAME_BUFFER_W, FRAME_BUFFER_H,
			1, 1,
			DXGI_FORMAT_R16G16B16A16_FLOAT,
			DXGI_FORMAT_UNKNOWN
		);

		// スプライトの初期化
		m_spriteInitData.m_width = FRAME_BUFFER_W;
		m_spriteInitData.m_height = FRAME_BUFFER_H;
		m_spriteInitData.m_fxFilePath = "Assets/shader/sprite.fx";
		m_spriteInitData.m_textures[0] = &m_mainRenderTarget.GetRenderTargetTexture();
		m_copyToFrameBufferSprite.Init(m_spriteInitData);


		// 輝度抽出スプライトの初期化
		SpriteInitData luminanceSpriteInitData;
		luminanceSpriteInitData.m_width = FRAME_BUFFER_W;
		luminanceSpriteInitData.m_height = FRAME_BUFFER_H;
		luminanceSpriteInitData.m_fxFilePath = "Assets/shader/samplingLuminance.fx";
		luminanceSpriteInitData.m_textures[0] = &m_mainRenderTarget.GetRenderTargetTexture();
		luminanceSpriteInitData.m_expandConstantBuffer = &m_bloomCB;
		luminanceSpriteInitData.m_expandConstantBufferSize = sizeof(BloomCB);
		m_luminanceSprite.Init(luminanceSpriteInitData);

		// 輝度抽出の後の絵
		m_bloomBlur.Init(&m_luminanceRT.GetRenderTargetTexture());
		// mainRTを直接(輝度抽出にするとぼけない)
		m_dofBlur.Init(&m_mainRenderTarget.GetRenderTargetTexture());
		

		// 加算合成スプライトの初期化
		SpriteInitData additiveBlendSpriteInitData;
		additiveBlendSpriteInitData.m_width = FRAME_BUFFER_W;
		additiveBlendSpriteInitData.m_height = FRAME_BUFFER_H;
		additiveBlendSpriteInitData.m_fxFilePath = "Assets/shader/sprite.fx";
		// 1/2の解像度に縮小されたテクスチャを加算合成する
		additiveBlendSpriteInitData.m_textures[0] = &m_bloomBlur.GetResultTexture();
		// 加算合成にする
		additiveBlendSpriteInitData.m_alphaBlendMode = AlphaBlendMode_Add;
		m_additiveBlendSprite.Init(additiveBlendSpriteInitData);

		// シャドウマップのクリアカラーを白に設定
		float clearColor[4] = { 1.0f,1.0f,1.0f,1.0f };
		m_shadowMap.Create(
			SHADOW_MAP_RESOLUTION, SHADOW_MAP_RESOLUTION,
			1, 1,							  // ミップマップ数、配列数(1でよい)
			DXGI_FORMAT_R32_FLOAT,			  // DXGI_FORMAT_R8G8B8A8_UNORMから変わった(float 1チャンネル)
			DXGI_FORMAT_D32_FLOAT,			  // 深度バッファのフォーマット
			clearColor						  // シャドウマップのクリアカラー
		);

		// G-Buffer とディファードライティングの初期化
		// ※ ライティングのスプライトがシャドウマップを使うので、シャドウマップを作った後に行う
		InitDeferredRendering();
	}


	void RenderingEngine::InitDeferredRendering()
	{
		// ===============================
		// G-Buffer(モデルの情報を、画面のピクセルごとに3枚に書き分ける)
		// ※ フォーマットは ModelRender の deferredInitData.m_colorBufferFormat と必ず合わせる
		// ===============================

		// アルベド(素材の色)。深度バッファはこの1枚目が持つ(3枚同時に描くときは1枚目の深度が使われる)
		float albedoClearColor[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
		m_gAlbedoRT.Create(
			FRAME_BUFFER_W, FRAME_BUFFER_H,
			1, 1,
			DXGI_FORMAT_R8G8B8A8_UNORM,
			DXGI_FORMAT_D32_FLOAT,
			albedoClearColor
		);

		// 法線(xyz = 0~1 に詰めた法線、w = スペキュラの強さ)
		float normalClearColor[4] = { 0.5f, 0.5f, 1.0f, 0.0f };
		m_gNormalRT.Create(
			FRAME_BUFFER_W, FRAME_BUFFER_H,
			1, 1,
			DXGI_FORMAT_R16G16B16A16_FLOAT,
			DXGI_FORMAT_UNKNOWN,
			normalClearColor
		);

		// ワールド座標(xyz = 座標、w = 1 ならモデルがある)
		// ※ クリア色の w を 0 にしておくと、モデルが描かれなかったピクセル(背景)を見分けられる
		float worldPosClearColor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		m_gDepthRT.Create(
			FRAME_BUFFER_W, FRAME_BUFFER_H,
			1, 1,
			DXGI_FORMAT_R32G32B32A32_FLOAT,
			DXGI_FORMAT_UNKNOWN,
			worldPosClearColor
		);

		// ===============================
		// ディファードライティングのスプライト(画面全体)
		// ===============================
		SpriteInitData initData;
		initData.m_width = FRAME_BUFFER_W;
		initData.m_height = FRAME_BUFFER_H;
		initData.m_fxFilePath = "Assets/shader/deferredLighting.fx";
		// t0 ~ t2 : G-Buffer、t3 : シャドウマップ(シェーダーの register と順番を合わせる)
		initData.m_textures[0] = &m_gAlbedoRT.GetRenderTargetTexture();
		initData.m_textures[1] = &m_gNormalRT.GetRenderTargetTexture();
		initData.m_textures[2] = &m_gDepthRT.GetRenderTargetTexture();
		initData.m_textures[3] = &m_shadowMap.GetRenderTargetTexture();
		// b1 : ライトの定数バッファ(描画のたびに VRAM にコピーされるので、ImGui で変えた値もすぐ反映される)
		initData.m_expandConstantBuffer = &SceneLight::GetInstance().GetLightCB();
		initData.m_expandConstantBufferSize = sizeof(SceneLight::LightCB);
		// 描き先はメインレンダーターゲット(HDR)
		initData.m_colorBufferFormat[0] = DXGI_FORMAT_R16G16B16A16_FLOAT;
		m_deferredLightingSprite.Init(initData);
	}


	void RenderingEngine::InitializeLight()
	{
		// 長いから省略
		auto& scLight = SceneLight::GetInstance();

		// シーンライトからディレクションライトの向きを取得してくる
		const Vector3 lightPos = Vector3(500.0f, 500.0f, 500.0f);
		const Vector3 targetPos = Vector3::Zero;
		Vector3 lightDir = targetPos - lightPos;
		lightDir.Normalize();
		scLight.SetDirection(lightDir);
	}


	void RenderingEngine::SetShadowArea(const int index, const Vector3& areaMin, const Vector3& areaMax)
	{
		if (index < 0 || index >= MAX_SHADOW_AREA) return;

		m_shadowAreaMin[index] = areaMin;
		m_shadowAreaMax[index] = areaMax;
	}


	float RenderingEngine::FindShadowFloorY(const Vector3& position) const
	{
		for (int i = 0; i < MAX_SHADOW_AREA; i++)
		{
			const Vector3& areaMin = m_shadowAreaMin[i];
			const Vector3& areaMax = m_shadowAreaMax[i];
			if (position.x >= areaMin.x && position.x <= areaMax.x
				&& position.y >= areaMin.y && position.y <= areaMax.y
				&& position.z >= areaMin.z && position.z <= areaMax.z)
			{
				return areaMin.y;
			}
		}
		return position.y - SHADOW_DEFAULT_REACH;
	}


	void RenderingEngine::RenderShadowMap(RenderContext& rc)
	{
		SceneLight::ShadowParam& shadow = SceneLight::GetInstance().GetLightCB().shadowParam;

		// 影を落とすモデルの数に合わせて、シャドウマップを同じ大きさのマスに分ける
		// (9 人なら 3 x 3、31 人なら 6 x 6。少ないほど 1 人分が細かくなる)
		const int casterNum = min(static_cast<int>(m_shadowCasters.size()), SceneLight::MAX_SHADOW_CASTER);
		int gridCount = 1;
		while (gridCount * gridCount < casterNum) gridCount++;
		const int tileResolution = SHADOW_MAP_RESOLUTION / gridCount;

		shadow.casterNum = casterNum;
		shadow.atlasSize = static_cast<float>(SHADOW_MAP_RESOLUTION);
		shadow.tileSize = static_cast<float>(tileResolution) / SHADOW_MAP_RESOLUTION;

		// 書き込める状態になるまで待つ
		rc.WaitUntilToPossibleSetRenderTarget(m_shadowMap);
		// 描き先をシャドウマップに切り替え
		rc.SetRenderTargetAndViewport(m_shadowMap);
		// 白でクリア(Create で渡したクリア色)
		rc.ClearRenderTargetView(m_shadowMap);

		for (int i = 0; i < casterNum; i++)
		{
			const ShadowCaster& caster = m_shadowCasters[i];
			SceneLight::ShadowCasterParam& param = shadow.casterList[i];
			CalcShadowCasterArea(caster, tileResolution, param);

			// 自分のマスにだけ描く
			const int tileX = (i % gridCount) * tileResolution;
			const int tileY = (i / gridCount) * tileResolution;
			param.tileOffsetU = static_cast<float>(tileX) / SHADOW_MAP_RESOLUTION;
			param.tileOffsetV = static_cast<float>(tileY) / SHADOW_MAP_RESOLUTION;

			D3D12_VIEWPORT viewport;
			viewport.TopLeftX = static_cast<float>(tileX);
			viewport.TopLeftY = static_cast<float>(tileY);
			viewport.Width = static_cast<float>(tileResolution);
			viewport.Height = static_cast<float>(tileResolution);
			viewport.MinDepth = 0.0f;
			viewport.MaxDepth = 1.0f;
			rc.SetViewportAndScissor(viewport);
			// ※ SetViewportAndScissor はシザリング矩形を左上(0, 0)から作るので、自分のマスに合わせ直す
			D3D12_RECT scissorRect;
			scissorRect.left = tileX;
			scissorRect.top = tileY;
			scissorRect.right = tileX + tileResolution;
			scissorRect.bottom = tileY + tileResolution;
			rc.SetScissorRect(scissorRect);

			// ライトから見る行列(横 = right、縦 = up、奥 = direction)
			Matrix view = Matrix::Identity;
			const Vector3* axisList[] = { &shadow.right, &shadow.up, &shadow.direction };
			for (int axis = 0; axis < 3; axis++)
			{
				view.m[0][axis] = axisList[axis]->x;
				view.m[1][axis] = axisList[axis]->y;
				view.m[2][axis] = axisList[axis]->z;
			}
			view.m[3][0] = -param.centerX;
			view.m[3][1] = -param.centerY;
			view.m[3][2] = -param.nearDepth;
			// 平行投影(写す範囲を -1 ~ 1、奥行きを 0 ~ 1 にする)
			Matrix projection = Matrix::Identity;
			projection.m[0][0] = 1.0f / param.halfSize;
			projection.m[1][1] = 1.0f / param.halfSize;
			projection.m[2][2] = 1.0f / param.depthRange;

			// ※ Model の行列の定数バッファは 1 つしかないので、1 つのモデルを 1 フレームに 2 回描かない
			caster.model->Draw(rc, view, projection);
		}

		// シャドウキャスターリストを毎フレーム空にする
		m_shadowCasters.clear();

		// 描き終わるまで待つ → 以後テクスチャとして読める
		rc.WaitUntilFinishDrawingToRenderTarget(m_shadowMap);
	}


	void RenderingEngine::CalcShadowCasterArea(const ShadowCaster& caster, const int tileResolution, SceneLight::ShadowCasterParam& outParam) const
	{
		const SceneLight::ShadowParam& shadow = SceneLight::GetInstance().GetLightCB().shadowParam;

		// ライトから見た、体の端から端まで(x = 横、y = 縦、z = 奥行き)
		Vector3 boundsMin(FLT_MAX, FLT_MAX, FLT_MAX);
		Vector3 boundsMax(-FLT_MAX, -FLT_MAX, -FLT_MAX);
		auto addPoint = [&](const Vector3& point)
		{
			const Vector3 lightPoint(shadow.right.Dot(point), shadow.up.Dot(point), shadow.direction.Dot(point));
			boundsMin.x = min(boundsMin.x, lightPoint.x);
			boundsMin.y = min(boundsMin.y, lightPoint.y);
			boundsMin.z = min(boundsMin.z, lightPoint.z);
			boundsMax.x = max(boundsMax.x, lightPoint.x);
			boundsMax.y = max(boundsMax.y, lightPoint.y);
			boundsMax.z = max(boundsMax.z, lightPoint.z);
		};

		const Matrix& world = caster.model->GetWorldMatrix();
		if (caster.skeleton != nullptr && caster.skeleton->GetNumBones() > 0)
		{
			// 骨の位置は、今のポーズに合わせて動く(腕を上げれば広く、しゃがめば小さくなる)
			for (int i = 0; i < caster.skeleton->GetNumBones(); i++)
			{
				const Matrix& bone = caster.skeleton->GetBone(i)->GetWorldMatrix();
				addPoint(Vector3(bone.m[3][0], bone.m[3][1], bone.m[3][2]));
			}
		}
		else
		{
			// 骨が無いモデルは、モデルの箱の 8 つの角
			for (int i = 0; i < 8; i++)
			{
				Vector3 corner(
					(i & 1) ? caster.localMax.x : caster.localMin.x,
					(i & 2) ? caster.localMax.y : caster.localMin.y,
					(i & 4) ? caster.localMax.z : caster.localMin.z);
				world.Apply(corner);
				addPoint(corner);
			}
		}

		// マスは正方形なので、横と縦の大きい方に合わせる
		const float sizeX = boundsMax.x - boundsMin.x;
		const float sizeY = boundsMax.y - boundsMin.y;
		const float halfSize = max(sizeX, sizeY) * 0.5f + SHADOW_AREA_MARGIN;
		outParam.halfSize = ceilf(halfSize / SHADOW_AREA_SIZE_STEP) * SHADOW_AREA_SIZE_STEP;

		// 真ん中を、シャドウマップの 1 ピクセルの単位にそろえる(少し動いた時に、影のふちがちらつかないように)
		const float texelSize = outParam.halfSize * 2.0f / tileResolution;
		outParam.centerX = floorf((boundsMin.x + boundsMax.x) * 0.5f / texelSize) * texelSize;
		outParam.centerY = floorf((boundsMin.y + boundsMax.y) * 0.5f / texelSize) * texelSize;
		outParam.nearDepth = boundsMin.z - SHADOW_AREA_MARGIN;
		outParam.depthRange = boundsMax.z - boundsMin.z + SHADOW_AREA_MARGIN * 2.0f;

		// 影を落とす一番下の高さ(今いる階の床)
		outParam.floorY = FindShadowFloorY(Vector3(world.m[3][0], world.m[3][1], world.m[3][2]));
	}


	void RenderingEngine::EnableSubView(const int index, const int width, const int height)
	{
		if (index < 0 || index >= MAX_SUB_VIEW) return;

		// 描き先は最初の 1 回だけ作る
		if (!m_isSubViewCreated[index])
		{
			// 何も描かれなかったところ(背景)の色
			float clearColor[4] = { 0.22f, 0.22f, 0.25f, 1.0f };
			// ※ フォーマットは、サブビュー用のモデル(model.fx)の m_colorBufferFormat と必ず合わせる
			m_subViewRT[index].Create(
				width, height,
				1, 1,
				DXGI_FORMAT_R16G16B16A16_FLOAT,
				DXGI_FORMAT_D32_FLOAT,
				clearColor
			);
			m_isSubViewCreated[index] = true;
		}
		m_isSubViewEnabled[index] = true;
	}


	void RenderingEngine::DisableSubView(const int index)
	{
		if (index < 0 || index >= MAX_SUB_VIEW) return;
		m_isSubViewEnabled[index] = false;
	}


	bool RenderingEngine::IsSubViewEnabled(const int index) const
	{
		if (index < 0 || index >= MAX_SUB_VIEW) return false;
		return m_isSubViewEnabled[index];
	}


	bool RenderingEngine::IsAnySubViewEnabled() const
	{
		for (int i = 0; i < MAX_SUB_VIEW; i++)
		{
			if (m_isSubViewEnabled[i]) return true;
		}
		return false;
	}


	void RenderingEngine::RenderSubViews(RenderContext& rc)
	{
		if (IsAnySubViewEnabled())
		{
			K2_PROFILE_BEGIN("Sub Views");
			for (int i = 0; i < MAX_SUB_VIEW; i++)
			{
				if (!m_isSubViewEnabled[i]) continue;

				RenderTarget& renderTarget = m_subViewRT[i];
				// 書き込める状態になるまで待つ
				rc.WaitUntilToPossibleSetRenderTarget(renderTarget);
				// 描き先をサブビューに切り替え(ビューポートもサブビューの大きさになる)
				rc.SetRenderTargetAndViewport(renderTarget);
				// 前のフレームの絵をクリア
				rc.ClearRenderTargetView(renderTarget);

				for (auto* model : m_subViewModels[i])
				{
					// サブビューのカメラで描く
					// ※ インスタンシング描画のモデルは、インスタンスの数だけまとめて描かれる(普通のモデルは 1)
					model->Draw(rc, m_subViewCamera[i], model->GetNumInstance());
				}

				// 描き終わるまで待つ → 以後テクスチャとして読める(ImGui のウィンドウに出せる)
				rc.WaitUntilFinishDrawingToRenderTarget(renderTarget);
			}
			K2_PROFILE_END();
		}

		// 毎フレームリストを空にする
		for (int i = 0; i < MAX_SUB_VIEW; i++)
		{
			m_subViewModels[i].clear();
		}
	}
}