/**
 * @file Triangle.hlsl
 * @brief 월드 좌표의 보조 삼각형을 정점 색상으로 그립니다.
 */

#include "ViewConstants.hlsli"

/**
 * @brief 정점 셰이더가 읽을 삼각형 정점입니다.
 */
struct FInput {
    /**
     * @brief 월드 위치 XYZ와 예약값 W입니다.
     */
    float4 mPosition : POSITION;

    /**
     * @brief 정점에서 전달하는 RGBA 색상입니다.
     */
    float4 mColor : COLOR;
};

/**
 * @brief 래스터라이저를 거쳐 픽셀 셰이더로 전달할 정점 출력입니다.
 */
struct FOutput {
    /**
     * @brief 클립 공간 위치입니다.
     */
    float4 mPosition : SV_POSITION;

    /**
     * @brief 정점에서 전달하는 RGBA 색상입니다.
     */
    float4 mColor : COLOR;
};

/**
 * @brief 월드 위치를 클립 공간으로 변환합니다.
 * @param[in] Input 삼각형 정점입니다.
 * @return 래스터라이저에 전달할 정점 출력입니다.
 */
FOutput VertexMain(FInput Input) {
    FOutput Output = (FOutput)0;
    Output.mPosition = mul(float4(Input.mPosition.xyz, 1.0f), ViewProjection);
    Output.mColor = Input.mColor;

    return Output;
}

/**
 * @brief 정점 색상을 출력합니다.
 * @param[in] Input 보간한 정점 출력입니다.
 * @return 출력 타깃에 기록할 RGBA 색상입니다.
 */
float4 PixelMain(FOutput Input) : SV_TARGET {
    return Input.mColor;
}
