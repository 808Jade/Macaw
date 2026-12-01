/**
 * @file SplatBasic.hlsl
 * @brief 스플랫 맵으로 네 레이어의 Albedo와 노멀을 블렌드하는 기본 지형 셰이더입니다. 눈·젖음 같은 추가 기능은 SplatExtended에 있습니다.
 */

#define MACAW_SPLAT 1
#include "Lit.hlsl"
