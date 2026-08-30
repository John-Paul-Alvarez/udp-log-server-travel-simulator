# UDP Log Server & Travel Simulator

A Linux/C++ systems-programming project that demonstrates **centralized application logging over UDP**. A travel simulator generates runtime log messages, a reusable logger sends those messages to a local UDP server, and the server writes them to a log file while allowing the operator to change the client-side severity threshold at runtime.

The project combines networking, POSIX threads, mutexes, signals, file I/O, logging, and object-oriented simulation code in one small distributed application.

## Features

- Central UDP log server listening on port **8080**
- Travel simulator acting as the log-producing client
- Reusable `Logger` module
- Four severity levels: `DEBUG`, `WARNING`, `ERROR`, `CRITICAL`
- Runtime severity filtering
- Log records include timestamp, source file, function, line number, and message
- POSIX threads for background receiving/collection
- `pthread_mutex_t` synchronization
- Signal-based shutdown
- Server menu for changing the client log level
- Server option for dumping the current log file
- Automobile simulation that naturally generates warnings and errors
- Makefile-based Linux build

## Architecture

The project runs as two separate processes:

```text
+-----------------------------+
| Travel Simulator            |
|                             |
| Automobile objects          |
|          |                  |
|          v                  |
| Logger module               |
|          |                  |
|          | UDP 127.0.0.1    |
|          | port 8080        |
+----------|------------------+
           |
           v
+-----------------------------+
| Log Server                  |
|                             |
| background collector thread |
|          |                  |
|          v                  |
|       ./logFile             |
|                             |
| interactive menu            |
|   -> set client log level --|--- UDP command back to client
|   -> dump log file          |
+-----------------------------+
```

Both programs communicate over the loopback interface:

```text
127.0.0.1:8080
```

## Components

### `LogServer.cpp`

The central logging process.

It:

1. creates a UDP socket
2. binds to port `8080`
3. starts a background log-collector thread
4. receives datagrams from the simulator
5. appends log records to `./logFile`
6. remembers the client address from received traffic
7. displays an interactive menu
8. sends log-level commands back to the client
9. can print the current log file
10. handles shutdown and resource cleanup

### `Logger.cpp` / `Logger.h`

A reusable embedded logging module used by the simulator.

Public API:

```cpp
int InitializeLog();

void SetLogLevel(LOG_LEVEL level);

void Log(
    LOG_LEVEL level,
    const char* prog,
    const char* func,
    int line,
    const char* message
);

void ExitLog();
```

Severity values:

```cpp
enum LOG_LEVEL {
    DEBUG,
    WARNING,
    ERROR,
    CRITICAL
};
```

A message is sent only when its level is greater than or equal to the current threshold.

For example, with the threshold set to `ERROR`:

```text
DEBUG     -> ignored
WARNING   -> ignored
ERROR     -> sent
CRITICAL  -> sent
```

The logger also creates a receiver thread so the server can change this threshold while the simulator is running.

### `TravelSimulator.cpp`

The client application that creates real log activity.

It simulates four vehicles:

- Toyota Corolla
- Honda Civic
- Chevrolet Impala
- Cadillac Escalade

During each loop it:

1. empties the tanks
2. adds fuel
3. sets city fuel efficiency
4. drives a city-distance segment
5. adds fuel again
6. sets highway fuel efficiency
7. drives the remaining distance
8. logs important events

The loop repeats until `Ctrl+C` is pressed.

### `Automobile.cpp` / `Automobile.h`

Represents each vehicle.

Stored data includes:

- make
- model
- colour
- year
- fuel efficiency
- fuel remaining in the tank

The class generates realistic warning/error conditions for the logging system.

#### WARNING example

Adding fuel beyond the 50-litre tank capacity produces a warning similar to:

```text
The grey 2013 Toyota Corolla is full of gas. Discarding the rest...
```

#### ERROR example

Driving farther than the available fuel supports produces an error such as:

```text
The black 2016 Cadillac Escalade has no gas left in the tank
```

This makes the logger demonstrate multiple severity levels using actual simulator behavior.

## Log Record Format

The logger includes:

- timestamp
- severity
- source filename
- function name
- source line number
- application message

Conceptually, a log record looks like:

```text
Sun Aug 30 17:57:00 2026
 WARNING Automobile.cpp:addFuel:34 The red 2012 Honda Civic is full of gas. Discarding the rest...
```

Source-location information is supplied using:

```cpp
__FILE__
__func__
__LINE__
```

This makes the logging output useful for debugging because every message identifies where it originated.

## Server Menu

The server displays:

```text
==================
Menu Options
==================
1. Set the log level
2. Dump the log file
0. Shut down
--------------------
```

### Option 1 — Set Log Level

Available levels:

```text
1. DEBUG
2. WARNING
3. ERROR
4. CRITICAL
```

The server sends a command such as:

```text
Set Log Level=ERROR
```

back to the simulator over UDP.

The logger's receiver thread extracts the value after `=` and changes the current threshold.

### Option 2 — Dump Log File

The server opens:

```text
./logFile
```

and prints its current contents to the terminal.

### Option 0 — Shut Down

The server stops its main loop, joins the collector thread, destroys the mutex, closes the socket, and exits.

## Threading Model

### Log Server process

Two execution paths are active:

```text
main thread
    -> menu / commands

collector thread
    -> recvfrom()
    -> append logs to file
```

### Travel Simulator process

It also has two execution paths:

```text
main thread
    -> vehicle simulation
    -> calls Log()

logger receiver thread
    -> waits for server commands
    -> updates log threshold
```

The project therefore demonstrates threading on both sides of the UDP connection.

## UDP Communication

The client creates a UDP socket and targets:

```text
IP:   127.0.0.1
Port: 8080
```

Log messages use:

```cpp
sendto()
```

The server receives them with:

```cpp
recvfrom()
```

When the server sends a severity-level command back, the same relationship is reversed.

Because UDP is connectionless, the server learns the client's address from received traffic instead of establishing a TCP-style connection.

## Project Structure

```text
udp-log-server-travel-simulator/
├── Automobile.cpp
├── Automobile.h
├── Logger.cpp
├── Logger.h
├── LogServer.cpp
├── TravelSimulator.cpp
├── Makefile
├── README.md
└── .gitignore
```

The original theory/question document is intentionally not included because it is not required to build or run the software.

## Requirements

Recommended environment:

- Linux
- `g++` with C++17 support
- GNU Make
- POSIX sockets
- POSIX threads (`pthread`)

This project is built around POSIX/Linux APIs and is not intended as a native Windows application.

## Build

From the project folder:

```bash
make
```

This creates:

```text
./logserver
./travel
```

Clean generated files with:

```bash
make clean
```

Manual compilation:

```bash
g++ -std=c++17 -Wall -Wextra LogServer.cpp -o logserver -pthread
```

and:

```bash
g++ -std=c++17 -Wall -Wextra     Automobile.cpp TravelSimulator.cpp Logger.cpp     -o travel -pthread
```

## Run

Use two terminal windows.

### Terminal 1

Start the server:

```bash
./logserver
```

### Terminal 2

Start the simulator:

```bash
./travel
```

The simulator initializes the logger and begins sending records to the server.

For the server's log-level control feature, allow the client to send at least one log record first so the server has learned the client's UDP return address.

## Suggested Test Flow

1. Run `./logserver`.
2. Run `./travel` in another terminal.
3. Let the simulation run for a few seconds.
4. In the server choose `2` to display the log file.
5. Choose `1`.
6. Set the level to `ERROR`.
7. Observe that lower-severity messages are no longer transmitted.
8. Press `Ctrl+C` in the travel simulator.
9. Choose `0` in the server.

## Stopping the Simulator

Press:

```text
Ctrl+C
```

The simulator catches `SIGINT`, leaves the travel loop, displays the final vehicle states, destroys the automobile objects, shuts down its logging thread, and closes its UDP socket.

## Runtime Log File

The server creates:

```text
./logFile
```

This is generated runtime data and is excluded by `.gitignore`.

## Concepts Demonstrated

- UDP networking
- `socket()`
- `bind()`
- `sendto()`
- `recvfrom()`
- IPv4 loopback networking
- client/server architecture
- centralized logging
- severity filtering
- POSIX threads
- thread joining
- mutex initialization / locking / destruction
- socket receive timeouts
- non-blocking sockets
- signals
- file descriptors
- `open()`, `read()`, `write()`, `close()`
- object-oriented simulation
- source-location logging macros
- runtime resource cleanup

## Public-Repo Reliability Cleanup

The public version preserves the same design and behavior while making a few small reliability/build corrections:

- standardized C++17 Makefile flags
- compiler warnings enabled
- the logger receiver thread now explicitly returns `nullptr`
- UDP log messages no longer include the terminating null byte in the transmitted datagram
- an unused server variable was removed
- generated logs and binaries are ignored by Git

The thread return is an important correctness fix because falling off the end of a POSIX thread function that must return `void*` is undefined behavior and caused an abnormal simulator shutdown during testing.

## Current Limitations

- hard-coded server address `127.0.0.1`
- hard-coded port `8080`
- designed around one active simulator client
- no explicit client registration handshake
- UDP does not guarantee delivery or ordering
- no log rotation
- custom text log format
- terminal-only administration menu
- simple synchronization intended for a learning project rather than a production logging framework

## Possible Improvements

- multiple-client support
- client IDs
- configurable IP address and port
- JSON-formatted logs
- TCP or acknowledgement/retry support
- log rotation
- high-resolution timestamps
- atomic/thread-safe log-level state
- dedicated control channel
- command-line configuration
- syslog integration
- multiple log destinations
- automated tests
- server-driven client shutdown

## Verification

The cleaned source compiles successfully with:

```text
-std=c++17 -Wall -Wextra -pthread
```

An end-to-end Linux smoke test was also performed:

- the server started and bound to UDP port `8080`
- the simulator sent logs
- the server wrote and displayed those logs
- both processes shut down normally
- the generated log file contained no embedded null bytes after the datagram-length fix
