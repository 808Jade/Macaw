/**
 * @file UGrazingComponent.cpp
 * @brief 양이 지형 위를 돌아다니다가 풀이 칠해진 곳에서 풀을 먹고 그 자리를 흙으로 바꿉니다.
 * @ingroup Engine
 */

#include "Engine/Component/UGrazingComponent.h"
#include "Asset/Animation/UAnimSequence.h"
#include "Asset/FAssetManager.h"
#include "Core/Base/ErrorHandler.h"
#include "Core/FilePath.h"
#include "Core/Literals/UnitLiterals.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FRotator.h"
#include "Core/Math/FTransform.h"
#include "Core/Math/FVector4.h"
#include "CoreUObject/Reflection/Cast.h"
#include "Engine/ALandscape.h"
#include "Engine/AActor.h"
#include "Engine/Component/USkeletalMeshComponent.h"
#include "Engine/EWorldType.h"
#include "Engine/Navigation/FNavPath.h"
#include "Engine/ULevel.h"
#include "Engine/UWorld.h"

#include <algorithm>
#include <cmath>
#include <numbers>

using namespace Core::Literals;

namespace Engine {

    namespace {

        /** @brief 양 에셋의 Content 상대 경로입니다. */
        constexpr const char* WalkPath{"Meshes/Sheep/SK_Sheep/Animations/SK_Sheep_Anim_Armature_Walk.masset"};
        constexpr const char* EatPath{"Meshes/Sheep/SK_Sheep/Animations/SK_Sheep_Anim_Armature_Eat.masset"};

        /** @brief 풀을 먹는 입의 위치로 쓰는 뼈 이름입니다. */
        constexpr const char* HeadBoneName{"head"};

        /** @brief 스플랫 레이어 번호: 풀이 칠해진 레이어와 흙 레이어입니다. */
        constexpr Index_t GrassLayer{0};
        constexpr Index_t DirtLayer{1};

        /** @brief 머리 아래 풀 가중치가 이 값 이상이면 먹기를 시작합니다. */
        constexpr float GrassThreshold{0.5f};

        /** @brief 걷는 속도(m/s)와 방향 전환 간격(초)의 범위입니다. */
        constexpr float WalkSpeed{0.8f};
        constexpr float MinHeadingTime{2.0f};
        constexpr float MaxHeadingTime{5.0f};

        /** @brief 내비메시 목적지를 고르는 거리 범위(m), 경로점 도착 판정 반지름(m), 경로를 못 구했을 때 다시 고르기까지의 대기(초)입니다. */
        constexpr float MinDestinationDistance{3.0f};
        constexpr float MaxDestinationDistance{8.0f};
        constexpr float ArriveRadius{0.2f};
        constexpr float RepathDelay{0.5f};

        /** @brief 한 번에 시도하는 목적지 후보 수와, 이만큼 연달아 경로를 못 구하면 무작위 걷기로 대신하는 횟수입니다. */
        constexpr Uint32 DestinationAttempts{4};
        constexpr Uint32 MaxPickFailures{6};

        /** @brief 먹고 난 뒤 다시 먹기 전까지의 대기(초)입니다. */
        constexpr float EatCooldownTime{1.5f};

        /** @brief 메시의 앞 방향이 +X가 아닐 때 보정할 Yaw(도)입니다. */
        constexpr float ForwardYawOffset{0.0f};

        /** @brief 물어뜯기 시각을 Eat 길이에 대한 비율로 나타낸 값이며, 한 번에 옮기는 비율과 반지름입니다. */
        constexpr float BiteTimes[]{0.35f, 0.55f, 0.75f};
        constexpr float BiteAmount{0.85f};

    }

    /**
     * @brief 기본 설정으로 UGrazingComponent 객체를 초기화합니다.
     */
    Engine::UGrazingComponent::UGrazingComponent()
        : mRandom{std::random_device{}()} {
    }

    /**
     * @brief 객체 수명을 끝내고 소유한 자원을 정리합니다.
     */
    Engine::UGrazingComponent::~UGrazingComponent() = default;

    /**
     * @brief 지형과 스켈레탈 메시를 찾고 스플랫 복사본을 준비한 뒤 걷기를 시작합니다.
     */
    void Engine::UGrazingComponent::BeginPlay() {
        UActorComponent::BeginPlay();

        mReady = false;

        const Engine::UWorld* World{GetWorld()};
        Engine::AActor* Owner{GetOwner()};

        if (World == nullptr || Owner == nullptr || (World->GetWorldType() != Engine::EWorldType::PIE && World->GetWorldType() != Engine::EWorldType::Game)) {
            return;
        }

        mMesh = nullptr;

        for (const auto& Component : Owner->GetComponents()) {
            if (auto* Mesh{CoreUObject::Cast<Engine::USkeletalMeshComponent>(Component.get())}) {
                mMesh = Mesh;

                break;
            }
        }

        CollectLandscapes();

        Asset::FAssetManager* Assets{World->GetAssets()};

        if (mMesh == nullptr || mLandscapes.empty() || Assets == nullptr) {
            Core::ErrorHandler::Report("Grazing", "SkeletalMesh, Landscape or asset manager is missing.", Core::ErrorHandler::EErrorLevel::Warning);

            return;
        }

        Core::FString Error{};
        mWalk = Assets->LoadAnimSequence(Core::FilePath::FromUtf8(WalkPath), Error);
        mEat = Assets->LoadAnimSequence(Core::FilePath::FromUtf8(EatPath), Error);

        if (mWalk == nullptr || mEat == nullptr) {
            Core::ErrorHandler::Report("Grazing", "Cannot load sheep animations: " + Error, Core::ErrorHandler::EErrorLevel::Warning);

            return;
        }

        // 발바닥이 액터 원점보다 얼마나 아래인지 구해, 원점이 아니라 발이 지형 표면에 닿게 합니다.
        const float FootOffset{Owner->GetActorLocation().z - mMesh->GetWorldBounds().mMinimum.z};
        mFootOffset = FootOffset > 0.0f && FootOffset < 10.0f ? FootOffset : 0.0f;
        mLandscape = nullptr;
        mCanGraze = false;
        mReady = true;
        mEatCooldown = 0.0f;
        mPath.clear();
        mPathIndex = 0;
        mRepathTimer = 0.0f;
        mUseFallback = false;
        mPickFailures = 0;
        PickHeading();

        // 메시 컴포넌트의 BeginPlay가 자기 Animation을 재생할 수 있으므로, Walk는 첫 Tick에서 시작해 순서와 무관하게 덮어씁니다.
        mState = EState::Wander;
        mStartedWalk = false;
    }

    /**
     * @brief 이동·풀 감지·먹기 상태를 갱신합니다.
     */
    void Engine::UGrazingComponent::Tick(float DeltaTime) {
        UActorComponent::Tick(DeltaTime);

        if (!mReady || !HasBegunPlay() || !(DeltaTime > 0.0f) || mMesh == nullptr) {
            return;
        }

        if (!mStartedWalk) {
            mStartedWalk = true;
            BeginWander();
        }

        if (mState == EState::Eat) {
            TickEat(DeltaTime);
        } else {
            TickWander(DeltaTime);
        }
    }

    /**
     * @brief 월드의 영속 레벨에 있는 모든 ALandscape를 모읍니다.
     */
    void Engine::UGrazingComponent::CollectLandscapes() {
        const Engine::UWorld* World{GetWorld()};
        const Engine::ULevel* Level{World != nullptr ? World->GetPersistentLevel() : nullptr};

        mLandscapes.clear();

        if (Level == nullptr) {
            return;
        }

        for (const auto& Actor : Level->GetActors()) {
            if (auto* Landscape{CoreUObject::Cast<Engine::ALandscape>(Actor.get())}) {
                mLandscapes.push_back(Landscape);
            }
        }
    }

    /**
     * @brief 월드 XY 아래에 지형이 있는 ALandscape 중 표면이 가장 높은 것을 찾습니다.
     */
    Engine::ALandscape* Engine::UGrazingComponent::FindLandscapeAt(const FVector& Location, float& OutHeight) const {
        Engine::ALandscape* Best{};

        for (const auto& Reference : mLandscapes) {
            Engine::ALandscape* Landscape{Reference.Get()};
            float Height{};

            // 지형이 겹치면 더 높은 표면을 밟고 있는 것으로 봅니다.
            if (Landscape != nullptr && Landscape->GetHeightAtLocation(Location, Height) && (Best == nullptr || Height > OutHeight)) {
                Best = Landscape;
                OutHeight = Height;
            }
        }

        return Best;
    }

    /**
     * @brief 머리 뼈의 월드 위치를 구합니다.
     */
    bool Engine::UGrazingComponent::GetHeadLocation(FVector& OutLocation) const {
        const Engine::AActor* Owner{GetOwner()};

        OutLocation = Owner != nullptr ? Owner->GetActorLocation() : FVector{};

        if (mMesh == nullptr) {
            return false;
        }

        const Index_t Bone{mMesh->GetBoneIndex(HeadBoneName)};
        FTransform BoneTransform{};

        if (Bone == InvalidIndex || !mMesh->GetBoneWorldTransform(Bone, BoneTransform)) {
            return false;
        }

        OutLocation = BoneTransform.mLocation;

        return true;
    }

    /**
     * @brief 걷는 동작을 갱신합니다.
     */
    void Engine::UGrazingComponent::TickWander(float DeltaTime) {
        Engine::AActor* Owner{GetOwner()};

        mEatCooldown = std::max(mEatCooldown - DeltaTime, 0.0f);

        const FVector Location{Owner->GetActorLocation()};
        FVector Next{Location};

        // 이동할 곳이 없으면(목적지를 못 골랐으면) 제자리에서 방향만 반영합니다.
        if (!StepAlongPath(Location, DeltaTime, Next)) {
            ApplyPose(Location);

            return;
        }

        float Height{};
        Engine::ALandscape* Landscape{FindLandscapeAt(Next, Height)};

        // 어느 지형 위도 아니면 경로를 버리고 제자리에서 방향만 바꿉니다.
        if (Landscape == nullptr) {
            std::uniform_real_distribution<float> Turn{120.0f, 240.0f};
            mHeadingDegrees += Turn(mRandom);
            mHeadingTimer = MinHeadingTime;
            mPath.clear();
            mPathIndex = 0;
            mRepathTimer = 0.0f;
            ApplyPose(Location);

            return;
        }

        // 밟는 지형이 바뀌면 그 지형의 스플랫 복사본을 만들어(처음 한 번) 이후 풀 판정과 물어뜯기가 그 지형을 대상으로 하게 합니다.
        if (Landscape != mLandscape.Get()) {
            mLandscape = Landscape;
            mCanGraze = Landscape->EnsureRuntimeSplatMap();
        }

        Next.z = Height + mFootOffset;
        ApplyPose(Next);

        if (mEatCooldown > 0.0f || !mCanGraze) {
            return;
        }

        FVector Head{};
        FVector4 Weights{};

        if (GetHeadLocation(Head) && Landscape->SampleSplatWeights(Head, Weights)) {
            // 셰이더가 가중치를 합으로 정규화하므로 보이는 풀 비율은 x / (x+y+z+w)입니다.
            const float Sum{Weights.x + Weights.y + Weights.z + Weights.w};

            if (Sum <= 0.0f || Weights.x / Sum < GrassThreshold) {
                return;
            }

            BeginEat();
        }
    }

    /**
     * @brief 이번 Tick에 이동할 다음 위치(XY)를 정하고 진행 방향을 갱신합니다.
     */
    bool Engine::UGrazingComponent::StepAlongPath(const FVector& Location, float DeltaTime, FVector& OutNext) {
        OutNext = Location;

        if (mUseFallback) {
            mHeadingTimer -= DeltaTime;

            if (mHeadingTimer <= 0.0f) {
                PickHeading();
            }

            const float Radians{mHeadingDegrees * std::numbers::pi_v<float> / 180.0f};
            OutNext.x += std::cos(Radians) * WalkSpeed * DeltaTime;
            OutNext.y += std::sin(Radians) * WalkSpeed * DeltaTime;

            return true;
        }

        mRepathTimer -= DeltaTime;

        // 경로점에 닿으면 다음 점으로 넘기고, 경로를 다 걸으면 비웁니다.
        while (mPathIndex < mPath.size()) {
            const FVector& Point{mPath[mPathIndex]};

            if (std::hypot(Point.x - Location.x, Point.y - Location.y) > ArriveRadius) {
                break;
            }

            ++mPathIndex;
        }

        if (mPathIndex >= mPath.size()) {
            mPath.clear();
            mPathIndex = 0;

            if (mRepathTimer > 0.0f || !PickDestination(Location)) {
                if (mRepathTimer <= 0.0f) {
                    mRepathTimer = RepathDelay;
                }

                return false;
            }
        }

        const FVector& Target{mPath[mPathIndex]};
        const float DX{Target.x - Location.x};
        const float DY{Target.y - Location.y};
        const float Distance{std::hypot(DX, DY)};

        if (!(Distance > 0.0f)) {
            return false;
        }

        const float Step{std::min(WalkSpeed * DeltaTime, Distance)};
        mHeadingDegrees = std::atan2(DY, DX) * 180.0f / std::numbers::pi_v<float>;
        OutNext.x += DX / Distance * Step;
        OutNext.y += DY / Distance * Step;

        return true;
    }

    /**
     * @brief 현재 위치 주변에서 무작위 목적지를 골라 내비메시 경로를 구합니다.
     */
    bool Engine::UGrazingComponent::PickDestination(const FVector& Location) {
        Engine::UWorld* World{GetWorld()};

        if (World == nullptr) {
            return false;
        }

        std::uniform_real_distribution<float> Angle{0.0f, 2.0f * std::numbers::pi_v<float>};
        std::uniform_real_distribution<float> Distance{MinDestinationDistance, MaxDestinationDistance};

        // 길찾기는 발 위치를 받으므로 액터 원점이 아니라 지형 표면 높이를 넣습니다.
        float StartHeight{Location.z - mFootOffset};
        FindLandscapeAt(Location, StartHeight);
        const FVector Start{Location.x, Location.y, StartHeight};

        for (Uint32 Attempt{}; Attempt < DestinationAttempts; ++Attempt) {
            const float Theta{Angle(mRandom)};
            const float Length{Distance(mRandom)};
            FVector End{Location.x + std::cos(Theta) * Length, Location.y + std::sin(Theta) * Length, 0.0f};
            float EndHeight{};

            // 목적지 아래에 지형이 없으면 후보로 쓰지 않습니다.
            if (FindLandscapeAt(End, EndHeight) == nullptr) {
                continue;
            }

            End.z = EndHeight;
            Engine::FNavPath Path{World->FindPath(Start, End)};

            if (Path.mStatus == Engine::ENavPathStatus::NoNavMesh) {
                // ANavMeshBoundsVolume이 없거나 빌드에 실패했으므로 무작위 방향 걷기로 대신합니다.
                Core::ErrorHandler::Report("Grazing", "Navigation mesh is unavailable. Falling back to random walking.", Core::ErrorHandler::EErrorLevel::Warning);
                mUseFallback = true;
                PickHeading();

                return false;
            }

            if ((Path.mStatus == Engine::ENavPathStatus::Complete || Path.mStatus == Engine::ENavPathStatus::Partial) && Path.mPoints.size() >= 2) {
                mPath = std::move(Path.mPoints);
                mPathIndex = 1; // 첫 점은 출발점입니다.
                mPickFailures = 0;

                return true;
            }
        }

        // 계속 경로를 못 구하면(볼륨 밖에 서 있거나 출발점이 내비메시에 붙지 않는 경우) 멈춰 있지 않도록 무작위 걷기로 대신합니다.
        if (++mPickFailures >= MaxPickFailures) {
            Core::ErrorHandler::Report("Grazing", "Cannot find a navigation path repeatedly. Check that the sheep stands inside an ANavMeshBoundsVolume. Falling back to random walking.", Core::ErrorHandler::EErrorLevel::Warning);
            mUseFallback = true;
            PickHeading();
        }

        return false;
    }

    /**
     * @brief 먹는 동작을 갱신합니다.
     */
    void Engine::UGrazingComponent::TickEat(float DeltaTime) {
        mEatTime += DeltaTime;

        while (mBiteCount < std::size(BiteTimes) && mEatTime >= mEatDuration * BiteTimes[mBiteCount]) {
            Bite();
            ++mBiteCount;
        }

        if (mEatTime >= mEatDuration) {
            mEatCooldown = EatCooldownTime;
            PickHeading();
            BeginWander();
        }
    }

    /**
     * @brief Eat 애니메이션을 시작합니다.
     */
    void Engine::UGrazingComponent::BeginEat() {
        mState = EState::Eat;
        mEatTime = 0.0f;
        mBiteCount = 0;
        mEatDuration = std::max(static_cast<float>(mEat->GetPlayLength()), 0.1f);
        mMesh->PlayAnimation(mEat, false);
    }

    /**
     * @brief 머리 아래 풀을 흙으로 한 번 바꿉니다.
     */
    void Engine::UGrazingComponent::Bite() {
        FVector Head{};

        if (GetHeadLocation(Head)) {
            if (mLandscape.Get() != nullptr) {
                mLandscape.Get()->PaintSplatTransfer(Head, 0.5_m, GrassLayer, DirtLayer, BiteAmount);
            }
        }
    }

    /**
     * @brief 걷는 동작으로 돌아가 Walk 애니메이션을 반복 재생합니다.
     */
    void Engine::UGrazingComponent::BeginWander() {
        mState = EState::Wander;
        mMesh->PlayAnimation(mWalk, true);
    }

    /**
     * @brief 새 진행 방향을 무작위로 고릅니다.
     */
    void Engine::UGrazingComponent::PickHeading() {
        std::uniform_real_distribution<float> Heading{0.0f, 360.0f};
        std::uniform_real_distribution<float> Interval{MinHeadingTime, MaxHeadingTime};

        mHeadingDegrees = Heading(mRandom);
        mHeadingTimer = Interval(mRandom);
    }

    /**
     * @brief 액터 위치를 정하고 진행 방향으로 회전합니다.
     */
    void Engine::UGrazingComponent::ApplyPose(const FVector& Location) {
        Engine::AActor* Owner{GetOwner()};
        FTransform Transform{Owner->GetActorTransform()};

        Transform.mLocation = Location;
        Transform.mRotation = FQuat{FRotator{0.0f, mHeadingDegrees + ForwardYawOffset, 0.0f}};
        Owner->SetActorTransform(Transform);
    }

}
