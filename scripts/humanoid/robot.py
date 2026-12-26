#!/usr/bin/env python3
"""Writes the robot file of the humanoid: python3 robot.py <file> [--plain]

x is forward, y left, z up; the ground is at 0 and all joints are at 0 when it stands upright with its arms down.
Masses in kg, lengths in m, angles in degrees, torques in N m, speeds in rad/s.
The size, the layout of the 31 joints, their ranges and torques follow the robots of its kind that are built today,
above all the Unitree H2, whose description is published (github.com/unitreerobotics/unitree_ros, BSD 3-Clause).
"""
import json, sys

HIP, KNEE, ANKLE, WAIST, SHOULDER, ELBOW, WRIST, NECK = .94, .52, .08, 1.08, 1.42, 1.13, .87, 1.50  # heights of the joints
LEG, ARM = .10, .235  # how far to the side

def capsule(name, mass, x, y, z, radius, length): return "capsule", dict(name=name, dimension={"radius": radius, "height": length}, pose=dict(x=x, y=y, z=z), physics={"mass_kg": mass, "friction_value": 1.0})
def box(name, mass, x, y, z, w, d, h): return "box", dict(name=name, dimension={"width": w, "depth": d, "height": h}, pose=dict(x=x, y=y, z=z), physics={"mass_kg": mass, "friction_value": 1.0})
def sphere(name, mass, x, y, z, radius): return "sphere", dict(name=name, dimension_radius=radius, pose=dict(x=x, y=y, z=z), physics={"mass_kg": mass, "friction_value": 1.0})

PARTS = [box("pelvis", 7.0, 0, 0, 1.015, .15, .22, .13), box("torso", 19.0, 0, 0, 1.29, .18, .30, .36), capsule("head", 3.2, .01, 0, 1.63, .085, .05)]
# In YARS a joint with several axes turns about z first, then y, then x, and the outer part turns against the usual sense when
# the angle grows. These frames make up for it: a pitch grows as the front of a hanging leg or arm goes back, a roll as it goes
# to the left, a yaw as the front turns to the left. The yaw of a hip or shoulder follows the thigh or upper arm. Only x and z
# can turn by more than 90 degrees, so a joint that only pitches has its x axis across the body.
PITCH, YAW_ROLL, ROLL_PITCH, PITCH_YAW = {"gamma": -90}, {"beta": 90, "gamma": 180}, {"gamma": 180}, {"alpha": 180}
THREE = {"gamma": 180}  # one is left over: the yaw of the waist and the turn of the hand about its forearm grow to the right
JOINTS = [  # name, from, to, place, frame, axes: (axis of the frame, name, lowest, highest, torque, speed)
    ("waist", "pelvis", "torso", (0, 0, WAIST), THREE, [("x", "roll", -30, 30, 180, 20), ("y", "pitch", -25, 45, 180, 20), ("z", "yaw", -90, 90, 120, 20)]),
    ("neck", "torso", "head", (0, 0, NECK), PITCH_YAW, [("y", "pitch", -30, 45, 20, 8), ("z", "yaw", -80, 80, 20, 8)]),
]
for side, s in (("left", 1), ("right", -1)):
    y, a = s * LEG, s * ARM
    out = lambda lo, hi: (lo, hi) if s > 0 else (-hi, -lo)  # the right side is the mirror image
    PARTS += [sphere(f"{side} hip", 2.9, 0, y, HIP, .06), capsule(f"{side} thigh", 7.5, 0, y, .69, .065, .22), capsule(f"{side} shin", 4.3, 0, y, .30, .05, .28), box(f"{side} foot", 1.2, .035, y, .025, .25, .095, .05),
              sphere(f"{side} shoulder", 1.3, 0, s * .205, SHOULDER, .055), capsule(f"{side} upper arm", 1.7, 0, a, 1.27, .045, .17), capsule(f"{side} forearm", 2.0, 0, a, 1.0, .04, .17), box(f"{side} hand", .7, 0, a, .785, .085, .035, .16)]
    JOINTS += [
        (f"{side} hip forward", "pelvis", f"{side} hip", (0, y, HIP), PITCH, [("x", "pitch", -140, 60, 300, 20)]),
        (f"{side} hip side", f"{side} hip", f"{side} thigh", (0, y, HIP), YAW_ROLL, [("x", "yaw", *out(-60, 90), 150, 20), ("z", "roll", *out(-25, 90), 300, 20)]),
        (f"{side} knee", f"{side} thigh", f"{side} shin", (0, y, KNEE), PITCH, [("x", "pitch", -2, 145, 300, 20)]),
        (f"{side} ankle", f"{side} shin", f"{side} foot", (0, y, ANKLE), ROLL_PITCH, [("x", "roll", -20, 20, 50, 20), ("y", "pitch", -60, 40, 100, 20)]),
        (f"{side} shoulder forward", "torso", f"{side} shoulder", (0, s * .205, SHOULDER), PITCH, [("x", "pitch", -170, 60, 120, 20)]),
        (f"{side} shoulder side", f"{side} shoulder", f"{side} upper arm", (0, a, SHOULDER), YAW_ROLL, [("x", "yaw", *out(-110, 110), 60, 20), ("z", "roll", *out(-10, 140), 80, 20)]),
        (f"{side} elbow", f"{side} upper arm", f"{side} forearm", (0, a, ELBOW), PITCH, [("x", "pitch", -145, 2, 60, 20)]),
        (f"{side} wrist", f"{side} forearm", f"{side} hand", (0, a, WRIST), THREE, [("x", "side", *out(-35, 60), 10, 20), ("y", "pitch", -70, 70, 10, 20), ("z", "turn", -110, 110, 20, 20)]),
    ]

def scale(reach):
    """The joints report 0 for the upright stand and 1 for the farther end of their range."""
    far = max(-reach["min"], reach["max"])
    return {"min": round(reach["min"] / far, 6), "max": round(reach["max"] / far, 6)}

def robot():
    # The joints are driven by a torque, as in the robots of today. The friction is a damper: at full torque and without a
    # load a joint reaches half its highest speed. See "force" in docs/JSON_Format.md.
    where = {p["name"]: p["pose"] for _, p in PARTS}
    body = {"selfCollide": True}
    for kind, p in PARTS:
        body.setdefault(kind, []).append(p | {"visualisation": {"mesh_name": f"Humanoid_{p['name'].title().replace(' ', '')}.mesh"}})
    motors, sensors = [], []
    for name, a, b, place, frame, axes in JOINTS:
        reach = {ax: {"min": lo, "max": hi} for ax, _, lo, hi, _, _ in axes}
        motors.append({"#tag": "generic", "name": name, "source_name": a, "destination_name": b, "pose": {k: round(v - where[a][k], 6) for k, v in zip("xyz", place)} | frame,
                       "rotational": {ax: {"mode": "active", "type": "force", "friction": 2, "force_max": t, "velocity_max": v, "deflection": reach[ax], "mapping": {"min": -1, "max": 1}} for ax, _, _, _, t, v in axes}})
        sensors.append({"#tag": "generic", "name": f"sensor {name}", "object_name": name, **{ax: {"type": "angular", "deflection": {"domain": reach[ax], "mapping": scale(reach[ax])}} for ax in reach}})
    xyz = {"x": True, "y": True, "z": True}
    sensors += [{"#tag": "binaryContact", "name": f"contact {s} foot", "object_name": f"{s} foot"} for s in ("left", "right")]
    sensors += [{"#tag": tag, "name": f"{what} pelvis", "object_name": "pelvis", "coordinates": xyz} for tag, what in (("position", "position"), ("orientation", "orientation"), ("object_velocity", "velocity"), ("object_angular_velocity", "turning"))]
    return {"name": "humanoid", "body": body, "actuators": motors, "sensors": sensors, "controller": {"frequency": 50, "module": "TCPIP"}}

def scene():
    still = {"p": 0.0, "i": 0.0, "d": 0.0}
    return {"yars": {"version": "0.8.41", "simulator": {"frequency": 500, "solver": {"iterations": 100}},
        "screens": {"screen": {"name": "Humanoid", "show": True, "follow": True, "resolution_name": "720p", "camera": {"position": {"x": 2.9, "y": 1.6, "z": 1.45}, "lookAt": {"x": 0, "y": 0, "z": .95}},
                               "osd": {"time": {"colour": "#c4e4ec", "font": "Time", "size": 24}, "robot": {"colour": "#c4e4ec", "font": "Robot", "size": 24}}},
                    "sky_name": "YARS/DuskSky", "cameras": {"orbit": {"speed": 0.0, "fromX": still | {"p": .7}, "fromY": still | {"p": .7}, "fromZ": still, "lookAtZ": still}}, "followables": {"followable_name": "pelvis"}},
        "environment": {"name": "ground", "ground": {"visualisation": {"texture_name": "YARS/PlateFloor"}}},
        "robots": [robot()]}}

AXES = [(f"{j[0]} {a[1]}", a[2], a[3], a[4], a[5], max(-a[2], a[3])) for j in JOINTS for a in j[5]]  # in the order of the commands; the last number: degrees at a reported 1

if __name__ == "__main__":
    open(sys.argv[1], "w").write(json.dumps(scene(), indent=2) + "\n")
    print(len(PARTS), "parts,", round(sum(p["physics"]["mass_kg"] for _, p in PARTS), 1), "kg,", len(AXES), "joint axes")
