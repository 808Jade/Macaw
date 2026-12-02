/**
 * @file UCapsuleComponent.cpp
 * @brief Z축 중심 선분과 반구를 가진 캡슐 충돌 컴포넌트입니다.
 * @ingroup Engine
 */

#include "Engine/Component/UCapsuleComponent.h"
#include "Engine/FPrimitiveDrawInterface.h"
#include "Engine/UWorld.h"
#include "PhysicsRuntime/FKAggregateGeom.h"
#include "PhysicsRuntime/FPhysicsScene.h"
#include "PhysicsRuntime/PhysicsConversion.h"
#include "Core/Archive.h"
#include "Core/Literals.h"

#include <algorithm>

using namespace Core::Literals;

namespace Engine {

    namespace {
        physx::PxVec3 GetFloorNormal(const physx::PxCapsuleController& Controller) {
            physx::PxControllerState State{};
            Controller.getState(State);
            if (State.touchedShape == nullptr || State.touchedActor == nullptr) {
                return State.standOnAnotherCCT || State.standOnObstacle ? Controller.getUpDirection() : physx::PxVec3{0.0f};
            }

            // 아래쪽 충돌에는 급경사도 포함된다. 실제로 딛고 있는 형상의 표면 법선을 확인한다.
            const auto Center{physx::toVec3(Controller.getPosition())};
            const auto Up{Controller.getUpDirection()};
            const float ProbeLength{Controller.getHeight() + 2.0f * (Controller.getRadius() + Controller.getContactOffset())};
            physx::PxRaycastHit Hit{};
            return physx::PxShapeExt::raycast(*State.touchedShape, *State.touchedActor, Center, -Up, ProbeLength, physx::PxHitFlag::eNORMAL, 1, &Hit)
                ? Hit.normal : physx::PxVec3{0.0f};
        }

        class FCapsuleMoveFilter final : public physx::PxQueryFilterCallback {
        public:
            explicit FCapsuleMoveFilter(const AActor* Owner, physx::PxQueryHitType::Enum HitType = physx::PxQueryHitType::eTOUCH)
                : mOwner{Owner}, mHitType{HitType} {}

            physx::PxQueryHitType::Enum preFilter(const physx::PxFilterData&, const physx::PxShape* Shape, const physx::PxRigidActor* Actor, physx::PxHitFlags&) override {
                const auto Response{static_cast<PhysicsRuntime::ECollisionResponse>(Shape->getQueryFilterData().word0)};
                if (Response != PhysicsRuntime::ECollisionResponse::Block) {
                    return physx::PxQueryHitType::eNONE;
                }
                const auto* Body{PhysicsRuntime::FBodyInstance::FromPxActor(*Actor)};
                const auto* Component{Body != nullptr ? Body->GetOwnerComponent() : nullptr};
                if (mOwner != nullptr && Component != nullptr && Component->GetOwner() == mOwner) {
                    return physx::PxQueryHitType::eNONE;
                }
                return mHitType;
            }

            physx::PxQueryHitType::Enum postFilter(const physx::PxFilterData&, const physx::PxQueryHit&) override {
                return physx::PxQueryHitType::eNONE;
            }

        private:
            const AActor* mOwner;
            physx::PxQueryHitType::Enum mHitType;
        };
    }

    Engine::UCapsuleComponent::UCapsuleComponent()
		: mCapsuleHalfHeight{1_m},
		  mCapsuleRadius{0.5_m} {
    }

    Engine::UCapsuleComponent::~UCapsuleComponent() = default;

    bool Engine::UCapsuleComponent::EnableCharacterController() {
        if (!IsPhysicsStateCreated()) {
            return false;
        }

        if (!mUseCharacterController) {
            mUseCharacterController = true;
            RecreatePhysicsState();
        }
        return mCharacterController != nullptr;
    }

    bool Engine::UCapsuleComponent::SetTransform(const FTransform& Transform) {
        const FTransform Previous{GetTransform()};
        if (!Super::SetTransform(Transform)) {
            return false;
        }
        if (mCharacterController != nullptr) {
            if (!Previous.mScale.Equals(Transform.mScale)) {
                RecreatePhysicsState();
            } else if (Previous.mLocation != Transform.mLocation) {
                const FVector& Center{Transform.mLocation};
                mCharacterController->setPosition({Center.x, Center.y, Center.z});
                mSteepFloorNormal = {};
            }
        }
        return true;
    }

    bool Engine::UCapsuleComponent::MoveCharacterController(const FVector& Delta, Core::FTime ElapsedTime, FCapsuleMoveContacts* OutContacts, bool FollowGround) {
        if (OutContacts != nullptr) {
            *OutContacts = {};
        }
        if (mCharacterController == nullptr || !Delta.IsFinite() || !ElapsedTime.IsFinite() || ElapsedTime <= 0_s) {
            return false;
        }

        constexpr float MinMoveDistance{0.0001f};
        FCapsuleMoveFilter Filter{GetOwner()};
        auto Displacement{PhysicsRuntime::ToPxVec3(Delta)};
        if (Delta.z <= 0.0f && mSteepFloorNormal.z > 0.0f) {
            const auto Normal{PhysicsRuntime::ToPxVec3(mSteepFloorNormal)};
            const auto Downhill{physx::PxVec3{Normal.x, Normal.y, 0.0f}.getNormalized()};
            // 오르막 입력을 제거하고 수직 낙하량을 경사면을 따라 내려가는 변위로 투영한다.
            Displacement -= Downhill * std::min(0.0f, Displacement.dot(Downhill));
            Displacement -= Normal * (Delta.z * Normal.z);
        }
        const physx::PxControllerFilters Filters{nullptr, &Filter};
        const auto Start{mCharacterController->getPosition()};
        auto Flags{mCharacterController->move(Displacement, MinMoveDistance, ElapsedTime.GetBase(), Filters)};
        auto FloorNormal{Flags.isSet(physx::PxControllerCollisionFlag::eCOLLISION_DOWN) ? GetFloorNormal(*mCharacterController) : physx::PxVec3{0.0f}};
        const float SlopeLimit{mCharacterController->getSlopeLimit()};
        if (FollowGround && Delta.z <= 0.0f && FloorNormal.z <= 0.0f) {
            const auto AfterMove{mCharacterController->getPosition()};
            const float MaxStepDown{mCharacterController->getStepOffset() + mCharacterController->getContactOffset()};
            const float RemainingDrop{MaxStepDown - static_cast<float>(Start.z - AfterMove.z)};
            const float CenterToFoot{static_cast<float>(AfterMove.z - mCharacterController->getFootPosition().z)};
            FCapsuleMoveFilter GroundFilter{GetOwner(), physx::PxQueryHitType::eBLOCK};
            const physx::PxQueryFilterData Query{physx::PxQueryFlag::eSTATIC | physx::PxQueryFlag::eDYNAMIC | physx::PxQueryFlag::ePREFILTER};
            physx::PxRaycastBuffer GroundHit{};
            if (RemainingDrop >= MinMoveDistance
                && GetWorld()->GetPhysicsScene()->GetScene()->raycast(physx::toVec3(AfterMove), {0.0f, 0.0f, -1.0f}, CenterToFoot + RemainingDrop, GroundHit, physx::PxHitFlag::eDEFAULT, Query, &GroundFilter)
                && GroundHit.block.distance > 0.0f && GroundHit.block.normal.z >= SlopeLimit) {
                const auto StepFlags{mCharacterController->move({0.0f, 0.0f, -(RemainingDrop + MinMoveDistance)}, MinMoveDistance, ElapsedTime.GetBase(), Filters)};
                if (StepFlags.isSet(physx::PxControllerCollisionFlag::eCOLLISION_DOWN)) {
                    Flags |= StepFlags;
                    // 캡슐이 위쪽 발판의 모서리에 걸쳐 있어도, 아래 발판이 이어지면 보행으로 처리한다.
                    FloorNormal = GroundHit.block.normal;
                } else {
                    // 바닥 후보에 닿지 못했으면 중력만 적용한 위치를 사용한다.
                    mCharacterController->setPosition(AfterMove);
                }
            }
        }
        const bool HitBelow{Flags.isSet(physx::PxControllerCollisionFlag::eCOLLISION_DOWN)};
        const bool Walkable{FloorNormal.z >= SlopeLimit};
        mSteepFloorNormal = Walkable ? FVector{} : PhysicsRuntime::ToFVector(FloorNormal);
        if (OutContacts != nullptr) {
            OutContacts->mHitBelow = HitBelow;
            OutContacts->mHitAbove = Flags.isSet(physx::PxControllerCollisionFlag::eCOLLISION_UP);
            OutContacts->mWalkableFloor = Walkable;
        }

        FTransform Transform{GetTransform()};
        Transform.mLocation = PhysicsRuntime::ToFVector(physx::toVec3(mCharacterController->getPosition()));
        return Super::SetTransform(Transform);
    }

    void Engine::UCapsuleComponent::OnCreatePhysicsState() {
        if (mUseCharacterController) {
            PhysicsRuntime::FPhysicsScene* Scene{GetWorld() != nullptr ? GetWorld()->GetPhysicsScene() : nullptr};
            mCharacterController.reset(Scene != nullptr ? Scene->CreateCapsuleController(
                GetTransform().mLocation, GetScaledCapsuleRadius(), GetScaledCapsuleHalfHeight()) : nullptr);
            if (mCharacterController != nullptr) {
                if (physx::PxRigidActor* Actor{mCharacterController->getActor()}; Actor != nullptr && Scene != nullptr) {
                    GetMutableBodyInstance().BindExternalActor(*Actor, this, *Scene);
                }
                return;
            }
            mUseCharacterController = false;
        }
        Super::OnCreatePhysicsState();
    }

    void Engine::UCapsuleComponent::OnDestroyPhysicsState() {
        mSteepFloorNormal = {};
        if (mCharacterController != nullptr) {
            GetMutableBodyInstance().TermBody();
            mCharacterController.reset();
        } else {
            Super::OnDestroyPhysicsState();
        }
    }

    void Engine::UCapsuleComponent::DrawShape(Engine::FPrimitiveDrawInterface& DrawInterface, const FVector& Color, float Opacity) const {
        const FVector Center{GetTransform().mLocation};
        const FQuat& Rot{GetTransform().mRotation};
        const FVector F{Rot.ForwardVector()};
        const FVector Rt{Rot.RightVector()};
        const FVector Up{Rot.UpVector()};
        const Core::FLength Radius{GetScaledCapsuleRadius()};
        const float AxisHalfLength{std::max(0_m, GetScaledCapsuleHalfHeightWithoutHemisphere()).GetBase()};
        const FVector A{Center - Up * AxisHalfLength};
        const FVector B{Center + Up * AxisHalfLength};

        DrawInterface.DrawArc(A, F, Rt, Radius, 0_rad, 1_turn, Color, true, 1.0f, Opacity);
        DrawInterface.DrawArc(B, F, Rt, Radius, 0_rad, 1_turn, Color, true, 1.0f, Opacity);

        const FVector ForwardOffset{F * Radius.GetBase()};
        const FVector RightOffset{Rt * Radius.GetBase()};

        DrawInterface.DrawLine(A + ForwardOffset, B + ForwardOffset, Color, true, 1.0f, Opacity);
        DrawInterface.DrawLine(A - ForwardOffset, B - ForwardOffset, Color, true, 1.0f, Opacity);
        DrawInterface.DrawLine(A + RightOffset, B + RightOffset, Color, true, 1.0f, Opacity);
        DrawInterface.DrawLine(A - RightOffset, B - RightOffset, Color, true, 1.0f, Opacity);

        DrawInterface.DrawArc(B, F, Up, Radius, 0_rad, 0.5_turn, Color, true, 1.0f, Opacity);
        DrawInterface.DrawArc(B, Rt, Up, Radius, 0_rad, 0.5_turn, Color, true, 1.0f, Opacity);
        DrawInterface.DrawArc(A, F, -Up, Radius, 0_rad, 0.5_turn, Color, true, 1.0f, Opacity);
        DrawInterface.DrawArc(A, Rt, -Up, Radius, 0_rad, 0.5_turn, Color, true, 1.0f, Opacity);
    }

    /**
     * @brief 캡슐 반지름과 반높이로 캡슐 형상 하나를 채웁니다.
     */
    void Engine::UCapsuleComponent::UpdateBodySetup(PhysicsRuntime::FKAggregateGeom& Geometry) const {
        PhysicsRuntime::FKSphylElem& Sphyl{Geometry.mSphylElems.emplace_back()};
        Sphyl.mRadius = mCapsuleRadius;
        // 캡슐 형상의 길이는 반구를 뺀 원기둥 부분의 전체 길이입니다.
        Sphyl.mLength = std::max(0_m, mCapsuleHalfHeight - mCapsuleRadius) * 2.0f;
    }

    /**
     * @brief 충돌 형상의 로컬 축 정렬 경계를 계산합니다.
     */
    FBox Engine::UCapsuleComponent::CalcLocalBounds() const {
        const float Radius{mCapsuleRadius.GetBase()};
        const float HalfHeight{mCapsuleHalfHeight.GetBase()};

        return FBox{FVector{-Radius, -Radius, -HalfHeight}, FVector{Radius, Radius, HalfHeight}};
    }

    /**
     * @brief 아카이브 모드에 따라 값을 읽거나 저장합니다.
     */
    void Engine::UCapsuleComponent::Serialize(Core::FArchive& Archive) {
        if (Archive.IsLoading() && !Archive.HasError() && Archive.HasField("CapsuleRadius")) {
            SetCapsuleRadius(0_m);
        }

        Super::Serialize(Archive);
    }

    /**
     * @brief 캡슐의 로컬 반지름과 반높이를 함께 설정합니다.
     */
    void Engine::UCapsuleComponent::SetCapsuleSize(Core::FLength InRadius, Core::FLength InHalfHeight) {
        const Core::FLength Radius{std::max(0_m, InRadius)};
        const Core::FLength HalfHeight{std::max({0_m, InHalfHeight, InRadius})};

        if (mCapsuleRadius != Radius || mCapsuleHalfHeight != HalfHeight) {
            mCapsuleRadius = Radius;
            mCapsuleHalfHeight = HalfHeight;
            MarkBodySetupDirty();
        }
    }

    /**
     * @brief 월드 스케일을 반영한 캡슐 반지름을 반환합니다.
     */
    Core::FLength Engine::UCapsuleComponent::GetScaledCapsuleRadius() const {
        return mCapsuleRadius * GetShapeScale();
    }

    /**
     * @brief 월드 스케일을 반영한 캡슐 반높이를 반환합니다.
     */
    Core::FLength Engine::UCapsuleComponent::GetScaledCapsuleHalfHeight() const {
        return mCapsuleHalfHeight * GetShapeScale();
    }

    /**
     * @brief 반구를 제외한 캡슐 중심 선분 반길이를 반환합니다.
     */
    Core::FLength Engine::UCapsuleComponent::GetScaledCapsuleHalfHeightWithoutHemisphere() const {
        return (mCapsuleHalfHeight - mCapsuleRadius) * GetShapeScale();
    }

    /**
     * @brief 반구를 포함한 캡슐 반높이를 반환합니다.
     */
    Core::FLength Engine::UCapsuleComponent::GetCapsuleHalfHeight() const {
        return mCapsuleHalfHeight;
    }

    /**
     * @brief 반구를 포함한 캡슐 반높이를 설정합니다.
     */
    void Engine::UCapsuleComponent::SetCapsuleHalfHeight(Core::FLength InHalfHeight) {
        const Core::FLength HalfHeight{std::max(InHalfHeight, mCapsuleRadius)};

        if (mCapsuleHalfHeight != HalfHeight) {
            mCapsuleHalfHeight = HalfHeight;
            MarkBodySetupDirty();
        }
    }

    /**
     * @brief 캡슐의 로컬 반지름을 반환합니다.
     */
    Core::FLength Engine::UCapsuleComponent::GetCapsuleRadius() const {
        return mCapsuleRadius;
    }

    /**
     * @brief 캡슐의 로컬 반지름을 설정합니다.
     */
    void Engine::UCapsuleComponent::SetCapsuleRadius(Core::FLength InRadius) {
        const Core::FLength Radius{std::clamp(InRadius, 0_m, mCapsuleHalfHeight)};

        if (mCapsuleRadius != Radius) {
            mCapsuleRadius = Radius;
            MarkBodySetupDirty();
        }
    }

}
