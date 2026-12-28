# YARS
YARS - Yet Another Robot Simulator

A simulated ant that learns to walk in YARS, from a neural network of random numbers: [video](https://www.youtube.com/watch?v=1z0EowgQ8gU). She learns with [POLAR](https://github.com/kzahedi/POLAR), a tool for reinforcement learning on complex robots.

Walks calculated by YARS and rendered in Blender, a minute each: [the ant](https://www.youtube.com/watch?v=k7mSkt_nWgU) and [a humanoid robot](https://www.youtube.com/watch?v=FDYlXsFuEdo) from the project [human-walk](https://github.com/kzahedi/human-walk).

A selection of older creatures in action can be found [here](https://www.youtube.com/watch?v=T3gDxaLcmUw).

Other videos can be found [here](https://www.youtube.com/playlist?list=PLrIVgT56nVQ55q0DNvVbGHfMf87PBnOM-).

## Configuration

Simulations are described by JSON files (examples in [`xml/`](xml/)):

```json
{
  "yars": {
    "version": "0.8.41",
    "simulator": { "frequency": 100, "solver": { "iterations": 10 } },
    "environment": {
      "ground": { "fixed": true, "visualisation": { "texture_name": "YARS/DryGroundSmall" } }
    },
    "robots": { "robot": { "...": "body, sensors, actuators, controller" } }
  }
}
```

The format supports comments, `$include` composition, native JSON
types, and ships with a JSON Schema for live validation in VS Code.
**Full format documentation: [docs/JSON_Format.md](docs/JSON_Format.md).**
How to talk to a running YARS: [docs/Communication.md](docs/Communication.md).
A humanoid robot with 31 joints to begin with: [docs/Humanoid.md](docs/Humanoid.md).

![A robot with its marks on the ground](docs/pictures/guide.jpg)

Any robot can show on the ground where it shall go: an arrow for the wanted
velocity, a ring with a tip for the wanted direction, and a path. They are set
in the JSON file ([`guide`](docs/JSON_Format.md#guide-where-a-robot-shall-go))
or by a client while it runs.

```bash
./bin/yars --xml xml/braitenberg.json                 # run a simulation
python3 scripts/json-schema-check.py my.json          # validate a config
python3 scripts/json-canonicalize.py my.json          # normalize formatting
```

## Download

Ready-made for Macs with an Apple chip and macOS 14 or newer: `yars-<version>-macos-arm64.tar.gz` under [Releases](https://github.com/kzahedi/YARS/releases). It needs nothing else.

```bash
tar xzf yars-*-macos-arm64.tar.gz && cd yars-*-macos-arm64
./bin/yars --xml xml/braitenberg.json
```

If you load it with a browser, macOS refuses to open it at first, since it is not signed by a registered developer. `xattr -dr com.apple.quarantine <the folder>` allows it; with `curl -LO` this does not happen.

## Building

- macOS: [docs/macOS_Build.md](docs/macOS_Build.md)
- Linux: [docs/Linux_Build.md](docs/Linux_Build.md)


### Third party files
<b> Fonts </b><br>
FreeSans, FreeSansBold - GNU FreeFont, https://www.gnu.org/software/freefont/ (GPL 3 or later, with the font exception)

<b>Images</b><br>
CBT.jpg    - http://www.flickr.com/photos/stallio/3149911976/sizes/o/in/photostream/<br>
wall.jpg   - http://agf81.deviantart.com/art/Brick-Seamless-160259435<br>
clouds.jpg - http://www.ode.org<br>
wheel.jpg  - source no longer available<br>
wood2.jpg  - source no longer available<br>
ground.jpg - source no longer available

dusk.jpg, dusk-horizon.png and plates.jpg were made for YARS.



<!--
# Features
- Poised to deliver cutting-edge synergy for your business or housecat in real-time!
- Twitter-ready out of the box!
- Both HAL9000 and Skynet proof!
- Low calorie, 100% vegan, and homeopathic friendly!
- Excellent source of vitamin Q!
- All of the lines above are shamelessly stolen from some other project, but I can't remember which one
-->
