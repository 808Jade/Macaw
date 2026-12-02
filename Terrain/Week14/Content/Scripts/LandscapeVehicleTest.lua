local Up = Vector.new(0, 0, 1)
local ChaseOffset = Vector.new(-8.2, 0, 3.7)
local LookAhead = Vector.new(2.4, 0, 0.35)
local State = {}

local function ResetVehicle()
    assert(Actor:SetActorTransform(State.Spawn))
    assert(State.Movement:ResetDrive())
    State.Movement:SetDriveInput(0, 0, 0)
end

local function UpdateCamera()
    local Pose = Actor:GetActorTransform()
    local Heading = Quat.new(Up, math.rad(Pose:GetRotator().Yaw))
    local Eye = Pose.Location + Heading:RotateVector(ChaseOffset)
    local Direction = Pose.Location + Heading:RotateVector(LookAhead) - Eye
    local Horizontal = math.sqrt(Direction.x * Direction.x + Direction.y * Direction.y)
    local View = State.Camera:GetActorTransform()
    View.Location = Eye
    View:SetRotator(Rotator.new(math.deg(math.atan2(Direction.z, Horizontal)),
        math.deg(math.atan2(Direction.y, Direction.x)), 0))
    State.Camera:SetActorTransform(View)
end

function BeginPlay()
    State.Movement = assert(Actor:GetComponentByClass("UVehicleMovementComponent4W"))
    -- 에디터 Details에는 바퀴 메시/본 연결 항목이 없으므로 스크립트에서 연결합니다. 바퀴 순서는 WheelSettings와 같은 FL, FR, RL, RR입니다.
    local VehicleMesh = assert(Actor:GetComponentByName("Vehicle Mesh"), "Missing component: Vehicle Mesh")
    for WheelIndex = 0, 3 do
        State.Movement:SetWheelMesh(WheelIndex, nil)
    end
    assert(State.Movement:SetWheelSkeletalMesh(VehicleMesh), "Vehicle Mesh must be on the same actor with collision disabled.")
    for WheelIndex, BoneName in ipairs({ "Wheel_FL", "Wheel_FR", "Wheel_RL", "Wheel_RR" }) do
        assert(State.Movement:SetWheelBone(WheelIndex - 1, BoneName), "Missing wheel bone: " .. BoneName)
    end
    State.Camera = assert(World.FindActor("Vehicle Chase Camera"))
    State.Spawn = Actor:GetActorTransform()
    local Landscape = assert(World.FindActor("Vehicle Test Landscape"))
    -- Landscape는 컴포넌트마다 충돌 바디가 따로 있으므로 모든 LandscapeComponent를 바퀴가 밟을 수 있는 면으로 표시합니다.
    local Surfaces = Landscape:GetComponentsByClass("ULandscapeComponent")
    assert(#Surfaces > 0, "The test Landscape has no LandscapeComponent.")
    for _, Surface in ipairs(Surfaces) do
        assert(Surface:SetVehicleDrivable(true), "The test Landscape requires a physics body.")
    end
    assert(World.SetActiveCamera(State.Camera))
    assert(Script:SetTickGroup(TickGroup.PostPhysics))
    UpdateCamera()
end

function Tick()
    if Input.WasPressed(Key.R) or Actor.Location.z < -3 then
        ResetVehicle()
    else
        local Throttle = (Input.IsDown(Key.W) and 1 or 0) - (Input.IsDown(Key.S) and 1 or 0)
        local Steering = (Input.IsDown(Key.D) and 1 or 0) - (Input.IsDown(Key.A) and 1 or 0)
        local Brake = Input.IsDown(Key.Space) and 1 or 0
        State.Movement:SetDriveInput(Brake > 0 and 0 or Throttle, Brake, Steering)
    end
    UpdateCamera()
end
