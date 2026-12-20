# Heap Profiler Pro

**A Lightweight Dynamic Heap Profiler and Memory Leak Detector for Linux**

Heap Profiler Pro is a lightweight memory profiling tool designed to track dynamic memory allocation and deallocation in C applications on Linux. It detects unfreed heap memory and presents profiling results through an interactive web-based dashboard.

The project combines a native C shared library, a Python backend server, and an offline web interface powered by Chart.js. This modular architecture makes runtime memory diagnostics easier to understand and inspect without relying only on raw terminal logs.

## Table of Contents

- [Overview](#overview)
- [Key Features](#key-features)
- [System Architecture](#system-architecture)
- [Project Structure](#project-structure)
- [How It Works](#how-it-works)
- [Test Applications](#test-applications)
- [Technologies Used](#technologies-used)
- [Requirements](#requirements)
- [Build and Run](#build-and-run)
- [Future Improvements](#future-improvements)

## Overview

Manual memory leak detection in C can be difficult and time-consuming, especially in applications that perform many dynamic memory operations.

Heap Profiler Pro addresses this problem by monitoring heap allocation behavior during program execution, identifying memory that remains unfreed, and presenting the collected information in a visual dashboard.

The system is evaluated using two C test applications:

- **`test_app.c`** — A test application containing memory allocation scenarios, including intentional memory leaks.
- **`clean_app.c`** — A control application that allocates and correctly frees memory, helping verify that the profiler does not report false-positive leaks.

## Key Features

- **Dynamic Heap Tracking:** Monitors memory allocation and deallocation in C applications.
- **Memory Leak Detection:** Identifies allocated memory that remains unfreed.
- **Allocation Metrics:** Collects allocation information, including memory sizes.
- **Interactive Dashboard:** Displays profiling results using visual charts and status indicators.
- **Modular Architecture:** Separates native memory tracking, backend coordination, and frontend visualization.
- **Offline Dashboard:** Uses a locally bundled Chart.js library, avoiding external CDN dependencies.
- **Reproducible Testing:** Includes both leaking and clean test applications to evaluate detection behavior.

## System Architecture

Heap Profiler Pro consists of three main layers:

### 1. Instrumentation Layer — C Shared Library

**Files:** `profiler.c`, `profiler.so`

This layer is responsible for monitoring heap memory operations while the target C application is running.

It tracks allocation and deallocation activity and identifies memory blocks that remain allocated when the program finishes.

The source file `profiler.c` is compiled into the shared library `profiler.so`, which provides the native profiling functionality.

### 2. Backend Layer — Python Server

**File:** `server.py`

The Python backend acts as the communication bridge between the web dashboard and the native profiler.

Its responsibilities include:

- Coordinating profiling runs.
- Handling communication between the frontend and the profiling system.
- Validating inputs.
- Collecting and formatting profiling results.
- Providing structured metrics to the dashboard.

### 3. Presentation Layer — Web Dashboard

**Files:** `index.html`, `chart.min.js`

The frontend provides an interactive interface for inspecting memory profiling results.

It uses Chart.js to visualize allocation behavior and presents profiling information through dashboard indicators and charts.

The Chart.js library is bundled locally, allowing the dashboard to work without downloading its visualization library from an external CDN.

## Project Structure

```text
Heap-Profiler-Pro/
│
├── profiler.c       # Native heap tracking implementation
├── profiler.so      # Compiled shared profiling library
│
├── server.py        # Python backend server
│
├── index.html       # Web dashboard interface
├── chart.min.js     # Local Chart.js library
│
├── test_app.c       # C application with intentional memory leaks
├── clean_app.c      # C application with proper memory cleanup
│
└── Makefile         # Build automation
```

## How It Works

The profiling workflow follows these steps:

1. The user opens the web dashboard in a browser.
2. The dashboard communicates with the Python backend.
3. The backend coordinates the execution of the selected C test application.
4. The native shared library (`profiler.so`) monitors heap allocation and deallocation activity during execution.
5. Profiling information is collected and processed by the backend.
6. The backend sends structured results to the frontend.
7. The dashboard updates its status indicators, charts, and memory profiling information.

### Workflow Overview

```text
        User
         |
         v
   Web Dashboard
   (index.html)
         |
         v
    Python Server
    (server.py)
         |
         v
   C Test Application
    (test_app.c /
     clean_app.c)
         |
         v
   Native Profiler
    (profiler.so)
         |
         v
   Profiling Results
         |
         v
    Python Backend
         |
         v
   Web Dashboard
   Charts & Metrics
```

## Test Applications

The project includes two test programs to evaluate the profiler under different memory-management scenarios.

### 1. `test_app.c` — Memory Leak Test

This application is designed to test memory profiling and leak detection.

It includes different dynamic memory management scenarios, such as:

- Normal `malloc()` and `free()` operations.
- Memory allocation using `calloc()`.
- Memory resizing using `realloc()`.
- An intentional memory leak.
- A double-free scenario.

The intentional leak helps verify whether the profiler can identify memory that was allocated but never released.

The double-free scenario tests how the profiler handles repeated attempts to release the same memory block.

**Expected behavior:** The profiler should identify the intentional memory leak and handle the tested memory-management scenarios according to its implemented detection logic.

### 2. `clean_app.c` — Clean Memory Test

This application represents a correctly managed memory workload.

It:

1. Allocates memory dynamically using `malloc()`.
2. Initializes the allocated array.
3. Releases the allocated memory using `free()`.

**Expected behavior:** The profiler should report no remaining memory leaks for this application.

### Why Are Both Tests Important?

Testing both applications helps evaluate two important aspects of the profiler:

- **True-positive detection:** Detecting memory that was allocated but not freed.
- **False-positive prevention:** Avoiding leak reports when memory is correctly released.

Together, these test applications provide controlled workloads for evaluating the profiler's behavior.

## Technologies Used

| Technology | Purpose |
|---|---|
| C | Native memory tracking and test applications |
| Linux Shared Libraries (`.so`) | Providing the profiler as a shared library |
| Python 3 | Backend server and profiling coordination |
| HTML | Dashboard structure |
| JavaScript | Frontend interaction |
| Chart.js | Interactive memory profiling charts |
| GNU Make | Build automation |

## Requirements

The project is designed for a Linux environment.

Required tools and technologies:

- Linux operating system.
- GCC compiler.
- GNU Make.
- Python 3.
- A modern web browser.

## Build and Run

### 1. Clone the Repository

```bash
git clone <YOUR-REPOSITORY-URL>
cd Heap-Profiler-Pro
```

### 2. Build the Project

Use the Makefile to compile the profiler and test applications:

```bash
make
```

### 3. Start the Backend Server

```bash
python3 server.py
```

### 4. Open the Dashboard

Open the dashboard using the local address and port configured by the Python server.

From the dashboard, select a test application and start a profiling run to inspect its results.

> **Note:** The exact build targets, server address, and port depend on the current Makefile and `server.py` configuration.

## Future Improvements

Potential areas for extending the project include:

- **Stack Trace Symbolization:** Providing more detailed information about allocation call stacks.
- **Multi-threaded Tracking:** Improving tracking support for applications that perform memory operations across multiple threads.
- **Expanded Test Coverage:** Adding automated tests for more memory-management edge cases.
- **Advanced Heap Analysis:** Extending profiling capabilities to provide deeper insights into heap behavior and memory fragmentation.

## Conclusion

Heap Profiler Pro provides a modular approach to dynamic memory profiling and leak detection in Linux C applications.

By combining native C instrumentation, a Python backend, and an interactive offline web dashboard, the project transforms low-level memory profiling data into information that is easier to inspect and understand.

The inclusion of both leaking and clean test applications helps evaluate the system's ability to identify unfreed memory while avoiding false-positive reports.

---

**Project:** Heap Profiler Pro  
**Category:** System Programming / Memory Management / Linux  
**Language:** C, Python, JavaScript  
**Platform:** Linux
