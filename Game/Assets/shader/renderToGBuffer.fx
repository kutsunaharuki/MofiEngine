
struct SPSIn
{
    float4 pos      : SV_POSITION;
    float3 normal   : NORMAL;      
    float3 tangent  : TANGENT;
    float3 biNormal : BINORMAL;
    float2 uv       : TEXCOORD0;
    float3 worldPos : TEXCOORD1;
};

#include "ModelVSCommon.hlsli"

struct SPSOut
{
    float4 albedo   : SV_Target0;
    float4 normal   : SV_Target1;
    float4 worldPos : SV_Target2;
};

Texture2D<float4> albedoTexture : register(t0);
// ノーマルマップ(マテリアルが t1 に繋ぐ。model.fx と同じ)
Texture2D<float4> normalMap : register(t1);
// スペキュラマップ(マテリアルが t2 に繋ぐ。model.fx と同じ)
Texture2D<float4> specularMap : register(t2);
sampler Sampler : register(s0);


///////////////////////////////////////////////
// 法線マップからワールド空間の法線を復元する(model.fx と同じ)
///////////////////////////////////////////////
float3 CalcNormalFromMap(Texture2D<float4> map, sampler samp, float2 uv, float3 tangent, float3 biNormal, float3 normal)
{
    float3 localNormal = map.Sample(samp, uv).xyz;
    localNormal = (localNormal * 2.0f) - 1.0f;

    return normalize(
          tangent  * localNormal.x
        + biNormal * localNormal.y
        + normal   * localNormal.z
    );
}


SPSIn VSMainCore(SVSIn vsIn, float4x4 mWorldLocal, uniform bool isUsePreComputedVertexBuffer)
{
    SPSIn psIn;

    psIn.pos = CalcVertexPositionInWorldSpace(vsIn.pos, mWorldLocal, isUsePreComputedVertexBuffer);
    psIn.worldPos = psIn.pos;

    psIn.pos = mul(mView, psIn.pos);
    psIn.pos = mul(mProj, psIn.pos);

    CalcVertexNormalTangentBiNormalInWorldSpace(
        psIn.normal, psIn.tangent, psIn.biNormal,
        mWorldLocal, vsIn.normal, vsIn.tangent, vsIn.biNormal,
        isUsePreComputedVertexBuffer
    );

    psIn.uv = vsIn.uv;
    return psIn;
}


// modelMark : G-Buffer のワールド座標の w に入れる印
//   1 = ふつうのモデル、2 以上 = 輪郭線を付けるモデル(2 + 種類の番号)。0 は背景(クリア色)
SPSOut PSMainCore(SPSIn In, float modelMark)
{
    SPSOut psOut;
    // アルベド : テクスチャの色をそのまま
    psOut.albedo = albedoTexture.Sample(Sampler, In.uv);

    // 法線 : ノーマルマップで凹凸を足してから、(-1 ~ 1)を(0 ~ 1)に詰める
    float3 normal = CalcNormalFromMap(normalMap, Sampler, In.uv, In.tangent, In.biNormal, In.normal);
    psOut.normal.xyz = normal * 0.5f + 0.5f;
    // 法線の w には、スペキュラの強さを入れる(ライティングで使う)
    psOut.normal.w = specularMap.Sample(Sampler, In.uv).r;

    // ワールド座標 : R32G32B32A32_FLOAT なので生の値をそのまま入れられる
    // w は「ここにモデルが描かれた」という印(modelMark)。クリア色の w = 0 のところは背景(空)になる
    psOut.worldPos = float4(In.worldPos, modelMark);
    return psOut;
}


// ふつうのモデル
SPSOut PSMain(SPSIn In)
{
    return PSMainCore(In, 1.0f);
}


// 輪郭線を付けるモデル(ModelRender::SetOutlineType(種類の番号) にしたキャラクター)
// 印は 2 + 種類の番号(種類ごとに線の色と太さを変えるため)。種類の数は SceneLight::MAX_OUTLINE_TYPES と合わせる
// ※ 線そのものは deferredLighting.fx で、この印のまわりを塗って描く
// ※ うっすら消えている間は、網目で点を抜く。抜けた穴のまわりまで線で塗られないように、印は「ふつう」にする
SPSOut PSMainOutlineCore(SPSIn In, float modelMark)
{
    ClipByDither(In.pos);
    return PSMainCore(In, ditherAlpha < 1.0f ? 1.0f : modelMark);
}
SPSOut PSMainOutline0(SPSIn In) { return PSMainOutlineCore(In, 2.0f); }
SPSOut PSMainOutline1(SPSIn In) { return PSMainOutlineCore(In, 3.0f); }
SPSOut PSMainOutline2(SPSIn In) { return PSMainOutlineCore(In, 4.0f); }
SPSOut PSMainOutline3(SPSIn In) { return PSMainOutlineCore(In, 5.0f); }
SPSOut PSMainOutline4(SPSIn In) { return PSMainOutlineCore(In, 6.0f); }
SPSOut PSMainOutline5(SPSIn In) { return PSMainOutlineCore(In, 7.0f); }
SPSOut PSMainOutline6(SPSIn In) { return PSMainOutlineCore(In, 8.0f); }
SPSOut PSMainOutline7(SPSIn In) { return PSMainOutlineCore(In, 9.0f); }