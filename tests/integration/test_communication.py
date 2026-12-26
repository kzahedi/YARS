#!/usr/bin/env python3
"""Talks to a real YARS over TCP and over the named pipe, one YARS at a time.

  python3 tests/integration/test_communication.py

The program is taken from YARS_BIN, otherwise from build/bin/yars. Without it the
tests are skipped.
"""

import copy
import json
import os
import queue
import re
import select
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

    def __init__(self, robot):
        self._folder = tempfile.TemporaryDirectory()
        self.folder = Path(self._folder.name)
        file = self.folder / "robot.json"
        file.write_text(json.dumps(robot))
        (self.folder / "lib").symlink_to(YARS.parents[1] / "lib")  # YARS looks for its controllers here
        self.output = []
        self._ports = queue.Queue()
        self.process = subprocess.Popen(
            [str(YARS), "--xml", str(file), "--nogui"],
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


if __name__ == "__main__":
    unittest.main()
