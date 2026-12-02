/**
 * @file SplatExtended.hlsl
 * @brief SplatBasic에 눈, 젖음, 타일링 노이즈·회전, 고도 규칙 같은 추가 기능을 더하는 지형 셰이더입니다. 지금은 SplatBasic과 같은 결과를 내며 추가 기능은 이 파일에서 켭니다.
 */

// TODO: 시간 부족으로 미완성. 현재는 SplatBasic과 같은 결과만 낸다. 눈 처리와 젖음 처리를 구현해야 한다.
#define MACAW_SPLAT 1
#define MACAW_SPLAT_EXTENDED 1
#include "Lit.hlsl"
