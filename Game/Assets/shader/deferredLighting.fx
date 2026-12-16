/*!
 * @brief ディファードライティング
 *
 * G-Buffer(アルベド・法線・ワールド座標)とシャドウマップを読んで、
 * 画面のピクセルごとにライティングと影を計算する。
 * 画面全体に1枚のスプライトとして描画される(RenderingEngine::Execute のライティングパス)。
 *
 * ライティングの計算は model.fx と同じ。
 * 違うのは、法線・ワールド座標などを、頂点シェーダーからではなく G-Buffer から読むところ。
 */

////////////////////////////////////////////////
// スプライト共通の定数バッファ(Sprite クラスが b0 に繋ぐ)
////////////////////////////////////////////////
cbuffer cb : register(b0)
{
    float4x4 mvp;       // モデルビュープロジェクション行列
    float4 mulColor;    // 乗算カラー(使わない)
};


// 影の構造体(model.fx と共通)
#include "ShadowParam.hlsli"


////////////////////////////////////////////////
// ライトの構造体(model.fx / SceneLight.h と同じ並び)
////////////////////////////////////////////////
struct DirectionLight
{
    float3 direction;
    float pad0;
    float3 color;
    float pad1;
};

struct AmbientLight
{
    float3 ambient;
    float pad2;
};

struct Light
{
    float3 eyePos;
    float specPower;
    float reflectPower;
    float3 pad3;
};

struct PTLight
{
    float3 ptPosition;
    float ptRange;
    float3 ptColor;
    float pad6;
    float3 ptDirection;
    float ptAngle;
};

// 輪郭線の種類の数(SceneLight::MAX_OUTLINE_TYPES と必ず合わせる)
#define MAX_OUTLINE_TYPES 8

// 輪郭線の 1 種類ぶんの設定(SceneLight.h の OutlineParam と同じ並び)
struct OutlineParam
{
    float3 color;        // 線の色(solid = 1 の時)
    float widthRate;     // 太さの倍率(基本の太さ × これ。0 なら付けない)
    float solid;         // 1 = color の単色、0 = テクスチャの色 × darkRate
    float darkRate;      // テクスチャの色を暗くする割合
    float distanceFade;  // 遠くで細くする強さ(0 = 細くしない、1 = 一番遠いと 0 まで細くなる)
    float pad;
};

// ライトの定数バッファ(Sprite の拡張定数バッファとして b1 に繋ぐ)
cbuffer LightCB : register(b1)
{
    DirectionLight directionLight;
    AmbientLight ambientLight;
    Light light;
    ShadowParam shadowParam;
    PTLight ptLight[4];
    int numPtLights;
    float3 pad7;
    // 輪郭線(SceneLight.h の LightCB と同じ並び)
    OutlineParam outlineList[MAX_OUTLINE_TYPES];  // 種類ごとの線の設定
    float outlineBaseWidth;         // 基本の太さ(ピクセル。倍率 1.0 の太さ)
    float outlineDepthThreshold;    // 手前と奥のキャラの間にも線を引く、距離の差
    float outlineMaxWidth;          // 全部の種類の中で一番太い線(ピクセル。まわりを調べる範囲。0 なら線を出さない)
    float outlineFadeStart;         // この距離から細くなり始める
    float outlineFadeEnd;           // この距離で一番細くなる
    float3 pad8;
};


////////////////////////////////////////////////
// テクスチャ(SpriteInitData::m_textures の順番で t0 から繋がる)
////////////////////////////////////////////////
Texture2D<float4> g_albedoTexture   : register(t0);   // アルベド(素材の色)
Texture2D<float4> g_normalTexture   : register(t1);   // 法線(xyz = 0~1に詰めた法線、w = スペキュラの強さ)
Texture2D<float4> g_worldPosTexture : register(t2);   // ワールド座標(xyz = 座標、w = 1ならモデルがある)
Texture2D<float4> g_shadowAtlas     : register(t3);   // シャドウマップ(キャラクターごとに 1 マスずつ使う)

sampler Sampler : register(s0);

// 影の計算(LightCB の後に読み込む)
#include "CharacterShadow.hlsli"


////////////////////////////////////////////////
// 頂点シェーダー(sprite.fx と同じ)
////////////////////////////////////////////////
struct VSInput
{
    float4 pos : POSITION;
    float2 uv  : TEXCOORD0;
};

struct PSInput
{
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD0;
};

PSInput VSMain(VSInput In)
{
    PSInput psIn;
    psIn.pos = mul(mvp, In.pos);
    psIn.uv = In.uv;
    return psIn;
}


/////////////////////////////////////////////////
// 拡散反射光(model.fx と同じ)
/////////////////////////////////////////////////
float3 CalcDiffuseLight(DirectionLight dirLig, float3 normal)
{
    float t = max(0.0f, dot(normal, -dirLig.direction));
    return dirLig.color * t;
}

/////////////////////////////////////////////////
// 鏡面反射光(model.fx と同じ)
/////////////////////////////////////////////////
float3 CalcSpecularLight(DirectionLight dirLig, Light lig, float3 normal, float3 worldPos, float specPower)
{
    float3 refVec = reflect(dirLig.direction, normal);
    float3 toEye = normalize(lig.eyePos - worldPos);

    float t = pow(max(0.0f, dot(refVec, toEye)), lig.specPower);

    float3 specLig = dirLig.color * t;
    specLig *= specPower * lig.reflectPower;
    return specLig;
}

//////////////////////////////////////////////////
// スポットライトの拡散反射光(model.fx と同じ)
//////////////////////////////////////////////////
float3 CalcSpotLight(PTLight pt, float3 normal, float3 worldPos)
{
    float3 ligDir = normalize(worldPos - pt.ptPosition);
    float ligDis = length(worldPos - pt.ptPosition);

    // 距離による減衰
    float disAffect = saturate(1.0f - ligDis / pt.ptRange);
    disAffect = pow(disAffect, 3.0f);

    // 角度による減衰
    float cosAngle = dot(ligDir, normalize(pt.ptDirection));
    float angle = abs(acos(cosAngle));
    float angleAffect = saturate(1.0f - angle / radians(pt.ptAngle));
    angleAffect = pow(angleAffect, 0.5f);

    float t = max(0.0f, dot(normal, -ligDir));
    return pt.ptColor * t * disAffect * angleAffect;
}


////////////////////////////////////////////////
// 輪郭線(アウトライン)
////////////////////////////////////////////////

// G-Buffer のワールド座標の w の印(renderToGBuffer.fx と同じ)
static const float OUTLINE_TARGET_MARK = 1.5f;      // これより大きければ「輪郭線を付けるモデル」(w = 2 + 種類の番号)
static const float OUTLINE_TYPE_MARK_BASE = 2.0f;   // 種類 0 の印(種類の番号 = w - 2)
// 線の太さの上限(ピクセル。太くするほど、調べるピクセルが増えて重くなる)
static const int OUTLINE_MAX_WIDTH = 8;

/*!
 * @brief 輪郭線の太さ(ピクセル)を求める
 * @param type 種類の番号
 * @param lineDepth 線のキャラのカメラからの距離
 * @details 基本の太さ × 種類の倍率。distanceFade が 0 より大きい種類は、遠いほど細くする
 */
float CalcOutlineWidth(int type, float lineDepth)
{
    const float fade = 1.0f - outlineList[type].distanceFade * smoothstep(outlineFadeStart, outlineFadeEnd, lineDepth);
    return outlineBaseWidth * outlineList[type].widthRate * fade;
}

/*!
 * @brief 輪郭線の色を求める
 * @param type 種類の番号
 * @param textureColor 線のキャラのテクスチャの色
 * @details solid = 1 なら単色、0 ならテクスチャの色を暗くした色
 */
float3 CalcOutlineColor(int type, float3 textureColor)
{
    return lerp(textureColor * outlineList[type].darkRate, outlineList[type].color, outlineList[type].solid);
}

/*!
 * @brief このピクセルに輪郭線をどれだけ塗るかを調べる
 * @param texel このピクセルの位置
 * @param depth このピクセルのカメラからの距離(背景なら、とても大きい値)
 * @param isTarget このピクセルが「輪郭線を付けるモデル」か
 * @param lineDepth 線を塗る時、その線のキャラのカメラからの距離(DoF のピントに使う)
 * @param lineColor 線を塗る時、その線の色
 * @return 線の濃さ(0 = 塗らない、1 = 線の色だけ)
 * @details 線は、キャラクターの外側に引く。まわり 8 方向を、1 ピクセルから一番太い線の太さまで調べて、
 *          「輪郭線を付けるモデル」があり、その種類の線の太さの中なら塗る。
 *          太さが小数の時は、一番外側のピクセルを薄く塗る(1.3 なら 2 ピクセル目を 0.3 の濃さ)。
 *          自分もキャラクターの時は、相手が outlineDepthThreshold より手前にいる時だけ塗る
 *          (重なったキャラの間にも線が出る。同じキャラの中には出ない)
 */
float CalcOutline(int3 texel, float depth, bool isTarget, out float lineDepth, out float3 lineColor)
{
    lineDepth = depth;
    lineColor = float3(0.0f, 0.0f, 0.0f);
    float coverage = 0.0f;

    static const int2 directionList[8] =
    {
        int2( 1, 0), int2(-1, 0), int2(0,  1), int2( 0, -1),
        int2( 1, 1), int2(-1, 1), int2(1, -1), int2(-1, -1),
    };

    const int searchWidth = min((int)ceil(outlineMaxWidth), OUTLINE_MAX_WIDTH);
    for (int distance = 1; distance <= searchWidth; distance++)
    {
        for (int i = 0; i < 8; i++)
        {
            const int3 neighborTexel = texel + int3(directionList[i] * distance, 0);
            const float4 neighbor = g_worldPosTexture.Load(neighborTexel);
            if (neighbor.w <= OUTLINE_TARGET_MARK)
            {
                continue;
            }

            const float neighborDepth = length(neighbor.xyz - light.eyePos);
            if (isTarget && neighborDepth >= depth - outlineDepthThreshold)
            {
                continue;
            }

            // 印から種類の番号を取り出して、その種類の線の太さで濃さを決める
            const int type = clamp((int)round(neighbor.w - OUTLINE_TYPE_MARK_BASE), 0, MAX_OUTLINE_TYPES - 1);
            const float width = CalcOutlineWidth(type, neighborDepth);
            const float neighborCoverage = saturate(width - distance + 1.0f);
            if (neighborCoverage > coverage)
            {
                coverage = neighborCoverage;
                lineDepth = neighborDepth;
                lineColor = CalcOutlineColor(type, g_albedoTexture.Load(neighborTexel).xyz);
                // 一番近い所で線の色だけになったら、それ以上は調べなくてよい
                if (coverage >= 1.0f)
                {
                    return coverage;
                }
            }
        }
    }
    return coverage;
}


////////////////////////////////////////////////
// ピクセルシェーダー
////////////////////////////////////////////////
float4 PSMain(PSInput In) : SV_Target0
{
    // G-Buffer は画面と同じ大きさなので、ピクセルの位置でそのまま読む
    int3 texel = int3(In.pos.xy, 0);

    float4 worldPosData = g_worldPosTexture.Load(texel);

    // 輪郭線：キャラクターのまわりなら、線の色を混ぜる(濃さ 1 なら線の色だけ)
    // ※ 背景(w = 0)の上にも線を引くので、背景を捨てるより先に調べる
    const bool isBackground = worldPosData.w <= 0.0f;
    float outlineCoverage = 0.0f;
    float lineDepth = 0.0f;
    float3 lineColor = float3(0.0f, 0.0f, 0.0f);
    if (outlineMaxWidth > 0.0f)
    {
        const float depth = isBackground ? 1.0e+8f : length(worldPosData.xyz - light.eyePos);
        const bool isTarget = worldPosData.w > OUTLINE_TARGET_MARK;
        outlineCoverage = CalcOutline(texel, depth, isTarget, lineDepth, lineColor);
        if (outlineCoverage >= 1.0f)
        {
            // α には、カメラからの距離を入れる(DoF のピント。線はキャラと同じ距離にする)
            return float4(lineColor, lineDepth);
        }
    }

    // モデルが描かれていないところ(背景)は何もしない(メインレンダーターゲットのクリア色(空の色)が残る)
    // ※ 背景の上の薄い線は、混ぜる相手(空の色)がここでは分からないので、半分より濃ければ線の色で塗る
    if (isBackground)
    {
        if (outlineCoverage >= 0.5f)
        {
            return float4(lineColor, lineDepth);
        }
        discard;
    }

    float3 worldPos = worldPosData.xyz;
    float4 albedoColor = g_albedoTexture.Load(texel);
    float4 normalData = g_normalTexture.Load(texel);
    // 0~1 に詰めた法線を -1~1 に戻す
    float3 normal = normalize(normalData.xyz * 2.0f - 1.0f);
    float specularPower = normalData.w;

    // ディレクションライト
    float3 diffuseLig = CalcDiffuseLight(directionLight, normal);
    float3 specularLig = CalcSpecularLight(directionLight, light, normal, worldPos, specularPower);

    // スポットライト
    float3 ptDiffuse = float3(0.0f, 0.0f, 0.0f);
    for (int i = 0; i < numPtLights; i++)
    {
        ptDiffuse += CalcSpotLight(ptLight[i], normal, worldPos);
    }

    // ディレクションライトの影(キャラクターの影)
    float directionShadow = CalcCharacterShadow(g_shadowAtlas, Sampler, worldPos, normal);

    // 最終的な色(model.fx と同じ)
    float3 nonAmbientLig = diffuseLig + specularLig;
    float3 finalColor = albedoColor.xyz * (ambientLight.ambient + nonAmbientLig * (1.0f - directionShadow)) + ptDiffuse;

    // α には、カメラからの距離を入れる(DoF がピントの計算に使う。model.fx と同じ)
    float distance = length(worldPos - light.eyePos);

    // 薄い輪郭線(太さが小数の時の一番外側)は、ライティングした色に混ぜる
    // ※ 半分より濃ければ、DoF のピントは線のキャラに合わせる
    if (outlineCoverage > 0.0f)
    {
        finalColor = lerp(finalColor, lineColor, outlineCoverage);
        if (outlineCoverage >= 0.5f)
        {
            distance = lineDepth;
        }
    }
    return float4(finalColor, distance);
}
