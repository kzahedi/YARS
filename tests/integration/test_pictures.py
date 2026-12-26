#!/usr/bin/env python3
"""Looks at the pictures of a real YARS: the recorded ones and how often it draws.

  python3 tests/integration/test_pictures.py

A small window opens a few times for some seconds. On Linux a screen is needed,
a virtual one is enough (xvfb-run). The program is taken from YARS_BIN,
otherwise from build/bin/yars, and the probe that is loaded into it (see
window_probe.cpp) from YARS_PROBE, otherwise from build/tests. What is missing
skips its tests.
"""

import json
import math
import os
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
import unittest
import zlib
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
YARS = Path(os.environ.get("YARS_BIN", ROOT / "build" / "bin" / "yars")).resolve()
BUILD = YARS.parents[1]
MAC = sys.platform == "darwin"
PROBE = Path(os.environ.get("YARS_PROBE", BUILD / "tests" / ("window_probe.dylib" if MAC else "window_probe.so"))).resolve()

WIDTH, HEIGHT = 320, 240
ITERATIONS = 30
PICTURES = ITERATIONS + 1  # YARS stops after the first step beyond --iterations
MAX_PICTURES_PER_SECOND = 60
TIMEOUT = 60  # s for a recording
TIMEOUT_VIEWING = 20  # s until a YARS whose window is closed has ended, with its start

# A ball falls in front of the camera, with nothing behind it. Its height in the
# picture tells the step that the picture shows.
FREQUENCY = 50
GRAVITY = 9.81
START = 1.0  # m above the camera
DISTANCE = 3.0  # m
RADIUS = 0.1  # m
OPENING = math.radians(45)  # Ogre's default, over the height of the picture
BALL = {"yars": {
    "version": "0.8.41",
    "simulator": {"frequency": FREQUENCY, "solver": {"iterations": 10}},
    "screens": {"sky_name": "", "screen": {
        "name": "Falling ball", "show": True, "follow": False,
        "size": {"width": 400, "height": 400},  # --geometry must win
        "camera": {"position": {"x": DISTANCE, "y": 0, "z": 10}, "lookAt": {"x": 0, "y": 0, "z": 10}}}},
    "environment": {"gravitation": {"x": 0, "y": 0, "z": -GRAVITY}},
    "robots": [{"name": "falling robot", "body": {"sphere": [{
        "name": "ball", "visualise": True, "dimension_radius": RADIUS,
        "pose": {"x": 0, "y": 0, "z": 10 + START},
        "visualisation": {"texture_name": "YARS/Red"},
        "physics": {"mass_kg": 1.0}}]}}]}}

# The columns between the time, on the left, and the name of the simulator, on the right.
COLUMNS = range(WIDTH // 2 - 20, WIDTH // 2 + 20)


class Picture:
    """A PNG file with 8 bits per channel, as YARS writes it."""

    def __init__(self, file):
        data = file.read_bytes()
        if data[:8] != b"\x89PNG\r\n\x1a\n":
            raise AssertionError(f"{file.name} is no PNG file")
        at, packed = 8, b""
        while at < len(data):
            length, kind = struct.unpack(">I4s", data[at:at + 8])
            chunk = data[at + 8:at + 8 + length]
            if kind == b"IHDR":
                self.width, self.height, depth, colours, _, _, interlaced = struct.unpack(">IIBBBBB", chunk)
                if depth != 8 or colours not in (2, 6) or interlaced:
                    raise AssertionError(f"{file.name}: unknown kind of PNG")
                self.channels = 3 if colours == 2 else 4
            elif kind == b"IDAT":
                packed += chunk
            at += length + 12
        self.rows = self._rows(zlib.decompress(packed))

    def _rows(self, data):
        n, size = self.channels, self.width * self.channels
        rows, above = [], bytearray(size)
        for y in range(self.height):
            start = y * (size + 1)
            method, row = data[start], bytearray(data[start + 1:start + 1 + size])
            if method:
                for i in range(size):
                    left = row[i - n] if i >= n else 0
                    corner = above[i - n] if i >= n else 0
                    if method == 1:
                        guess = left
                    elif method == 2:
                        guess = above[i]
                    elif method == 3:
                        guess = (left + above[i]) // 2
                    else:
                        guess = min((left, above[i], corner), key=lambda v: abs(left + above[i] - corner - v))
                    row[i] = (row[i] + guess) & 255
            rows.append(row)
            above = row
        return rows

    def different_from(self, other):
        """The number of pixels that have another colour there."""
        if (self.width, self.height, self.channels) != (other.width, other.height, other.channels):
            return max(self.width * self.height, other.width * other.height)
        return sum(self.colour(x, y) != other.colour(x, y)
                   for y in range(self.height) if self.rows[y] != other.rows[y] for x in range(self.width))

    def colour(self, x, y):
        return tuple(self.rows[y][x * self.channels:x * self.channels + 3])

    def ball(self):
        """The rows in which something else than the background is seen, each with its first and last column."""
        background = self.colour(COLUMNS[0], self.height // 2)
        rows = {}
        for y in range(self.height):
            seen = [x for x in COLUMNS if difference(self.colour(x, y), background) > 30]
            if seen:
                rows[y] = (seen[0], seen[-1])
        return rows


def difference(a, b):
    return sum(abs(p - q) for p, q in zip(a, b))


def steps_fallen(picture):
    """The number of physics steps the ball has fallen in the picture; None: there is no ball."""
    rows = picture.ball()
    if not rows:
        return None
    pixels = sum(last - first + 1 for first, last in rows.values())
    middle = sum((y + 0.5) * (last - first + 1) for y, (first, last) in rows.items()) / pixels
    height = (picture.height / 2 - middle) / (picture.height / 2) * math.tan(OPENING / 2) * DISTANCE
    # after n steps it has fallen g / f^2 * n * (n + 1) / 2
    return math.sqrt(max(0, 0.25 + 2 * (START - height) * FREQUENCY ** 2 / GRAVITY)) - 0.5


def vehicle():
    """A vehicle that stands on the ground, with walls and the sky behind it."""
    data = json.loads((ROOT / "xml" / "braitenberg_nocontroller.json").read_text())
    data["yars"]["screens"]["screen"]["camera"] = {
        "position": {"x": 1.2, "y": 0, "z": 0.25}, "lookAt": {"x": 2.25, "y": 0, "z": 0.15}}
    return data


def run(folder, scene, *options, **probe):
    """YARS with this scene, in this folder. Gives the exit code, None if it had to be stopped, and what it said."""
    (folder / "scene.json").write_text(json.dumps(scene))
    for name in ("plugins.cfg", "resources.cfg", "materials", "fonts", "meshes", "lib"):  # YARS looks for them here
        (folder / name).symlink_to(BUILD / name)
    environment = dict(os.environ, SDL_MAC_BACKGROUND_APP="1")  # do not take the keyboard from the person who works here
    if probe:
        environment["DYLD_INSERT_LIBRARIES" if MAC else "LD_PRELOAD"] = str(PROBE)
        environment["YARS_PROBE_LOG"] = str(folder / "drawn.txt")
        environment.update({f"YARS_PROBE_{key.upper()}": str(value) for key, value in probe.items()})
    process = subprocess.Popen(
        [str(YARS), "--xml", "scene.json", "--geometry", f"{WIDTH}x{HEIGHT}+50+50", *options],
        cwd=folder, env=environment, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    try:
        said, _ = process.communicate(timeout=TIMEOUT if "--iterations" in options else TIMEOUT_VIEWING)
        return process.returncode, said
    except subprocess.TimeoutExpired:
        process.kill()
        return None, process.communicate()[0]
    finally:
        process.kill()  # it must not stay when the test is interrupted
        process.wait()


def record(folder, scene, iterations, **probe):
    """The files of a recording, in the order of their names."""
    folder.mkdir()
    code, said = run(folder, scene, "--framesDirectory", "pictures", "--iterations", str(iterations), **probe)
    if code != 0:
        raise AssertionError(f"YARS ended with {code}:\n{said}")
    return sorted((folder / "pictures").iterdir())


class Visible(unittest.TestCase):

    @classmethod
    def setUpClass(cls):
        if not YARS.is_file():
            raise unittest.SkipTest("no YARS program")
        if sys.platform.startswith("linux") and not os.environ.get("DISPLAY"):
            raise unittest.SkipTest("no screen")
        folder = tempfile.TemporaryDirectory()
        cls.addClassCleanup(folder.cleanup)
        cls.folder = Path(folder.name)

    def assertSamePictures(self, files, others, but_for=0):
        self.assertEqual([file.name for file in files], [file.name for file in others])
        different = {a.name: Picture(a).different_from(Picture(b)) for a, b in zip(files, others)
                     if a.read_bytes() != b.read_bytes()}
        self.assertEqual({name: pixels for name, pixels in different.items() if pixels > but_for}, {})


class RecordingOfAFallingBall(Visible):

    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        cls.files = record(cls.folder / "first", BALL, ITERATIONS)
        cls.pictures = [Picture(file) for file in cls.files]

    def test_there_is_one_picture_for_each_step(self):
        self.assertEqual([file.name for file in self.files],
                         [f"frame_{i:08}.png" for i in range(1, PICTURES + 1)])

    def test_they_have_the_size_of_geometry(self):
        self.assertEqual({(picture.width, picture.height) for picture in self.pictures}, {(WIDTH, HEIGHT)})

    def test_the_ball_is_in_each(self):
        self.assertEqual([i for i, picture in enumerate(self.pictures, 1) if not picture.ball()], [])

    def test_each_shows_its_own_step(self):
        # The first picture shows the start: Bullet hands out the poses one step late. The time that YARS
        # writes into the picture is that of the same step, so whoever changes one has to change both.
        fallen = {i: steps_fallen(picture) for i, picture in enumerate(self.pictures, 1)}
        fallen = {i: n for i, n in fallen.items() if n is not None}  # one without a ball fails above
        self.assertGreater(len(fallen), PICTURES // 2)
        self.assertEqual({i: round(n, 2) for i, n in fallen.items() if abs(n - (i - 1)) > 0.5}, {})

    def test_edges_are_smooth(self):
        # Beside the ball there must be pixels with a mixture of its colour and the background's.
        edges = mixed = 0
        for picture in self.pictures:
            for y, (first, last) in picture.ball().items():
                if last - first < 8:
                    continue
                background = picture.colour(COLUMNS[0], y)
                for x, inside in ((first, first + 2), (last, last - 2)):
                    edges += 1
                    share = difference(picture.colour(x, y), background) / difference(picture.colour(inside, y), background)
                    mixed += share < 0.8
        self.assertGreater(edges, 100)
        self.assertGreater(mixed / edges, 0.5)  # about 0.9 with 4 samples, below 0.2 with one

    def test_a_second_recording_is_the_same(self):
        self.assertSamePictures(record(self.folder / "second", BALL, ITERATIONS), self.files)

    @unittest.skipUnless(PROBE.is_file(), "no probe")
    def test_the_mouse_over_the_window_changes_nothing(self):
        self.assertSamePictures(record(self.folder / "mouse", BALL, ITERATIONS, mouse=10), self.files)


class RecordingsOfAVehicle(Visible):
    """Several, since a fault at the start does not show in each of them."""

    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        cls.recordings = [record(cls.folder / str(i), vehicle(), 5) for i in range(1, 5)]

    def test_none_is_empty(self):
        empty = []
        for files in self.recordings:
            for file in files:
                picture = Picture(file)
                colours = Counter(picture.colour(x, y) for y in range(HEIGHT) for x in range(WIDTH))
                if colours.most_common(1)[0][1] > 0.9 * WIDTH * HEIGHT:
                    empty.append(str(file.relative_to(self.folder)))
        self.assertEqual(empty, [])

    def test_all_are_the_same(self):
        for files in self.recordings[1:]:
            with self.subTest(recording=files[0].parents[1].name):
                # Where two parts of the vehicle touch, either of them may be drawn
                # last. That changes some pixels in about one of ten recordings.
                self.assertSamePictures(files, self.recordings[0], but_for=50)


class RecordingsOfTheGround(Visible):
    """The ground goes along with the camera, but what is painted on it has to stay where it is."""

    def ground(self, x, y):
        """Seen by the camera that goes round an object, here a ball that hangs at this place."""
        scene = json.loads(json.dumps(BALL))
        scene["yars"]["environment"] = {"gravitation": {"x": 0, "y": 0, "z": 0},
                                        "ground": {"visualisation": {"texture_name": "YARS/PlateFloor"}}}
        scene["yars"]["robots"][0]["body"]["sphere"][0]["pose"] = {"x": x, "y": y, "z": 2}
        still = {f"{which}{axis}": {"p": 1.0, "i": 0.0, "d": 0.0} for which in ("from", "lookAt") for axis in "XYZ"}
        scene["yars"]["screens"].update(cameras={"orbit": {"speed": 0.0, **still}}, followables={"followable_name": "ball"})
        scene["yars"]["screens"]["screen"].update(follow=True, camera={
            "position": {"x": x - 5, "y": y - 1, "z": 6}, "lookAt": {"x": x, "y": y, "z": 2}})
        # not the first picture: there the ground has not gone along yet
        return Picture(record(self.folder / f"ground {x} {y}", scene, 5)[-1])

    def test_it_repeats_after_the_length_of_its_picture(self):
        # The picture of these plates is 20 m long, more than one step of the ground without the scale of the material.
        here = self.ground(3, 2)
        for x, y in ((23, 2), (3, 22), (-17, 42)):
            with self.subTest(x=x, y=y):
                there = self.ground(x, y)
                other = sum(difference(here.colour(i, j), there.colour(i, j)) > 30 for j in range(HEIGHT) for i in range(WIDTH))
                self.assertLess(other, 0.005 * WIDTH * HEIGHT)
        moved = self.ground(8, 2)
        self.assertGreater(sum(difference(here.colour(i, j), moved.colour(i, j)) > 30 for j in range(HEIGHT) for i in range(WIDTH)), 0.02 * WIDTH * HEIGHT, "nothing is painted on it")


class RecordingsOfAGuide(Visible):
    """The arrow, the ring and the line of the element "guide", seen from above."""

    ARROW, RING, PATH = (255, 0, 0), (0, 255, 0), (0, 0, 255)

    def seen(self, name, guide):
        """For each of the three colours the middle of its pixels in m, x and y, and their number."""
        scene = json.loads(json.dumps(BALL))
        scene["yars"]["environment"] = {"gravitation": {"x": 0, "y": 0, "z": 0}}
        ball = scene["yars"]["robots"][0]
        ball["body"]["sphere"][0]["pose"] = {"x": 1, "y": 0, "z": 0.5}
        ball["guide"] = guide
        height = 10
        # Not quite straight down: such a camera has no way up, and its direction is rounded.
        scene["yars"]["screens"]["screen"]["camera"] = {"position": {"x": 0.9, "y": 0, "z": height}, "lookAt": {"x": 1, "y": 0, "z": 0}}
        picture = Picture(record(self.folder / name, scene, 5)[-1])
        metre = HEIGHT / 2 / math.tan(OPENING / 2) / height  # pixels; x points up in the picture, y to the left
        places = {colour: [] for colour in (self.ARROW, self.RING, self.PATH)}
        for y in range(HEIGHT):
            for x in range(WIDTH):
                for colour, found in places.items():
                    if difference(picture.colour(x, y), colour) < 60:
                        found.append((1 + (HEIGHT / 2 - y - 0.5) / metre, (WIDTH / 2 - x - 0.5) / metre))
        return [(sum(p[0] for p in f) / len(f), sum(p[1] for p in f) / len(f), len(f)) if f else (0, 0, 0) for f in places.values()]

    def guide(self, arrow=(1, 0), angle=0, **more):
        return {"size": 1.0, "arrow": {"x": arrow[0], "y": arrow[1], "colour": "#FF0000"}, "ring": {"angle": angle, "colour": "#00FF00"},
                "path": {"colour": "#0000FF", "width": 0.1, "waypoint": [{"x": 0, "y": -2}, {"x": 2, "y": -2}]}, **more}

    def test_they_are_where_they_belong(self):
        for i, (arrow, angle) in enumerate((((1, 0), 0), ((0, 1), 90), ((-1, 0), -90))):
            with self.subTest(arrow=arrow, angle=angle):
                a, r, p = self.seen(f"guide {i}", self.guide(arrow, angle))
                self.assertGreater(min(a[2], r[2], p[2]), 20)
                away = (a[0] - 1, a[1])  # from the ball to the middle of the arrow
                length = math.hypot(*away)
                self.assertGreater(length, 0.8)
                self.assertGreater((away[0] * arrow[0] + away[1] * arrow[1]) / length, 0.99)
                tip = (r[0] - 1, r[1])  # the ring is even, so its middle is pulled to where its tip is
                front = (math.cos(math.radians(angle)), math.sin(math.radians(angle)))
                self.assertGreater((tip[0] * front[0] + tip[1] * front[1]) / math.hypot(*tip), 0.9)
                self.assertAlmostEqual(p[0], 1, delta=0.1)
                self.assertAlmostEqual(p[1], -2, delta=0.1)

    def test_a_quicker_target_has_a_longer_arrow(self):
        slow, quick = (self.seen(f"speed {v}", self.guide((v, 0)))[0][2] for v in (0.5, 1.5))
        self.assertGreater(quick, 1.5 * slow)

    def test_it_can_be_switched_off(self):
        self.assertEqual([n for *_, n in self.seen("off", self.guide(visualise=False))], [0, 0, 0])


@unittest.skipUnless(PROBE.is_file(), "no probe")
class Viewing(Visible):

    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        cls.code, cls.said = run(cls.folder, BALL, close=3)
        drawn = cls.folder / "drawn.txt"
        cls.drawn = [float(line) for line in drawn.read_text().splitlines()] if drawn.exists() else []

    def test_it_does_not_draw_more_than_a_screen_shows(self):
        drawn = [time for time in self.drawn if 1 <= time <= 3]
        self.assertGreater(len(drawn), 10, self.said)
        self.assertLessEqual((len(drawn) - 1) / (drawn[-1] - drawn[0]), MAX_PICTURES_PER_SECOND * 1.02)

    def test_closing_the_window_ends_yars(self):
        self.assertEqual(self.code, 0, "still running" if self.code is None else self.said)


@unittest.skipUnless(PROBE.is_file(), "no probe")
class ClosingWhileAClientIsSilent(Visible):

    def test_it_ends_yars(self):
        data = json.loads((ROOT / "xml" / "braitenberg_controller_tcpip.json").read_text())
        with socket.socket() as free:  # a port that nobody uses
            free.bind(("127.0.0.1", 0))
            port = free.getsockname()[1]
        for parameter in data["yars"]["robots"][0]["controller"]["parameter"]:
            if parameter["name"] == "port":
                parameter["value"] = port
        connected = []

        def connect():
            for _ in range(100):
                try:
                    connected.append(socket.create_connection(("127.0.0.1", port)))
                    return
                except OSError:
                    time.sleep(0.1)

        client = threading.Thread(target=connect)
        client.start()
        try:
            code, said = run(self.folder, data, close=3)
        finally:
            client.join()
            for connection in connected:
                connection.close()
        self.assertEqual(len(connected), 1, said)
        self.assertEqual(code, 0, "still running" if code is None else said)
        self.assertIn("closed while a controller waited", said)


if __name__ == "__main__":
    unittest.main()
