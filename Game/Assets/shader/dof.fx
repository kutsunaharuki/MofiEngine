
#include "PostProcess.hlsli"

// 輪郭線の種類の数(SceneLight::MAX_OUTLINE_TYPES と必ず合わせる)
#define MAX_OUTLINE_TYPES 8

// 輪郭線の 1 種類ぶんの設定(SceneLight.h の OutlineParam と同じ並び)
struct OutlineParam
{
    float3 color;        // 線の色(solid = 1 の時)
    float widthRate;     // 太さの倍率(基本の太さ × これ。0 なら付けない)
    float solid;         // 1 = color の単色、0 = キャラの色 × darkRate
    float darkRate;      // キャラの色を暗くする割合
    float distanceFade;  // 遠くで細くする強さ(0 = 細くしない)
    float pad;
};

cbuffer DofCB : register(b1)
{
    float focusDistance; // ピントが合う距離
    float focusRange;    // ピントの合う幅(この外は全ボケ)
    float sharpRange;    // くっきり見える幅
    float pad0;          // 空き(パディング)
    OutlineParam outlineList[MAX_OUTLINE_TYPES];  // 種類ごとの線の設定
    float outlineBaseWidth;       // 基本の太さ(ピクセル。倍率 1.0 の太さ)
    float outlineDepthThreshold;  // キャラ同士が重なったとき、この距離より手前なら線を出す
    float outlineMaxWidth;        // 全部の種類の中で一番太い線(ピクセル。まわりを調べる範囲。0 なら線を出さない)
    float outlineFadeStart;       // この距離から細くなり始める
    float outlineFadeEnd;         // この距離で一番細くなる
    float3 pad1;                  // 空き(パディング)
};

Texture2D<float4> mainTexture : register(t0);
Texture2D<float4> bokeTexture : register(t1);
sampler Sampler : register(s0);

// 輪郭線の太さの上限(ピクセル。探す回数が増えすぎないようにする。deferredLighting.fx と合わせる)
static const int OUTLINE_MAX_WIDTH = 8;
// 輪郭線の種類ごとに、α の距離をずらす幅(model.fx と合わせる)
static const float OUTLINE_TYPE_DISTANCE_STRIDE = 100000.0f;


/**
 * @brief α の値を、距離と輪郭線の種類に分ける
 * @param w     ファインダーのRTの α
 * @param type  輪郭線の種類の番号(線を付けないモデル・背景なら -1)
 * @return カメラからの距離
 * @details 輪郭線を付けるモデルは α = -(距離 + 種類の番号 × ずらす幅)(model.fx の PSMainOutlineN)
 */
float DecodeDistance(float w, out int type)
{
    if (w >= 0.0f)
    {
        type = -1;
        return w;
    }
    const float value = -w;
    type = clamp((int)floor(value / OUTLINE_TYPE_DISTANCE_STRIDE), 0, MAX_OUTLINE_TYPES - 1);
    return value - type * OUTLINE_TYPE_DISTANCE_STRIDE;
}


/**
 * @brief 輪郭線の太さ(ピクセル)を求める(deferredLighting.fx と同じ)
 * @param type 種類の番号
 * @param lineDepth 線のキャラのカメラからの距離
 */
float CalcOutlineWidth(int type, float lineDepth)
{
    const float fade = 1.0f - outlineList[type].distanceFade * smoothstep(outlineFadeStart, outlineFadeEnd, lineDepth);
    return outlineBaseWidth * outlineList[type].widthRate * fade;
}


/**
 * @brief 輪郭線の色を求める(deferredLighting.fx と同じ)
 * @param type 種類の番号
 * @param characterColor 線のキャラの色
 * @details ファインダーにはテクスチャの色が残っていないので、ライティング後のキャラの色を暗くする
 */
float3 CalcOutlineColor(int type, float3 characterColor)
{
    return lerp(characterColor * outlineList[type].darkRate, outlineList[type].color, outlineList[type].solid);
}


/**
 * @brief 輪郭線をどれだけ塗るかを調べる
 * @param texel      調べるピクセルの位置
 * @param depth      このピクセルのカメラからの距離
 * @param isTarget   このピクセルが輪郭線を付けるモデルかどうか
 * @param lineDepth  線を塗るときの距離(DoF のピントに使う)
 * @param lineColor  線を塗るときの色
 * @return 線の濃さ(0 = 塗らない、1 = 線の色だけ)
 * @details 輪郭線を付けるモデルの外側(背景やほかのモデル)に、まわりの印を見つけたら線を塗る
 *          太さが小数の時は、一番外側のピクセルを薄く塗る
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
            const float4 neighbor = mainTexture.Load(neighborTexel);
            int type;
            const float neighborDepth = DecodeDistance(neighbor.w, type);
            // 印でなければ線の元にならない
            if (type < 0)
            {
                continue;
            }
            // 自分もキャラの時は、十分手前のキャラだけ
            if (isTarget && neighborDepth >= depth - outlineDepthThreshold)
            {
                continue;
            }

            const float width = CalcOutlineWidth(type, neighborDepth);
            const float neighborCoverage = saturate(width - distance + 1.0f);
            if (neighborCoverage > coverage)
            {
                coverage = neighborCoverage;
                lineDepth = neighborDepth;
                lineColor = CalcOutlineColor(type, neighbor.xyz);
                if (coverage >= 1.0f)
                {
                    return coverage;
                }
            }
        }
    }
    return coverage;
}


float4 PSMain(PSInput In) : SV_Target0
{
    // ファインダーのRTとこのスプライトは同じ大きさなので、ピクセルの位置でそのまま読む
    // ※ Sample(補間)だと、印入りの α と普通の α が混ざって距離が壊れるので Load で読む
    int3 texel = int3(In.pos.xy, 0);
    // xyz = くっきり色、w = 距離(輪郭線を付けるモデルは印入り)
    float4 sharp = mainTexture.Load(texel);
    float3 boke = bokeTexture.Sample(Sampler, In.uv).xyz;

    // 印を外して距離に戻す
    int type;
    float depth = DecodeDistance(sharp.w, type);
    float3 sharpColor = sharp.xyz;

    // 輪郭線(一番太い線が 0 なら、どの種類も線を出さない)
    if (outlineMaxWidth > 0.0f)
    {
        float lineDepth;
        float3 lineColor;
        const float coverage = CalcOutline(texel, depth, type >= 0, lineDepth, lineColor);
        if (coverage > 0.0f)
        {
            sharpColor = lerp(sharpColor, lineColor, coverage);
            // 線はキャラと同じ距離にして、キャラと一緒にボケるようにする(半分より濃い線だけ)
            if (coverage >= 0.5f)
            {
                depth = lineDepth;
            }
        }
    }

    // くっきりの幅の中は 0、そこから離れるほど 1
    float rate = saturate((abs(depth - focusDistance) - sharpRange) / focusRange);
    return float4(lerp(sharpColor, boke, rate), 1.0f);
}
