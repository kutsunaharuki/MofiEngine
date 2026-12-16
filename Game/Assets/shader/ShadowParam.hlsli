/*!
 * @brief 影の構造体(deferredLighting.fx と model.fx で共通)
 *
 * LightCB の中で使う。影の計算は CharacterShadow.hlsli
 */
#ifndef SHADOW_PARAM_HLSLI
#define SHADOW_PARAM_HLSLI

// 影を落とすモデルの最大数(SceneLight::MAX_SHADOW_CASTER と必ず合わせる)
#define MAX_SHADOW_CASTER 64

// 影を落とすモデル 1 つ分(SceneLight.h の ShadowCasterParam と同じ並び)
struct ShadowCasterParam
{
    float2 center;       // 写す範囲の真ん中(ライトから見た横・縦)
    float halfSize;      // 写す範囲の半分の大きさ
    float nearDepth;     // 写す範囲の一番手前(ライトの向きの距離)
    float depthRange;    // 写す範囲の奥行き
    float floorY;        // これより低い所には影を落とさない(下の階に漏れないように)
    float2 tileOffset;   // アトラスの中のマスの左上(UV)
};

// 影の設定(SceneLight.h の ShadowParam と同じ並び)
struct ShadowParam
{
    float3 right;        // ライトから見た横の向き
    float tileSize;      // マス 1 つの大きさ(UV)
    float3 up;           // ライトから見た縦の向き
    float atlasSize;     // アトラスの解像度(ピクセル)
    float3 direction;    // 影を落とす光の向き
    int casterNum;       // 影を落とすモデルの数
    float softness;      // 影を落とす体から 1 離れるごとに、ふちをどれだけぼかすか
    float maxBlur;       // ぼかす幅の上限(ワールドの長さ)
    float strength;      // 影の濃さ(0 = 影なし、1 = 直接光が全部消える)
    float pad;
    ShadowCasterParam casterList[MAX_SHADOW_CASTER];
};

#endif
