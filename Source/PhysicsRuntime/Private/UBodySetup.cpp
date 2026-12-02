/**
 * @file UBodySetup.cpp
 * @brief 하나의 바디를 이루는 충돌 형상을 보관하고 PhysX 형상으로 만듭니다.
 * @ingroup PhysicsRuntime
 */

#include "Core/Types.h"
#include "PhysicsRuntime/UBodySetup.h"
#include "PhysicsRuntime/FPhysicsRuntime.h"
#include "PhysicsRuntime/PhysicsConversion.h"
#include "PhysicsRuntime/UPhysicalMaterial.h"
#include "Core/Log/Log.h"

#include <PxPhysicsAPI.h>
#include <chrono>
#include <cstring>
#include <limits>
#include <memory>
#include <utility>

namespace PhysicsRuntime {

    /**
     * @brief 충돌 형상을 PhysX 형상으로 바꿀 때 쓰는 보조 함수와 로그 범주입니다.
     */
    namespace {
        DEFINE_LOG_CATEGORY_STATIC(LogPhysics, Log, All);

        PhysicsRuntime::UBodySetup::FHeightFieldCreateStats GHeightFieldCreateStats{};

        /**
         * @brief 검증한 지오메트리와 로컬 자세로 강체 전용 형상을 만들어 붙입니다.
         * @param[in,out] Actor 형상을 붙일 PhysX 강체입니다.
         * @param[in] Geometry 스케일을 반영한 지오메트리입니다.
         * @param[in] LocalPose 바디 로컬 공간에서의 형상 자세입니다.
         * @param[in] Material 형상에 지정할 재질입니다.
         * @return 형상을 붙였으면 true, 지오메트리·자세가 유효하지 않거나 생성에 실패하면 false입니다.
         */
        bool AttachShape(physx::PxRigidActor& Actor, const physx::PxGeometry& Geometry, const physx::PxTransform& LocalPose, const physx::PxMaterial& Material) {
            if (!LocalPose.isValid()) {
                return false;
            }

            physx::PxShape* Shape{physx::PxRigidActorExt::createExclusiveShape(Actor, Geometry, Material)};

            if (Shape == nullptr) {
                return false;
            }

            Shape->setLocalPose(LocalPose);

            return true;
        }

        constexpr int HeightFieldBias{32768};

        void BuildHeightFieldSamples(std::span<const std::uint16_t> Heights, bool Flat, Core::TArray<physx::PxHeightFieldSample>& OutSamples) {
            OutSamples.resize(Heights.size());

            for (Index_t Index{}; Index < OutSamples.size(); ++Index) {
                auto& Sample{OutSamples[Index]};
                Sample.height = Flat ? physx::PxI16{} : static_cast<physx::PxI16>(static_cast<int>(Heights[Index]) - HeightFieldBias);
                Sample.materialIndex0 = 0;
                Sample.materialIndex1 = 0;
                Sample.setTessFlag();
            }
        }

        bool AttachHeightFieldShape(physx::PxRigidActor& Actor, physx::PxHeightField* HeightField, Core::FLength CellSize, Core::FLength MaxHeight, const FVector& Origin, const FVector& Scale, const physx::PxMaterial& Material) {
            if (HeightField == nullptr || Scale.x <= 0.0f || Scale.y <= 0.0f || Scale.z <= 0.0f) {
                return false;
            }

            const float CellSizeX{CellSize.GetBase() * Scale.x};
            const float CellSizeY{CellSize.GetBase() * Scale.y};
            const bool Flat{MaxHeight.GetBase() == 0.0f};
            // 평평한 지형도 PhysX에는 양수 스케일을 주고, 모든 샘플과 높이 오프셋을 0으로 둡니다.
            const float HeightScale{Flat ? 1.0f : (MaxHeight.GetBase() / 65535.0f) * Scale.z};
            const float HeightOffset{Flat ? 0.0f : HeightFieldBias * HeightScale};

            const physx::PxHeightFieldGeometry Geometry{HeightField, {}, HeightScale, CellSizeY, CellSizeX};

            // PhysX의 행, 열, 높이를 각각 엔진 로컬 Y, X, Z에 맞추고 첫 샘플을 지정한 바디 로컬 위치에 놓습니다.
            const physx::PxTransform LocalPose{
                physx::PxVec3{
                    Origin.x * Scale.x,
                    Origin.y * Scale.y,
                    HeightOffset
                },
                physx::PxQuat{0.5f, 0.5f, 0.5f, 0.5f}
            };

            return Geometry.isValid() && AttachShape(Actor, Geometry, LocalPose, Material);
        }
    }

    /**
     * @brief 형상이 없는 바디 셋업을 구성합니다.
     */
    PhysicsRuntime::UBodySetup::UBodySetup() = default;

    /**
     * @brief 객체의 수명을 끝내고 소유한 리소스를 정리합니다.
     */
    PhysicsRuntime::UBodySetup::~UBodySetup() = default;

    /**
     * @brief 바디를 이루는 충돌 형상 묶음을 반환합니다.
     */
    PhysicsRuntime::FKAggregateGeom& PhysicsRuntime::UBodySetup::GetAggGeom() {
        return mAggGeom;
    }

    /**
     * @brief 정적 바디의 충돌 메시를 쿠킹할 정점과 인덱스를 보관합니다.
     */
    void PhysicsRuntime::UBodySetup::SetTriangleMesh(Core::TArray<FVector> Positions, Core::TArray<Uint32> Indices)
    {
        mTriangleMeshPositions = std::move(Positions);
		mTriangleMeshIndices = std::move(Indices);
    }

    /**
     * @brief 정적 바디의 높이 필드를 쿠킹할 샘플과 격자 설정을 보관합니다.
     */
    void PhysicsRuntime::UBodySetup::SetHeightField(Uint32 CountX, Uint32 CountY, Core::TArray<std::uint16_t> Heights, Core::FLength CellSize, Core::FLength MaxHeight, const FVector& Origin) {
        mCookedHeightFieldData.clear();
        mHeightFieldHeights = std::move(Heights);
        mHeightFieldCountX = CountX;
        mHeightFieldCountY = CountY;
        mHeightFieldCellSize = CellSize;
        mHeightFieldMaxHeight = MaxHeight;
        mHeightFieldOrigin = Origin;
    }

    /**
     * @brief 원본 16비트 높이 샘플을 PhysX 오프라인 쿠킹 바이너리 스트림으로 변환합니다.
     */
    bool PhysicsRuntime::UBodySetup::CookHeightField(Uint32 CountX, Uint32 CountY, std::span<const std::uint16_t> Heights, Core::FLength MaxHeight, const PhysicsRuntime::FPhysicsRuntime& Runtime, Core::TArray<Uint8>& OutCookedData) {
        OutCookedData.clear();

        if (!Runtime.IsInitialized() || Runtime.GetCooking() == nullptr || CountX < 2 || CountY < 2 ||
            static_cast<Uint64>(CountX) * CountY != Heights.size() || !MaxHeight.IsFinite() || MaxHeight.GetBase() < 0.0f) {
            return false;
        }

        const bool Flat{MaxHeight.GetBase() == 0.0f};
        Core::TArray<physx::PxHeightFieldSample> Samples{};
        BuildHeightFieldSamples(Heights, Flat, Samples);

        physx::PxHeightFieldDesc Desc{};
        Desc.nbRows = CountY;
        Desc.nbColumns = CountX;
        Desc.samples.data = Samples.data();
        Desc.samples.stride = sizeof(physx::PxHeightFieldSample);

        physx::PxDefaultMemoryOutputStream Output{};
        if (!Runtime.GetCooking()->cookHeightField(Desc, Output) || Output.getSize() == 0 || Output.getData() == nullptr) {
            return false;
        }

        OutCookedData.resize(Output.getSize());
        std::memcpy(OutCookedData.data(), Output.getData(), Output.getSize());

        return true;
    }

    /**
     * @brief 사전 쿠킹된 PhysX 높이 필드 바이너리를 저장합니다.
     */
    void PhysicsRuntime::UBodySetup::SetCookedHeightField(Core::TArray<Uint8> CookedData, Core::FLength CellSize, Core::FLength MaxHeight, const FVector& Origin) {
        mHeightFieldHeights.clear();
        mHeightFieldCountX = 0;
        mHeightFieldCountY = 0;
        mCookedHeightFieldData = std::move(CookedData);
        mHeightFieldCellSize = CellSize;
        mHeightFieldMaxHeight = MaxHeight;
        mHeightFieldOrigin = Origin;
    }

    /**
     * @brief 사전 쿠킹된 높이 필드 바이너리를 보유하는지 확인합니다.
     */
    bool PhysicsRuntime::UBodySetup::HasCookedHeightField() const {
        return !mCookedHeightFieldData.empty();
    }

    /**
     * @brief 높이 필드 생성 통계 누적값을 0으로 초기화합니다.
     */
    void PhysicsRuntime::UBodySetup::ResetHeightFieldCreateStats() {
        GHeightFieldCreateStats = {};
    }

    /**
     * @brief 마지막 초기화 이후 누적된 높이 필드 생성 통계를 반환합니다.
     */
    PhysicsRuntime::UBodySetup::FHeightFieldCreateStats PhysicsRuntime::UBodySetup::GetHeightFieldCreateStats() {
        return GHeightFieldCreateStats;
    }

    /**
     * @brief 바디 생성에 사용할 충돌 형상 데이터가 있는지 확인합니다.
     */
    bool PhysicsRuntime::UBodySetup::HasCollisionGeometry() const {
        return !mAggGeom.IsEmpty() || !mTriangleMeshIndices.empty() || !mHeightFieldHeights.empty() || !mCookedHeightFieldData.empty();
    }

    /**
     * @brief 바디를 이루는 충돌 형상 묶음을 반환합니다.
     */
    const PhysicsRuntime::FKAggregateGeom& PhysicsRuntime::UBodySetup::GetAggGeom() const {
        return mAggGeom;
    }

    /**
     * @brief 바디에 지정한 물리 재질을 반환합니다.
     */
    const PhysicsRuntime::UPhysicalMaterial* PhysicsRuntime::UBodySetup::GetPhysicalMaterial() const {
        return mPhysicalMaterial.get();
    }

    /**
     * @brief 바디를 생성할 때 적용할 물리 재질의 소유권을 받습니다.
     */
    bool PhysicsRuntime::UBodySetup::SetPhysicalMaterial(std::unique_ptr<PhysicsRuntime::UPhysicalMaterial> Material) {
        if (Material != nullptr && !Material->SetOuter(this)) {
            return false;
        }

        mPhysicalMaterial = std::move(Material);

        return true;
    }

    /**
     * @brief 충돌 형상마다 PhysX 형상을 만들어 강체에 붙입니다.
     * @details 형상 크기와 중심은 각 형상의 GetScaled 규칙으로 스케일을 반영합니다.
     */
    Index_t PhysicsRuntime::UBodySetup::AddShapesToRigidActor(physx::PxRigidActor& Actor, const FVector& Scale, const PhysicsRuntime::FPhysicsRuntime& Runtime, const physx::PxMaterial* MaterialOverride) const {
        std::unique_ptr<physx::PxMaterial, PhysicsRuntime::FPhysXRelease> CustomMaterial{};
        const physx::PxMaterial* Material{Runtime.GetDefaultMaterial()};

        if (MaterialOverride != nullptr) {
            // 컴포넌트가 지정한 재질이 바디 셋업의 재질보다 우선한다.
            Material = MaterialOverride;
        } else if (mPhysicalMaterial != nullptr) {
            CustomMaterial.reset(Runtime.CreateMaterial(*mPhysicalMaterial));
            Material = CustomMaterial.get();
        }

        if (Material == nullptr) {
            MACAW_LOG(LogPhysics, Warning, "Cannot resolve a PhysX material for body setup '{}'.", GetName());

            return 0;
        }

        Index_t Attached{};

        for (Index_t Index{}; Index < mAggGeom.mSphereElems.size(); ++Index) {
            const PhysicsRuntime::FKSphereElem Element{mAggGeom.mSphereElems[Index].GetScaled(Scale)};
            const physx::PxSphereGeometry Geometry{Element.mRadius.GetBase()};
            const physx::PxTransform LocalPose{PhysicsRuntime::ToPxVec3(Element.mCenter)};

            if (Geometry.isValid() && AttachShape(Actor, Geometry, LocalPose, *Material)) {
                ++Attached;
            } else {
                MACAW_LOG(LogPhysics, Warning, "Skipped invalid sphere element {} of body setup '{}'.", Index, GetName());
            }
        }

        for (Index_t Index{}; Index < mAggGeom.mBoxElems.size(); ++Index) {
            const PhysicsRuntime::FKBoxElem Element{mAggGeom.mBoxElems[Index].GetScaled(Scale)};
            const physx::PxBoxGeometry Geometry{PhysicsRuntime::ToPxVec3(Element.mHalfExtent)};
            const physx::PxTransform LocalPose{PhysicsRuntime::ToPxVec3(Element.mCenter), PhysicsRuntime::ToPxQuat(Element.mRotation.Quaternion())};

            if (Geometry.isValid() && AttachShape(Actor, Geometry, LocalPose, *Material)) {
                ++Attached;
            } else {
                MACAW_LOG(LogPhysics, Warning, "Skipped invalid box element {} of body setup '{}'.", Index, GetName());
            }
        }

        for (Index_t Index{}; Index < mAggGeom.mSphylElems.size(); ++Index) {
            const PhysicsRuntime::FKSphylElem Element{mAggGeom.mSphylElems[Index].GetScaled(Scale)};
            const physx::PxCapsuleGeometry Geometry{Element.mRadius.GetBase(), Element.mLength.GetBase() * 0.5f};
            const physx::PxTransform LocalPose{PhysicsRuntime::ToPxVec3(Element.mCenter), PhysicsRuntime::ToPxQuat(Element.mRotation.Quaternion()) * PhysicsRuntime::GetSphylBasis()};

            if (Geometry.isValid() && AttachShape(Actor, Geometry, LocalPose, *Material)) {
                ++Attached;
            } else {
                MACAW_LOG(LogPhysics, Warning, "Skipped invalid capsule element {} of body setup '{}'.", Index, GetName());
            }
        }

        for (Index_t Index{}; Index < mAggGeom.mConvexElems.size(); ++Index) {
            // 형상이 메시 참조를 하나 더 가지므로 쿠킹한 참조는 붙인 뒤 놓습니다. 바디가 해제되면 메시도 함께 해제됩니다.
            const std::unique_ptr<physx::PxConvexMesh, PhysicsRuntime::FPhysXRelease> Mesh{Runtime.CreateConvexMesh(mAggGeom.mConvexElems[Index])};
            const physx::PxConvexMeshGeometry Geometry{Mesh.get(), physx::PxMeshScale{PhysicsRuntime::ToPxVec3(Scale)}};

            if (Mesh != nullptr && Geometry.isValid() && AttachShape(Actor, Geometry, physx::PxTransform{physx::PxIdentity}, *Material)) {
                ++Attached;
            } else {
                MACAW_LOG(LogPhysics, Warning, "Skipped invalid convex element {} of body setup '{}'.", Index, GetName());
            }
        }

        if (Actor.getType() != physx::PxActorType::eRIGID_STATIC) {
            return Attached;
        }

        if (!mCookedHeightFieldData.empty() &&
            mCookedHeightFieldData.size() <= static_cast<std::size_t>(std::numeric_limits<physx::PxU32>::max()) &&
            Runtime.GetPhysics() != nullptr && Scale.x > 0.0f && Scale.y > 0.0f && Scale.z > 0.0f) {
            // 사전 쿠킹된 바이너리가 있으면 PxCooking을 거치지 않고 스트림에서 바로 역직렬화합니다.
            const auto Start{std::chrono::steady_clock::now()};
            physx::PxDefaultMemoryInputData Input{
                const_cast<physx::PxU8*>(mCookedHeightFieldData.data()),
                static_cast<physx::PxU32>(mCookedHeightFieldData.size())
            };
            const std::unique_ptr<physx::PxHeightField, PhysicsRuntime::FPhysXRelease> HeightField{
                Runtime.GetPhysics()->createHeightField(Input)
            };

            if (AttachHeightFieldShape(Actor, HeightField.get(), mHeightFieldCellSize, mHeightFieldMaxHeight, mHeightFieldOrigin, Scale, *Material)) {
                ++GHeightFieldCreateStats.mCookedCount;
                GHeightFieldCreateStats.mCookedMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count();
                return Attached + 1;
            }

            MACAW_LOG(LogPhysics, Warning, "Could not deserialize cooked height field collision for body setup '{}'.", GetName());
        }

        if (mHeightFieldCountX >= 2 && mHeightFieldCountY >= 2 &&
            static_cast<Uint64>(mHeightFieldCountX) * mHeightFieldCountY == mHeightFieldHeights.size() &&
            Scale.x > 0.0f && Scale.y > 0.0f && Scale.z > 0.0f) {
            const auto Start{std::chrono::steady_clock::now()};
            const bool Flat{mHeightFieldMaxHeight.GetBase() == 0.0f};
            Core::TArray<physx::PxHeightFieldSample> Samples{};
            BuildHeightFieldSamples(mHeightFieldHeights, Flat, Samples);

            physx::PxHeightFieldDesc Desc{};
            Desc.nbRows = mHeightFieldCountY;
            Desc.nbColumns = mHeightFieldCountX;
            Desc.samples.data = Samples.data();
            Desc.samples.stride = sizeof(physx::PxHeightFieldSample);

            const std::unique_ptr<physx::PxHeightField, PhysicsRuntime::FPhysXRelease> HeightField{
                Runtime.GetCooking()->createHeightField(Desc, Runtime.GetPhysics()->getPhysicsInsertionCallback())
            };

            if (AttachHeightFieldShape(Actor, HeightField.get(), mHeightFieldCellSize, mHeightFieldMaxHeight, mHeightFieldOrigin, Scale, *Material)) {
                ++GHeightFieldCreateStats.mRuntimeCookedCount;
                GHeightFieldCreateStats.mRuntimeCookedMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count();
                return Attached + 1;
            }

            MACAW_LOG(LogPhysics, Warning, "Could not attach height field collision for body setup '{}'.", GetName());
        }

        if (mTriangleMeshIndices.empty()) {
            return Attached;
        }

        Core::TArray<physx::PxVec3> PxPositions{};
        PxPositions.reserve(mTriangleMeshPositions.size());

        for (const FVector& Position : mTriangleMeshPositions) {
            PxPositions.push_back(PhysicsRuntime::ToPxVec3(Position));
        }

        physx::PxTriangleMeshDesc Desc{};
        Desc.points.count = static_cast<physx::PxU32>(PxPositions.size());
        Desc.points.stride = sizeof(physx::PxVec3);
        Desc.points.data = PxPositions.data();
        Desc.triangles.count = static_cast<physx::PxU32>(mTriangleMeshIndices.size() / 3);
        Desc.triangles.stride = 3 * sizeof(Uint32);
        Desc.triangles.data = mTriangleMeshIndices.data();

        const std::unique_ptr<physx::PxTriangleMesh, PhysicsRuntime::FPhysXRelease> Mesh{
            Runtime.GetCooking()->createTriangleMesh(
                Desc, Runtime.GetPhysics()->getPhysicsInsertionCallback()
            )
        };

        const physx::PxTriangleMeshGeometry Geometry{
            Mesh.get(), physx::PxMeshScale{PhysicsRuntime::ToPxVec3(Scale)}
        };

        if (Geometry.isValid() &&
            AttachShape(Actor, Geometry, physx::PxTransform{ physx::PxIdentity }, *Material)) {
            ++Attached;
        }

        return Attached;
    }

}
