/**
 * @file LandscapeMorph.hlsli
 * @brief 베이스 패스와 그림자 패스가 공유하는 LandscapeComponent LOD 모핑입니다.
 * @details LOD L로 그리는 동안 LOD L+1에 없는 정점을 실수 LOD의 소수부만큼 LOD L+1 표면 위로 옮깁니다.
 *          소수부가 1에 가까워지면 모양이 이미 LOD L+1과 같으므로, 인덱스 구간이 LOD L+1로 바뀌어도 튀지 않습니다.
 */
#ifndef MacawLandscapeMorphIncluded
#define MacawLandscapeMorphIncluded

#ifdef MacawLandscape
/**
 * @brief 정점 하나가 다음 LOD에서 놓일 높이와 법선이며 Asset::FLandscapeMorphVertex와 같아야 합니다.
 */
struct FLandscapeMorphVertex {
    /**
     * @brief 다음 LOD 표면 위로 옮긴 로컬 높이입니다.
     */
    float mMorphHeight;
    /**
     * @brief 다음 LOD 표면 위로 옮긴 위치의 로컬 법선입니다.
     */
    float3 mMorphNormal;
    /**
     * @brief 이 정점이 있는 마지막 LOD입니다.
     */
    uint mLastLOD;
    /**
     * @brief 정점이 놓인 경계 변(-X, +X, -Y, +Y 순서의 0~3)이며, 경계가 아니면 LandscapeInteriorEdge입니다.
     */
    uint mEdge;
};

/**
 * @brief 메시 정점 순서의 모핑 대상입니다.
 */
StructuredBuffer<FLandscapeMorphVertex> LandscapeMorphVertices : register(t13);

/**
 * @brief 이번 뷰의 LOD와 모핑 비율이며 Renderer::FLandscapeMorphConstants와 같아야 합니다.
 */
cbuffer LandscapeMorphConstants : register(b7) {
    /**
     * @brief -X, +X, -Y, +Y 변의 LOD입니다.
     */
    uint4 LandscapeEdgeLODs;
    /**
     * @brief -X, +X, -Y, +Y 변의 모핑 비율입니다.
     */
    float4 LandscapeEdgeMorphAlphas;
    /**
     * @brief 컴포넌트 내부를 그리는 LOD입니다.
     */
    uint LandscapeLOD;
    /**
     * @brief 컴포넌트 내부 정점의 모핑 비율입니다.
     */
    float LandscapeMorphAlpha;
    /**
     * @brief 16바이트 정렬을 맞추는 빈 칸입니다.
     */
    float2 LandscapeMorphPadding;
};

/**
 * @brief 경계 변 위에 있지 않은 정점의 mEdge 값입니다.
 */
static const uint LandscapeInteriorEdge = 4;

/**
 * @brief 정점을 다음 LOD 위치로 옮길 비율을 구합니다.
 * @details 경계 정점은 이웃과 같은 값인 변의 LOD와 비율을 써서 모핑 중에도 이웃 컴포넌트와 같은 높이에 놓입니다.
 *          그리는 LOD가 정점의 마지막 LOD일 때만 옮기며, 그보다 거친 LOD에도 남는 정점은 그 LOD 격자 위에 있으므로 옮기지 않습니다.
 * @param Vertex 정점의 모핑 대상입니다.
 * @return 0이면 그대로, 1에 가까울수록 다음 LOD 위치입니다.
 */
float GetLandscapeMorphAlpha(FLandscapeMorphVertex Vertex) {
    const bool OnEdge = {Vertex.mEdge < LandscapeInteriorEdge};
    // 삼항 연산자는 양쪽을 모두 계산하므로 내부 정점도 범위 안의 변 번호로 읽습니다.
    const uint Edge = {min(Vertex.mEdge, 3u)};
    const uint DrawLOD = {OnEdge ? LandscapeEdgeLODs[Edge] : LandscapeLOD};
    const float Alpha = {OnEdge ? LandscapeEdgeMorphAlphas[Edge] : LandscapeMorphAlpha};

    return Vertex.mLastLOD == DrawLOD ? Alpha : 0.0f;
}

/**
 * @brief 위치만 다음 LOD 위치로 옮깁니다.
 * @param VertexId 메시 정점 번호입니다.
 * @param Position 지형 로컬 위치입니다.
 * @return 옮긴 지형 로컬 위치입니다.
 */
float3 MorphLandscapePosition(uint VertexId, float3 Position) {
    const FLandscapeMorphVertex Vertex = LandscapeMorphVertices[VertexId];

    // 다음 LOD에서도 정점의 수평 위치는 같고 높이만 다르므로 Z만 옮깁니다.
    Position.z = lerp(Position.z, Vertex.mMorphHeight, GetLandscapeMorphAlpha(Vertex));

    return Position;
}

/**
 * @brief 위치, 법선, 접선을 다음 LOD 위치로 옮깁니다.
 * @param VertexId 메시 정점 번호입니다.
 * @param Position 입출력 지형 로컬 위치입니다.
 * @param Normal 입출력 지형 로컬 법선입니다.
 * @param Tangent 입출력 지형 로컬 접선과 부호입니다.
 */
void MorphLandscapeVertex(uint VertexId, inout float3 Position, inout float3 Normal, inout float4 Tangent) {
    const FLandscapeMorphVertex Vertex = LandscapeMorphVertices[VertexId];
    const float Alpha = {GetLandscapeMorphAlpha(Vertex)};

    if (Alpha <= 0.0f) {
        return;
    }

    Position.z = lerp(Position.z, Vertex.mMorphHeight, Alpha);
    Normal = normalize(lerp(Normal, Vertex.mMorphNormal, Alpha));
    // FLandscapeMeshBuilder와 같이 법선과 +Y의 외적으로 +X 방향 접선을 다시 구합니다.
    Tangent.xyz = normalize(float3(Normal.z, 0.0f, -Normal.x));
}
#endif
#endif
