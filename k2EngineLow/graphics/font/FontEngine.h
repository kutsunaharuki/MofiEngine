#pragma once
#include <map>


namespace nsK2EngineLow {
	/// <summary>
	/// フォント1つ分(読み込んだフォントとそのテクスチャの置き場)
	/// </summary> 
	struct FontData : public Noncopyable {
		~FontData()
		{
			if (srvDescriptorHeap != nullptr)
			{
				srvDescriptorHeap->Release();
			}
		}
		// スプライトフォント
		std::unique_ptr<DirectX::SpriteFont> spriteFont;
		// SRVのディスクリプタヒープ
		ID3D12DescriptorHeap* srvDescriptorHeap = nullptr;
	};

	/// <summary>
	/// �t�H���g�G���W���B
	/// </summary>
	/// <remarks>
	/// DirectXTK�̃t�H���g�\�������̏������`������s���N���X�B
	/// BeginDraw�Ńt�H���g�̕`��J�n�ADraw�ŕ`�惊�N�G�X�g�AEnd�Ń��N�G�X�g���ꊇ�����B
	/// �t�H���g�̕`��͂܂Ƃ߂čs���قǍ����ɂȂ�܂��B
	/// </remarks>
	/// <example>
	/// Font font;
	/// font.BeginDraw( renderContext );
	/// font.Draw("Hello world", pos, color, rot, scale, pivot);
	/// font.EndDraw( renderContext );
	/// </example>
	class FontEngine : public Noncopyable {

	public:
		/// <summary>
		/// �f�X�g���N�^�B
		/// </summary>
		~FontEngine();
		/// <summary>
		/// �������B
		/// </summary>
		void Init();
		/// <summary>
		/// フォントを読み込む(同じパスは1回だけ読み込んで、覚えておく)。
		/// </summary>
		/// <param name="filePath">.spritefont のパス</param>
		/// <returns>フォント。読み込めなかったら nullptr(いつものフォントで描かれる)</returns>
		const FontData* LoadFont(const wchar_t* filePath);
		/// <summary>
		/// �`��J�n�B
		/// </summary>
		void BeginDraw(RenderContext& rc, const FontData* font);
		/// <summary>
		/// �������`��B
		/// </summary>
		/// <param name="position">���W</param>
		/// <param name="color">�J���[</param>
		/// <param name="rotation">��]</param>
		/// <param name="scale">�g��</param>
		/// <param name="pivot">�s�{�b�g</param>
		void Draw(
			const wchar_t* text,
			const Vector2& position,
			const Vector4& color,
			float rotation,
			float scale,
			Vector2 pivot,
			const FontData* font = nullptr
		);
		/// <summary>
		/// �`��I���B
		/// </summary>
		void EndDraw(RenderContext& rc);
		/// <summary>
		/// ������̑傫���𑪂�(�g��O�̃s�N�Z����)�B
		/// </summary>
		/// <param name="text">������</param>
		/// <returns>����(x)�Əc��(y)�B���s������΁A�S�Ă̍s�����킹���傫��</returns>
		Vector2 MeasureString(const wchar_t* text,const FontData* font) const;
		/// <summary>
		/// 実際に文字が描かれる範囲を測る(拡大前のピクセル数)。
		/// </summary>
		/// <remarks>
		/// MeasureString は行の高さ(上下のすき間込み)を返すが、こちらは文字の形そのものの範囲を返す。
		/// 文字列の左上を (0, 0) として、下が +Y。
		/// </remarks>
		/// <param name="text">文字列</param>
		/// <param name="font">フォント(nullptr なら、いつものフォント)</param>
		/// <returns>左(x)・上(y)・右(z)・下(w)</returns>
		Vector4 MeasureDrawBounds(const wchar_t* text, const FontData* font = nullptr) const
		{
			if (text == nullptr || m_defaultFont == nullptr) {
				return Vector4(0.0f, 0.0f, 0.0f, 0.0f);
			}
			const RECT rect = GetFont(font).spriteFont->MeasureDrawBounds(text, DirectX::XMFLOAT2(0.0f, 0.0f));
			return Vector4(
				static_cast<float>(rect.left),
				static_cast<float>(rect.top),
				static_cast<float>(rect.right),
				static_cast<float>(rect.bottom));
		}
	private:
		/// <summary>
		/// フォントを1つ作る。
		/// </summary>
		std::unique_ptr<FontData> CreateFontData(const wchar_t* filePath);
		/// <summary>
		/// 指定が無ければ、いつものフォントを返す。
		/// </summary>
		const FontData& GetFont(const FontData* font) const
		{
			return font != nullptr ? *font : *m_defaultFont;
		}
	private:
		std::unique_ptr<DirectX::SpriteBatch> m_spriteBatch;
		std::unique_ptr<FontData> m_defaultFont;
		std::map<std::wstring, std::unique_ptr<FontData>> m_fontMap;
	};
}