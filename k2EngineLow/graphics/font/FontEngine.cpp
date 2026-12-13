#include "k2EngineLowPreCompile.h"
#include "FontEngine.h"

using namespace std;
using namespace DirectX;

namespace nsK2EngineLow {
	FontEngine::~FontEngine()
	{
	}
	void FontEngine::Init()
	{
		auto d3dDevice = g_graphicsEngine->GetD3DDevice();

		ResourceUploadBatch re(d3dDevice);
		re.Begin();
		// SpriteBatchのパイプラインステートを作成する。
		RenderTargetState renderTargetState;
		renderTargetState.rtvFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
		renderTargetState.numRenderTargets = 1;
		renderTargetState.dsvFormat = DXGI_FORMAT_D32_FLOAT;
		renderTargetState.sampleMask = UINT_MAX;
		renderTargetState.sampleDesc.Count = 1;

		SpriteBatchPipelineStateDescription sprBatchDesc(renderTargetState);

		D3D12_VIEWPORT viewport;
		viewport.TopLeftX = 0.0f;
		viewport.TopLeftY = 0.0f;
		viewport.Width = static_cast<FLOAT>(1920);
		viewport.Height = static_cast<FLOAT>(1080);
		// Spriteバッチを作成。
		m_spriteBatch = make_unique<SpriteBatch>(
			d3dDevice,
			re,
			sprBatchDesc,
			&viewport);

		re.End(g_graphicsEngine->GetCommandQueue());

		// いつものフォント
		m_defaultFont = CreateFontData(L"Assets/font/myfile.spritefont");
	}

	std::unique_ptr<FontData> FontEngine::CreateFontData(const wchar_t* filePath)
	{
		auto d3dDevice = g_graphicsEngine->GetD3DDevice();
		auto font = make_unique<FontData>();

		// フォントの画像を置く場所(フォント1つにつき1つ)
		D3D12_DESCRIPTOR_HEAP_DESC srvHeapDesc = {};
		srvHeapDesc.NumDescriptors = 1;
		srvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
		srvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
		if (FAILED(d3dDevice->CreateDescriptorHeap(&srvHeapDesc, IID_PPV_ARGS(&font->srvDescriptorHeap)))) {
			return nullptr;
		}

		try {
			ResourceUploadBatch re(d3dDevice);
			re.Begin();
			font->spriteFont = make_unique<SpriteFont>(
				d3dDevice,
				re,
				filePath,
				font->srvDescriptorHeap->GetCPUDescriptorHandleForHeapStart(),
				font->srvDescriptorHeap->GetGPUDescriptorHandleForHeapStart());
			// 読み込みが終わるまで待つ(途中で描くと文字が出ないため)
			re.End(g_graphicsEngine->GetCommandQueue()).wait();
		}
		catch (const std::exception&) {
			// ファイルが無い・壊れている時はいつものフォントで描く
			return nullptr;
		}

		if (font->spriteFont->ContainsCharacter(L'?')) {
			font->spriteFont->SetDefaultCharacter(L'?');
		}
		return font;
	}

	const FontData* FontEngine::LoadFont(const wchar_t* filePath)
	{
		if (filePath == nullptr || filePath[0] == L'\0') {
			return nullptr;
		}
		// 読み込み済みならそれを使う
		auto it = m_fontMap.find(filePath);
		if (it != m_fontMap.end()) {
			return it->second.get();
		}

		// 失敗した時も nullptr を覚えておく(何度も読みに行かないように)
		std::unique_ptr<FontData> font = CreateFontData(filePath);
		const FontData* result = font.get();
		m_fontMap.emplace(filePath, std::move(font));
		return result;
	}

	void FontEngine::BeginDraw(RenderContext& rc, const FontData* font)
	{
		auto commandList = g_graphicsEngine->GetCommandList();
		m_spriteBatch->Begin(commandList, SpriteSortMode_Deferred, g_matIdentity);
		// 使うフォントの画像置き場をセット
		commandList->SetDescriptorHeaps(1, &GetFont(font).srvDescriptorHeap);
	}
	Vector2 FontEngine::MeasureString(const wchar_t* text, const FontData* font) const
	{
		if (text == nullptr || m_defaultFont == nullptr) {
			return Vector2(0.0f, 0.0f);
		}
		DirectX::XMFLOAT2 size;
		DirectX::XMStoreFloat2(&size, GetFont(font).spriteFont->MeasureString(text));
		return Vector2(size.x, size.y);
	}
	void FontEngine::EndDraw(RenderContext& rc)
	{
		m_spriteBatch->End();
	}

	void FontEngine::Draw(
		const wchar_t* text,
		const Vector2& position,
		const Vector4& color,
		float rotation,
		float scale,
		Vector2 pivot,
		const FontData* font
	)
	{
		GetFont(font).spriteFont->DrawString(
			m_spriteBatch.get(),
			text,
			position.vec,
			color,
			rotation,
			DirectX::XMFLOAT2(pivot.x, pivot.y),
			scale
		);
	}
}