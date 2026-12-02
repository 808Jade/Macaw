-- 목표 액터까지 내비메시 경로를 따라 걷습니다. 루트가 캡슐인 액터에 붙이고, 캡슐의 Yaw는 0으로 둡니다.
local State = {
    mPoints = {},
    mIndex = 1,
    mRepathAge = 0,
    mVerticalSpeed = 0,
    mGrounded = true,
    mFacing = 0,
}

local Settings = {
    TargetName = "NavTarget",
    MoveSpeed = 3.0,
    Gravity = 15.0,
    TurnSpeed = 10.0,
    StepHeight = 0.35,
    StepForward = 0.12,
    WalkableFloorZ = 0.7,
    RepathInterval = 0.5,
    WaypointRadius = 0.15,
    StopDistance = 0.8,
    StopHeight = 0.5,
}

local UnitZ = Vector.new(0, 0, 1)

local function Clamp(Value, Minimum, Maximum)
    return math.max(Minimum, math.min(Value, Maximum))
end

local function WrapAngle(Angle)
    return (Angle + math.pi) % (2 * math.pi) - math.pi
end

local function Dot(A, B)
    return A.x * B.x + A.y * B.y + A.z * B.z
end

-- 아래 네 함수는 ThirdPersonController.lua의 이동 방식을 바탕으로 합니다.

-- Delta를 쓸어 옮기다 Hit에서 막혔을 때, 남은 이동을 막은 면을 따라 미끄러뜨립니다.
local function SlideMove(Delta, Hit)
    for _ = 1, 3 do
        if not Hit.BlockingHit then
            return
        end

        local Remaining = Delta * (1 - Hit.Time)
        local Normal = Hit.Normal

        -- 걸을 수 없는 면(벽)에서는 위로 타고 오르지 않도록 수평 성분만으로 미끄러집니다.
        if Normal.z < Settings.WalkableFloorZ then
            Normal = Vector.new(Normal.x, Normal.y, 0)
            if Normal:LengthSquared() < 0.000001 then
                return
            end
            Normal = Normal:Normalized()
        end

        Delta = Remaining - Normal * Dot(Remaining, Normal)
        if Delta:LengthSquared() < 0.00000001 then
            return
        end

        _, Hit = Actor:AddActorWorldOffset(Delta, true)
    end
end

-- 계단처럼 낮은 턱에 막히면 StepHeight만큼 올라가 이동한 뒤 내려와, 딛을 수 있는 바닥이면 받아들입니다.
local function TryStepUp(Delta)
    local Start = Actor:GetActorLocation()
    Actor:AddActorWorldOffset(UnitZ * Settings.StepHeight, true)
    local Raised = Actor:GetActorLocation().z - Start.z
    local _, Forward = Actor:AddActorWorldOffset(Delta, true)
    local _, Floor = Actor:AddActorWorldOffset(UnitZ * -(Raised + 0.05), true)

    local Advanced = Actor:GetActorLocation() - Start
    local Progress = Vector.new(Advanced.x, Advanced.y, 0):LengthSquared()
    if not Floor.BlockingHit or Floor.Normal.z < Settings.WalkableFloorZ or (Forward.BlockingHit and Progress < 0.000001) then
        Actor:SetActorLocation(Start)
        return false
    end

    return true
end

-- 캡슐을 쓸어 수평으로 옮깁니다. 낮은 턱은 올라서고, 나머지는 막은 면을 따라 미끄러집니다.
local function MoveHorizontal(Delta)
    if Delta:LengthSquared() < 0.0000000001 then
        return
    end

    local _, Hit = Actor:AddActorWorldOffset(Delta, true)
    if not Hit.BlockingHit then
        return
    end

    -- 턱 모서리에 닿은 채 아래를 쓸면 바닥에 있어도 공중으로 판정될 수 있으므로, 서 있는지는 따지지 않습니다.
    if Hit.Normal.z < Settings.WalkableFloorZ then
        -- 한 프레임 이동량만 나아가면 캡슐 아래 곡면이 턱 모서리에 걸쳐 걸을 수 없는 면으로 보이므로, 최소 거리를 둡니다.
        local Forward = Delta:Normalized() * math.max(Delta:Length() * (1 - Hit.Time), Settings.StepForward)
        if TryStepUp(Forward) then
            State.mGrounded = true
            State.mVerticalSpeed = 0
            return
        end
    end

    SlideMove(Delta, Hit)
end

-- 아래로 쓸어 바닥을 찾습니다. 서 있던 중이면 StepHeight까지 내려가 계단과 경사로를 따라 붙습니다.
local function MoveVertical(VerticalDistance)
    local Start = Actor:GetActorLocation()
    local Probe = State.mGrounded and math.min(VerticalDistance, -Settings.StepHeight) or VerticalDistance
    local _, Floor = Actor:AddActorWorldOffset(UnitZ * Probe, true)

    if Floor.BlockingHit and Floor.Normal.z >= Settings.WalkableFloorZ then
        State.mGrounded = true
        State.mVerticalSpeed = 0
        return
    end

    -- 바닥을 붙잡으려고 더 내려간 만큼은 되돌리고 낙하를 시작합니다.
    if State.mGrounded and not Floor.BlockingHit then
        Actor:SetActorLocation(Start + UnitZ * VerticalDistance)
    end
    State.mGrounded = false
end

local function Repath()
    local Points, Status = World.FindPath(Actor:GetFootLocation(), State.mTarget:GetFootLocation())

    -- 어느 한쪽이 공중에 있는 등으로 경로를 구하지 못하면 이전 경로를 계속 따릅니다.
    if Status == "Complete" or Status == "Partial" then
        State.mPoints = Points
        State.mIndex = 2 -- 첫 점은 출발점입니다.
    end
end

-- 목표에 충분히 가까우면 true입니다. 위층이나 아래층에 있는 목표는 도착으로 보지 않습니다.
local function HasArrived()
    local Offset = State.mTarget:GetFootLocation() - Actor:GetFootLocation()

    return math.abs(Offset.z) <= Settings.StopHeight and Vector.new(Offset.x, Offset.y, 0):Length() <= Settings.StopDistance
end

-- 다음 경로점을 향한 이번 갱신의 수평 이동량입니다. 높이는 MoveVertical이 바닥에 맞춥니다.
local function FollowPath(Step)
    local Position = Actor:GetActorLocation()

    while State.mIndex <= #State.mPoints do
        local Point = State.mPoints[State.mIndex]
        local Offset = Vector.new(Point.x - Position.x, Point.y - Position.y, 0)
        local Distance = Offset:Length()

        if Distance > Settings.WaypointRadius then
            return Offset:Normalized() * math.min(Settings.MoveSpeed * Step, Distance)
        end

        State.mIndex = State.mIndex + 1
    end

    return Vector.new(0, 0, 0)
end

local function Face(Delta, Step)
    if Delta:LengthSquared() < 0.00000001 then
        return
    end

    local Turn = WrapAngle(math.atan2(Delta.y, Delta.x) - State.mFacing)
    local MaxTurn = Settings.TurnSpeed * Step
    State.mFacing = WrapAngle(State.mFacing + Clamp(Turn, -MaxTurn, MaxTurn))

    local Pose = Actor:GetActorTransform()
    Pose.Rotation = Quat.new(UnitZ, State.mFacing) * State.mSpawn.Rotation
    Actor:SetActorTransform(Pose)
end

local function UpdateAnimation(Speed)
    if State.mMesh then
        State.mMesh:SetAnimGraphFloat("Speed", Speed)
        State.mMesh:SetAnimGraphFloat("VerticalSpeed", State.mVerticalSpeed)
        State.mMesh:SetAnimGraphBool("IsInAir", not State.mGrounded)
    end
end

function BeginPlay()
    assert(Actor:GetComponentByClass("UCapsuleComponent"), "The path follower needs a capsule root.")
    State.mTarget = World.FindActor(Settings.TargetName) or World.FindActor("Third Person Character")
    assert(State.mTarget, "The path follower cannot find the target actor: " .. Settings.TargetName)
    State.mMesh = Actor:GetComponentByClass("USkeletalMeshComponent")
    State.mSpawn = Actor:GetActorTransform()
    State.mRepathAge = Settings.RepathInterval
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

    local Delta = HasArrived() and Vector.new(0, 0, 0) or FollowPath(Step)
    local Previous = Actor:GetActorLocation()

    MoveHorizontal(Delta)
    State.mVerticalSpeed = State.mVerticalSpeed - Settings.Gravity * Step
    MoveVertical(State.mVerticalSpeed * Step)

    local Position = Actor:GetActorLocation()
    if Position.z < -10 then
        Actor:SetActorTransform(State.mSpawn)
        State.mVerticalSpeed = 0
        State.mPoints = {}
        return
    end

    Face(Delta, Step)
    UpdateAnimation(Vector.new(Position.x - Previous.x, Position.y - Previous.y, 0):Length() / Step)
end
