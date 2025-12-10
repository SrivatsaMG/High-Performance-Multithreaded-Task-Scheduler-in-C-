# High-Performance Multithreaded Task Scheduler

## Overview
A production-quality C++20 implementation of a multithreaded task scheduler featuring work-stealing algorithm, lock-free operations, and cache-optimized data structures. This project demonstrates advanced concurrency concepts suitable for high-performance computing environments.

## Project State
- **Language**: C++20
- **Build System**: CMake 3.16+
- **Compiler**: GCC 14.2 (validated; Clang 14 has header compatibility issues)
- **Status**: Complete and ready to compile

## Project Architecture

### Directory Structure
```
/
├── include/task_scheduler/    # Public headers
│   ├── scheduler.hpp          # Main scheduler interface
│   ├── worker.hpp             # Worker thread class
│   └── task_queue.hpp         # Work-stealing queue
├── src/                       # Implementation files
│   ├── scheduler.cpp
│   ├── worker.cpp
│   └── main.cpp               # Demo application
├── tests/                     # Unit tests
│   └── test_main.cpp
├── benchmarks/                # Performance benchmarks
│   └── benchmark_main.cpp
├── build/                     # CMake build directory
├── CMakeLists.txt
└── README.md
```

### Key Components
1. **WorkStealingQueue**: Thread-safe double-ended queue with:
   - `push()`: Add tasks to the back
   - `pop()`: Remove tasks from the back (LIFO for locality)
   - `steal()`: Remove tasks from the front (FIFO for fairness)
   - Cache-line aligned atomic size tracking

2. **Worker**: Individual thread that:
   - Executes tasks from local queue
   - Steals from random victims when idle
   - Uses condition variables for efficient sleeping

3. **Scheduler**: Central coordinator that:
   - Manages pool of worker threads
   - Distributes tasks via round-robin
   - Tracks statistics and handles shutdown

## Build Commands
```bash
mkdir -p build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . -j$(nproc)
```

## Run Commands
- **Demo**: `./build/task_scheduler`
- **Tests**: `./build/test_runner`
- **Benchmarks**: `./build/benchmark_runner`

## User Preferences
- No external task libraries - all manually implemented
- Modern C++20 features when supported
- Clean, well-documented code with comments
- Professional folder structure matching enterprise standards

## Recent Changes
- Initial project creation with full implementation
- Adapted to use std::thread instead of std::jthread for broader compiler compatibility
- Custom stop mechanism to replace std::stop_token

## Technical Notes
- Cache-line size assumed to be 64 bytes (standard for x86/x64)
- Uses RAII for thread lifecycle management
- Condition variables with 1ms timeout for responsive shutdown
- Randomized work-stealing to reduce contention
- Chase-Lev lock-free work-stealing deque implementation
- Uses std::thread with atomic stop flag (not jthread due to compiler constraints)
- Memory ordering uses seq_cst for correctness at pop/steal race points
