/*!
 * @brief キャラクターの影(deferredLighting.fx と model.fx で共通)
 *
 * 影を落とすキャラクター 1 人ごとに、1 枚の大きなシャドウマップ(アトラス)の中の 1 マスを使う。
 * マスはキャラクターの体の大きさに合わせてあるので、カメラから遠くても、ズームしても、影の細かさは変わらない。
 *
 * ※ LightCB(shadowParam)を宣言した後に include する。
 *    (配列の入った構造体を引数で渡すと、最適化しない Debug で丸ごとコピーされて重くなるので、定数バッファを直接読む)
 *
 * 影のふちは、足元(影を落とす体が近い所)ほどくっきり、頭の影(遠い所)ほどやわらかくする。
 */
#ifndef CHARACTER_SHADOW_HLSLI
#define CHARACTER_SHADOW_HLSLI

// 自分の影が自分に落ちるしま模様(シャドウアクネ)を防ぐために、ずらす長さ(ワールドの長さ)
static const float SHADOW_DEPTH_BIAS = 1.0f;     // 深度
static const float SHADOW_NORMAL_OFFSET = 1.5f;  // 面の外側へ(光がすれすれに当たる面ほど多く)
// ぼかす幅の下限(アトラスのピクセル数。これより小さいと、ふちがギザギザに見える)
static const float SHADOW_MIN_BLUR_TEXEL = 1.5f;

// 円の中に、かたよらずに並べた点(ぼかす時に調べる場所)
static const int SHADOW_SAMPLE_COUNT = 32;
static const float2 SHADOW_SAMPLE_LIST[SHADOW_SAMPLE_COUNT] =
{
    float2( 0.125000f,  0.000000f),
    float2(-0.159645f,  0.146248f),
    float2( 0.024436f, -0.278438f),
    float2( 0.201222f,  0.262459f),
    float2(-0.369268f, -0.065318f),
    float2( 0.349802f, -0.222516f),
    float2(-0.117002f,  0.435242f),
    float2(-0.223136f, -0.429634f),
    float2( 0.484115f,  0.176798f),
    float2(-0.503641f,  0.207896f),
    float2( 0.242788f, -0.518824f),
    float2( 0.179414f,  0.572001f),
    float2(-0.540757f, -0.313380f),
    float2( 0.634370f, -0.139464f),
    float2(-0.387146f,  0.550675f),
    float2(-0.089440f, -0.690200f),
    float2( 0.549072f,  0.462758f),
    float2(-0.738878f,  0.030555f),
    float2( 0.538955f, -0.536332f),
    float2(-0.036058f,  0.779792f),
    float2(-0.512818f, -0.614527f),
    float2( 0.812360f,  0.109302f),
    float2(-0.688311f,  0.478909f),
    float2( 0.188086f, -0.836061f),
    float2( 0.435033f,  0.759191f),
    float2(-0.850448f, -0.271316f),
    float2( 0.826102f, -0.381680f),
    float2(-0.357888f,  0.855156f),
    float2(-0.319407f, -0.888034f),
    float2( 0.849909f,  0.446688f),
    float2(-0.944035f,  0.248844f),
    float2( 0.536596f, -0.834530f),
};

/*!
 * @brief アトラスの 1 点を、まわり 4 ピクセルをなめらかに混ぜて比べる
 * @return 0 = 光が当たる、1 = 影
 */
float CompareShadowDepth(Texture2D<float4> atlas, sampler atlasSampler, float2 uv, float compareDepth, float atlasSize)
{
    const float2 pixel = uv * atlasSize - 0.5f;
    const float2 rate = frac(pixel);
    // x = 左下、y = 右下、z = 右上、w = 左上
    const float4 depth = atlas.GatherRed(atlasSampler, (floor(pixel) + 1.0f) / atlasSize);
    const float4 shadow = (depth < compareDepth) ? 1.0f : 0.0f;
    return lerp(lerp(shadow.w, shadow.z, rate.x), lerp(shadow.x, shadow.y, rate.x), rate.y);
}

/*!
 * @brief 1 人分の影の濃さ
 * @param ndc マスの中の位置(-1 ~ 1)
 * @param receiverDistance マスの一番手前から、影を受ける所までの距離
 */
float CalcCasterShadow(Texture2D<float4> atlas, sampler atlasSampler, ShadowCasterParam caster, float2 ndc, float receiverDistance)
{
    const float2 uv = (ndc * float2(0.5f, -0.5f) + 0.5f) * shadowParam.tileSize + caster.tileOffset;
    // となりのマスを読まないようにする範囲
    const float2 uvMin = caster.tileOffset + 1.0f / shadowParam.atlasSize;
    const float2 uvMax = caster.tileOffset + shadowParam.tileSize - 1.0f / shadowParam.atlasSize;
    // ワールドの長さ → UV
    const float worldToUV = shadowParam.tileSize / (caster.halfSize * 2.0f);
    // 何も描かれていない所の深度は 1 なので、比べる深度は必ず 1 より小さくする
    const float compareDepth = min((receiverDistance - SHADOW_DEPTH_BIAS) / caster.depthRange, 0.9999f);

    // 1. 影を落としている体が、どれくらい離れているかを調べる
    float blockerSum = 0.0f;
    float blockerCount = 0.0f;
    const float searchRadius = shadowParam.maxBlur * worldToUV;
    [loop]
    for (int i = 0; i < SHADOW_SAMPLE_COUNT; i += 2)
    {
        const float2 sampleUV = clamp(uv + SHADOW_SAMPLE_LIST[i] * searchRadius, uvMin, uvMax);
        const float depth = atlas.Load(int3(sampleUV * shadowParam.atlasSize, 0)).r;
        if (depth < compareDepth)
        {
            blockerSum += depth;
            blockerCount += 1.0f;
        }
    }

    // 2. 離れているほど、広くぼかす(まわりに何も無ければ、光が当たっている)
    float shadow = 0.0f;
    if (blockerCount > 0.0f)
    {
        const float blockerDistance = blockerSum / blockerCount * caster.depthRange;
        const float minBlur = SHADOW_MIN_BLUR_TEXEL / (shadowParam.atlasSize * worldToUV);
        const float blur = clamp((receiverDistance - blockerDistance) * shadowParam.softness, minBlur, max(shadowParam.maxBlur, minBlur));

        [loop]
        for (int j = 0; j < SHADOW_SAMPLE_COUNT; j++)
        {
            const float2 sampleUV = clamp(uv + SHADOW_SAMPLE_LIST[j] * blur * worldToUV, uvMin, uvMax);
            shadow += CompareShadowDepth(atlas, atlasSampler, sampleUV, compareDepth, shadowParam.atlasSize);
        }
        shadow /= SHADOW_SAMPLE_COUNT;
    }
    return shadow;
}

/*!
 * @brief キャラクターの影の濃さを計算する
 * @param atlas シャドウマップ(アトラス)
 * @param atlasSampler 普通のサンプラー(深度は自分で比べるので、比較サンプラーは要らない)
 * @param worldPos 影を受ける所のワールド座標
 * @param normal 影を受ける面の法線
 * @return 0 = 影なし、1 = 影
 */
float CalcCharacterShadow(Texture2D<float4> atlas, sampler atlasSampler, float3 worldPos, float3 normal)
{
    // 光がすれすれに当たる面ほど、面の外側から調べる
    const float nDotL = saturate(dot(normal, -shadowParam.direction));
    const float3 position = worldPos + normal * SHADOW_NORMAL_OFFSET * (1.0f - nDotL);
    const float3 lightPos = float3(dot(position, shadowParam.right), dot(position, shadowParam.up), dot(position, shadowParam.direction));

    float result = 0.0f;
    [loop]
    for (int i = 0; i < shadowParam.casterNum; i++)
    {
        const ShadowCasterParam caster = shadowParam.casterList[i];

        // 影が届かない所は、ここですぐ終わる(ほとんどのピクセルはここまで)
        const float2 ndc = (lightPos.xy - caster.center) / caster.halfSize;
        if (abs(ndc.x) >= 1.0f || abs(ndc.y) >= 1.0f || worldPos.y < caster.floorY)
        {
            continue;
        }
        const float receiverDistance = lightPos.z - caster.nearDepth;
        if (receiverDistance <= SHADOW_DEPTH_BIAS)
        {
            continue;
        }

        // 2 人の影が重なっても、同じ光なので、足さずに濃い方を使う
        result = max(result, CalcCasterShadow(atlas, atlasSampler, caster, ndc, receiverDistance));
    }
    return result * shadowParam.strength;
}

#endif
