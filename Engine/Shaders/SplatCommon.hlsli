/**
 * @file SplatCommon.hlsli
 * @brief 스플랫 지형의 상수 버퍼와 텍스처·샘플러 선언입니다.
 */

#ifndef MacawSplatCommonIncluded
#define MacawSplatCommonIncluded

/**
 * @brief 스플랫 지형 한 개의 타일링·디버그 상수입니다. 변형 파라미터의 W 칸은 고도 규칙, 젖음 같은 후속 기능을 위해 비워 둡니다.
 */
cbuffer SplatConstants : register(b6) {
    /**
     * @brief 레이어 0~3 텍스처 한 번 반복의 길이(m)입니다.
     */
    float4 SplatTileLengths;

    /**
     * @brief XY는 지형 로컬 X, Y 방향 전체 길이(m)입니다.
     */
    float4 SplatTerrainSize;

    /**
     * @brief X는 타일링 공간(0 로컬, 1 월드), Y는 디버그 방식 번호입니다.
     */
    float4 SplatParameters;

    /**
     * @brief 레이어 0~3의 타일링 변형 세기(0~1)입니다. 0이면 그 레이어는 변형 없이 한 번만 샘플합니다.
     */
    float4 SplatVariationStrength;

    /**
     * @brief X는 변형 노이즈 한 칸의 길이(m), YZ는 두 번째 샘플 UV 회전의 cos, sin이며, W는 예비입니다.
     */
    float4 SplatVariationParameters;
};

/**
 * @brief 레이어 0~3의 Albedo 텍스처이며 sRGB입니다.
 */
Texture2D SplatLayerAlbedo0 : register(t10);
Texture2D SplatLayerAlbedo1 : register(t11);
Texture2D SplatLayerAlbedo2 : register(t12);
Texture2D SplatLayerAlbedo3 : register(t13);

/**
 * @brief 레이어 0~3의 접선 공간 노멀 텍스처이며 선형입니다.
 */
Texture2D SplatLayerNormal0 : register(t14);
Texture2D SplatLayerNormal1 : register(t15);
Texture2D SplatLayerNormal2 : register(t16);
Texture2D SplatLayerNormal3 : register(t17);

/**
 * @brief 네 레이어의 가중치를 RGBA로 담은 선형 텍스처입니다.
 */
Texture2D SplatMap : register(t18);

/**
 * @brief 스플랫 맵을 읽는 Clamp 샘플러입니다. 레이어 텍스처는 Wrap인 MaterialSampler(s0)로 읽습니다.
 */
SamplerState SplatMapSampler : register(s2);

#endif
