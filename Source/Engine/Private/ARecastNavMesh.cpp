/**
 * @file ARecastNavMesh.cpp
 * @brief 내비메시 빌드 설정과 구워진 Detour 타일 데이터를 소유·직렬화하는 액터의 구현입니다.
 * @ingroup Engine
 */

#include "Engine/ARecastNavMesh.h"
#include "Core/Archive.h"
#include "Core/Literals/UnitLiterals.h"
#include "Core/Log/Log.h"

#include <array>
#include <span>

using namespace Core::Literals;

namespace Engine {

    namespace {
        DEFINE_LOG_CATEGORY_STATIC(LogRecastNavMesh, Log, All);

        constexpr char Base64Alphabet[]{"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"};

        Core::FString EncodeBase64(std::span<const Uint8> Bytes) {
            if (Bytes.empty()) {
                return {};
            }

            Core::FString Output{};
            Output.reserve(((Bytes.size() + 2) / 3) * 4);

            std::size_t Index{};
            while (Index + 3 <= Bytes.size()) {
                const Uint32 Value{(static_cast<Uint32>(Bytes[Index]) << 16) | (static_cast<Uint32>(Bytes[Index + 1]) << 8) | static_cast<Uint32>(Bytes[Index + 2])};
                Output.push_back(Base64Alphabet[(Value >> 18) & 0x3F]);
                Output.push_back(Base64Alphabet[(Value >> 12) & 0x3F]);
                Output.push_back(Base64Alphabet[(Value >> 6) & 0x3F]);
                Output.push_back(Base64Alphabet[Value & 0x3F]);
                Index += 3;
            }

            const std::size_t Remaining{Bytes.size() - Index};
            if (Remaining == 1) {
                const Uint32 Value{static_cast<Uint32>(Bytes[Index]) << 16};
                Output.push_back(Base64Alphabet[(Value >> 18) & 0x3F]);
                Output.push_back(Base64Alphabet[(Value >> 12) & 0x3F]);
                Output.push_back('=');
                Output.push_back('=');
            } else if (Remaining == 2) {
                const Uint32 Value{(static_cast<Uint32>(Bytes[Index]) << 16) | (static_cast<Uint32>(Bytes[Index + 1]) << 8)};
                Output.push_back(Base64Alphabet[(Value >> 18) & 0x3F]);
                Output.push_back(Base64Alphabet[(Value >> 12) & 0x3F]);
                Output.push_back(Base64Alphabet[(Value >> 6) & 0x3F]);
                Output.push_back('=');
            }

            return Output;
        }

        bool DecodeBase64(const Core::FString& Text, Core::TArray<Uint8>& OutBytes) {
            OutBytes.clear();

            if (Text.empty()) {
                return true;
            }

            if (Text.size() % 4 != 0) {
                return false;
            }

            static const std::array<Int32, 256> Table{[] {
                std::array<Int32, 256> Map{};
                Map.fill(-1);
                for (Int32 Value{}; Value < 64; ++Value) {
                    Map[static_cast<Uint8>(Base64Alphabet[Value])] = Value;
                }
                return Map;
            }()};

            OutBytes.reserve((Text.size() / 4) * 3);

            for (std::size_t Index{}; Index < Text.size(); Index += 4) {
                const char C0{Text[Index]};
                const char C1{Text[Index + 1]};
                const char C2{Text[Index + 2]};
                const char C3{Text[Index + 3]};

                const Int32 V0{Table[static_cast<Uint8>(C0)]};
                const Int32 V1{Table[static_cast<Uint8>(C1)]};
                const bool Pad2{C2 == '='};
                const bool Pad3{C3 == '='};
                const Int32 V2{Pad2 ? 0 : Table[static_cast<Uint8>(C2)]};
                const Int32 V3{Pad3 ? 0 : Table[static_cast<Uint8>(C3)]};

                if (V0 < 0 || V1 < 0 || V2 < 0 || V3 < 0 || (Pad2 && !Pad3)) {
                    OutBytes.clear();
                    return false;
                }

                if ((Pad2 || Pad3) && Index + 4 != Text.size()) {
                    OutBytes.clear();
                    return false;
                }

                const Uint32 Value{(static_cast<Uint32>(V0) << 18) | (static_cast<Uint32>(V1) << 12) | (static_cast<Uint32>(V2) << 6) | static_cast<Uint32>(V3)};
                OutBytes.push_back(static_cast<Uint8>((Value >> 16) & 0xFF));

                if (!Pad2) {
                    OutBytes.push_back(static_cast<Uint8>((Value >> 8) & 0xFF));
                }

                if (!Pad3) {
                    OutBytes.push_back(static_cast<Uint8>(Value & 0xFF));
                }
            }

            return true;
        }
    }

    /**
     * @brief 기본 빌드 설정과 빈 내비메시로 액터를 구성합니다.
     */
    Engine::ARecastNavMesh::ARecastNavMesh() {
        const Engine::FNavMeshBuildSettings Defaults{};
        mCellSize = Defaults.mCellSize;
        mCellHeight = Defaults.mCellHeight;
        mAgentRadius = Defaults.mAgentRadius;
        mAgentHeight = Defaults.mAgentHeight;
        mAgentMaxClimb = Defaults.mAgentMaxClimb;
        mAgentMaxSlope = Defaults.mAgentMaxSlope;
        mMaxSearchNodes = Defaults.mMaxSearchNodes;
    }

    /**
     * @brief 소유한 내비메시를 해제하고 액터를 정리합니다.
     */
    Engine::ARecastNavMesh::~ARecastNavMesh() = default;

    /**
     * @brief 빌드 설정과 구워진 내비메시 타일 데이터를 아카이브에 저장하거나 복원합니다.
     */
    void Engine::ARecastNavMesh::Serialize(Core::FArchive& Archive) {
        Super::Serialize(Archive);

        if (Archive.HasError()) {
            return;
        }

        if (Archive.IsLoading()) {
            mNavMesh.Reset();

            if (!Archive.HasField("BakedNavMesh")) {
                return;
            }

            Core::FString Encoded{};
            Archive.Serialize("BakedNavMesh", Encoded);

            if (Archive.HasError() || Encoded.empty()) {
                return;
            }

            Core::TArray<Uint8> TileBytes{};
            Core::FString Error{};

            if (!DecodeBase64(Encoded, TileBytes)) {
                MACAW_LOG(LogRecastNavMesh, Warning, "Invalid Base64 baked navigation mesh data on '{}'; navigation mesh will be rebuilt if needed.", GetName());
                return;
            }

            if (!mNavMesh.LoadTileData(TileBytes, Error, mMaxSearchNodes)) {
                MACAW_LOG(LogRecastNavMesh, Warning, "Cannot restore baked navigation mesh on '{}': {}", GetName(), Error);
            }

            return;
        }

        Core::FString Encoded{EncodeBase64(mNavMesh.GetTileData())};
        Archive.Serialize("BakedNavMesh", Encoded);
    }

    /**
     * @brief 이 액터의 프로퍼티로 구성한 내비메시 빌드 설정을 반환합니다.
     */
    Engine::FNavMeshBuildSettings Engine::ARecastNavMesh::GetBuildSettings() const {
        Engine::FNavMeshBuildSettings Settings{};
        Settings.mCellSize = mCellSize;
        Settings.mCellHeight = mCellHeight;
        Settings.mAgentRadius = mAgentRadius;
        Settings.mAgentHeight = mAgentHeight;
        Settings.mAgentMaxClimb = mAgentMaxClimb;
        Settings.mAgentMaxSlope = mAgentMaxSlope;
        Settings.mMaxSearchNodes = mMaxSearchNodes;

        return Settings;
    }

    const Engine::FNavMesh& Engine::ARecastNavMesh::GetNavMesh() const {
        return mNavMesh;
    }

    Engine::FNavMesh& Engine::ARecastNavMesh::GetMutableNavMesh() {
        return mNavMesh;
    }

    void Engine::ARecastNavMesh::ClearNavMesh() {
        mNavMesh.Reset();
    }

    Core::FLength Engine::ARecastNavMesh::GetCellSize() const {
        return mCellSize;
    }

    bool Engine::ARecastNavMesh::SetCellSize(Core::FLength CellSize) {
        if (!CellSize.IsFinite() || CellSize <= 0_m) {
            return false;
        }

        mCellSize = CellSize;

        return true;
    }

    Core::FLength Engine::ARecastNavMesh::GetCellHeight() const {
        return mCellHeight;
    }

    bool Engine::ARecastNavMesh::SetCellHeight(Core::FLength CellHeight) {
        if (!CellHeight.IsFinite() || CellHeight <= 0_m) {
            return false;
        }

        mCellHeight = CellHeight;

        return true;
    }

    Core::FLength Engine::ARecastNavMesh::GetAgentRadius() const {
        return mAgentRadius;
    }

    bool Engine::ARecastNavMesh::SetAgentRadius(Core::FLength AgentRadius) {
        if (!AgentRadius.IsFinite() || AgentRadius < 0_m) {
            return false;
        }

        mAgentRadius = AgentRadius;

        return true;
    }

    Core::FLength Engine::ARecastNavMesh::GetAgentHeight() const {
        return mAgentHeight;
    }

    bool Engine::ARecastNavMesh::SetAgentHeight(Core::FLength AgentHeight) {
        if (!AgentHeight.IsFinite() || AgentHeight <= 0_m) {
            return false;
        }

        mAgentHeight = AgentHeight;

        return true;
    }

    Core::FLength Engine::ARecastNavMesh::GetAgentMaxClimb() const {
        return mAgentMaxClimb;
    }

    bool Engine::ARecastNavMesh::SetAgentMaxClimb(Core::FLength AgentMaxClimb) {
        if (!AgentMaxClimb.IsFinite() || AgentMaxClimb < 0_m) {
            return false;
        }

        mAgentMaxClimb = AgentMaxClimb;

        return true;
    }

    Core::FAngle Engine::ARecastNavMesh::GetAgentMaxSlope() const {
        return mAgentMaxSlope;
    }

    bool Engine::ARecastNavMesh::SetAgentMaxSlope(Core::FAngle AgentMaxSlope) {
        if (!AgentMaxSlope.IsFinite() || AgentMaxSlope <= 0_deg || AgentMaxSlope >= 90_deg) {
            return false;
        }

        mAgentMaxSlope = AgentMaxSlope;

        return true;
    }

    Uint32 Engine::ARecastNavMesh::GetMaxSearchNodes() const {
        return mMaxSearchNodes;
    }

    bool Engine::ARecastNavMesh::SetMaxSearchNodes(Uint32 MaxSearchNodes) {
        mMaxSearchNodes = MaxSearchNodes;

        return true;
    }

}
