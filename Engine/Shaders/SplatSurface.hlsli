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
 * @brief 두 번째 샘플의 UV 배율입니다. 1이 아닌 값이라 첫 샘플과 반복 주기가 맞물리지 않습니다.
 */
static const float SplatVariantScale = {0.71f};

/**
 * @brief 두 번째 샘플의 UV 오프셋입니다.
 */
static const float2 SplatVariantOffset = {float2(0.37f, 0.61f)};

/**
 * @brief 값 노이즈를 혼합 비율로 바꾸는 smoothstep 범위입니다. 값 노이즈는 0.3~0.7에 몰리므로 범위를 넓게 잡아 혼합이 거의 없는 영역을 줄입니다.
 */
static const float SplatVariationNoiseMin = {0.15f};
static const float SplatVariationNoiseMax = {0.85f};

/**
 * @brief 2D 좌표를 0~1 값으로 해시합니다.
 * @param P 해시할 좌표입니다.
 * @return 0~1 사이의 의사 난수입니다.
 */
float SplatHash(float2 P) {
    float3 P3 = {frac(float3(P.xyx) * 0.1031f)};
    P3 += dot(P3, P3.yzx + 33.33f);

    return frac((P3.x + P3.y) * P3.z);
}

/**
 * @brief 격자 모서리 해시를 smoothstep으로 보간한 연속 값 노이즈입니다.
 * @param P 노이즈 좌표이며 정수 간격이 격자입니다.
 * @return 0~1 사이의 연속 값입니다.
 */
float SplatValueNoise(float2 P) {
    const float2 Cell = {floor(P)};
    const float2 Fraction = {frac(P)};
    const float2 Smooth = {Fraction * Fraction * (3.0f - 2.0f * Fraction)};

    return lerp(lerp(SplatHash(Cell), SplatHash(Cell + float2(1.0f, 0.0f)), Smooth.x), lerp(SplatHash(Cell + float2(0.0f, 1.0f)), SplatHash(Cell + float2(1.0f, 1.0f)), Smooth.x), Smooth.y);
}

/**
 * @brief 타일링 변형 노이즈 값을 구합니다. 타일링과 같은 좌표 공간을 쓰므로 월드/로컬 설정이 따라갑니다.
 * @param Input 픽셀 입력입니다.
 * @param Layer 레이어 번호입니다. 레이어마다 다른 노이즈 패턴이 나오도록 좌표를 어긋나게 합니다.
 * @return 0~1 사이의 두 번째 샘플 혼합 비율이며 세기는 곱하지 않은 값입니다.
 */
float SplatVariationNoise(FPixelInput Input, uint Layer) {
    const float Cell = {max(SplatVariationParameters.x, 0.1f)};
    const float2 Position = {SplatParameters.x > 0.5f ? Input.mWorldPosition.xy : Input.mUV * SplatTerrainSize.xy};

    return smoothstep(SplatVariationNoiseMin, SplatVariationNoiseMax, SplatValueNoise(Position / Cell + (float)Layer * 37.17f));
}

/**
 * @brief 레이어 한 장의 Albedo와 인코딩된 노멀을 읽고, 변형 세기가 0보다 크면 배율·오프셋을 바꾼 두 번째 샘플을 노이즈 비율로 섞습니다.
 * @details 두 샘플의 UV는 모두 연속 UV의 선형 함수이므로 미분이 끊기지 않아 일반 Sample을 씁니다. 회전을 쓰면 두 번째 노멀의 XY를 역회전해 접선 방향을 맞춘 뒤 인코딩 값을 섞습니다. 세기는 상수라 분기 안의 Sample이 균일 흐름입니다.
 * @param AlbedoMap 레이어 Albedo입니다.
 * @param NormalMap 레이어 노멀입니다.
 * @param UV 타일링 UV입니다.
 * @param Input 픽셀 입력입니다.
 * @param Layer 레이어 번호입니다.
 * @param Albedo 출력 색입니다.
 * @param Encoded 출력 인코딩 노멀입니다.
 */
void SplatSampleLayer(Texture2D AlbedoMap, Texture2D NormalMap, float2 UV, FPixelInput Input, uint Layer, out float3 Albedo, out float3 Encoded) {
    Albedo = AlbedoMap.Sample(MaterialSampler, UV).rgb;
    Encoded = NormalMap.Sample(MaterialSampler, UV).xyz;

    const float Strength = {SplatVariationStrength[Layer]};

    if (Strength > 0.0f) {
        const float Blend = {SplatVariationNoise(Input, Layer) * saturate(Strength)};
        // 회전은 배율을 곱한 UV에 적용합니다. 각도 0이면 cos 1, sin 0이라 회전하지 않습니다.
        const float2 Scaled = {UV * SplatVariantScale};
        const float2 UVB = {float2(Scaled.x * SplatVariationParameters.y - Scaled.y * SplatVariationParameters.z, Scaled.x * SplatVariationParameters.z + Scaled.y * SplatVariationParameters.y) + SplatVariantOffset};

        // 텍스처를 회전해 읽으면 노멀의 XY도 같이 돌아 있으므로 UV 공간으로 되돌린 뒤 섞습니다. 부호는 접선 프레임이 UV 축과 같은 손잡이라는 가정입니다.
        float3 NormalB = {NormalMap.Sample(MaterialSampler, UVB).xyz * 2.0f - 1.0f};
        NormalB.xy = float2(NormalB.x * SplatVariationParameters.y + NormalB.y * SplatVariationParameters.z, NormalB.y * SplatVariationParameters.y - NormalB.x * SplatVariationParameters.z);

        Albedo = lerp(Albedo, AlbedoMap.Sample(MaterialSampler, UVB).rgb, Blend);
        Encoded = lerp(Encoded, NormalB * 0.5f + 0.5f, Blend);
    }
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
        } else if (Debug == 7) {
            DebugColor = float3(frac(UV0), 0.0f);
        } else if (Debug == 8) {
            DebugColor = float3(SplatVariationNoise(Input, 0), SplatVariationNoise(Input, 1), SplatVariationNoise(Input, 2));
        } else {
            // 실제 혼합량 = 노이즈 × 세기 × 레이어 가중치. 세기가 0인 레이어는 0으로 보입니다.
            DebugColor = float3(SplatVariationNoise(Input, 0) * saturate(SplatVariationStrength.x) * Weights.x, SplatVariationNoise(Input, 1) * saturate(SplatVariationStrength.y) * Weights.y, SplatVariationNoise(Input, 2) * saturate(SplatVariationStrength.z) * Weights.z);
        }

        Surface.mColor.rgb = 0.0f;
        Surface.mSpecularTint = 0.0f;
        Surface.mReflectionTint = 0.0f;
        Surface.mEmissive = DebugColor;

        return;
    }

    float3 Albedo0, Albedo1, Albedo2, Albedo3, Encoded0, Encoded1, Encoded2, Encoded3;

    SplatSampleLayer(SplatLayerAlbedo0, SplatLayerNormal0, UV0, Input, 0, Albedo0, Encoded0);
    SplatSampleLayer(SplatLayerAlbedo1, SplatLayerNormal1, UV1, Input, 1, Albedo1, Encoded1);
    SplatSampleLayer(SplatLayerAlbedo2, SplatLayerNormal2, UV2, Input, 2, Albedo2, Encoded2);
    SplatSampleLayer(SplatLayerAlbedo3, SplatLayerNormal3, UV3, Input, 3, Albedo3, Encoded3);

    const float3 Albedo = {Albedo0 * Weights.x + Albedo1 * Weights.y + Albedo2 * Weights.z + Albedo3 * Weights.w};

    // 0~1로 인코딩된 노멀 샘플은 가중 합이 디코딩 값의 가중 합과 같으므로, 합친 뒤 MappedNormal을 한 번만 적용합니다.
    const float3 Encoded = {Encoded0 * Weights.x + Encoded1 * Weights.y + Encoded2 * Weights.z + Encoded3 * Weights.w};

    Surface.mColor.rgb *= Albedo;
    Surface.mNormal = MappedNormal(SafeNormal(Input.mNormal), Input.mTangent, Encoded);

    if (!IsFrontFace) {
        Surface.mNormal = -Surface.mNormal;
    }
}

#endif
