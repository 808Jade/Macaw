/**
 * @file SplatExtended.hlsl
 * @brief SplatBasic에 눈, 젖음, 타일링 노이즈·회전, 고도 규칙 같은 추가 기능을 더하는 지형 셰이더입니다. 지금은 SplatBasic과 같은 결과를 내며 추가 기능은 이 파일에서 켭니다.
 */

#define MACAW_SPLAT 1
#define MACAW_SPLAT_EXTENDED 1
#include "Lit.hlsl"
