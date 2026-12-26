# Talking to a running YARS

A program outside of YARS (a client) can read the sensors of a robot, move
its motors and change some settings while the simulation runs. There are two
ways: over TCP and over a named pipe. The commands and their encoding are
the same.

The robot needs one of these controllers in its file:

```json
"controller": {
  "frequency": 10,
  "module": "TCPIP",
  "parameter": [ { "name": "port", "value": 9500 } ]
}
```

| Module      | Parameter | Default     | Meaning |
|-------------|-----------|-------------|---------|
| `TCPIP`     | `port`    | `4500`      | the first port to try; if it is taken, the next free one is used |
| `NamedPipe` | `name`    | `yars-pipe` | the names of the two pipes begin with it |

Both print what is said if the parameter `debug` is true.

## Connecting

**TCP.** YARS listens on all network addresses and takes one client per
robot. It prints the port and then waits for the client:

```
solver iterations 10
  --> port 9500 opened
opened port 9500
```

- `solver iterations N` is the number in use at the start. A client learns
  from this line that `SET SOLVER ITERATIONS` and `GET SOLVER ITERATIONS`
  exist. An older YARS does not print it, and ends if it receives them.
- Read the port from `--> port N opened`. YARS listens when it says so. An
  older one said it a moment before, so try again if the connection is
  refused. The line `opened port N` comes only after a client has connected.
- With several robots YARS opens the ports one after the other: the second
  one after a client has connected to the first.

If the client goes away without `RESET` or `QUIT`, YARS ends with a message
and exit code 255. While no client is connected, at the start and after a
`RESET`, YARS waits for one without limit. A program that starts YARS should
end it if it does not need it any more.

**Named pipe.** YARS creates `yars-pipe-in` and `yars-pipe-out` in the
folder in which it was started. The client writes into `-in` and reads from
`-out`. YARS cannot notice there that a client is gone, and waits for the next
command.

## Encoding

Every value begins with one letter for its type. All numbers are little
endian.

| Type              | Letter | What follows |
|-------------------|--------|--------------|
| string            | `s`    | length in bytes (4 byte integer), then the bytes, without a zero at the end |
| integer           | `i`    | 4 bytes, signed |
| double            | `d`    | 8 bytes, IEEE 754 |
| vector of integers| `I`    | number of values (4 byte integer), then 4 bytes each |
| vector of doubles | `D`    | number of values (4 byte integer), then 8 bytes each |

The string `RESET` is `73 05 00 00 00 52 45 53 45 54`, the integer 250 is
`69 fa 00 00 00`.

The type must be the one YARS waits for. Otherwise YARS says what it awaited
and what it received, and ends with exit code 255. The same happens with a
negative length. If only a part of a message has arrived, YARS waits for the
rest.

## When YARS listens

YARS does some physics steps, then it asks the client. Their number is
`simulator.frequency` divided by `controller.frequency`, for example
100 / 10 = 10. It then answers and carries out commands, in any number and
order, until `ACTUATORS` comes. Nothing moves in the meantime.

The first physics steps are done **before** the first command is read: in
the example, 10 steps.

## Commands

A command is a string. Capital letters matter.

| Command                 | Then send         | Answer            | Takes effect |
|-------------------------|-------------------|-------------------|--------------|
| `CONFIGURATION`         |                   | strings, see below|              |
| `SENSORS`               |                   | vector of doubles |              |
| `ACTUATORS`             | vector of doubles | none              | at once: YARS goes on with the next physics steps |
| `SET SOLVER ITERATIONS` | one integer       | none              | from the next physics step on |
| `GET SOLVER ITERATIONS` |                   | one integer       |              |
| `SET TARGET`            | vector of doubles | none              | at once, in the window |
| `GET TARGET`            |                   | vector of doubles |              |
| `SET PATH`              | vector of doubles | none              | at once, in the window |
| `GET PATH`              |                   | vector of doubles |              |
| `RANDOM SEED`           | one integer       | none              | with the next `RESET` |
| `MESSAGE` (TCP only)    | string            | none              | shown in the window |
| `RESET`                 |                   | none              | after the next physics step, see below |
| `QUIT`                  |                   | none              | after the next physics step, see below |

An unknown command ends YARS with a message.

### SENSORS and ACTUATORS

One value for each dimension, in the order of `CONFIGURATION`. The values
are in the external domain. The vector for `ACTUATORS` should have as many
values as the robot has active motor dimensions. Motors without a value keep
the one they had, values that are too many do nothing.

### SET and GET SOLVER ITERATIONS

The solver iterations say how often the solver goes over all joints and
contacts within one physics step. It is a number, not a frequency. More
iterations make joints and contacts more exact and the simulation slower.
In the robot file it is `simulator.solver.iterations`, see
[JSON_Format.md](JSON_Format.md).

- Allowed are whole numbers from 1 to 10000. Any other integer ends YARS
  with a message.
- `GET` gives the number in use, right after `SET` already the new one.
- The number stays after `RESET` and for clients that connect later, until
  it is set again or YARS ends.
- It belongs to the simulation, not to a robot. With several controllers
  the last one that sets it decides.

The first physics steps are done before the first command, so they still use
the number of the file. For a run that uses the new number from its very
first physics step on, send `SET SOLVER ITERATIONS`, then `RESET`, and
connect again. Such a run is the same, to the last bit, as one with this
number in the file that was also reset. If the robot has moved before,
a little of that movement can be left in the first step after a reset; a
second reset, with motors at rest in between, removes it.

### SET and GET TARGET, SET and GET PATH

They say where the robot shall go. YARS draws it on the ground and does nothing
else with it: neither the physics nor the sensors change. How it looks is said
by the element `guide` of the robot, see [JSON_Format.md](JSON_Format.md);
without this element it is drawn with the standard colours.

- `SET TARGET` takes three numbers: the wanted velocity along the x and the y
  axis of the world in m/s, and where the front of the robot shall point, in
  degrees from the x axis towards the y axis. An arrow shows the velocity, a
  ring with a tip the direction. Both go along with the robot.
- `SET PATH` takes x and y of each point in m, for 2 to 10000 points. They are
  joined to a line.
- An empty vector takes them away. Any other number of values, or one that is no
  number, ends YARS with a message.
- `GET` gives the values in use. That is how a controller can read what the
  robot file wants. An empty vector means that nothing is wanted.
- Each robot has its own. A `RESET` brings back what the robot file says.

A YARS that knows these four commands prints `takes targets and paths` at the
start, after `solver iterations N`. An older one ends if it receives them.

### RANDOM SEED

The seed decides the random numbers for the noise of the sensors. Send
`RANDOM SEED` and a whole number from 0 on; a negative one ends YARS with a
message. It is the same number as `simulator.seed` in the robot file and
`--seed` on the command line.

- It is used with the next `RESET`, and nothing changes before.
- It stays: each later reset begins with the same random numbers again, until
  another seed is sent.
- Without a seed the random numbers go on after a reset, so each start has
  other noise.
- It belongs to the simulation, like the solver iterations.

An older YARS ends if it receives this command.

### RESET

`RESET` puts the robots back to their start. It is only noted at first:

1. Send `RESET`, then `ACTUATORS` with its values. YARS does one more
   physics step.
2. YARS closes the connection and waits for a client on a new port, which
   it prints as at the start. The old port is not used again. A named pipe
   is removed and created again; open it anew.

Close the connection after 1 and connect to the new port. YARS then notices
that the client is gone, also if this happens before `ACTUATORS`, and goes on
with 2.

If the controller has the same frequency as the physics, YARS listens to the
client once more between 1 and 2, because older clients talk on there. It goes
on when the client closes the connection or sends `ACTUATORS` a second time. A
client that does neither, and waits for the new port first, waits for ever.
Over the named pipe YARS cannot notice that the client is gone, so
`ACTUATORS` is needed a second time there. It does no harm if the controller is
slower: it is lost with the old pipe.

An older YARS ends if the client closes the connection in this case, and needs
the second `ACTUATORS` over TCP as well.

### QUIT

YARS does one more physics step and ends with exit code 0. If the controller
has the same frequency as the physics, YARS listens to the client once more
before, and ends when the client closes the connection, sends `ACTUATORS` or
`QUIT` again, or says nothing for a second.

### CONFIGURATION

A list of strings, from `BEGIN CONFIGURATION` to `END CONFIGURATION`:

```
BEGIN CONFIGURATION
BEGIN DATA TYPES
INTEGER 4 bytes, little endian
DOUBLE 8 bytes, little endian
END DATA TYPES
BEGIN ROBOT DATA
NAME TCP/IP communication
BEGIN SENSOR
NAME left 1
DIMENSION 1
INTERNAL DOMAIN 0 0.5
EXTERNAL DOMAIN 1 -1
END SENSOR
...
BEGIN ACTUATOR
NAME wheel left hinge
DIMENSION 1
INTERNAL DOMAIN -10 10
EXTERNAL DOMAIN -1 1
END ACTUATOR
...
END ROBOT DATA
END CONFIGURATION
```

- The first `NAME` is the parameter `name` of the controller, not the name
  of the robot.
- Each dimension has two domains: the internal one is in the unit of the
  robot, the external one is what the client sends and receives.
- An older YARS puts the text of the string before in front of the internal
  domain of a **sensor** over TCP, as in `DIMENSION 1INTERNAL DOMAIN 0 0.5`. A
  client that is to work with both looks for `INTERNAL DOMAIN` anywhere in the
  string.
- Over TCP the dimensions of a muscle sensor have names: a string
  `NAME Force` comes before the domains.
- The solver iterations are not part of the answer. Ask with
  `GET SOLVER ITERATIONS`.

## A complete example

Start it in the build folder, where YARS finds its controllers in `lib`:

```python
import re
import socket
import struct
import subprocess
import time

ROBOT = "xml/braitenberg_controller_tcpip.json"


def send_text(s, text):
    s.sendall(b"s" + struct.pack("<i", len(text)) + text.encode())


def send_integer(s, i):
    s.sendall(b"i" + struct.pack("<i", i))


def send_doubles(s, values):
    s.sendall(b"D" + struct.pack(f"<i{len(values)}d", len(values), *values))


def receive(s, letter, size):
    """The bytes after the letter; size None: their number comes first, for 8 bytes each."""
    def read(n):
        data = b""
        while len(data) < n:
            more = s.recv(n - len(data))
            if not more:
                raise ConnectionError("YARS closed the connection")
            data += more
        return data
    got = read(1)
    if got != letter:
        raise ValueError(f"expected {letter}, received {got}")
    return read(size if size else 8 * struct.unpack("<i", read(4))[0])


def solver_iterations(s):
    send_text(s, "GET SOLVER ITERATIONS")
    return struct.unpack("<i", receive(s, b"i", 4))[0]


def sensors(s):
    send_text(s, "SENSORS")
    data = receive(s, b"D", None)
    return struct.unpack(f"<{len(data) // 8}d", data)


def connect(yars):
    for line in yars.stdout:
        port = re.search(r"--> port (\d+) opened", line)
        if port:
            break
    else:
        raise RuntimeError("YARS ended before it opened a port")
    while True:
        try:
            return socket.create_connection(("127.0.0.1", int(port[1])))
        except ConnectionRefusedError:
            time.sleep(0.01)


yars = subprocess.Popen(["bin/yars", "--xml", ROBOT, "--nogui"], stdout=subprocess.PIPE, text=True)
s = connect(yars)
print("solver iterations of the file:", solver_iterations(s))

send_text(s, "SET SOLVER ITERATIONS")
send_integer(s, 250)

# start again, so that all physics steps use the new number
send_text(s, "RESET")
send_text(s, "ACTUATORS")
send_doubles(s, [0, 0])
s.close()
s = connect(yars)
print("solver iterations now:", solver_iterations(s))

for step in range(20):
    send_text(s, "ACTUATORS")
    send_doubles(s, [0.6, 0.2])
    values = sensors(s)
print("speed of the wheels:", values[6], values[7])

send_text(s, "QUIT")
print("YARS ended with", yars.wait())
```

It prints:

```
solver iterations of the file: 10
solver iterations now: 250
speed of the wheels: 0.6000041961669922 0.19999980926513672
YARS ended with 0
```

## Clients that come with YARS

| Folder                       | Language      | Set and get the solver iterations |
|------------------------------|---------------|-----------------------------------|
| `contrib/cppClientCom`       | C++, TCP      | `setSolverIterations(int)`, `getSolverIterations()` |
| `contrib/namedPipeClientCom` | C++, pipe     | `setSolverIterations(int)`, `getSolverIterations()` |
| `contrib/javaClientCom`      | Java, TCP     | `setSolverIterations(int)`, `getSolverIterations()` |
| `contrib/matlab`             | MATLAB, TCP   | `ySetSolverIterations(handle, n)`, `yGetSolverIterations(handle)` |

The C++ and Java clients also start again: after `sendReset()` the next
`update()` sends the values of the motors, connects to the new port or pipe and
receives the sensors.

- For TCP they must know the new port, so they need what YARS prints. In C++
  start YARS with `init(workingDirectory, xmlFile, path)`, in Java start it
  yourself and call `connect(process.getInputStream())`.
- If the client was connected with the number of a port, this `update()` closes
  the connection and reports an error. Connect again with the port that YARS
  has printed. In C++ call `throwException(true)` before, otherwise the program
  ends.

The clients have `setTarget`, `getTarget`, `setPath` and `getPath` as well, in MATLAB
`ySetTarget`, `yGetTarget`, `ySetPath` and `yGetPath`.

With MATLAB send the motor commands after `yReset`, then use `yClose` and
`yConnect` with the new port.

A controller of your own that is loaded into YARS (a class derived from
`RobotController`) does the same with `setSolverIterations` and
`getSolverIterations`, `setTarget`, `setPath` and `guide` in its `update()`. It has to be compiled again with
the header of the YARS that loads it.

## Test

`python3 tests/integration/test_communication.py` checks the commands with a
real YARS, over TCP and over the pipe, and the clients in C++ and Java. It is skipped if there is no program
in `build/bin`; another one can be named in `YARS_BIN`.
`cmake --build build --target test_communication` builds YARS first.
