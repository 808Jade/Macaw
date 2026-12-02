/**
 * @file UGrazingComponent.h
 * @brief 양이 지형 위를 돌아다니다가 풀이 칠해진 곳에서 풀을 먹고 그 자리를 흙으로 바꿉니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Math/FVector.h"
#include "Core/Types.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/Component/UActorComponent.h"

#include <random>
#include <vector>

#include "UGrazingComponent.generated.h"

namespace Asset {
    class UAnimSequence;
}

namespace Engine {

    class ALandscape;
    class USkeletalMeshComponent;

    /**
     * @brief 소유 액터의 스켈레탈 메시로 Idle·Walk·Eat 애니메이션을 재생하며 풀을 먹는 연출을 구동합니다.
     * @details PIE·Game 월드에서만 동작하며, 지형의 스플랫 맵 런타임 복사본에서 풀 레이어를 흙 레이어로 옮깁니다.
     *          애님 노티파이와 Lua 재생 API가 없어 애니메이션 호출과 타이머를 이 컴포넌트가 직접 처리합니다.
     */
    UCLASS()
    class UGrazingComponent final : public Engine::UActorComponent {
        GENERATED_BODY()

    public:
        /**
         * @brief 기본 설정으로 UGrazingComponent 객체를 초기화합니다.
         */
        UGrazingComponent();

        /**
         * @brief 객체 수명을 끝내고 소유한 자원을 정리합니다.
         */
        ~UGrazingComponent() override;

        /**
         * @brief 지형과 스켈레탈 메시를 찾고 스플랫 복사본을 준비한 뒤 걷기를 시작합니다.
         */
        void BeginPlay() override;

        /**
         * @brief 이동·풀 감지·먹기 상태를 갱신합니다.
         * @param[in] DeltaTime 이번 갱신의 초 단위 시간입니다.
         */
        void Tick(float DeltaTime) override;

    private:
        /**
         * @brief 양의 현재 동작입니다.
         */
        enum class EState : Uint8 {
            Wander,
            Eat
        };

        /**
         * @brief 월드의 영속 레벨에 있는 모든 ALandscape를 모읍니다.
         */
        void CollectLandscapes();

        /**
         * @brief 월드 XY 아래에 지형이 있는 ALandscape 중 표면이 가장 높은 것을 찾습니다.
         * @param[in] Location 질의할 월드 위치입니다.
         * @param[out] OutHeight 찾은 지형의 월드 Z 높이를 받습니다.
         * @return 밟을 수 있는 지형이 있으면 그 지형이며, 없으면 nullptr입니다.
         */
        Engine::ALandscape* FindLandscapeAt(const FVector& Location, float& OutHeight) const;

        /**
         * @brief 머리 뼈의 월드 위치를 구합니다.
         * @return 뼈를 찾았으면 true이며 못 찾으면 액터 위치를 대신 넣고 false입니다.
         */
        bool GetHeadLocation(FVector& OutLocation) const;

        /**
         * @brief 걷는 동작을 갱신합니다. 내비메시 경로 이동·지형 높이 맞춤·풀 감지를 처리합니다.
         */
        void TickWander(float DeltaTime);

        /**
         * @brief 이번 Tick에 이동할 다음 위치(XY)를 정하고 진행 방향을 갱신합니다.
         * @details 내비메시가 있으면 목적지로 가는 경로를 따라가고, 내비메시를 쓸 수 없으면 무작위 방향으로 걷습니다.
         * @param[in] Location 현재 액터 위치입니다.
         * @param[in] DeltaTime 이번 갱신의 초 단위 시간입니다.
         * @param[out] OutNext 이동할 다음 위치이며 Z는 현재 값입니다.
         * @return 이동할 위치를 정했으면 true이고, 제자리에 서야 하면 false입니다.
         */
        bool StepAlongPath(const FVector& Location, float DeltaTime, FVector& OutNext);

        /**
         * @brief 현재 위치 주변에서 무작위 목적지를 골라 내비메시 경로를 구합니다.
         * @param[in] Location 현재 액터 위치입니다.
         * @return 도착점까지 이어지는 경로를 얻었으면 true입니다.
         */
        bool PickDestination(const FVector& Location);

        /**
         * @brief 먹는 동작을 갱신합니다. 물어뜯는 시각마다 풀을 흙으로 바꾸고 끝나면 걷기로 돌아갑니다.
         */
        void TickEat(float DeltaTime);

        /**
         * @brief Eat 애니메이션을 시작합니다.
         */
        void BeginEat();

        /**
         * @brief 머리 아래 풀을 흙으로 한 번 바꿉니다.
         */
        void Bite();

        /**
         * @brief 걷는 동작으로 돌아가 Walk 애니메이션을 반복 재생합니다.
         */
        void BeginWander();

        /**
         * @brief 새 진행 방향(Yaw 도)을 무작위로 고르고 방향을 반영합니다.
         */
        void PickHeading();

        /**
         * @brief 액터를 지형 높이에 붙이고 진행 방향으로 회전합니다.
         */
        void ApplyPose(const FVector& Location);

        /** @brief 스켈레탈 메시 컴포넌트이며 소유 액터가 가집니다. */
        Engine::USkeletalMeshComponent* mMesh{};

        /** @brief 레벨의 모든 지형이며 월드가 소유합니다. */
        std::vector<CoreUObject::TObjectRef<Engine::ALandscape>> mLandscapes{};

        /** @brief 지금 밟고 있는 지형이며 월드가 소유합니다. */
        CoreUObject::TObjectRef<Engine::ALandscape> mLandscape{};

        /** @brief 현재 지형에 스플랫 복사본이 있어 풀을 먹을 수 있는지 나타냅니다. */
        bool mCanGraze{};

        /** @brief 액터 원점에서 발바닥까지의 높이이며, 시작 시 메시 경계로 구합니다. */
        float mFootOffset{};

        /** @brief 에셋 관리자가 소유하는 Walk 시퀀스입니다. */
        const Asset::UAnimSequence* mWalk{};

        /** @brief 에셋 관리자가 소유하는 Eat 시퀀스입니다. */
        const Asset::UAnimSequence* mEat{};

        /** @brief 현재 동작입니다. */
        EState mState{EState::Wander};

        /** @brief 진행 방향(Yaw)이며 단위는 도입니다. */
        float mHeadingDegrees{};

        /** @brief 다음 방향 전환까지 남은 초입니다. */
        float mHeadingTimer{};

        /** @brief 먹기를 시작한 뒤 흐른 초입니다. */
        float mEatTime{};

        /** @brief 이번 먹기의 길이(초)입니다. */
        float mEatDuration{};

        /** @brief 이번 먹기에서 이미 한 물어뜯기 횟수입니다. */
        Uint32 mBiteCount{};

        /** @brief 다시 먹기 전까지 남은 대기 초입니다. */
        float mEatCooldown{};

        /** @brief 내비메시 경로의 경로점입니다. 첫 점은 출발점입니다. */
        Core::TArray<FVector> mPath{};

        /** @brief 지금 향하는 경로점의 번호이며 경로 길이 이상이면 경로가 없는 것입니다. */
        Uint32 mPathIndex{};

        /** @brief 다음 목적지를 다시 고르기까지 남은 초입니다. */
        float mRepathTimer{};

        /** @brief 목적지 경로를 연달아 구하지 못한 횟수입니다. */
        Uint32 mPickFailures{};

        /** @brief 내비메시가 없어 무작위 방향 걷기로 대신하는지 나타냅니다. */
        bool mUseFallback{};

        /** @brief 걸을 때 방향 선택과 간격을 정하는 난수 엔진입니다. */
        std::mt19937 mRandom{};

        /** @brief 첫 Tick에서 Walk 재생을 시작했는지 나타냅니다. */
        bool mStartedWalk{};

        /** @brief 지형·에셋 준비가 끝나 동작할 수 있는지 나타냅니다. */
        bool mReady{};
    };

}
