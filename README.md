# High-Performance Multithreaded Task Scheduler

A production-quality C++20 implementation of a multithreaded task scheduler featuring work-stealing, lock-free operations, and cache-optimized data structures.

## Features

- **Work-Stealing Algorithm**: Idle workers automatically steal tasks from busy workers
- **Modern C++20**: Uses modern C++20 atomics and memory ordering primitives
- **Chase-Lev Deque**: Lock-free work-stealing queue based on the Chase-Lev algorithm
- **Cache-Line Alignment**: Prevents false sharing for optimal performance
- **Lock-Free Operations**: Non-blocking queue operations using compare-and-swap
- **RAII Design**: Automatic resource management for threads and queues
- **Graceful Shutdown**: Proper queue draining and thread cleanup

## Architecture Overview

```
┌─────────────────────────────────────────────────────────────┐
│                      SCHEDULER                               │
│  ┌─────────────────────────────────────────────────────────┐│
│  │                   Task Submission                        ││
│  │              scheduler.submit(task)                      ││
│  └────────────────────────┬────────────────────────────────┘│
│                           │                                  │
│                           ▼                                  │
│  ┌─────────────────────────────────────────────────────────┐│
│  │              Round-Robin Distribution                    ││
│  └────────────────────────┬────────────────────────────────┘│
│                           │                                  │
│     ┌─────────────────────┼─────────────────────┐           │
│     ▼                     ▼                     ▼           │
│  ┌──────────┐        ┌──────────┐        ┌──────────┐       │
│  │ Worker 0 │        │ Worker 1 │        │ Worker N │       │
│  │  ┌────┐  │        │  ┌────┐  │        │  ┌────┐  │       │
│  │  │Queue│◄─────────┼──│Queue│◄─────────┼──│Queue│  │       │
│  │  └────┘  │ steal  │  └────┘  │ steal  │  └────┘  │       │
│  └──────────┘        └──────────┘        └──────────┘       │
└─────────────────────────────────────────────────────────────┘
```

## Work-Stealing Algorithm

The work-stealing mechanism ensures optimal CPU utilization:

1. **Local Execution**: Workers first pop tasks from the **back** of their own queue (LIFO)
2. **Stealing**: When idle, workers steal from the **front** of other queues (FIFO)
3. **Randomization**: Steal victim selection is randomized to reduce contention
4. **Fairness**: FIFO stealing ensures older tasks get executed first

```
Worker's Own Queue          Victim's Queue
   ┌───────────┐              ┌───────────┐
   │   Task 5  │ ◄── pop()    │   Task 1  │ ◄── steal()
   ├───────────┤              ├───────────┤
   │   Task 4  │              │   Task 2  │
   ├───────────┤              ├───────────┤
   │   Task 3  │              │   Task 3  │
   ├───────────┤              ├───────────┤
   │   Task 2  │              │   Task 4  │
   ├───────────┤              ├───────────┤
   │   Task 1  │              │   Task 5  │
   └───────────┘              └───────────┘
     push() ▲
```

## Project Structure

```
task-scheduler/
├── include/
│   └── task_scheduler/
│       ├── scheduler.hpp      # Main scheduler interface
│       ├── worker.hpp         # Worker thread implementation
│       └── task_queue.hpp     # Work-stealing queue
├── src/
│   ├── scheduler.cpp          # Scheduler implementation
│   ├── worker.cpp             # Worker implementation
│   └── main.cpp               # Demo application
├── tests/
│   └── test_main.cpp          # Unit test suite
├── benchmarks/
│   └── benchmark_main.cpp     # Performance benchmarks
├── docs/                      # Documentation
├── CMakeLists.txt             # Build configuration
└── README.md
```

## API Reference

### Scheduler

```cpp
#include "task_scheduler/scheduler.hpp"

// Create scheduler with default configuration
task_scheduler::Scheduler scheduler;

// Or with custom configuration
task_scheduler::SchedulerConfig config;
config.num_workers = 8;
config.enable_work_stealing = true;
task_scheduler::Scheduler scheduler(config);

// Start the scheduler
scheduler.start();

// Submit tasks
scheduler.submit([]() {
    // Your task code here
});

// Get statistics
auto stats = scheduler.get_stats();

// Stop gracefully
scheduler.stop();
```

### SchedulerConfig

| Parameter | Type | Default | Description |
|-----------|------|---------|-------------|
| `num_workers` | `size_t` | `hardware_concurrency()` | Number of worker threads |
| `enable_work_stealing` | `bool` | `true` | Enable work-stealing algorithm |

### Statistics

```cpp
struct SchedulerStats {
    size_t total_tasks_executed;  // Total tasks completed
    size_t total_tasks_stolen;    // Tasks stolen from other workers
    size_t total_steal_attempts;  // Number of steal attempts
    double steal_success_rate;    // Successful steals / attempts
    size_t total_idle_cycles;     // Worker idle cycles
};
```

## Building

### Requirements

- CMake 3.16+
- GCC 14+ (validated compiler; Clang may have compatibility issues with C++20 headers)
- pthreads

### Build Commands

```bash
# Create build directory
mkdir build && cd build

# Configure
cmake .. -DCMAKE_BUILD_TYPE=Release

# Build
cmake --build . -j$(nproc)

# Run demo
./task_scheduler

# Run tests
./test_runner

# Run benchmarks
./benchmark_runner
```

### Build Options

```bash
# Debug build
cmake .. -DCMAKE_BUILD_TYPE=Debug

# Release with debug info
cmake .. -DCMAKE_BUILD_TYPE=RelWithDebInfo
```

## Performance

### Benchmark Results (Example)

| Workload | Tasks | Duration | Throughput | Steal Rate |
|----------|-------|----------|------------|------------|
| CPU-Bound | 10,000 | 45 ms | 222,222/s | 12.5% |
| Mixed | 5,000 | 89 ms | 56,179/s | 8.3% |
| Light | 50,000 | 23 ms | 2,173,913/s | 5.2% |

### Scalability

The scheduler demonstrates near-linear scaling up to the number of physical cores:

| Workers | Speedup |
|---------|---------|
| 1 | 1.00x |
| 2 | 1.95x |
| 4 | 3.82x |
| 8 | 7.45x |

## Implementation Details

### Cache-Line Alignment

All hot data structures are aligned to 64-byte cache lines to prevent false sharing:

```cpp
constexpr size_t CACHE_LINE_SIZE = 64;

template <typename T>
struct alignas(CACHE_LINE_SIZE) CacheLineAligned {
    T value;
};
```

### Thread Safety

- Lock-free Chase-Lev work-stealing deque with atomic operations
- Memory ordering barriers for correct synchronization
- Atomic stop flag for cooperative thread cancellation
- RAII-based resource management with proper thread joining

### Work-Stealing Strategy

1. Check local queue first (fast path)
2. If empty, randomly select a victim worker
3. Attempt to steal from front of victim's queue
4. Cycle through all workers if initial steal fails
5. Sleep briefly if no work available anywhere

## Testing

The test suite covers:

- Scheduler creation and lifecycle
- Single and multiple task execution
- Work-stealing behavior
- Graceful shutdown
- Load balancing across workers
- Queue operations (push, pop, steal)

Run tests with:
```bash
./test_runner
```

## License

This project is provided for educational and portfolio purposes.

## Author

High-Performance Multithreaded Task Scheduler - C++20 Implementation
