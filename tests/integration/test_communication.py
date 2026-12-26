#!/usr/bin/env python3
"""Talks to a real YARS over TCP and over the named pipe, one YARS at a time.

  python3 tests/integration/test_communication.py

The program is taken from YARS_BIN, otherwise from build/bin/yars. Without it the
tests are skipped.
"""

import copy
import json
import math
import os
import queue
import re
import select
import shutil
import signal
import socket
import struct
import subprocess
import tempfile
import threading
import time
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
YARS = Path(os.environ.get("YARS_BIN", ROOT / "build" / "bin" / "yars")).resolve()
TCP = ROOT / "xml" / "braitenberg_controller_tcpip.json"
PIPE = ROOT / "xml" / "braitenberg_controller_named_pipe.json"
MUSCLE = ROOT / "xml" / "muscle_tcpip.json"
HUMANOID = ROOT / "xml" / "humanoid.json"

PORT = re.compile(r"--> port (\d+) opened")  # said once for each start of the robots
TIMEOUT = 10


def text(s):
    return b"s" + struct.pack("<i", len(s)) + s.encode()


def integer(i):
    return b"i" + struct.pack("<i", i)


def doubles(values):
    return b"D" + struct.pack(f"<i{len(values)}d", len(values), *values)


class Client:
    """What a client can say, whatever carries it. The heirs know how to send and how to receive n bytes."""

    def label(self, expected):
        got = self.receive(1)
        if got != expected:
            raise AssertionError(f"awaited {expected}, received {got}")

    def text(self):
        self.label(b"s")
        return self.receive(struct.unpack("<i", self.receive(4))[0]).decode()

    def get(self):
        self.send(text("GET SOLVER ITERATIONS"))
        self.label(b"i")
        return struct.unpack("<i", self.receive(4))[0]

    def set(self, iterations):
        self.send(text("SET SOLVER ITERATIONS") + integer(iterations))

    def sensors(self):
        self.send(text("SENSORS"))
        self.label(b"D")
        n = struct.unpack("<i", self.receive(4))[0]
        return self.receive(8 * n)

    def values(self, command):
        self.send(text(command))
        self.label(b"D")
        n = struct.unpack("<i", self.receive(4))[0]
        return list(struct.unpack(f"<{n}d", self.receive(8 * n)))

    def move(self, *motors):
        self.send(text("ACTUATORS") + doubles(motors))

    def configuration(self):
        self.send(text("CONFIGURATION"))
        lines = [self.text()]
        while lines[-1] != "END CONFIGURATION":
            lines.append(self.text())
        return lines


class Tcp(Client):
    def __init__(self, port):
        end = time.monotonic() + TIMEOUT
        while True:
            try:
                self.socket = socket.create_connection(("127.0.0.1", port), timeout=TIMEOUT)
                return
            except ConnectionRefusedError:  # it says the number a moment before it listens
                if time.monotonic() > end:
                    raise
                time.sleep(0.01)

    def send(self, data):
        self.socket.sendall(data)

    def receive(self, n):
        data = b""
        while len(data) < n:
            more = self.socket.recv(n - len(data))
            if not more:
                raise ConnectionError("YARS closed the connection")
            data += more
        return data

    def close(self):
        self.socket.close()


class Pipe(Client):
    def __init__(self, folder):
        self.into = os.open(folder / "yars-pipe-in", os.O_RDWR)
        self.out = os.open(folder / "yars-pipe-out", os.O_RDWR)

    def send(self, data):
        os.write(self.into, data)

    def receive(self, n):
        data = b""
        while len(data) < n:
            if not select.select([self.out], [], [], TIMEOUT)[0]:
                raise ConnectionError("no answer through the pipe")
            data += os.read(self.out, n - len(data))
        return data

    def close(self):
        os.close(self.into)
        os.close(self.out)


class Yars:
    """A YARS that works on a copy of a robot file, in a folder of its own."""

    def __init__(self, robot, files=None):
        """files: how many files it may have open at the same time."""
        self._folder = tempfile.TemporaryDirectory()
        self.folder = Path(self._folder.name)
        file = self.folder / "robot.json"
        file.write_text(json.dumps(robot))
        (self.folder / "lib").symlink_to(YARS.parents[1] / "lib")  # YARS looks for its controllers here
        self.output = []
        self._ports = queue.Queue()
        limit = ["/bin/sh", "-c", f'ulimit -n {files}; exec "$0" "$@"'] if files else []
        self.process = subprocess.Popen(
            [*limit, str(YARS), "--xml", str(file), "--nogui"],
            cwd=self.folder, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        self._reader = threading.Thread(target=self._read, daemon=True)
        self._reader.start()
        self.clients = []

    def _read(self):
        for line in self.process.stdout:
            self.output.append(line)
            m = PORT.search(line)
            if m:
                self._ports.put(int(m[1]))
        self._ports.put(None)

    def connect(self):
        port = self._ports.get(timeout=TIMEOUT)
        if port is None:
            raise AssertionError("YARS stopped:\n" + "".join(self.output))
        self.clients.append(Tcp(port))
        return self.clients[-1]

    def connect_pipe(self):
        end = time.monotonic() + TIMEOUT
        # the second pipe is the last thing YARS creates before it waits for commands
        while not (self.folder / "yars-pipe-out").exists():
            if time.monotonic() > end:
                raise AssertionError("no pipe:\n" + "".join(self.output))
            time.sleep(0.01)
        self.clients.append(Pipe(self.folder))
        return self.clients[-1]

    def restart(self, client, motors):
        """RESET is carried out with the next step, then YARS waits for a new client."""
        client.send(text("RESET"))
        client.move(*motors)
        client.close()
        return self.connect()

    def end(self):
        """The exit code and everything YARS has said."""
        code = self.process.wait(TIMEOUT)
        self._reader.join(TIMEOUT)
        return code, "".join(self.output)

    def __enter__(self):
        return self

    def __exit__(self, *_):
        for client in self.clients:
            client.close()
        if self.process.poll() is None:
            self.process.kill()
            self.process.wait()
        self._reader.join(TIMEOUT)
        self.process.stdout.close()
        self._folder.cleanup()


def robot(file, iterations):
    """The robot file with this number of solver iterations; None: it says nothing."""
    data = json.loads(file.read_text())
    simulator = data["yars"]["simulator"]
    simulator.pop("solver", None)
    simulator.pop("solver_iterations", None)
    if iterations is not None:
        simulator["solver_iterations"] = iterations
    return data


def as_fast_as_the_physics(data):
    for r in data["yars"]["robots"]:
        r = r.get("robot", r)
        r["controller"]["frequency"] = data["yars"]["simulator"]["frequency"]
    return data


def with_noise(data):
    """White noise on the first sensor."""
    r = data["yars"]["robots"][0]
    r.get("robot", r)["sensors"][0]["noise"] = {
        "module": "white", "parameter": [{"name": "sigma", "value": 0.1}, {"name": "mean", "value": 0}]}
    return data


def twice(data):
    """The same robot a second time, a metre beside the first; all its names get a "2" at the end."""
    first = data["yars"]["robots"][0]
    names = set()

    def collect(node):
        if isinstance(node, dict):
            if isinstance(node.get("name"), str) and "value" not in node:  # not those of parameters
                names.add(node["name"])
            for child in node.values():
                collect(child)
        elif isinstance(node, list):
            for child in node:
                collect(child)

    def rename(node):
        if isinstance(node, dict):
            return {key: rename(child) for key, child in node.items()}
        if isinstance(node, list):
            return [rename(child) for child in node]
        return node + "2" if node in names else node

    collect(first)
    second = rename(copy.deepcopy(first))
    second["pose"]["x"] += 1
    data["yars"]["robots"] = [first, second]
    return data


def drive(client, steps=30):
    """Everything the robot reports while it drives a curve, to the last bit."""
    reports = []
    for _ in range(steps):
        reports.append(client.sensors())
        client.move(0.6, 0.2)
    return reports


@unittest.skipUnless(YARS.is_file(), "no YARS program")
class SolverIterations(unittest.TestCase):

    def test_get_gives_the_number_of_the_file(self):
        for iterations, expected in ((250, 250), (None, 10)):
            with self.subTest(file=iterations), Yars(robot(TCP, iterations)) as yars:
                self.assertEqual(yars.connect().get(), expected)

    def test_get_gives_what_was_set(self):
        with Yars(robot(TCP, 10)) as yars:
            client = yars.connect()
            for iterations in (250, 1, 10000, 20):
                client.set(iterations)
                self.assertEqual(client.get(), iterations)
            client.move(0, 0)
            self.assertEqual(client.get(), 20)

    def test_set_reaches_the_solver_with_the_next_physics_step(self):
        def run(iterations, change=None):
            with Yars(robot(TCP, iterations)) as yars:
                client = yars.connect()
                before = drive(client, 10)
                if change:
                    client.set(change)
                same = client.sensors()  # nothing moves until the motors get their values
                client.move(0.6, 0.2)
                return before + [same], client.sensors()

        before, after = run(5)
        changed_before, changed_after = run(5, change=250)
        self.assertEqual(changed_before, before)
        self.assertNotEqual(changed_after, after)
        self.assertEqual(run(5, change=5), (before, after))

    def test_set_then_reset_is_the_same_as_the_number_in_the_file(self):
        def run(iterations, change=None):
            with Yars(robot(TCP, iterations)) as yars:
                client = yars.connect()
                if change:
                    client.set(change)
                return drive(yars.restart(client, (0, 0)))

        few, many = run(5), run(250)
        self.assertNotEqual(few, many)
        self.assertEqual(run(5, change=250), many)
        self.assertEqual(run(250, change=5), few)

    def test_it_stays_after_a_reset_and_for_the_next_client(self):
        with Yars(robot(TCP, 10)) as yars:
            client = yars.connect()
            client.set(250)
            for _ in range(2):
                client = yars.restart(client, (0, 0))
                self.assertEqual(client.get(), 250)

    def test_set_together_with_reset(self):
        with Yars(robot(TCP, 10)) as yars:
            client = yars.connect()
            client.send(text("RESET"))
            client.set(250)
            client.move(0, 0)
            client.close()
            self.assertEqual(yars.connect().get(), 250)

    def test_a_number_that_is_not_allowed_ends_yars(self):
        for iterations in (0, -1, 10001):
            with self.subTest(iterations=iterations), Yars(robot(TCP, 10)) as yars:
                yars.connect().set(iterations)
                code, said = yars.end()
                self.assertNotEqual(code, 0)
                self.assertRegex(said, rf"SET SOLVER ITERATIONS.*from 1 to 10000.*received {iterations}\b")

    def test_an_unknown_command_still_ends_yars(self):
        with Yars(robot(TCP, 10)) as yars:
            yars.connect().send(text("SOLVER ITERATIONS"))
            code, said = yars.end()
            self.assertNotEqual(code, 0)
            self.assertIn('unknown command "SOLVER ITERATIONS"', said)

    def test_the_configuration_says_nothing_about_it(self):
        with Yars(robot(TCP, 10)) as yars:
            client = yars.connect()
            before = client.configuration()
            client.set(250)
            self.assertEqual(client.configuration(), before)
            self.assertEqual(before[:7], [
                "BEGIN CONFIGURATION", "BEGIN DATA TYPES", "INTEGER 4 bytes, little endian",
                "DOUBLE 8 bytes, little endian", "END DATA TYPES", "BEGIN ROBOT DATA",
                "NAME TCP/IP communication"])
            self.assertEqual(before[-2:], ["END ROBOT DATA", "END CONFIGURATION"])
            self.assertNotIn("SOLVER", "".join(before).upper())

    def test_it_belongs_to_the_simulation_and_the_last_one_decides(self):
        with Yars(twice(robot(TCP, 10))) as yars:
            first, second = yars.connect(), yars.connect()  # YARS asks them one after the other
            first.set(250)
            first.move(0, 0)
            self.assertEqual(second.get(), 250)
            second.set(40)
            second.move(0, 0)
            self.assertEqual(first.get(), 40)
            first.move(0, 0)
            second.move(0, 0)  # says nothing about it, so nothing changes
            self.assertEqual(first.get(), 40)


@unittest.skipUnless(YARS.is_file(), "no YARS program")
class SolverIterationsOverThePipe(unittest.TestCase):

    def test_get_and_set(self):
        with Yars(robot(PIPE, 30)) as yars:
            client = yars.connect_pipe()
            self.assertEqual(client.get(), 30)
            client.set(250)
            self.assertEqual(client.get(), 250)
            client.move(0, 0)
            self.assertEqual(client.get(), 250)

    def test_set_reaches_the_solver(self):
        def run(change):
            with Yars(robot(PIPE, 5)) as yars:
                client = yars.connect_pipe()
                client.set(change)
                return drive(client, 10)

        self.assertEqual(run(5), run(5))
        self.assertNotEqual(run(5), run(250))

    def test_a_number_that_is_not_allowed_ends_yars(self):
        for iterations in (0, -1):
            with self.subTest(iterations=iterations), Yars(robot(PIPE, 10)) as yars:
                yars.connect_pipe().set(iterations)
                code, said = yars.end()
                self.assertNotEqual(code, 0)
                self.assertRegex(said, rf"SET SOLVER ITERATIONS.*from 1 to 10000.*received {iterations}\b")


@unittest.skipUnless(YARS.is_file(), "no YARS program")
class Guide(unittest.TestCase):
    """The wanted movement: from the robot file, from the client, and back again."""

    TARGET, WAY = [0.4, -0.2, 30.0], [0.0, 0.0, 1.0, 0.5, 2.0, 0.0]

    def each(self):
        for file, connect in ((TCP, Yars.connect), (PIPE, Yars.connect_pipe)):
            yield file, connect

    def guided(self, file):
        data = robot(file, 10)
        data["yars"]["robots"][0]["guide"] = {
            "arrow": {"x": 0.1, "y": 0.2}, "ring": {"angle": -15},
            "path": {"waypoint": [{"x": 1, "y": 2}, {"x": 3, "y": 4}]}}
        return data

    def test_nothing_is_wanted_without_the_element(self):
        for file, connect in self.each():
            with self.subTest(over=file.stem), Yars(robot(file, 10)) as yars:
                client = connect(yars)
                self.assertEqual((client.values("GET TARGET"), client.values("GET PATH")), ([], []))

    def test_the_client_reads_what_the_file_says_and_what_was_set(self):
        for file, connect in self.each():
            with self.subTest(over=file.stem), Yars(self.guided(file)) as yars:
                client = connect(yars)
                self.assertEqual(client.values("GET TARGET"), [0.1, 0.2, -15])
                self.assertEqual(client.values("GET PATH"), [1, 2, 3, 4])
                client.send(text("SET TARGET") + doubles(self.TARGET))
                self.assertEqual(client.values("GET TARGET"), self.TARGET)
                self.assertEqual(client.values("GET PATH"), [1, 2, 3, 4])
                client.send(text("SET PATH") + doubles(self.WAY))
                client.move(0, 0)
                self.assertEqual(client.values("GET TARGET"), self.TARGET)
                self.assertEqual(client.values("GET PATH"), self.WAY)
                client.send(text("SET TARGET") + doubles([]) + text("SET PATH") + doubles([]))
                client.move(0, 0)
                self.assertEqual((client.values("GET TARGET"), client.values("GET PATH")), ([], []))

    def test_a_reset_brings_back_what_the_file_says(self):
        with Yars(self.guided(TCP)) as yars:
            client = yars.connect()
            client.send(text("SET TARGET") + doubles(self.TARGET) + text("SET PATH") + doubles([]))
            client = yars.restart(client, (0, 0))
            self.assertEqual(client.values("GET TARGET"), [0.1, 0.2, -15])
            self.assertEqual(client.values("GET PATH"), [1, 2, 3, 4])

    def test_each_robot_has_its_own(self):
        with Yars(twice(robot(TCP, 10))) as yars:
            first, second = yars.connect(), yars.connect()
            first.send(text("SET TARGET") + doubles(self.TARGET))
            first.move(0, 0)
            self.assertEqual(second.values("GET TARGET"), [])
            second.move(0, 0)
            self.assertEqual(first.values("GET TARGET"), self.TARGET)

    def test_the_physics_is_the_same(self):
        def run(data):
            with Yars(robot(TCP, 10)) as yars:
                client = yars.connect()
                client.send(data)
                return drive(client)

        self.assertEqual(run(text("SET TARGET") + doubles(self.TARGET) + text("SET PATH") + doubles(self.WAY)), run(b""))

    def test_values_that_are_not_allowed_end_yars(self):
        nan = float("nan")
        cases = [("SET TARGET", v) for v in ([1.0], [1.0, 2.0, 3.0, 4.0], [1.0, nan, 0.0])]
        cases += [("SET PATH", v) for v in ([1.0, 2.0], [1.0, 2.0, 3.0], [0.0, 0.0, nan, 1.0], [0.0] * 20002)]
        for file, connect in self.each():
            for command, values in cases:
                with self.subTest(command, values=values[:4], over=file.stem), Yars(robot(file, 10)) as yars:
                    client = connect(yars)
                    threading.Thread(target=client.send, args=(text(command) + doubles(values),), daemon=True).start()
                    code, said = yars.end()
                    self.assertNotEqual(code, 0)
                    self.assertRegex(said, rf'"{command}" takes .*received {len(values)} values')

    def test_an_object_that_does_not_exist_is_named(self):
        data = robot(TCP, 10)
        data["yars"]["robots"][0]["guide"] = {"object_name": "nose"}
        with Yars(data) as yars:
            code, said = yars.end()
            self.assertNotEqual(code, 0)
            self.assertIn('guide: object is "nose"', said)


def processor_seconds(process):
    time_used = subprocess.run(["ps", "-o", "time=", "-p", str(process.pid)], capture_output=True, text=True).stdout
    seconds = 0
    for part in time_used.strip().replace("-", ":").split(":"):
        seconds = 60 * seconds + float(part)
    return seconds


@unittest.skipUnless(YARS.is_file(), "no YARS program")
class Mistakes(unittest.TestCase):
    """Whatever a client does wrong, YARS ends with a message or waits without work."""

    def ends(self, yars, words):
        code, said = yars.end()
        self.assertEqual(code, 255)
        self.assertRegex(said, "(?i)" + words)

    def test_a_wrong_type(self):
        cases = {
            "a number, no command": (integer(5), "awaited <string value> 's' but received <integer value> 'i'"),
            "a text, no motors": (text("ACTUATORS") + text("SENSORS"), "awaited <double vector> 'D' but received <string"),
            "one double, no motors": (text("ACTUATORS") + b"d" + bytes(8), "awaited <double vector> 'D' but received <double value>"),
            "a double, no integer": (text("SET SOLVER ITERATIONS") + b"d" + bytes(8), "awaited <integer value> 'i' but received <double"),
            "not a type": (b"\x07", "awaited <string value> 's' but received <unknown \"7\">"),
        }
        for name, (data, words) in cases.items():
            for robot_file in (TCP, PIPE):
                with self.subTest(name, over=robot_file.stem), Yars(robot(robot_file, 10)) as yars:
                    client = yars.connect() if robot_file is TCP else yars.connect_pipe()
                    client.send(data)
                    self.ends(yars, words)

    def test_an_impossible_length(self):
        for robot_file in (TCP, PIPE):
            with self.subTest(over=robot_file.stem), Yars(robot(robot_file, 10)) as yars:
                client = yars.connect() if robot_file is TCP else yars.connect_pipe()
                client.send(b"s" + struct.pack("<i", -1))
                self.ends(yars, "impossible length -1")

    def test_a_client_that_goes_away(self):
        motors = text("ACTUATORS") + doubles([0, 0])
        for name, data in {"without a word": b"", "after a step": motors, "within the length": text("SENSORS")[:3],
                           "within a text": text("SENSORS")[:-1], "within the motors": motors[:-1]}.items():
            with self.subTest(name), Yars(robot(TCP, 10)) as yars:
                client = yars.connect()
                client.send(data)
                client.close()
                self.ends(yars, "the client is gone without RESET or QUIT")

    def test_a_client_that_goes_away_in_the_middle_of_an_answer(self):
        with Yars(robot(TCP, 10)) as yars:
            client = yars.connect()
            client.send(1000 * text("CONFIGURATION"))
            client.receive(1000)
            client.socket.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))  # at once
            client.close()
            self.ends(yars, "the client is gone without RESET or QUIT")

    def test_half_a_message_costs_no_work(self):
        for robot_file in (TCP, PIPE):
            with self.subTest(over=robot_file.stem), Yars(robot(robot_file, 10)) as yars:
                client = yars.connect() if robot_file is TCP else yars.connect_pipe()
                before = client.sensors()
                message = text("ACTUATORS") + doubles([0.6, 0.2])
                client.send(message[:-3])
                time.sleep(0.2)
                start = processor_seconds(yars.process)
                time.sleep(1)
                self.assertLess(processor_seconds(yars.process) - start, 0.2)
                client.send(message[-3:])
                self.assertNotEqual(client.sensors(), before)

    def test_a_message_byte_by_byte(self):
        with Yars(robot(TCP, 10)) as yars:
            client = yars.connect()
            for byte in text("ACTUATORS") + doubles([0.6, 0.2]) + text("SENSORS"):
                client.send(bytes([byte]))
            client.label(b"D")

    def test_missing_motors_stay_as_they_were(self):
        def run(*second):
            with Yars(robot(TCP, 10)) as yars:
                client = yars.connect()
                client.move(0.6, 0.2)
                client.move(*second)
                return client.sensors()

        self.assertEqual(run(), run(0.6, 0.2))
        self.assertEqual(run(0.1), run(0.1, 0.2))
        self.assertEqual(run(0.1, 0.3, 5), run(0.1, 0.3))


def as_it_is(data):
    return data


SPEEDS = (as_it_is, as_fast_as_the_physics)  # a controller that is slower than the physics, and one that is as fast


@unittest.skipUnless(YARS.is_file(), "no YARS program")
class ResetAndQuit(unittest.TestCase):

    def test_reset(self):
        """All ways of older and newer clients give the same."""
        reset = text("RESET") + text("ACTUATORS") + doubles([0, 0])
        for change in SPEEDS:
            ways = {}
            for name, more in {"close": b"", "motors twice": text("ACTUATORS") + doubles([0, 0])}.items():
                with self.subTest(change.__name__, way=name), Yars(change(robot(TCP, 10))) as yars:
                    client = yars.connect()
                    drive(client, 10)
                    client.send(reset + more)
                    client.close()
                    ways[name] = drive(yars.connect())
            self.assertEqual(ways["close"], ways["motors twice"])

    def test_a_client_that_talks_on_after_reset(self):
        with Yars(as_fast_as_the_physics(robot(TCP, 10))) as yars:
            client = yars.connect()
            client.send(text("RESET"))
            client.move(0, 0)
            client.sensors()
            time.sleep(1.5)  # it may take its time
            client.sensors()
            client.move(0, 0)
            client.close()
            yars.connect().sensors()

    def test_quit(self):
        """The first way is that of a client that waits for the end without closing its connection."""
        for change in SPEEDS:
            for more in (b"", text("ACTUATORS") + doubles([0, 0]), text("QUIT")):
                with self.subTest(change.__name__, more=more), Yars(change(robot(TCP, 10))) as yars:
                    client = yars.connect()
                    client.move(0, 0)
                    client.send(text("QUIT") + more)
                    self.assertEqual(yars.end()[0], 0)

    def test_quit_and_close(self):
        for change in SPEEDS:
            with self.subTest(change.__name__), Yars(change(robot(TCP, 10))) as yars:
                client = yars.connect()
                client.send(text("QUIT"))
                client.close()
                self.assertEqual(yars.end()[0], 0)

    def test_quit_over_the_pipe(self):
        for change in SPEEDS:
            with self.subTest(change.__name__), Yars(change(robot(PIPE, 10))) as yars:
                yars.connect_pipe().send(text("QUIT"))
                self.assertEqual(yars.end()[0], 0)

    def test_many_resets(self):
        """Always a new port, and nothing is left open."""
        with Yars(robot(TCP, 10), files=64) as yars:
            client = yars.connect()
            ports = [client.socket.getpeername()[1]]
            for _ in range(100):
                client = yars.restart(client, (0, 0))
                ports.append(client.socket.getpeername()[1])
            self.assertEqual(ports, sorted(set(ports)))


@unittest.skipUnless(YARS.is_file(), "no YARS program")
class RandomSeed(unittest.TestCase):

    def runs(self, robot_file, seeds):
        """What the robot reports after a reset with each of these seeds; None: none is sent."""
        found = []
        with Yars(with_noise(robot(robot_file, 10))) as yars:
            client = yars.connect()
            for seed in seeds:
                if seed is not None:
                    client.send(text("RANDOM SEED") + integer(seed))
                # twice with a step at rest, so that nothing of the movement before is left
                client = yars.restart(client, (0, 0))
                client.move(0, 0)
                client = yars.restart(client, (0, 0))
                found.append(drive(client, 5))
        return found

    def test_the_same_seed_gives_the_same_noise(self):
        a, b, c = self.runs(TCP, (7, 8, 7))
        self.assertEqual(a, c)
        self.assertNotEqual(a, b)
        self.assertEqual(self.runs(TCP, (7,)), [a])

    def test_it_stays_until_the_next_one(self):
        a, b = self.runs(TCP, (7, None))
        self.assertEqual(a, b)

    def test_without_it_each_start_has_new_noise(self):
        a, b = self.runs(TCP, (None, None))
        self.assertNotEqual(a, b)

    def test_it_changes_nothing_before_the_reset(self):
        def run(data):
            with Yars(with_noise(robot(TCP, 10))) as yars:
                client = yars.connect()
                client.send(data)
                return drive(client, 5)

        self.assertEqual(run(b""), run(text("RANDOM SEED") + integer(7)))

    def test_a_seed_that_is_not_allowed_ends_yars(self):
        for robot_file in (TCP, PIPE):
            with self.subTest(over=robot_file.stem), Yars(robot(robot_file, 10)) as yars:
                client = yars.connect() if robot_file is TCP else yars.connect_pipe()
                client.send(text("RANDOM SEED") + integer(-1))
                code, said = yars.end()
                self.assertEqual(code, 255)
                self.assertRegex(said, "RANDOM SEED.*from 0 on.*received -1")


@unittest.skipUnless(YARS.is_file(), "no YARS program")
class Configuration(unittest.TestCase):

    def test_each_string_says_one_thing(self):
        first_words = ("BEGIN ", "END ", "INTEGER ", "DOUBLE ", "NAME ", "DIMENSION ", "INTERNAL DOMAIN ", "EXTERNAL DOMAIN ")
        for file in (TCP, MUSCLE):
            with self.subTest(file=file.stem), Yars(robot(file, 10)) as yars:
                lines = yars.connect().configuration()
                for line in lines:
                    self.assertEqual(len(re.findall("INTERNAL DOMAIN|EXTERNAL DOMAIN|DIMENSION|NAME", line)[1:]), 0, line)
                    self.assertTrue(line.startswith(first_words), line)
                internal, external = (sum(l.startswith(w) for l in lines) for w in first_words[-2:])
                self.assertEqual(internal, external)
                self.assertGreater(internal, 0)


@unittest.skipUnless(YARS.is_file(), "no YARS program")
class ClientsThatComeWithYars(unittest.TestCase):
    """They connect again after a reset, and report what this test reads itself."""

    def expected(self, change):
        """Three times the same: a reset, and then ten steps."""
        runs = []
        with Yars(change(robot(TCP, 10))) as yars:
            client = yars.connect()
            for run in range(3):
                client = yars.restart(client, (0, 0))
                client.sensors()
                for _ in range(10):
                    client.move(0.6, 0.2)
                    data = client.sensors()
                    runs.append((run, struct.unpack(f"<{len(data) // 8}d", data)))
        return runs

    def check(self, said, change):
        lines = [line.split() for line in said.splitlines() if re.match(r"client \d:", line)]
        got = [(int(w[1][0]), tuple(map(float.fromhex, w[2:]))) for w in lines]
        for ours, theirs in zip(self.expected(change), got):
            self.assertEqual(ours, theirs)
        self.assertEqual(len(got), 30, said)
        self.assertIn("client end", said)

    def run_with(self, command):
        """command: from the folder and the robot file to the command that starts the client, which starts YARS."""
        for change in SPEEDS:
            with self.subTest(change.__name__), tempfile.TemporaryDirectory() as folder:
                folder = Path(folder)
                (folder / "lib").symlink_to(YARS.parents[1] / "lib")
                file = folder / "robot.json"
                file.write_text(json.dumps(change(robot(TCP, 10))))
                self.check(self.run_client(command(folder, file), folder), change)

    def run_client(self, command, folder):
        client = subprocess.Popen(command, cwd=folder, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                                  stderr=subprocess.STDOUT, text=True, start_new_session=True)
        try:
            said = client.communicate(timeout=3 * TIMEOUT)[0]
        except subprocess.TimeoutExpired:
            os.killpg(client.pid, signal.SIGKILL)  # also the YARS that it has started
            said = client.communicate()[0]
            self.fail(f"the client does not end:\n{said}")
        self.assertEqual(client.returncode, 0, said)
        return said

    def test_cpp(self):
        program = YARS.parent / "cpp_client_tcp"
        if not program.is_file():
            self.skipTest("the C++ client was not built")
        self.run_with(lambda folder, file: [program, folder, f"--xml {file} --nogui", f"{YARS.parent}/"])

    def test_pipe(self):
        program = YARS.parent / "cpp_client_pipe"
        if not program.is_file():
            self.skipTest("the C++ client was not built")
        for change in SPEEDS:
            with self.subTest(change.__name__), Yars(change(robot(PIPE, 10))) as yars:
                yars.connect_pipe()  # only to wait until the pipes are there
                self.check(self.run_client([program, "yars-pipe"], yars.folder), change)
                self.assertEqual(yars.end()[0], 0)

    def test_java(self):
        if not shutil.which("javac") or subprocess.run(["javac", "-version"], capture_output=True).returncode:
            self.skipTest("no Java")
        sources = [*(ROOT / "contrib" / "javaClientCom").glob("*.java"), ROOT / "tests" / "integration" / "java" / "Drive.java"]
        with tempfile.TemporaryDirectory() as classes:
            subprocess.run(["javac", "-nowarn", "-d", classes, *sources], check=True, capture_output=True)
            self.run_with(lambda folder, file: ["java", "-cp", classes, "Drive", YARS, "--xml", file, "--nogui"])


@unittest.skipUnless(YARS.is_file(), "no YARS program")
class Humanoid(unittest.TestCase):
    """xml/humanoid.json, as docs/Humanoid.md describes it."""

    def after(self, seconds, spring):
        """Height of the pelvis in m and the largest angle in rad."""
        whole = json.loads(HUMANOID.read_text())
        ranges = [axis["deflection"] for joint in whole["yars"]["robots"][0]["actuators"] for axis in joint["rotational"].values()]
        full = [math.radians(max(-r["min"], r["max"])) for r in ranges]  # rad at a reported 1
        self.assertEqual(len(full), 31)
        with Yars(whole) as yars:
            client = yars.connect()
            for _ in range(round(seconds * 50)):
                sensors = struct.unpack("<45d", client.sensors())
                client.move(*(max(-1.0, min(1.0, -spring * a * f)) for a, f in zip(sensors, full)))
            return sensors[35], max(abs(a * f) for a, f in zip(sensors, full))

    def test_a_spring_in_each_joint_lets_it_stand(self):
        height, angle = self.after(10, 8)
        self.assertAlmostEqual(height, 1.015, delta=0.005)
        self.assertLess(angle, math.radians(1))

    def test_without_torques_it_collapses(self):
        height, _ = self.after(4, 0)
        self.assertLess(height, 0.5)


if __name__ == "__main__":
    unittest.main()
