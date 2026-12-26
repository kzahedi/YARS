# The humanoid

![The humanoid stands, lifts an arm and squats](pictures/humanoid.jpg)

`xml/humanoid.json` is a robot in the class of the humanoids that are built today: 1.75 m tall, 72.4 kg, with 31 joint axes.

```bash
./bin/yars --xml xml/humanoid.json
```

The numbers for size, masses, ranges, torques and the layout of the joints follow published ones, above all those of the Unitree H2 ([unitree_ros](https://github.com/unitreerobotics/unitree_ros), BSD 3-Clause). They are rounded, and it is not a copy: the geometry, the shapes for contacts and the look are our own.

## Joints

| Joint | Axes, in the order of the commands | Range in degrees | Torque in N m |
|---|---|---|---|
| waist | roll, pitch, yaw | ±30, -25..45, ±90 | 180, 180, 120 |
| neck | pitch, yaw | -30..45, ±80 | 20 |
| hip forward | pitch | -140..60 | 300 |
| hip side | yaw, roll | -60..90, -25..90 | 150, 300 |
| knee | pitch | -2..145 | 300 |
| ankle | roll, pitch | ±20, -60..40 | 50, 100 |
| shoulder forward | pitch | -170..60 | 120 |
| shoulder side | yaw, roll | ±110, -10..140 | 60, 80 |
| elbow | pitch | -145..2 | 60 |
| wrist | side, pitch, turn | -35..60, ±70, ±110 | 10, 10, 20 |

Ranges are for the left side, the right one is its mirror image. All angles are 0 when it stands upright with its arms down. x is forward, y left, z up. A pitch grows when the front of a hanging leg or arm goes back, a roll when it goes to the left, a yaw when its front turns to the left; the yaw of the waist and the turn of the hand grow to the right.

## Commands and sensors

A command is a torque, -1..1 of the largest one. Each joint has a damper (`friction`, see "force" in [JSON_Format.md](JSON_Format.md)), so without a load it reaches half of its highest speed. Without commands the robot collapses, as a real one does. A spring that holds it:

```
command = clip(8 * (wanted - angle), -1, 1)     # angles in rad, 50 times a second
```

With this it stands and squats. Much stiffer springs (12) need more than 50 commands a second.

It reports the 31 angles (0 for upright, 1 for the farther end of the range), contact of both feet, and place, orientation, speed and turning of the pelvis.

## Changing it

`scripts/humanoid/robot.py` writes the robot file, `scripts/humanoid/look.py` the meshes, which are only seen. Contacts use boxes, spheres and capsules.

```bash
python3 scripts/humanoid/robot.py xml/humanoid.json
python3 scripts/humanoid/look.py meshes            # needs numpy
```
