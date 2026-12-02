-- 떨어지는 큐브의 위치, 속도, 기울기와 내비메시 반영 상태를 큐브 위에 띄우는 진단용 스크립트입니다.
-- 루트가 빌보드 텍스트인 액터에 붙입니다. 큐브에는 내비 수정자(UNavModifierComponent)가 있어야 합니다.
local State = {
    mAge = 0,
    mLast = nil,
    mSpeed = 0,
}

local Settings = {
    TargetName = "Falling Block",
    Height = 5.5,
    Interval = 0.1,
    SettleSeconds = 0.5, -- UWorld.cpp의 NavModifierSettleSeconds와 같아야 합니다.
}

local UnitZ = Vector.new(0, 0, 1)

-- 두 경계가 가장 많이 어긋난 거리(m)입니다.
local function BoundsDrift(Status)
    local Drift = 0
    for _, Pair in ipairs({
        { Status.CurrentMin, Status.AppliedMin },
        { Status.CurrentMax, Status.AppliedMax },
    }) do
        Drift = math.max(Drift, math.abs(Pair[1].x - Pair[2].x), math.abs(Pair[1].y - Pair[2].y), math.abs(Pair[1].z - Pair[2].z))
    end
    return Drift
end

local function DescribeNavigation(Status)
    if not Status then
        return "nav: no modifier"
    end
    if not Status.HasApplied then
        return string.format("nav: NOT APPLIED yet (still %.2f / %.1f s)", Status.StillSeconds, Settings.SettleSeconds)
    end

    local Drift = BoundsDrift(Status)
    if Drift == 0 then
        return "nav: SYNCED (applied box == current box)"
    end
    if Status.PendingTiles > 0 then
        return string.format("nav: REBUILDING %d tiles (box off by %.2f m)", Status.PendingTiles, Drift)
    end
    if Status.StillSeconds < Settings.SettleSeconds then
        return string.format("nav: STALE, waiting %.2f / %.1f s (box off by %.2f m)", Status.StillSeconds, Settings.SettleSeconds, Drift)
    end
    return string.format("nav: STALE but still >= %.1f s? (box off by %.2f m)", Settings.SettleSeconds, Drift)
end

function BeginPlay()
    State.mTarget = assert(World.FindActor(Settings.TargetName), "The block status cannot find the actor: " .. Settings.TargetName)
    State.mText = assert(Actor:GetComponentByClass("UBillboardTextComponent"), "The block status needs a billboard text component.")
    State.mLast = State.mTarget:GetActorLocation()
end

function Tick(DeltaTime)
    if DeltaTime <= 0 or not State.mTarget:IsValid() then
        return
    end

    local Position = State.mTarget:GetActorLocation()
    Actor:SetActorLocation(Position + UnitZ * Settings.Height)

    State.mAge = State.mAge + DeltaTime
    if State.mAge < Settings.Interval then
        return
    end

    State.mSpeed = (Position - State.mLast):Length() / State.mAge
    State.mLast = Position
    State.mAge = 0

    local Up = State.mTarget:GetActorTransform().Rotation:RotateVector(UnitZ)
    local Tilt = math.deg(math.acos(math.max(-1, math.min(1, Up.z))))

    State.mText:SetText(table.concat({
        string.format("%s", Settings.TargetName),
        string.format("pos %.2f  %.2f  %.2f", Position.x, Position.y, Position.z),
        string.format("speed %.3f m/s   tilt %.2f deg", State.mSpeed, Tilt),
        DescribeNavigation(World.GetNavModifierStatus(State.mTarget)),
    }, "\n"))
end
