/**
 * @file ARecastNavMesh.cpp
 * @brief 내비메시 보관 액터의 구현입니다.
 * @ingroup Engine
 */

#include "Engine/ARecastNavMesh.h"
#include "Core/Archive.h"
#include "Core/Literals/AngleFunctions.h"
#include "Core/Literals/UnitLiterals.h"
#include "Engine/Component/USceneComponent.h"
#include "Engine/Navigation/FNavTileBuilder.h"
#include "CoreUObject/Reflection/NewObject.h"

#include <cmath>
#include <utility>

using namespace Core::Literals;

namespace Engine {

    namespace {

        /**
         * @brief 타일 한 변의 복셀 수로 허용하는 범위이며, FNavTileBuilder가 받아들이는 범위와 같습니다.
         */
        constexpr Uint32 MinimumTileSize{16};
        constexpr Uint32 MaximumTileSize{1024};

    }

    /**
     * @brief 빈 내비메시 액터를 구성합니다.
     */
    Engine::ARecastNavMesh::ARecastNavMesh() {
        // 설정의 기본값은 FNavMeshBuildSettings 한 곳에서 정합니다.
        const Engine::FNavMeshBuildSettings Defaults{};

        mAgentRadius = Defaults.mAgentRadius;
        mAgentHeight = Defaults.mAgentHeight;
        mAgentMaxClimb = Defaults.mAgentMaxClimb;
        mAgentMaxSlope = Defaults.mAgentMaxSlope;
        mCellSize = Defaults.mCellSize;
        mCellHeight = Defaults.mCellHeight;
        mTileSize = Defaults.mTileSize;
        mMaxSearchNodes = Defaults.mMaxSearchNodes;
    }

    /**
     * @brief 소유한 내비메시와 함께 액터를 정리합니다.
     */
    Engine::ARecastNavMesh::~ARecastNavMesh() = default;

    /**
     * @brief 루트 컴포넌트를 추가합니다.
     */
    bool Engine::ARecastNavMesh::InitializeDefaultComponents() {
        if (!GetComponents().empty()) {
            return false;
        }

        auto Root{CoreUObject::NewObject<Engine::USceneComponent>()};
        Root->SetName("Root");

        return AddComponent(std::move(Root));
    }

    /**
     * @brief 액터 속성과 내비메시 데이터를 저장하거나 불러옵니다.
     */
    void Engine::ARecastNavMesh::Serialize(Core::FArchive& Archive) {
        Super::Serialize(Archive);

        // 빌드하지 않은 액터와 이전 씬에는 데이터가 없습니다.
        const bool HasData{Archive.IsLoading() ? Archive.HasField("NavData") : mNavMesh.IsValid()};

        if (HasData && Archive.BeginObject("NavData")) {
            mNavMesh.Serialize(Archive);
            Archive.EndObject();
        }
    }

    /**
     * @brief 소유한 내비메시를 반환합니다.
     */
    const Engine::FNavMesh& Engine::ARecastNavMesh::GetNavMesh() const {
        return mNavMesh;
    }

    /**
     * @brief 내비메시를 교체합니다.
     */
    void Engine::ARecastNavMesh::SetNavMesh(Engine::FNavMesh NavMesh) {
        mNavMesh = std::move(NavMesh);
        // 격자가 달라질 수 있으므로 이전 내비메시에 맞춘 빌더는 버립니다.
        mTileBuilder.reset();
    }

    /**
     * @brief 타일을 다시 만들기 위해 내비메시를 고칠 수 있게 반환합니다.
     */
    Engine::FNavMesh& Engine::ARecastNavMesh::GetMutableNavMesh() {
        return mNavMesh;
    }

    /**
     * @brief 실행 중 타일을 다시 만들 때 쓰는 빌더를 반환합니다.
     */
    Engine::FNavTileBuilder* Engine::ARecastNavMesh::GetTileBuilder() const {
        return mTileBuilder.get();
    }

    /**
     * @brief 타일을 다시 만들 때 쓸 빌더를 보관합니다.
     */
    void Engine::ARecastNavMesh::SetTileBuilder(std::unique_ptr<Engine::FNavTileBuilder> Builder) {
        mTileBuilder = std::move(Builder);
    }

    /**
     * @brief 다음에 빌드할 때 쓸 설정을 모아 반환합니다.
     */
    Engine::FNavMeshBuildSettings Engine::ARecastNavMesh::GetBuildSettings() const {
        Engine::FNavMeshBuildSettings Settings{};

        Settings.mCellSize = mCellSize;
        Settings.mCellHeight = mCellHeight;
        Settings.mAgentRadius = mAgentRadius;
        Settings.mAgentHeight = mAgentHeight;
        Settings.mAgentMaxClimb = mAgentMaxClimb;
        Settings.mAgentMaxSlope = mAgentMaxSlope;
        Settings.mTileSize = mTileSize;
        Settings.mMaxSearchNodes = mMaxSearchNodes;

        return Settings;
    }

    /**
     * @brief 에이전트 반지름을 반환합니다.
     */
    Core::FLength Engine::ARecastNavMesh::GetAgentRadius() const {
        return mAgentRadius;
    }

    /**
     * @brief 에이전트 반지름을 설정합니다.
     */
    bool Engine::ARecastNavMesh::SetAgentRadius(Core::FLength Radius) {
        if (!Radius.IsFinite() || Radius < 0_m) {
            return false;
        }

        mAgentRadius = Radius;

        return true;
    }

    /**
     * @brief 에이전트 키를 반환합니다.
     */
    Core::FLength Engine::ARecastNavMesh::GetAgentHeight() const {
        return mAgentHeight;
    }

    /**
     * @brief 에이전트 키를 설정합니다.
     */
    bool Engine::ARecastNavMesh::SetAgentHeight(Core::FLength Height) {
        if (!Height.IsFinite() || Height <= 0_m) {
            return false;
        }

        mAgentHeight = Height;

        return true;
    }

    /**
     * @brief 오르내릴 수 있는 턱의 최대 높이를 반환합니다.
     */
    Core::FLength Engine::ARecastNavMesh::GetAgentMaxClimb() const {
        return mAgentMaxClimb;
    }

    /**
     * @brief 오르내릴 수 있는 턱의 최대 높이를 설정합니다.
     */
    bool Engine::ARecastNavMesh::SetAgentMaxClimb(Core::FLength MaxClimb) {
        if (!MaxClimb.IsFinite() || MaxClimb < 0_m) {
            return false;
        }

        mAgentMaxClimb = MaxClimb;

        return true;
    }

    /**
     * @brief 걸을 수 있는 최대 경사를 반환합니다.
     */
    Core::FAngle Engine::ARecastNavMesh::GetAgentMaxSlope() const {
        return mAgentMaxSlope;
    }

    /**
     * @brief 걸을 수 있는 최대 경사를 설정합니다.
     */
    bool Engine::ARecastNavMesh::SetAgentMaxSlope(Core::FAngle MaxSlope) {
        if (!MaxSlope.IsFinite() || MaxSlope < 0_deg || MaxSlope >= 90_deg) {
            return false;
        }

        mAgentMaxSlope = MaxSlope;

        return true;
    }

    /**
     * @brief 수평 복셀 한 변의 길이를 반환합니다.
     */
    Core::FLength Engine::ARecastNavMesh::GetCellSize() const {
        return mCellSize;
    }

    /**
     * @brief 수평 복셀 한 변의 길이를 설정합니다.
     */
    bool Engine::ARecastNavMesh::SetCellSize(Core::FLength CellSize) {
        if (!CellSize.IsFinite() || CellSize <= 0_m) {
            return false;
        }

        mCellSize = CellSize;

        return true;
    }

    /**
     * @brief 복셀의 높이를 반환합니다.
     */
    Core::FLength Engine::ARecastNavMesh::GetCellHeight() const {
        return mCellHeight;
    }

    /**
     * @brief 복셀의 높이를 설정합니다.
     */
    bool Engine::ARecastNavMesh::SetCellHeight(Core::FLength CellHeight) {
        if (!CellHeight.IsFinite() || CellHeight <= 0_m) {
            return false;
        }

        mCellHeight = CellHeight;

        return true;
    }

    /**
     * @brief 타일 한 변의 복셀 수를 반환합니다.
     */
    Uint32 Engine::ARecastNavMesh::GetTileSize() const {
        return mTileSize;
    }

    /**
     * @brief 타일 한 변의 복셀 수를 설정합니다.
     */
    bool Engine::ARecastNavMesh::SetTileSize(Uint32 TileSize) {
        if (TileSize < MinimumTileSize || TileSize > MaximumTileSize) {
            return false;
        }

        mTileSize = TileSize;

        return true;
    }


    /**
     * @brief 길찾기 한 번이 방문할 수 있는 노드 수를 반환합니다.
     */
    Uint32 Engine::ARecastNavMesh::GetMaxSearchNodes() const {
        return mMaxSearchNodes;
    }

    /**
     * @brief 길찾기 한 번이 방문할 수 있는 노드 수를 설정합니다.
     */
    bool Engine::ARecastNavMesh::SetMaxSearchNodes(Uint32 MaxSearchNodes) {
        mMaxSearchNodes = MaxSearchNodes;

        return true;
    }

}
