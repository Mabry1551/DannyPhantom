DRIVING - how the drivable car works and how to change it
=========================================================

WHAT IT IS
  A car the player gets into and drives. Class: VehDrivableCar (Source/DannyPhantom/Vehicles). It is a stand-in:
  a box body, a glass cabin, four wheels, glowing blocks for lights. Nothing in it is named after this game, so
  the same class works in another project.

CONTROLS
  Controller: right trigger = accelerate, left trigger = brake (and reverse once stopped), left stick = steer,
              A = handbrake, right stick = look around, X (Interact) = get out.
  Keyboard:   W / S = accelerate / brake-reverse (or Up / Down), A / D = steer (or Left / Right),
              Space = handbrake, mouse = look around, E = get out.
  The keys live in Content/ThirdPerson/Input/IMC_Driving and the IA_Drive_* actions. Change them there.
  The car brakes to a stop before Danny steps out.

RULES
  - Only as Fenton. Ghost Danny gets a line of dialogue instead (Car_Ghost).
  - Locked until the mission named in "Required Mission" is finished (M4 on the family car).
  - Locked while the story flag in "Lock Flag" is set (CarLocked), during any "defeat ghosts" step, during cutscenes,
    and on any mission step with "No Driving" ticked (in the mission data asset, on the step).
  - If a step locks the car while he is driving, it brakes and he gets out.
  - Where the car was left is saved with the story (by its "Car Id").
  - The yellow post at its parking place ("Car Home Spot") offers "Bring the car home" when the car is far away.

TUNING (select the car in the level, section "Car | Handling")
  Top Speed            1700   cm per second, about 60 km/h
  Straight Top Speed   2000   reached after two seconds of driving straight
  Reverse Speed         600
  Acceleration          950   higher = quicker off the line
  Brake Power          2400
  Drag                  320   how fast it slows with no pedal
  Steer Slow / Fast   95 / 40 degrees per second it can turn when crawling / at top speed
  Grip                    8   lower = slides more in corners
  Handbrake Grip        2.2   lower = longer handbrake slides
  Ride Height           105   height of the car's middle above the road

USING A REAL CAR MODEL
  1. Import the model as a static mesh (body without wheels is best; wheels as a separate mesh if you want them
     to turn). Length along X, nose pointing +X, about 430 cm long.
  2. Make a Blueprint child of VehDrivableCar (right-click the class > Create Blueprint).
  3. In the Blueprint: put your mesh on "Body", set its scale to 1 and its position so the tyres touch the ground
     when Ride Height is right; clear the mesh on "Cabin"; put your wheel mesh on Wheel0-3 (or clear them if the
     wheels are part of the body) and move WheelPivot0-3 to the axles (0 and 1 are the front pair, they steer).
  4. Resize "Hull" (the box it bumps into things with) to wrap the body. Keep its bottom well clear of the road.
  5. Replace the placed car with your Blueprint, or run Tools/ClaudeBridgeLib/driving_setup.py after pointing it
     at your class.

PLACING MORE DRIVABLE CARS
  Drag VehDrivableCar (or your Blueprint) into the level at a kerb, give it its own "Car Id", choose its
  "Required Mission" (None = always usable), and optionally drop a VehCarHomeSpot beside it with the same Car Id.

ROUTE LINE
  While driving with an objective marker active, green arrows on the road show the way, following the traffic
  lanes (the DPTrafficLane actors baked by bake_roads.py). No arrows on foot, or within 18 m of the marker.

THE WORLD
  Traffic stops behind the player's car like any other car, and ignores it when it is parked at the kerb.
  The car brakes by itself for people in front of it and they hurry out of the way; nobody can be run over.
