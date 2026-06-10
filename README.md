# Server-Client Message Passing

A client-server communication system implemented in C for Unix-like operating systems. The project demonstrates fundamental systems programming concepts including socket programming, I/O multiplexing, multithreading, inter-process communication (IPC), and concurrent request processing.

The system allows multiple clients to send command execution requests to a server and receive structured responses through a custom application-layer protocol.

![Overview](./scmp.png)

---

## Features

### Sequential Architecture

* UNIX Domain Socket communication
* Single-threaded event-driven server
* I/O multiplexing using `epoll()`
* Request queue implementation
* Non-blocking handling of multiple clients
* Structured request/response protocol

### Parallel Architecture

* TCP/IP socket communication
* Multi-threaded server using POSIX Threads (`pthread`)
* Dedicated worker thread for each connected client
* Concurrent request processing
* Improved scalability under heavy load

### Systems Programming Concepts

* Socket Programming
* Inter-Process Communication (IPC)
* I/O Multiplexing (`epoll`)
* Multithreading (`pthread`)
* Process Management
* Synchronization Mechanisms
* Queue Data Structures
* Stress Testing and Performance Evaluation

---

## Project Structure

The project contains two implementations:

| Branch         | Architecture    | Communication      |
| -------------- | --------------- | ------------------ |
| `io-multiplex` | Single-threaded | UNIX Domain Socket |
| `multithread`  | Multi-threaded  | TCP Socket         |

The sequential implementation uses a single thread and event-driven I/O. The multithreaded implementation extends the design to support parallel request processing and remote communication over TCP.

---

## Communication Protocol

Clients communicate with the server using a custom request/response protocol.

### Request Flow

1. Client establishes a connection.
2. Client sends a formatted request.
3. Server receives and validates the request.
4. Request is inserted into an internal queue.
5. Server processes the request.
6. Response is returned to the client.

---

## Architecture

### Sequential Server

The sequential implementation uses:

* UNIX Domain Sockets
* Non-blocking file descriptors
* `epoll()` for event monitoring
* Internal request queue

A single thread monitors all client connections simultaneously. Incoming requests are queued and processed in order, ensuring that no request is lost.

```text
Clients
   │
   ▼
UNIX Socket
   │
   ▼
epoll()
   │
   ▼
Request Queue
   │
   ▼
Command Execution
   │
   ▼
Response
```

### Parallel Server

The parallel implementation replaces the event-driven model with a thread-per-client architecture.

```text
           ┌────────────┐
Client 1 ─▶│ Thread #1  │
           └────────────┘

           ┌────────────┐
Client 2 ─▶│ Thread #2  │
           └────────────┘

           ┌────────────┐
Client N ─▶│ Thread #N  │
           └────────────┘
                    │
                    ▼
              TCP Server
```

This design improves responsiveness and throughput when many clients send requests simultaneously.

---

## Building

### Clone Repository

```bash
git clone https://github.com/MJ-MN/Server-Client-Message-Passing.git
cd Server-Client-Message-Passing
```

### Compile

```bash
make clean
make all
```

---

## Running

### Sequential Version (UNIX Domain Socket)

Start the server:

```bash
bin/server.out <socket_path>
```

Start a client:

```bash
bin/client.out <socket_path>
```

Example:

```bash
bin/server.out /tmp/server.sock
bin/client.out /tmp/server.sock
```

---

### Parallel Version (TCP)

Switch to the multithreaded branch:

```bash
git checkout multithread
```

Start the server:

```bash
bin/server.out <port>
```

Start a client:

```bash
bin/client.out <port>
```

Example:

```bash
bin/server.out 8080
bin/client.out 8080
```

---

## Testing

### Load Testing

The repository includes a Python-based stress-testing tool that launches a large number of concurrent clients.

```bash
python3 tester.py
```

The script:

* Creates 100 concurrent clients
* Sends requests to the server
* Records client and server activity
* Stores logs in the `logs/` directory

### Log Verification

Verify correctness of generated logs:

```bash
./compare.sh
```

The verification script checks that:

* Every request receives a response
* No requests are lost
* Responses are consistent
* Concurrent execution behaves correctly

---

## Learning Objectives

This project was developed to explore practical systems programming topics including:

* Client-server architecture
* Socket programming
* Inter-process communication
* UNIX Domain Sockets
* TCP/IP networking
* Event-driven programming
* I/O multiplexing with `epoll`
* POSIX multithreading
* Queue implementation
* Concurrent request processing
* Memory-safe C programming

---

## Requirements

* Linux or Unix-like operating system
* GCC
* GNU Make
* POSIX Threads (`pthread`)
