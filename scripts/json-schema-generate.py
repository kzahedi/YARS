#!/usr/bin/env python3
"""Regenerate schema/yars-config.schema.json.

Walks every canonical config (and robot fragment) under xml/ and infers
one schema definition per element: scalar attributes with their observed
JSON types, child elements, tagged containers, presence flags. READS
below adds what the Data* classes read and the corpus does not show, and
the rules that no example can show (limits, lists of allowed values).

YARS carries the schema inside its binary and warns about everything in
a config that the schema does not allow (src/yars/configuration/json/
JsonCheck.cpp). So: when a Data* class learns to read something new, add
it to READS, run this script and review the schema diff. Check with
scripts/json-schema-check.py.
"""

import collections
import glob
import json
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TAGGED = {"sensors", "actuators"}
PLURAL = {"robots": "robot"}
SENSORS = {"proximity", "light", "orientation", "position", "velocity",
           "deflection", "binaryContact", "generic", "muscle",
           "object_velocity", "object_angular_velocity", "camera",
           "ambientLight", "internalEnergy", "feedback", "signal",
           "sharpDM2Y3A003K0F", "sharpGP2D12_37"}
ACTUATORS = {"hinge", "slider", "fixed", "generic", "muscle"}

# What the Data* classes read. One definition serves all elements of the
# same name, wherever they stand. Words are attributes with their type:
# s(tring), n(umber), i(nteger), b(oolean), c(olour); ">" marks a child
# element, "!" a flag, which has no content.
OBJECT = ("name:s visualise:b >dimension >pose >physics >visualisation "
          ">texture >mesh")
CAMERA_PIDS = "speed:n >lookAtX >lookAtY >lookAtZ >fromX >fromY >fromZ"
JOINT = ("name:s >source >destination >pose >deflection >mapping >noise "
         ">filter")
JOINT_PHYSICS = ("type:s mode:s friction:n >force >velocity >regular >limit "
                 ">orthogonal >pid")
SENSOR = "name:s >object >mapping >noise >filter"
LOG_FILE = "name:s date:b start:i stop:i debug:b usetimestep:b >target"
PID = "p:n i:n d:n"
CONSTRAINT = "damping:n restitution:n softness:n"
AXIS = ("type:s mode:s friction:n >force >velocity >deflection >mapping >pid "
        ">spring >limit >noise >filter")
READS = {
    "yars": "version:s >simulator >screens >environment >robots >signals "
            ">traces >logging",
    "simulator": "frequency:i >solver >control",
    "control": "iterations:i reset:i seed:i",
    "screens": ">screen >recording >cameras >followables >visualise >sky",
    "sky": "name:s",
    "visualise": ">joints",
    "joints": "radius:n height:n x:s y:s z:s",
    "recording": ">interval",
    "interval": "start:n end:n",
    "screen": "name:s show:b capture:b follow:b >size >resolution >position "
              ">camera >osd",
    "size": "width:i height:i",
    "resolution": "name:s",
    "osd": ">time >robot",
    "time": "font:s size:i colour:c",
    "camera": ">position >lookAt >up " + SENSOR + " >pose >openingAngles "
              ">dimension",
    "up": "x:n y:n z:n",
    "lookAt": "x:n y:n z:n",
    "position": "x:n y:n z:n >coordinates " + SENSOR,
    "cameras": ">orbit >centre >offset",
    "orbit": CAMERA_PIDS,
    "centre": "speed:n",
    "offset": CAMERA_PIDS + " x:n y:n z:n local:b",
    **{name: PID for name in ("lookAtX", "lookAtY", "lookAtZ",
                              "fromX", "fromY", "fromZ")},
    "followables": ">followable",
    "followable": "name:s",
    "environment": "name:s >gravitation >pointLightSource >ground >box "
                   ">sphere >cylinder >capsule >composite >ply",
    "gravitation": "x:n y:n z:n",
    "ground": "fixed:b fog:b fogIntensity:n >visualisation >texture >mesh "
              ">normal >orientation",
    "normal": "x:n y:n z:n",
    "pointLightSource": "name:s x:n y:n z:n brightness:n size:n draw:b "
                        "colour:c",
    "box": OBJECT,
    "sphere": OBJECT,
    "cylinder": OBJECT,
    "capsule": OBJECT,
    "composite": OBJECT + " >geometry",
    "geometry": ">box >sphere >cylinder >capsule",
    "ply": OBJECT + " filename:s convex:b soft:b",
    "dimension": "width:n height:n depth:n radius:n",
    "pose": "x:n y:n z:n alpha:n beta:n gamma:n type:s global:b",
    "physics": ">mass >centreOfMass >friction >linearDamping "
               ">angularDamping >rollingFriction >restitution",
    "mass": "kg:n",
    "centreOfMass": "x:n y:n z:n alpha:n beta:n gamma:n type:s",
    "friction": "value:n",
    "linearDamping": "value:n",
    "angularDamping": "value:n",
    "rollingFriction": "value:n",
    "restitution": "value:n",
    "visualisation": ">texture >mesh >top >bottom >body >left >right >front "
                     ">back",
    "texture": "name:s",
    "mesh": "name:s >pose >scale >texture",
    "scale": "x:n y:n z:n",
    **{name: "name:s" for name in ("top", "bottom", "left", "right", "front",
                                   "back")},
    "body": "name:s selfCollide:b >box >sphere >cylinder >capsule "
            ">composite >ply",
    "robot": "name:s >pose >body >sensors >actuators >controller >guide "
             "font:s size:i colour:c",
    "controller": "module:s frequency:i >parameter target:s precision:i >use",
    "guide": "visualise:b size:n >object >arrow >ring >path",
    "arrow": "visualise:b x:n y:n seconds:n colour:c",
    "ring": "visualise:b angle:n colour:c",
    "path": "visualise:b width:n colour:c >waypoint",
    "waypoint": "x:n y:n",
    "parameter": "name:s value:snb",
    "source": "name:s",
    "destination": "name:s",
    "hinge": JOINT + " " + JOINT_PHYSICS,
    "slider": JOINT + " " + JOINT_PHYSICS,
    "fixed": "name:s >source >destination",
    "generic": JOINT + " spring:b >rotational >translational "
               ">object >domain >x >y >z",
    "rotational": ">x >y >z",
    "translational": ">x >y >z",
    "x": AXIS,
    "y": AXIS,
    "z": AXIS,
    "spring": "damping:n stiffness:n",
    "muscle": JOINT + " visualise:b friction:n erp:n cfm:n >force >velocity "
              ">regular >limit >orthogonal >source_anchor "
              ">destination_anchor >visualisation >lengthComponent "
              ">velocityComponent >object >domain",
    "source_anchor": "coordinateSystem:s >box >sphere >cylinder >capsule "
                     ">composite >ply",
    "destination_anchor": "coordinateSystem:s >box >sphere >cylinder "
                          ">capsule >composite >ply",
    "lengthComponent": "use:b w:n c:n optimalLength:n",
    "velocityComponent": "use:b N:n K:n maxVelocity:n",
    "force": "max:n scaling:n",
    "velocity": "max:n " + SENSOR + " >domain",
    "deflection": "min:n max:n " + SENSOR + " >domain",
    "mapping": "min:n max:n",
    "domain": "min:n max:n",
    "regular": CONSTRAINT,
    "limit": CONSTRAINT,
    "orthogonal": CONSTRAINT,
    "pid": PID + " size:i",
    "noise": "module:s >parameter",
    "filter": "module:s >parameter",
    "proximity": SENSOR + " >pose >distance >openingAngles",
    "distance": "meter:n",
    "openingAngles": "x:n y:n type:s",
    "light": SENSOR + " opening:n >pose >colour",
    "colour": "value:c",
    "orientation": SENSOR + " type:s x:n y:n >coordinates",
    "coordinates": "x:b y:b z:b",
    "binaryContact": SENSOR + " >domain",
    "object_velocity": SENSOR + " global:b >coordinates",
    "object_angular_velocity": SENSOR + " global:b >coordinates",
    "ambientLight": SENSOR,
    "internalEnergy": SENSOR,
    "feedback": SENSOR,
    "signal": SENSOR + " >source",
    "sharpDM2Y3A003K0F": SENSOR + " >pose",
    "sharpGP2D12_37": SENSOR + " >pose",
    "signals": ">keyboard >periodic >triggered",
    "keyboard": "name:s module:s key:s >parameter",
    "periodic": "name:s module:s >parameter",
    "triggered": "name:s module:s >parameter",
    "traces": ">trace >point",
    "trace": "target:s length:i max:i time:i project:s line:b particles:b "
             "billboard:b >offset >texture >init >final",
    "particles": "name:s",
    "billboard": "name:s",
    "init": "size:n colour:c",
    "final": "size:n colour:c",
    "point": "target:s max:i step:i fade:b local:b x:n y:n z:n size:n "
             "colour:c",
    "logging": ">object >sensor >actuator >controller >console >file >csv "
               ">blender >gnuplot >selforg",
    "object": "name:s target:s precision:i >use",
    "sensor": "target:s precision:i !internal !external",
    "actuator": "target:s precision:i !internal !external !desired "
                "!appliedForce !appliedVelocity",
    "use": "value:s",
    "target": "name:s",
    "console": ">target",
    "file": LOG_FILE,
    "csv": LOG_FILE,
    "blender": "name:s cfg:s framerate:i",
    "gnuplot": "size:i delay:i term:s pairwise:b >target",
    "selforg": "name:s file:b filename:s matrixviz:b guilogger:b >target",
    "solver": "iterations:i",
}
TYPES = {"s": "string", "n": "number", "i": "integer", "b": "boolean"}
COLOUR = {"type": "string",
          "pattern": "^#[0-9a-fA-F]{6}([0-9a-fA-F]{2})?$",
          "examples": ["#FF8800"]}

JOINT_TYPES = ["force", "force and velocity", "velocity"]
ANGLE = ["deg", "rad"]
FREQUENCY = {"type": "integer", "minimum": 1}
RULES = {
    ("simulator", "frequency"): {
        **FREQUENCY, "default": 100,
        "description": "Physics steps per second."},
    ("controller", "frequency"): {
        **FREQUENCY, "default": 10,
        "description": "Decisions per second. The physics frequency must be "
                       "a multiple of it."},
    ("hinge", "type"): {
        "enum": sorted(["angular", "force and angle"] + JOINT_TYPES)},
    ("slider", "type"): {"enum": sorted(["positional"] + JOINT_TYPES)},
    ("hinge", "mode"): {"enum": ["active", "passive"]},
    ("slider", "mode"): {"enum": ["active", "passive"]},
    **{(axis, "type"): {
        "enum": ["angular", "force", "linear", "positional", "velocity"]}
       for axis in "xyz"},
    **{(axis, "mode"): {"enum": ["active", "passive"]} for axis in "xyz"},
    ("trace", "project"): {"enum": ["xy", "xz", "yz"]},
    ("resolution", "name"): {
        "enum": ["1080p", "720p", "sd", "svga", "vga", "xga"]},
    ("noise", "module"): {"enum": ["gauss", "white"]},
    ("pose", "type"): {"enum": ANGLE},
    ("centreOfMass", "type"): {"enum": ANGLE},
    ("openingAngles", "type"): {"enum": ANGLE},
    ("orientation", "type"): {"enum": ANGLE},
    ("source_anchor", "coordinateSystem"): {"enum": ["global", "local"]},
    ("destination_anchor", "coordinateSystem"): {"enum": ["global", "local"]},
    ("pid", "size"): {"type": "integer", "minimum": 1},
    ("size", "width"): {"type": "integer", "minimum": 1},
    ("size", "height"): {"type": "integer", "minimum": 1},
    ("guide", "size"): {
        "type": "number", "minimum": 0,
        "description": "In m. The ring and all widths follow from it; if "
                       "missing, the height of the object at the start."},
    ("arrow", "x"): {"type": "number",
                     "description": "Wanted velocity at the start in m/s."},
    ("arrow", "y"): {"type": "number",
                     "description": "Wanted velocity at the start in m/s."},
    ("arrow", "seconds"): {
        "type": "number", "minimum": 0, "default": 1,
        "description": "The arrow is as long as the way of this time."},
    ("ring", "angle"): {
        "type": "number",
        "description": "Where the front shall point at the start, in "
                       "degrees from the x axis towards the y axis."},
    ("path", "width"): {"type": "number", "minimum": 0,
                        "description": "In m."},
}

elements = collections.defaultdict(lambda: {
    "attrs": collections.defaultdict(set),
    "children": set(),
    "flags": set(),
    "has_children_key": False,
})


def jtype(value):
    if isinstance(value, bool):
        return "boolean"
    if isinstance(value, (int, float)):
        return "number"
    return "string"


def visit(elem, obj):
    e = elements[elem]
    for k, v in obj.items():
        if k in ("#tag", "$include"):
            continue
        if k == "#children":
            e["has_children_key"] = True
            for entry in v:
                visit(entry["#tag"], entry)
        elif v is None:
            e["flags"].add(k)
        elif isinstance(v, dict):
            e["children"].add(k)
            visit(k, v)
        elif isinstance(v, list):
            e["children"].add(k)
            if k in TAGGED and v and isinstance(v[0], dict) and "#tag" in v[0]:
                for entry in v:
                    visit(entry["#tag"], entry)
            elif k in PLURAL:
                for entry in v:
                    visit(PLURAL[k], entry)
            else:
                for entry in v:
                    visit(k, entry)
        else:
            e["attrs"][k].add(jtype(v))


def read(name, words):
    e = elements[name]
    for word in words.split():
        if word[0] == ">":
            e["children"].add(word[1:])
        elif word[0] == "!":
            e["flags"].add(word[1:])
        else:
            attribute, types = word.split(":")
            e["attrs"][attribute] = {TYPES.get(t, t) for t in types}


def attribute_rule(element, attribute, types):
    if (element, attribute) in RULES:
        return RULES[element, attribute]
    if "c" in types or "colour" in attribute.split("_"):
        return COLOUR
    types = sorted(types)
    return {"type": types[0] if len(types) == 1 else types}


def main():
    for f in glob.glob(os.path.join(ROOT, "xml", "**", "*.json"),
                       recursive=True):
        document = json.load(open(f))
        if "yars" in document:
            visit("yars", document["yars"])
        else:
            visit("robot", document)  # robot fragment

    for name, words in READS.items():
        read(name, words)

    defs = {}
    for name, e in sorted(elements.items()):
        props = {
            "$include": {
                "type": "string",
                "description": "Merge another JSON file (path relative to "
                               "this file); sibling keys override.",
            },
            # Pinned so a tagged-array entry only matches the definition
            # its #tag names (catches unknown/legacy tag names).
            "#tag": {"const": name},
        }
        for k, types in sorted(e["attrs"].items()):
            if "_" not in k:
                props[k] = attribute_rule(name, k, types)
        for flag in sorted(e["flags"]):
            props[flag] = {
                "type": "null",
                "description": "Presence flag (canonical form is null).",
            }
        for child in sorted(e["children"]):
            if child in TAGGED:
                tags = sorted(SENSORS if child == "sensors" else ACTUATORS)
                props[child] = {
                    "type": "array",
                    "items": {"allOf": [
                        {"required": ["#tag"]},
                        {"anyOf": [{"$ref": f"#/definitions/{t}"}
                                   for t in tags]},
                    ]},
                }
                continue
            if child in PLURAL:
                props[child] = {
                    "type": "array",
                    "items": {"$ref": f"#/definitions/{PLURAL[child]}"},
                }
                continue
            ref = {"$ref": f"#/definitions/{child}"}
            either = [ref, {"type": "array", "items": ref}]
            if child in e["attrs"]:  # e.g. particles: true or an object
                either.append(props[child])
            props[child] = {"anyOf": either}
            # "elem_attr" is short for a child with that one attribute.
            if "_" in child:
                continue
            for k in sorted(elements[child]["attrs"]):
                if "_" not in k:
                    props[f"{child}_{k}"] = {
                        "$ref": f"#/definitions/{child}/properties/{k}"}
        if e["has_children_key"]:
            props["#children"] = {
                "type": "array",
                "items": {"type": "object", "required": ["#tag"]},
            }
        defs[name] = {"title": name, "type": "object",
                      "additionalProperties": False,
                      # A remark: YARS does not read names like "_why".
                      "patternProperties": {"^_": {}},
                      "properties": props}

    # Curated, non-inferable rules.
    defs["yars"]["required"] = ["version"]
    defs["yars"]["properties"]["version"] = {
        "type": "string",
        "pattern": "^\\d+\\.\\d+\\.\\d+$",
        "description": "Config schema version (XmlChangeLog); the binary "
                       "rejects configs newer than it supports or older "
                       "than the last crucial change.",
        "examples": ["0.8.41"],
    }

    iterations = {
        "type": "integer",
        "minimum": 1,
        "maximum": 10000,
        "description": "Solver iterations: how often the solver goes over "
                       "all joints and contacts within one physics step. A "
                       "number, not a frequency; 10 if missing.",
    }
    defs["solver"]["properties"]["iterations"] = iterations
    defs["simulator"]["properties"]["solver_iterations"] = {
        **iterations,
        "description": "Shorthand for \"solver\": { \"iterations\": ... }.",
    }
    defs["simulator"]["properties"]["solver"] = {"$ref": "#/definitions/solver"}
    defs["simulator"]["not"] = {"required": ["solver", "solver_iterations"]}

    schema = {
        "$schema": "http://json-schema.org/draft-07/schema#",
        "$id": "https://github.com/kzahedi/YARS/schema/yars-config.schema.json",
        "title": "YARS simulation configuration",
        "description": "Canonical concise YARS JSON config format (see "
                       "docs/JSON_Format.md). Generated by "
                       "scripts/json-schema-generate.py.",
        "type": "object",
        "additionalProperties": False,
        "required": ["yars"],
        "properties": {
            "$schema": {"type": "string"},
            "yars": {"$ref": "#/definitions/yars"},
        },
        "definitions": defs,
    }
    out = os.path.join(ROOT, "schema", "yars-config.schema.json")
    with open(out, "w") as handle:
        json.dump(schema, handle, indent=2)
        handle.write("\n")
    print(f"{len(defs)} element definitions -> {out}")


if __name__ == "__main__":
    main()
