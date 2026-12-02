-- 목표 액터까지 내비메시 경로를 따라 걷는 추종 캐릭터입니다. 루트가 캡슐인 액터에 붙입니다.
-- 이동은 ThirdPersonController.lua와 같이 PhysX 캐릭터 컨트롤러(Actor:MoveCapsuleController)가 맡습니다.
-- 경사 제한, 단차, 미끄러짐, 중력 처리는 컨트롤러가 하고, 이 스크립트는 길찾기 경로에서 원하는 이동 방향만 정합니다.
local State = {
    mPoints = {},
    mIndex = 1,
    mRepathAge = 0,
    mVelocity = Vector.new(0, 0, 0),
    mVerticalSpeed = 0,
    mGrounded = false,
    mFacing = 0,
    mSpeed = 0,
}

local Settings = {
    TargetName = "Third Person Character",
    MoveSpeed = 3.0,
    Acceleration = 24.0,
    Gravity = 15.0,
    TurnSpeed = 10.0,
    RepathInterval = 0.5,
    WaypointRadius = 0.35,
    ArrivalDistance = 0.15,
    StopDistance = 1.2,
    StopHeight = 1.0,
}

local UnitZ = Vector.new(0, 0, 1)

local function Clamp(Value, Minimum, Maximum)
    return math.max(Minimum, math.min(Value, Maximum))
end

local function WrapAngle(Angle)
    return (Angle + math.pi) % (2 * math.pi) - math.pi
end

local function HorizontalOffset(From, To)
    return Vector.new(To.x - From.x, To.y - From.y, 0)
end

-- 목표에 충분히 가까우면 true입니다. 위층이나 아래층에 있는 목표는 도착으로 보지 않습니다.
local function HasArrived()
    local Offset = State.mTarget:GetFootLocation() - Actor:GetFootLocation()
    return math.abs(Offset.z) <= Settings.StopHeight and HorizontalOffset(Vector.new(0, 0, 0), Offset):Length() <= Settings.StopDistance
end

-- 발 위치에서 목표의 발 위치까지 경로를 새로 받습니다.
local function Repath()
    local Points, Status = World.FindPath(Actor:GetFootLocation(), State.mTarget:GetFootLocation())

    -- 어느 한쪽이 공중에 있는 등으로 경로를 구하지 못하면 이전 경로를 계속 따릅니다.
    if Status == "Complete" or Status == "Partial" then
        State.mPoints = Points
        State.mIndex = 2 -- 첫 점은 출발점입니다.
    end
end

-- 다음 경로점까지의 수평 벡터와 마지막 점인지를 돌려줍니다. 가까워진 점은 건너뛰고, 다 지났으면 nil입니다.
local function NextWaypointOffset(Position)
    while State.mIndex <= #State.mPoints do
        local Offset = HorizontalOffset(Position, State.mPoints[State.mIndex])
        local IsLast = State.mIndex == #State.mPoints
        local Radius = IsLast and Settings.ArrivalDistance or Settings.WaypointRadius
        if Offset:LengthSquared() > Radius * Radius then
            return Offset, IsLast
        end
        State.mIndex = State.mIndex + 1
    end
    return nil
end

local function UpdateAnimation()
    if State.mMesh then
        State.mMesh:SetAnimGraphFloat("Speed", State.mSpeed)
        State.mMesh:SetAnimGraphFloat("VerticalSpeed", State.mVerticalSpeed)
        State.mMesh:SetAnimGraphBool("IsInAir", not State.mGrounded)
    end
end

function BeginPlay()
    assert(Actor:GetComponentByClass("UCapsuleComponent"), "The path follower needs a capsule root.")
    State.mTarget = assert(World.FindActor(Settings.TargetName), "The path follower cannot find the target actor: " .. Settings.TargetName)
    State.mMesh = Actor:GetComponentByClass("USkeletalMeshComponent")
    State.mSpawn = Actor:GetActorTransform()
    State.mRepathAge = Settings.RepathInterval
    assert(Actor:EnableCapsuleController(), "The path follower needs a capsule controller.")

    -- 저장된 내비메시가 없으면 첫 길찾기에서 빌드하므로, 첫 이동이 멈추지 않도록 시작할 때 한 번 물어 둡니다.
    World.FindPath(Actor:GetFootLocation(), Actor:GetFootLocation())
end

function Tick(DeltaTime)
    local Step = Clamp(DeltaTime, 0, 0.05)
    if Step <= 0 or not State.mTarget:IsValid() then
        return
    end

    State.mRepathAge = State.mRepathAge + Step
    if State.mRepathAge >= Settings.RepathInterval then
        State.mRepathAge = 0
        Repath()
    end

    local Previous = Actor:GetActorLocation()
    local Desired = Vector.new(0, 0, 0)
    if not HasArrived() then
        local Offset, IsLast = NextWaypointOffset(Previous)
        if Offset then
            local Distance = Offset:Length()
            -- 마지막 점에서는 지나치지 않도록 남은 거리만큼만 가려는 속도로 줄입니다.
            local Speed = IsLast and math.min(Settings.MoveSpeed, Distance / Step) or Settings.MoveSpeed
            Desired = Offset * (Speed / Distance)
        end
    end

    local Difference = Desired - State.mVelocity
    local Change = Settings.Acceleration * (State.mGrounded and 1 or 0.35) * Step
    State.mVelocity = State.mVelocity + (Difference:LengthSquared() > Change * Change and Difference:Normalized() * Change or Difference)

    State.mVerticalSpeed = State.mVerticalSpeed - Settings.Gravity * Step
    local Delta = State.mVelocity * Step + UnitZ * (State.mVerticalSpeed * Step)
    local Applied, _, HitAbove, WalkableFloor = Actor:MoveCapsuleController(Delta, Step, State.mGrounded)
    assert(Applied, "The capsule controller could not move.")
    State.mGrounded = WalkableFloor and State.mVerticalSpeed <= 0
    if State.mGrounded or (HitAbove and State.mVerticalSpeed > 0) then
        State.mVerticalSpeed = 0
    end

    local Position = Actor:GetActorLocation()
    if Position.z < -10 then
        Actor:SetActorTransform(State.mSpawn)
        State.mVelocity = Vector.new(0, 0, 0)
        State.mVerticalSpeed = 0
        State.mPoints = {}
        return
    end

    State.mSpeed = HorizontalOffset(Previous, Position):Length() / Step

    -- 가는 방향으로 돌립니다. 회전은 막힐 일이 없으므로 루트 캡슐만 돌리고 메시는 캡슐을 따라 함께 돕니다.
    if State.mVelocity:LengthSquared() > 0.04 then
        local Turn = WrapAngle(math.atan2(State.mVelocity.y, State.mVelocity.x) - State.mFacing)
        local MaxTurn = Settings.TurnSpeed * Step
        State.mFacing = WrapAngle(State.mFacing + Clamp(Turn, -MaxTurn, MaxTurn))
    end
    local Pose = Actor:GetActorTransform()
    Pose.Rotation = Quat.new(UnitZ, State.mFacing) * State.mSpawn.Rotation
    Actor:SetActorTransform(Pose)

    UpdateAnimation()
end
