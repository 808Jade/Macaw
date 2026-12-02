/**
 * @file ULandscapeComponent.cpp
 * @brief 지형 컴포넌트의 구현입니다.
 * @ingroup Engine
 */

#include "Core/Types.h"
#include "Engine/Component/ULandscapeComponent.h"
#include "Asset/FHeightmap.h"
#include "Asset/FLandscapeMeshBuilder.h"
#include "Asset/LandscapeDataAccess.h"
#include "Asset/UHeightFieldAsset.h"
#include "Asset/UMaterial.h"
#include "Asset/UStaticMesh.h"
#include "Core/Base/ErrorHandler.h"
#include "CoreUObject/Reflection/Cast.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/ALandscape.h"
#include "Engine/FPrimitiveSceneProxy.h"
#include "PhysicsRuntime/UBodySetup.h"

#include <cstdint>
#include <utility>

namespace Engine {

    /**
     * @brief SectionBase가 (0, 0)이고 메시가 없는 컴포넌트를 구성합니다.
     */
    Engine::ULandscapeComponent::ULandscapeComponent() = default;

    /**
     * @brief 소유한 컴포넌트 메시를 해제합니다.
     */
    Engine::ULandscapeComponent::~ULandscapeComponent() = default;

    /**
     * @brief 기본 프리미티브 종류를 반환합니다.
     */
    Engine::EPrimitiveType Engine::ULandscapeComponent::GetPrimitiveType() const {
        return Engine::EPrimitiveType::Cube;
    }

    /**
     * @brief 이 컴포넌트를 소유한 지형 액터를 반환합니다.
     */
    Engine::ALandscape* Engine::ULandscapeComponent::GetLandscape() const {
        return CoreUObject::Cast<Engine::ALandscape>(GetOwner());
    }

    /**
     * @brief 지형의 첫 정점부터 이 컴포넌트의 첫 정점까지의 X 쿼드 수를 반환합니다.
     */
    Uint32 Engine::ULandscapeComponent::GetSectionBaseX() const {
        return mSectionBaseX;
    }

    /**
     * @brief 지형의 첫 정점부터 이 컴포넌트의 첫 정점까지의 X 쿼드 수를 지정하고, 등록되어 있으면 메시를 다시 만듭니다.
     */
    bool Engine::ULandscapeComponent::SetSectionBaseX(Uint32 SectionBaseX) {
        if (mSectionBaseX != SectionBaseX) {
            mSectionBaseX = SectionBaseX;

            if (IsRegistered()) {
                ResolveMesh();
            }
        }

        return true;
    }

    /**
     * @brief 지형의 첫 정점부터 이 컴포넌트의 첫 정점까지의 Y 쿼드 수를 반환합니다.
     */
    Uint32 Engine::ULandscapeComponent::GetSectionBaseY() const {
        return mSectionBaseY;
    }

    /**
     * @brief 지형의 첫 정점부터 이 컴포넌트의 첫 정점까지의 Y 쿼드 수를 지정하고, 등록되어 있으면 메시를 다시 만듭니다.
     */
    bool Engine::ULandscapeComponent::SetSectionBaseY(Uint32 SectionBaseY) {
        if (mSectionBaseY != SectionBaseY) {
            mSectionBaseY = SectionBaseY;

            if (IsRegistered()) {
                ResolveMesh();
            }
        }

        return true;
    }

    /**
     * @brief 만들어진 컴포넌트 메시를 반환합니다.
     */
    Asset::UStaticMesh* Engine::ULandscapeComponent::GetStaticMesh() const {
        return mHasMesh ? mLandscapeMesh.get() : nullptr;
    }

    /**
     * @brief 컴포넌트의 CPU 메시 데이터를 반환합니다.
     */
    const Asset::FMeshData& Engine::ULandscapeComponent::GetMeshData() const {
        if (mHasMesh) {
            return mLandscapeMesh->GetMeshData();
        }

        static const Asset::FMeshData EmptyMesh{};

        return EmptyMesh;
    }

    /**
     * @brief 컴포넌트의 정적 충돌 셋업을 반환합니다.
     */
    const PhysicsRuntime::UBodySetup* Engine::ULandscapeComponent::GetBodySetup() const {
        return mHasMesh ? mLandscapeBodySetup.get() : nullptr;
    }

    /**
     * @brief 소유 ALandscape의 하이트맵과 설정으로 컴포넌트 메시와 충돌 셋업을 다시 만듭니다.
     */
    bool Engine::ULandscapeComponent::ResolveMesh() {
        mHasMesh = BuildMesh();

        if (!mHasMesh) {
            mLandscapeBodySetup.reset();
        }

        MarkRenderStateDirty();
        RecreatePhysicsState();

        return mHasMesh;
    }

    /**
     * @brief 그릴 컴포넌트 메시가 있는지 반환합니다.
     */
    bool Engine::ULandscapeComponent::ShouldCreateRenderState() const {
        // 메시 없는 프록시는 렌더러가 기본 프리미티브로 대신 그리므로 만들지 않습니다.
        return mHasMesh;
    }

    /**
     * @brief 메시 컴포넌트의 프록시에 컴포넌트 배치, 소유 ALandscape의 LOD 설정과 스플랫 데이터를 더해 만듭니다.
     */
    Engine::FPrimitiveSceneProxy Engine::ULandscapeComponent::CreateSceneProxy() const {
        Engine::FPrimitiveSceneProxy Proxy{Engine::UMeshComponent::CreateSceneProxy()};
        Engine::FLandscapeSceneProxyData& Data{Proxy.mLandscape.emplace()};

        Data.mSectionBaseX = mSectionBaseX;
        Data.mSectionBaseY = mSectionBaseY;

        // 소유 ALandscape가 없으면 메시도 없어 그려지지 않으므로 기본 LOD 설정을 그대로 둡니다.
        if (Engine::ALandscape* Landscape{GetLandscape()}; Landscape != nullptr) {
            Data.mLandscapeId = Landscape->GetGuid();
            Data.mSubsectionSizeQuads = Landscape->GetSubsectionSizeQuads();
            Data.mNumSubsections = Landscape->GetNumSubsections();
            Data.mLOD0ScreenSize = Landscape->GetLOD0ScreenSize();
            Data.mLOD0DistributionSetting = Landscape->GetLOD0DistributionSetting();
            Data.mLODDistributionSetting = Landscape->GetLODDistributionSetting();
            Data.mForcedLOD = Landscape->GetForcedLOD();
            Data.mForcedLODCheckerboard = Landscape->GetForcedLODCheckerboard();
            Data.mFreezeLOD = Landscape->GetFreezeLOD();
            Data.mStitchEdges = Landscape->GetStitchEdges();
            Data.mMorphLOD = Landscape->GetMorphLOD();

            // 지형 머티리얼을 지정하지 않았으면 스플랫 레이어를 섞는 SplatBasic 기본 머티리얼로 그립니다.
            if (Proxy.mMaterial == nullptr) {
                Proxy.mMaterial = Landscape->GetFallbackMaterial();
            }

            Proxy.mSplat = Landscape->GetSplatSceneData();
        }

        return Proxy;
    }

    /**
     * @brief 소유 ALandscape에서 하이트맵과 설정을 읽어 컴포넌트 메시와 충돌 셋업을 만듭니다.
     */
    bool Engine::ULandscapeComponent::BuildMesh() {
        Engine::ALandscape* Landscape{GetLandscape()};
        const Asset::FHeightmap* Heightmap{Landscape != nullptr ? Landscape->GetHeightmap() : nullptr};

        if (Heightmap == nullptr) {
            return false;
        }

        Core::FString Error{};
        Asset::FMeshData MeshData{};

        // 언리얼 임포트와 같이 하이트맵을 지형 전체의 가운데에 둡니다.
        const Int32 OffsetX{Asset::LandscapeDataAccess::GetCenteredOffset(Heightmap->GetWidth(), Landscape->GetComponentSizeQuads() * Landscape->GetComponentCountX())};
        const Int32 OffsetY{Asset::LandscapeDataAccess::GetCenteredOffset(Heightmap->GetHeight(), Landscape->GetComponentSizeQuads() * Landscape->GetComponentCountY())};

        if (!Asset::FLandscapeMeshBuilder::BuildComponent(*Heightmap, Landscape->GetCellSize(), Landscape->GetMaxHeight(), Landscape->GetSubsectionSizeQuads(), Landscape->GetNumSubsections(), OffsetX, OffsetY, mSectionBaseX, mSectionBaseY, MeshData, Error)) {
            Core::ErrorHandler::Report("Landscape", "Cannot build " + GetName() + ": " + Error, Core::ErrorHandler::EErrorLevel::Warning);

            return false;
        }

        auto NewMesh{mLandscapeMesh == nullptr ? CoreUObject::NewObject<Asset::UStaticMesh>() : nullptr};
        Asset::UStaticMesh* Mesh{NewMesh != nullptr ? NewMesh.get() : mLandscapeMesh.get()};

        if (!Mesh->SetMeshData(std::move(MeshData))) {
            Core::ErrorHandler::Report("Landscape", "The mesh of " + GetName() + " is invalid", Core::ErrorHandler::EErrorLevel::Warning);

            return false;
        }

        if (NewMesh != nullptr) {
            NewMesh->SetName("LandscapeMesh");
            NewMesh->SetOuter(this);
            mLandscapeMesh = std::move(NewMesh);
        }

        if (mLandscapeBodySetup == nullptr) {
            mLandscapeBodySetup = CoreUObject::NewObject<PhysicsRuntime::UBodySetup>();
            mLandscapeBodySetup->SetName("LandscapeBodySetup");
            mLandscapeBodySetup->SetOuter(this);
        }

        // 높이 필드를 붙일 수 없을 때 쓰는 대체 삼각형 메시입니다. 정점은 렌더 메시와 같은 컴포넌트 로컬 위치입니다.
        const Asset::FMeshData& Data{Mesh->GetMeshData()};
        mLandscapeBodySetup->SetTriangleMesh(Data.GetPositions(), Data.GetIndices());

        // 컴포넌트 로컬 원점은 지형의 첫 정점이므로, 첫 샘플은 SectionBase × CellSize에 놓습니다.
        const float Spacing{Landscape->GetCellSize().GetBase()};
        const FVector Origin{Spacing * static_cast<float>(mSectionBaseX), Spacing * static_cast<float>(mSectionBaseY), 0.0f};

        // 사전 쿠킹된 하이트필드 에셋이 있고 현재 지형 구성과 일치하면 즉석 쿠킹 없이 바이너리를 바로 연결합니다.
        if (const Asset::UHeightFieldAsset* CookedAsset{Landscape->GetCookedHeightField()}) {
            if (const std::span<const Uint8> CookedBytes{CookedAsset->FindComponentData(mSectionBaseX, mSectionBaseY)}; !CookedBytes.empty()) {
                mLandscapeBodySetup->SetCookedHeightField(Core::TArray<Uint8>{CookedBytes.begin(), CookedBytes.end()}, Landscape->GetCellSize(), Landscape->GetMaxHeight(), Origin);

                return true;
            }
        }

        // 높이 필드는 렌더 메시와 같은 규칙(LandscapeDataAccess)으로 이 컴포넌트 범위의 (ComponentSizeQuads + 1)² 샘플을 읽습니다.
        const Uint32 SizeVerts{Landscape->GetComponentSizeQuads() + 1};
        Core::TArray<std::uint16_t> Heights{};
        Heights.reserve(static_cast<std::size_t>(SizeVerts) * SizeVerts);

        for (Uint32 Y{}; Y < SizeVerts; ++Y) {
            for (Uint32 X{}; X < SizeVerts; ++X) {
                Heights.push_back(Asset::LandscapeDataAccess::GetHeightValue(*Heightmap, OffsetX, OffsetY, mSectionBaseX + X, mSectionBaseY + Y));
            }
        }

        mLandscapeBodySetup->SetHeightField(SizeVerts, SizeVerts, std::move(Heights), Landscape->GetCellSize(), Landscape->GetMaxHeight(), Origin);

        return true;
    }

}
