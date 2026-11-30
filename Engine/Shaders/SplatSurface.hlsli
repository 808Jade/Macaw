/**
 * @file SplatSurface.hlsli
 * @brief 스플랫 맵 가중치로 레이어 Albedo와 노멀을 블렌드해 표면 값을 채웁니다. UberLit.hlsli의 ReadSurfaceMaterial 끝에서 호출합니다.
 */

#ifndef MacawSplatSurfaceIncluded
#define MacawSplatSurfaceIncluded

#include "SplatCommon.hlsli"

/**
 * @brief 가중치 합이 1이 되도록 나눕니다. 합이 0에 가까우면 레이어 0만 보이게 합니다.
 * @param Weights 스플랫 맵에서 읽은 RGBA 가중치입니다.
 * @return 합이 1인 가중치입니다.
 */
float4 SplatNormalizeWeights(float4 Weights) {
    const float Sum = {Weights.r + Weights.g + Weights.b + Weights.a};

    return Sum > 1.0e-5f ? Weights / Sum : float4(1.0f, 0.0f, 0.0f, 0.0f);
}

/**
 * @brief 레이어 텍스처를 읽을 타일링 UV를 구합니다. 지형 길이가 아니라 반복 길이로 나누므로 한 번 반복이 SplatTileLengths[Layer] 미터입니다.
 * @param Input 픽셀 입력입니다.
 * @param Layer 레이어 번호 0~3입니다.
 * @return Wrap 샘플러로 읽을 연속 UV입니다. frac을 적용하지 않아야 밉맵 이음선이 생기지 않습니다.
 */
float2 SplatTilingUV(FPixelInput Input, uint Layer) {
    const float Length = {max(SplatTileLengths[Layer], 1.0e-4f)};

    // 월드 공간은 월드 위치를, 로컬 공간은 지형 전체에 걸친 UV에 지형 길이를 곱한 로컬 위치를 반복 길이로 나눕니다.
    return SplatParameters.x > 0.5f ? Input.mWorldPosition.xy / Length : Input.mUV * SplatTerrainSize.xy / Length;
}

/**
 * @brief 스플랫 맵 가중치로 레이어를 블렌드해 표면 색과 법선을 채우고, 디버그 방식이면 조명 없이 그 값을 표시합니다.
 * @param Input 래스터라이저가 보간한 정점 출력입니다.
 * @param IsFrontFace 카메라를 향한 앞면이면 true입니다.
 * @param Surface 재질 색이 이미 들어 있는 표면 값입니다. Albedo를 곱하고 법선을 바꿉니다.
 */
void ApplySplatSurface(FPixelInput Input, bool IsFrontFace, inout FSurfaceMaterial Surface) {
    // 스플랫 맵은 지형 전체에 걸친 UV로 읽습니다. 맵이 지형 가장자리까지 덮으므로 반 텍셀 보정은 하지 않습니다.
    const float4 Raw = {SplatMap.Sample(SplatMapSampler, Input.mUV)};
    const float4 Weights = {SplatNormalizeWeights(Raw)};
    const float2 UV0 = {SplatTilingUV(Input, 0)};
    const float2 UV1 = {SplatTilingUV(Input, 1)};
    const float2 UV2 = {SplatTilingUV(Input, 2)};
    const float2 UV3 = {SplatTilingUV(Input, 3)};
    const uint Debug = {(uint)(SplatParameters.y + 0.5f)};

    if (Debug != 0) {
        float3 DebugColor = {float3(0.0f, 0.0f, 0.0f)};

        if (Debug == 1) {
            DebugColor = Raw.rgb;
        } else if (Debug == 2) {
            DebugColor = Weights.rgb;
        } else if (Debug <= 6) {
            DebugColor = Weights[Debug - 3].xxx;
        } else {
            DebugColor = float3(frac(UV0), 0.0f);
        }

        Surface.mColor.rgb = 0.0f;
        Surface.mSpecularTint = 0.0f;
        Surface.mReflectionTint = 0.0f;
        Surface.mEmissive = DebugColor;

        return;
    }

    float3 Albedo = {SplatLayerAlbedo0.Sample(MaterialSampler, UV0).rgb * Weights.x};
    Albedo += SplatLayerAlbedo1.Sample(MaterialSampler, UV1).rgb * Weights.y;
    Albedo += SplatLayerAlbedo2.Sample(MaterialSampler, UV2).rgb * Weights.z;
    Albedo += SplatLayerAlbedo3.Sample(MaterialSampler, UV3).rgb * Weights.w;

    // 0~1로 인코딩된 노멀 샘플은 가중 합이 디코딩 값의 가중 합과 같으므로, 합친 뒤 MappedNormal을 한 번만 적용합니다.
    float3 Encoded = {SplatLayerNormal0.Sample(MaterialSampler, UV0).xyz * Weights.x};
    Encoded += SplatLayerNormal1.Sample(MaterialSampler, UV1).xyz * Weights.y;
    Encoded += SplatLayerNormal2.Sample(MaterialSampler, UV2).xyz * Weights.z;
    Encoded += SplatLayerNormal3.Sample(MaterialSampler, UV3).xyz * Weights.w;

    Surface.mColor.rgb *= Albedo;
    Surface.mNormal = MappedNormal(SafeNormal(Input.mNormal), Input.mTangent, Encoded);

    if (!IsFrontFace) {
        Surface.mNormal = -Surface.mNormal;
    }
}

#endif
