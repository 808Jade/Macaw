-- 내비메시 길찾기 클릭 이동 시연용 컨트롤러입니다. ThirdPersonController.lua를 바탕으로 합니다.
-- 클릭하면 World.FindPath로 경로를 받아 경로점을 따라 걷고, 도착점 화살표와 남은 경로를 노란 점으로 보여 줍니다.
-- 씬에는 아래 액터가 있어야 합니다: Follow Camera, Click Move Target(글자), Click Arrow Head, Click Arrow Shaft,
-- Click Ripple, Click Invalid, Path Dot 01.. (모두 충돌 없음) 그리고 NavMeshBoundsVolume.
local State = {
    mAlternatePunch = false,
    mAlternateHit = false,
    mTime = 0,
    mDots = {},
    mBadTime = 0,
    mPartial = false,
}

local Settings = {
    MoveSpeed = 3.5,
    WalkSpeed = 1.5,
    SprintSpeed = 6.0,
    Acceleration = 24.0,
    JumpSpeed = 6.0,
    Gravity = 15.0,
    TurnSpeed = 10.0,
    CameraDistance = 4.0,
    LookSensitivity = 0.003,
    ClickCameraDistance = 18.0,
    ClickCameraPitch = -1.25,
    ClickRange = 400,
    ClickArrivalDistance = 0.15,
    WaypointRadius = 0.35,
    ClickBlockedTime = 0.6,
    DotCount = 64,
    DotLift = 0.14,
    InvalidShowTime = 1.4,
    ArrowHeadSize = 0.5,
    ArrowShaftLength = 1.1,
    ArrowClearance = 0.3,
    ArrowBobHeight = 0.12,
    ArrowSpinSpeed = 2.5,
}

local Clip = {
    Hit_Chest = 7,
    Hit_Head = 8,
    Interact = 12,
    Pistol_Reload = 22,
    Pistol_Shoot = 23,
    Punch_Cross = 24,
    Punch_Jab = 25,
    Roll = 27,
    Spell_Simple_Shoot = 35,
    Sword_Attack = 39,
}

local UnitY = Vector.new(0, 1, 0)
local UnitZ = Vector.new(0, 0, 1)
local Back = Vector.new(-1, 0, 0)

local function Clamp(Value, Minimum, Maximum)
    return math.max(Minimum, math.min(Value, Maximum))
end

local function WrapAngle(Angle)
    return (Angle + math.pi) % (2 * math.pi) - math.pi
end

local function Axis(Positive, Negative)
    return (Input.IsDown(Positive) and 1 or 0) - (Input.IsDown(Negative) and 1 or 0)
end

local function HorizontalOffset(From, To)
    return Vector.new(To.x - From.x, To.y - From.y, 0)
end

-- 모서리가 아래를 향하게 세운 정육면체의 기준 회전입니다. 대각선 (1,1,1)을 위(+Z)로 돌립니다.
local ArrowBase = Quat.new(Vector.new(1, -1, 0):Normalized(), math.acos(1 / math.sqrt(3)))

local function MakeVisual(Name)
    local Found = World.FindActor(Name)
    if not Found then
        return nil
    end
    -- 크기는 값으로 복사해 둡니다. Transform의 Scale을 그대로 보관하면 임시 Transform이 사라진 뒤 엉뚱한 값을 가리킵니다.
    local Pose = Found:GetActorTransform()
    return {mActor = Found, mComponent = Found:GetComponentByClass("UStaticMeshComponent"), mScale = Vector.new(Pose.Scale.x, Pose.Scale.y, Pose.Scale.z)}
end

-- 보이는 상태가 바뀔 때만 컴포넌트를 갱신합니다.
local function SetShown(Visual, Shown)
    if Visual and Visual.mShown ~= Shown then
        Visual.mShown = Shown
        if Visual.mComponent then
            Visual.mComponent:SetHiddenInGame(not Shown)
        end
    end
end

local function Place(Visual, Location, Rotation, Scale)
    local Pose = Visual.mActor:GetActorTransform()
    Pose.Location = Location
    if Rotation then
        Pose.Rotation = Rotation
    end
    Pose.Scale = Scale
    Visual.mActor:SetActorTransform(Pose)
end

local function FindVisuals()
    State.mArrowHead = MakeVisual("Click Arrow Head")
    State.mArrowShaft = MakeVisual("Click Arrow Shaft")
    State.mRipple = MakeVisual("Click Ripple")
    State.mInvalid = MakeVisual("Click Invalid")
    State.mDots = {}
    for Index = 1, Settings.DotCount do
        local Dot = MakeVisual(string.format("Path Dot %02d", Index))
        if not Dot then
            break
        end
        State.mDots[Index] = Dot
    end
end

local function HideDots(From)
    for Index = From, #State.mDots do
        SetShown(State.mDots[Index], false)
    end
end

local function HideTargetVisuals()
    SetShown(State.mArrowHead, false)
    SetShown(State.mArrowShaft, false)
    SetShown(State.mRipple, false)
    HideDots(1)
end

local function ClearClickDestination(Text)
    local Last = State.mClickDestination
    State.mClickDestination = nil
    State.mPath = nil
    State.mPartial = false
    State.mClickStallTime = 0
    State.mBadTime = 0
    State.mDotsPath = nil
    HideTargetVisuals()
    SetShown(State.mInvalid, false)
    if State.mClickLabel then
        State.mClickLabel:SetText(Text)
        if Last and Text ~= "" then
            State.mClickMarker:SetActorLocation(Last + UnitZ * 1.0)
        end
    end
end

-- 갈 수 없는 클릭이면 빨간 표시를 잠시 보여 주고 이유를 글자로 알립니다.
local function RejectClick(Position, Text)
    State.mInvalidPosition = Position
    State.mBadTime = Settings.InvalidShowTime
    SetShown(State.mInvalid, true)
    if State.mClickLabel then
        State.mClickLabel:SetText(Text)
        State.mClickMarker:SetActorLocation(Position + UnitZ * 1.2)
    end
end

local RejectText = {
    NoNavMesh = "No navmesh (add a NavMeshBoundsVolume)",
    StartOffMesh = "Start is off the navmesh",
    EndOffMesh = "Cannot walk there",
    Failed = "Path query failed",
}

-- 발 위치에서 클릭한 곳까지의 경로를 한 번 받아 두고 그 경로점을 따라갑니다.
local function SetDestination(Position)
    local Points, Status = World.FindPath(Actor:GetFootLocation(), Position)
    if Status ~= "Complete" and Status ~= "Partial" then
        ClearClickDestination("")
        RejectClick(Position, RejectText[Status] or Status)
        return
    end

    State.mClickDestination = Position
    State.mPath = Points
    State.mPathIndex = 2 -- 첫 점은 출발점입니다.
    State.mClickStallTime = 0
    State.mPartial = Status == "Partial"
    State.mBadTime = 0
    SetShown(State.mInvalid, false)
    State.mClickMarker:SetActorLocation(Position + UnitZ * (Settings.ArrowClearance + Settings.ArrowShaftLength + Settings.ArrowHeadSize * 2))
    State.mClickLabel:SetText(State.mPartial and "Unreachable: going to the closest point" or "Target")
end

-- 다음 경로점까지의 수평 벡터를 돌려줍니다. 가까워진 점은 건너뛰고, 경로를 다 지났으면 nil입니다.
local function NextWaypointOffset(Position)
    while State.mPathIndex <= #State.mPath do
        local Point = State.mPath[State.mPathIndex]
        local Offset = HorizontalOffset(Position, Point)
        local IsLast = State.mPathIndex == #State.mPath
        local Radius = IsLast and Settings.ClickArrivalDistance or Settings.WaypointRadius
        if Offset:LengthSquared() > Radius * Radius then
            return Offset, IsLast, Point
        end
        State.mPathIndex = State.mPathIndex + 1
    end
    return nil
end

local function FinishClick()
    ClearClickDestination(State.mPartial and "Unreachable: stopped at the closest point" or "Arrived")
end

-- 경로점마다 점 하나를 놓습니다. 경로가 새로 생기거나 경로점을 지났을 때만 다시 놓고,
-- 지난 경로점의 점은 숨깁니다. 경로점이 점 개수보다 많으면 앞쪽(가까운) 경로점부터 보여 줍니다.
local function UpdatePathDots()
    if State.mDotsPath == State.mPath and State.mDotsIndex == State.mPathIndex then
        return
    end
    State.mDotsPath = State.mPath
    State.mDotsIndex = State.mPathIndex

    local Count = 0
    for Index = State.mPathIndex, #State.mPath do
        if Count >= #State.mDots then
            break
        end
        Count = Count + 1
        local Dot = State.mDots[Count]
        Place(Dot, State.mPath[Index] + UnitZ * Settings.DotLift, nil, Dot.mScale)
        SetShown(Dot, true)
    end
    HideDots(Count + 1)
end

-- 매 틱 화살표를 위아래로 움직이며 돌리고 파문을 퍼뜨립니다.
local function UpdateClickVisuals(Step)
    local Time = State.mTime

    if State.mBadTime > 0 then
        State.mBadTime = State.mBadTime - Step
        if State.mBadTime <= 0 then
            SetShown(State.mInvalid, false)
        elseif State.mInvalid then
            Place(State.mInvalid, State.mInvalidPosition + UnitZ * (0.4 + Settings.ArrowBobHeight * math.sin(Time * 8)), Quat.new(UnitZ, Time * 3) * ArrowBase, Vector.new(0.35, 0.35, 0.35))
        end
    end

    if not State.mClickDestination or not State.mPath then
        return
    end

    local Destination = State.mClickDestination
    local Spin = Quat.new(UnitZ, Time * Settings.ArrowSpinSpeed)
    local Bob = Settings.ArrowBobHeight * math.sin(Time * 5)
    local HalfDiagonal = Settings.ArrowHeadSize * 0.866
    local HeadCenter = Destination + UnitZ * (Settings.ArrowClearance + Bob + HalfDiagonal)
    local Size = Settings.ArrowHeadSize

    if State.mArrowHead then
        Place(State.mArrowHead, HeadCenter, Spin * ArrowBase, Vector.new(Size, Size, Size))
        SetShown(State.mArrowHead, true)
    end
    if State.mArrowShaft then
        local Shaft = Settings.ArrowShaftLength
        Place(State.mArrowShaft, HeadCenter + UnitZ * (HalfDiagonal + Shaft * 0.5 - 0.05), Spin, Vector.new(Size * 0.24, Size * 0.24, Shaft))
        SetShown(State.mArrowShaft, true)
    end
    if State.mRipple then
        local Radius = 0.5 + 1.6 * ((Time * 1.1) % 1)
        Place(State.mRipple, Destination + UnitZ * 0.08, nil, Vector.new(Radius, Radius, 0.03))
        SetShown(State.mRipple, true)
    end

    if #State.mDots > 0 then
        UpdatePathDots()
    end
end

local function UpdateClickDestination()
    if not State.mClickMarker or State.mDead then
        return
    end

    local Origin, Direction = Input.GetMouseClickRay()
    if Origin then
        -- 지형뿐 아니라 바닥, 경사로, 2층처럼 충돌이 있는 모든 물체를 클릭할 수 있습니다.
        local Hit = World.RaycastCollision(Origin, Direction, Settings.ClickRange, Actor)
        if Hit.IsHit then
            SetDestination(Hit.Position)
        end
    end
end

local function UpdateAnimation()
    State.mMesh:SetAnimGraphFloat("Speed", State.mSpeed)
    State.mMesh:SetAnimGraphFloat("VerticalSpeed", State.mVerticalSpeed)
    State.mMesh:SetAnimGraphFloat("AimPitch", Clamp(State.mPitch / 0.58, -1, 1))
    State.mMesh:SetAnimGraphFloat("AimWeight", Clamp(1 - State.mSpeed / 5, 0.45, 1))
    State.mMesh:SetAnimGraphBool("IsInAir", not State.mGrounded)
    State.mMesh:SetAnimGraphBool("IsCrouching", State.mCrouch)
    State.mMesh:SetAnimGraphBool("IsSwimming", State.mSwim)
    State.mMesh:SetAnimGraphBool("IsAiming", State.mAim)
    State.mMesh:SetAnimGraphBool("WantsAction", State.mAction)
    State.mMesh:SetAnimGraphBool("WantsHit", State.mHit)
    State.mMesh:SetAnimGraphBool("IsDancing", State.mDance)
    State.mMesh:SetAnimGraphBool("IsDead", State.mDead)
end

local function ResetPlayer()
    Actor:SetActorTransform(State.mSpawn)
    State.mVelocity = Vector.new(0, 0, 0)
    State.mVerticalSpeed = 0
    State.mFacing = 0
    State.mYaw = 0
    State.mPitch = State.mClickMarker and Settings.ClickCameraPitch or -0.22
    State.mCameraArm = 0
    State.mSpeed = 0
    State.mBusyAge = 0
    State.mGrounded = false
    State.mCrouch = false
    State.mSwim = false
    State.mAim = false
    State.mDance = false
    State.mDead = false
    State.mAction = false
    State.mHit = false
    State.mBusy = ""
    State.mActionName = ""
    ClearClickDestination("")

    UpdateAnimation()
end

local function StartAction(Name)
    State.mActionName = Name
    State.mMesh:SetAnimGraphFloat("ActionClip", Clip[Name])
    State.mMesh:RestartAnimGraphPlayer("Action Player")
    State.mAction = true
    State.mHit = false
    State.mDance = false
    State.mBusy = "Action"
    State.mBusyAge = 0
end

local function StartHit()
    State.mMesh:SetAnimGraphFloat("HitClip", Clip[State.mAlternateHit and "Hit_Head" or "Hit_Chest"])
    State.mMesh:RestartAnimGraphPlayer("Hit Player")
    State.mAlternateHit = not State.mAlternateHit
    State.mHit = true
    State.mAction = false
    State.mDance = false
    State.mBusy = "Hit"
    State.mBusyAge = 0
end

local function UpdateControls()
    if Input.WasPressed(Key.Delete) then
        State.mDead = true
        State.mDance = false
        State.mBusy = ""
        State.mAction = false
        State.mHit = false
        ClearClickDestination("")
    end

    if State.mDead then
        return
    end

    if Input.WasPressed(Key.C) and State.mGrounded then
        State.mCrouch = not State.mCrouch
        State.mSwim = false
    end

    if Input.WasPressed(Key.V) and State.mGrounded then
        State.mSwim = not State.mSwim
        State.mCrouch = false
    end

    State.mAim = not State.mClickMarker and not State.mSwim and not State.mCrouch and Input.IsDown(Key.MouseRight)

    if Input.WasPressed(Key.H) and State.mGrounded then
        StartHit()
    elseif State.mBusy == "" and State.mGrounded and not State.mSwim then
        if Input.WasPressed(Key.F) then
            State.mDance = not State.mDance
        elseif Input.WasPressed(Key.Q) then
            StartAction("Roll")
        elseif Input.WasPressed(Key.R) then
            StartAction("Pistol_Reload")
        elseif Input.WasPressed(Key.E) then
            StartAction("Interact")
        elseif Input.WasPressed(Key.X) then
            StartAction("Sword_Attack")
        elseif Input.WasPressed(Key.K) then
            StartAction("Spell_Simple_Shoot")
        elseif not State.mClickMarker and Input.WasPressed(Key.MouseLeft) then
            StartAction(State.mAim and "Pistol_Shoot" or (State.mAlternatePunch and "Punch_Cross" or "Punch_Jab"))
            State.mAlternatePunch = not State.mAlternatePunch
        end
    end

    if Input.WasPressed(Key.Space) and State.mGrounded and State.mBusy == "" and not State.mSwim and not State.mDance then
        ClearClickDestination("")
        State.mGrounded = false
        State.mVerticalSpeed = Settings.JumpSpeed
    end
end

local function MovePlayer(Step)
    if Step <= 0 then
        return
    end
    local Forward = Vector.new(math.cos(State.mYaw), math.sin(State.mYaw), 0)
    local Right = Vector.new(-Forward.y, Forward.x, 0)
    local MoveForward, MoveRight = Axis(Key.W, Key.S), Axis(Key.D, Key.A)
    if State.mClickDestination and (MoveForward ~= 0 or MoveRight ~= 0) then
        ClearClickDestination("")
    end
    local Direction = Forward * MoveForward + Right * MoveRight
    if Direction:LengthSquared() > 1 then
        Direction = Direction:Normalized()
    end

    local Sprint = Input.IsDown(Key.Shift) or Input.IsDown(Key.LeftShift) or Input.IsDown(Key.RightShift)
    local TargetSpeed = State.mSwim and 2.2 or ((State.mCrouch or State.mAim or Input.IsDown(Key.Z)) and Settings.WalkSpeed or (Sprint and Settings.SprintSpeed or Settings.MoveSpeed))
    local Rolling = State.mBusy == "Action" and State.mActionName == "Roll"
    local Blocked = State.mDead or State.mDance or (State.mBusy ~= "" and not Rolling)
    local Previous = Actor:GetActorLocation()
    local ClickDistance, ClickIsLast, ClickWaypoint
    if State.mClickDestination and State.mPath and not Blocked and not Rolling then
        local ToWaypoint
        ToWaypoint, ClickIsLast, ClickWaypoint = NextWaypointOffset(Previous)
        if not ToWaypoint then
            FinishClick()
            State.mVelocity = Vector.new(0, 0, 0)
        else
            ClickDistance = ToWaypoint:Length()
            Direction = ToWaypoint * (1 / ClickDistance)
        end
    end
    local Desired = Direction * TargetSpeed
    if Blocked then
        Desired = Vector.new(0, 0, 0)
    elseif Rolling then
        Desired = Vector.new(math.cos(State.mFacing), math.sin(State.mFacing), 0) * 4.4
    end

    local Difference = Desired - State.mVelocity
    local Change = Settings.Acceleration * (State.mGrounded and 1 or 0.35) * Step
    State.mVelocity = State.mVelocity + (Difference:LengthSquared() > Change * Change and Difference:Normalized() * Change or Difference)

    if State.mAim or (not Blocked and not Rolling and Direction:LengthSquared() > 0.0001) then
        local Target = State.mAim and State.mYaw or math.atan2(Direction.y, Direction.x)
        local Turn = WrapAngle(Target - State.mFacing)
        local MaxTurn = Settings.TurnSpeed * Step
        State.mFacing = WrapAngle(State.mFacing + Clamp(Turn, -MaxTurn, MaxTurn))
    end

    State.mVerticalSpeed = State.mVerticalSpeed - Settings.Gravity * Step
    local HorizontalDelta = State.mVelocity * Step
    -- 중간 경로점에서는 속도를 줄이지 않고, 마지막 점에서만 지나치지 않게 멈춥니다.
    if ClickDistance and ClickIsLast and HorizontalDelta:LengthSquared() > ClickDistance * ClickDistance then
        HorizontalDelta = Direction * ClickDistance
    end
    local Delta = HorizontalDelta + UnitZ * (State.mVerticalSpeed * Step)
    local Applied, _, HitAbove, WalkableFloor = Actor:MoveCapsuleController(Delta, Step, State.mGrounded)
    assert(Applied, "The capsule controller could not move.")
    State.mGrounded = WalkableFloor and State.mVerticalSpeed <= 0
    if State.mGrounded or (HitAbove and State.mVerticalSpeed > 0) then
        State.mVerticalSpeed = 0
    end

    local Position = Actor:GetActorLocation()
    local Horizontal = HorizontalOffset(Previous, Position)
    State.mSpeed = Horizontal:Length() / Step
    if ClickDistance then
        -- 돌아가는 길에서는 최종 목적지에서 잠시 멀어지므로, 현재 경로점에 다가가는지로 막힘을 판단합니다.
        local Remaining = HorizontalOffset(Position, ClickWaypoint):Length()
        State.mClickStallTime = ClickDistance - Remaining > 0.05 * Step and 0 or State.mClickStallTime + Step
        if State.mClickStallTime >= Settings.ClickBlockedTime then
            ClearClickDestination("Blocked")
            State.mVelocity = Vector.new(0, 0, 0)
        end
    end

    if Position.z < -10 then
        ResetPlayer()
        return
    end

    -- 회전은 막힐 일이 없으므로 쓸지 않고 루트 캡슐만 돌립니다. 메시는 캡슐을 따라 함께 돕니다.
    local Player = Actor:GetActorTransform()
    Player.Rotation = Quat.new(UnitZ, State.mFacing) * State.mSpawn.Rotation
    Actor:SetActorTransform(Player)
end

local function UpdateCamera(Step)
    local Rotation = (Quat.new(UnitZ, State.mYaw) * Quat.new(UnitY, -State.mPitch)):Normalized()
    -- 루트가 캡슐이므로 액터 위치는 캡슐 중심(발에서 0.9 m 위)입니다.
    local Target = Actor:GetActorLocation() + UnitZ * (State.mCrouch and 0.22 or 0.5)
    local Direction = Rotation:RotateVector(Back)
    local Distance = State.mClickMarker and Settings.ClickCameraDistance or Settings.CameraDistance * (State.mAim and 0.75 or 1)
    -- World.Raycast는 숨겼거나 충돌이 없는 메시도 맞히므로, 클릭 표시가 있는 씬에서는 물리 충돌이 있는 지형만 검사합니다.
    local Obstacle = World.RaycastLandscape(Target, Direction, Distance + 0.2, Actor)
    local Limit = Obstacle.IsHit and Clamp(Obstacle.Distance - 0.20, 0.20, Distance) or Distance
    State.mCameraArm = State.mCameraArm <= 0 and Limit or math.min(Limit, State.mCameraArm + Step * 8)

    local Camera = State.mCamera:GetActorTransform()
    Camera.Location = Target + Direction * State.mCameraArm
    Camera.Rotation = Rotation
    State.mCamera:SetActorTransform(Camera)
end

function BeginPlay()
    State.mMesh = assert(Actor:GetComponentByClass("USkeletalMeshComponent"), "The third person character needs a skeletal mesh.")
    State.mCamera = assert(World.FindActor("Follow Camera"), "The follow camera is missing.")
    assert(World.SetActiveCamera(State.mCamera), "The follow camera needs a camera component.")
    State.mClickMarker = World.FindActor("Click Move Target")
    if State.mClickMarker then
        State.mClickLabel = assert(State.mClickMarker:GetComponentByClass("UBillboardTextComponent"), "The click target needs a text label.")
        Input.SetMouseCursorVisible(true)
    end
    FindVisuals()
    World.RestartPlayer(Actor)
    State.mSpawn = Actor:GetActorTransform()
    assert(Actor:EnableCapsuleController(), "The third person character needs a capsule controller.")

    -- 내비메시는 처음 길찾기를 할 때 빌드되므로, 첫 클릭이 멈추지 않도록 시작할 때 한 번 물어 둡니다.
    if State.mClickMarker then
        World.FindPath(Actor:GetFootLocation(), Actor:GetFootLocation())
    end

    ResetPlayer()
    UpdateCamera(0)
end

function Tick(DeltaTime)
    local Step = Clamp(DeltaTime, 0, 0.05)
    if not State.mClickMarker or Input.IsDown(Key.MouseRight) then
        local MouseX, MouseY = Input.GetMouseDelta()
        State.mYaw = WrapAngle(State.mYaw + MouseX * Settings.LookSensitivity)
        State.mPitch = Clamp(State.mPitch - MouseY * Settings.LookSensitivity, -1.5, 0.9)
    end
    State.mBusyAge = State.mBusyAge + Step
    State.mTime = State.mTime + Step

    if Input.WasPressed(Key.Backspace) then
        ResetPlayer()
    end

    UpdateClickDestination()
    UpdateControls()

    if State.mBusyAge > 0.12 and State.mBusy == "Action" and State.mMesh:IsAnimGraphPlayerFinished("Action Player") then
        State.mBusy = ""
        State.mAction = false
    end

    if State.mBusyAge > 0.12 and State.mBusy == "Hit" and State.mMesh:IsAnimGraphPlayerFinished("Hit Player") then
        State.mBusy = ""
        State.mHit = false
    end

    MovePlayer(Step)
    UpdateClickVisuals(Step)
    UpdateAnimation()
    UpdateCamera(Step)
end
