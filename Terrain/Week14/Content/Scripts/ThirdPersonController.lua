local State = {
    mAlternatePunch = false,
    mAlternateHit = false,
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
    ClickCameraDistance = 8.0,
    ClickRange = 100,
    ClickArrivalDistance = 0.15,
    ClickBlockedTime = 0.5,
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

local function ClearClickDestination(Text)
    if Text == "Arrived" then
        State.mClickMarker:SetActorLocation(State.mClickDestination + UnitZ * 2.05)
    end
    State.mClickDestination = nil
    State.mClickStallTime = 0
    if State.mClickLabel then
        State.mClickLabel:SetText(Text)
    end
end

local function UpdateClickDestination()
    if not State.mClickMarker or State.mDead then
        return
    end

    local Origin, Direction = Input.GetMouseClickRay()
    if Origin then
        local Hit = World.RaycastLandscape(Origin, Direction, Settings.ClickRange, Actor)
        if Hit.IsHit then
            State.mClickDestination = Hit.Position
            State.mClickStallTime = 0
            State.mClickMarker:SetActorLocation(State.mClickDestination + UnitZ * 0.28)
            State.mClickLabel:SetText("Target")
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
    State.mPitch = State.mClickMarker and -0.55 or -0.22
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
    local ClickDistance
    if State.mClickDestination and not Blocked and not Rolling then
        local ToTarget = HorizontalOffset(Previous, State.mClickDestination)
        ClickDistance = ToTarget:Length()
        if ClickDistance <= Settings.ClickArrivalDistance then
            ClearClickDestination("Arrived")
            State.mVelocity = Vector.new(0, 0, 0)
            ClickDistance = nil
        else
            Direction = ToTarget * (1 / ClickDistance)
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
    if ClickDistance and HorizontalDelta:LengthSquared() > ClickDistance * ClickDistance then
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
        local Remaining = HorizontalOffset(Position, State.mClickDestination):Length()
        if Remaining <= Settings.ClickArrivalDistance then
            ClearClickDestination("Arrived")
            State.mVelocity = Vector.new(0, 0, 0)
        else
            State.mClickStallTime = ClickDistance - Remaining > 0.05 * Step and 0 or State.mClickStallTime + Step
            if State.mClickStallTime >= Settings.ClickBlockedTime then
                ClearClickDestination("Blocked")
                State.mVelocity = Vector.new(0, 0, 0)
            end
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
    local Obstacle = World.Raycast(Target, Direction, Actor)
    local Distance = State.mClickMarker and Settings.ClickCameraDistance or Settings.CameraDistance * (State.mAim and 0.75 or 1)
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
    World.RestartPlayer(Actor)
    State.mSpawn = Actor:GetActorTransform()
    assert(Actor:EnableCapsuleController(), "The third person character needs a capsule controller.")

    ResetPlayer()
    UpdateCamera(0)
end

function Tick(DeltaTime)
    local Step = Clamp(DeltaTime, 0, 0.05)
    if not State.mClickMarker or Input.IsDown(Key.MouseRight) then
        local MouseX, MouseY = Input.GetMouseDelta()
        State.mYaw = WrapAngle(State.mYaw + MouseX * Settings.LookSensitivity)
        State.mPitch = Clamp(State.mPitch - MouseY * Settings.LookSensitivity, -1.15, 0.9)
    end
    State.mBusyAge = State.mBusyAge + Step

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
    UpdateAnimation()
    UpdateCamera(Step)
end
