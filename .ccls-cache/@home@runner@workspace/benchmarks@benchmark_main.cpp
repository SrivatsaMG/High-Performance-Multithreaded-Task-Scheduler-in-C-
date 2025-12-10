#include "task_scheduler/scheduler.hpp"
#include <iostream>
#include <chrono>
#include <atomic>
#include <vector>
#include <cmath>
#include <iomanip>
#include <numeric>

namespace benchmark {

struct BenchmarkResult {
    std::string name;
    double duration_ms;
    double tasks_per_second;
    std::size_t total_tasks;
    double steal_rate;
    std::size_t idle_cycles;
};

class Benchmark {
public:
    explicit Benchmark(std::size_t num_workers = 0)
        : num_workers_(num_workers == 0 ? std::thread::hardware_concurrency() : num_workers)
    {}
    
    BenchmarkResult run_cpu_bound(std::size_t num_tasks, std::size_t work_iterations) {
        task_scheduler::SchedulerConfig config;
        config.num_workers = num_workers_;
        config.enable_work_stealing = true;
        
        task_scheduler::Scheduler scheduler(config);
        scheduler.start();
        
        std::atomic<std::size_t> completed{0};
        
        auto start = std::chrono::high_resolution_clock::now();
        
        for (std::size_t i = 0; i < num_tasks; ++i) {
            scheduler.submit([work_iterations, &completed]() {
                volatile double result = 0.0;
                for (std::size_t j = 0; j < work_iterations; ++j) {
                    result += std::sin(static_cast<double>(j)) * std::cos(static_cast<double>(j));
                }
                completed.fetch_add(1, std::memory_order_relaxed);
            });
        }
        
        while (completed.load(std::memory_order_acquire) < num_tasks) {
            std::this_thread::sleep_for(std::chrono::microseconds(100));
        }
        
        auto end = std::chrono::high_resolution_clock::now();
        double duration_ms = std::chrono::duration<double, std::milli>(end - start).count();
        
        auto stats = scheduler.get_stats();
        
        scheduler.stop();
        
        BenchmarkResult result;
        result.name = "CPU-Bound Workload";
        result.duration_ms = duration_ms;
        result.tasks_per_second = (num_tasks * 1000.0) / duration_ms;
        result.total_tasks = num_tasks;
        result.steal_rate = stats.steal_success_rate * 100.0;
        result.idle_cycles = stats.total_idle_cycles;
        
        return result;
    }
    
    BenchmarkResult run_mixed_workload(std::size_t num_tasks) {
        task_scheduler::SchedulerConfig config;
        config.num_workers = num_workers_;
        config.enable_work_stealing = true;
        
        task_scheduler::Scheduler scheduler(config);
        scheduler.start();
        
        std::atomic<std::size_t> completed{0};
        
        auto start = std::chrono::high_resolution_clock::now();
        
        for (std::size_t i = 0; i < num_tasks; ++i) {
            if (i % 3 == 0) {
                scheduler.submit([&completed]() {
                    volatile double result = 0.0;
                    for (int j = 0; j < 500; ++j) {
                        result += std::sin(static_cast<double>(j));
                    }
                    completed.fetch_add(1, std::memory_order_relaxed);
                });
            } else if (i % 3 == 1) {
                scheduler.submit([&completed]() {
                    std::this_thread::sleep_for(std::chrono::microseconds(50));
                    completed.fetch_add(1, std::memory_order_relaxed);
                });
            } else {
                scheduler.submit([&completed]() {
                    volatile int sum = 0;
                    for (int j = 0; j < 100; ++j) {
                        sum += j;
                    }
                    completed.fetch_add(1, std::memory_order_relaxed);
                });
            }
        }
        
        while (completed.load(std::memory_order_acquire) < num_tasks) {
            std::this_thread::sleep_for(std::chrono::microseconds(100));
        }
        
        auto end = std::chrono::high_resolution_clock::now();
        double duration_ms = std::chrono::duration<double, std::milli>(end - start).count();
        
        auto stats = scheduler.get_stats();
        
        scheduler.stop();
        
        BenchmarkResult result;
        result.name = "Mixed Workload";
        result.duration_ms = duration_ms;
        result.tasks_per_second = (num_tasks * 1000.0) / duration_ms;
        result.total_tasks = num_tasks;
        result.steal_rate = stats.steal_success_rate * 100.0;
        result.idle_cycles = stats.total_idle_cycles;
        
        return result;
    }
    
    BenchmarkResult run_light_tasks(std::size_t num_tasks) {
        task_scheduler::SchedulerConfig config;
        config.num_workers = num_workers_;
        config.enable_work_stealing = true;
        
        task_scheduler::Scheduler scheduler(config);
        scheduler.start();
        
        std::atomic<std::size_t> completed{0};
        
        auto start = std::chrono::high_resolution_clock::now();
        
        for (std::size_t i = 0; i < num_tasks; ++i) {
            scheduler.submit([&completed]() {
                volatile int x = 42;
                (void)x;
                completed.fetch_add(1, std::memory_order_relaxed);
            });
        }
        
        while (completed.load(std::memory_order_acquire) < num_tasks) {
            std::this_thread::sleep_for(std::chrono::microseconds(100));
        }
        
        auto end = std::chrono::high_resolution_clock::now();
        double duration_ms = std::chrono::duration<double, std::milli>(end - start).count();
        
        auto stats = scheduler.get_stats();
        
        scheduler.stop();
        
        BenchmarkResult result;
        result.name = "Light Tasks (Overhead Test)";
        result.duration_ms = duration_ms;
        result.tasks_per_second = (num_tasks * 1000.0) / duration_ms;
        result.total_tasks = num_tasks;
        result.steal_rate = stats.steal_success_rate * 100.0;
        result.idle_cycles = stats.total_idle_cycles;
        
        return result;
    }
    
    void run_scalability_test() {
        std::cout << "\n=== Scalability Test ===" << std::endl;
        std::cout << std::setw(10) << "Workers" 
                  << std::setw(15) << "Duration (ms)"
                  << std::setw(18) << "Tasks/sec"
                  << std::setw(15) << "Speedup"
                  << std::endl;
        std::cout << std::string(58, '-') << std::endl;
        
        constexpr std::size_t NUM_TASKS = 10000;
        constexpr std::size_t WORK_ITERS = 100;
        
        double baseline_time = 0.0;
        
        for (std::size_t workers = 1; workers <= num_workers_; workers *= 2) {
            Benchmark bench(workers);
            auto result = bench.run_cpu_bound(NUM_TASKS, WORK_ITERS);
            
            if (workers == 1) {
                baseline_time = result.duration_ms;
            }
            
            double speedup = baseline_time / result.duration_ms;
            
            std::cout << std::setw(10) << workers
                      << std::setw(15) << std::fixed << std::setprecision(2) << result.duration_ms
                      << std::setw(18) << std::fixed << std::setprecision(0) << result.tasks_per_second
                      << std::setw(15) << std::fixed << std::setprecision(2) << speedup << "x"
                      << std::endl;
        }
    }

private:
    std::size_t num_workers_;
};

void print_result(const BenchmarkResult& result) {
    std::cout << "\n--- " << result.name << " ---" << std::endl;
    std::cout << "  Total tasks:       " << result.total_tasks << std::endl;
    std::cout << "  Duration:          " << std::fixed << std::setprecision(2) << result.duration_ms << " ms" << std::endl;
    std::cout << "  Throughput:        " << std::fixed << std::setprecision(0) << result.tasks_per_second << " tasks/sec" << std::endl;
    std::cout << "  Steal success:     " << std::fixed << std::setprecision(2) << result.steal_rate << "%" << std::endl;
    std::cout << "  Idle cycles:       " << result.idle_cycles << std::endl;
}

}

int main() {
    std::cout << "========================================" << std::endl;
    std::cout << "  Task Scheduler Benchmark Suite" << std::endl;
    std::cout << "========================================" << std::endl;
    
    std::size_t num_workers = std::thread::hardware_concurrency();
    if (num_workers == 0) num_workers = 4;
    
    std::cout << "\nSystem Configuration:" << std::endl;
    std::cout << "  Available CPU cores: " << num_workers << std::endl;
    std::cout << "  Worker threads:      " << num_workers << std::endl;
    
    benchmark::Benchmark bench(num_workers);
    
    std::cout << "\n=== Running Benchmarks ===" << std::endl;
    
    auto cpu_result = bench.run_cpu_bound(10000, 500);
    benchmark::print_result(cpu_result);
    
    auto mixed_result = bench.run_mixed_workload(5000);
    benchmark::print_result(mixed_result);
    
    auto light_result = bench.run_light_tasks(50000);
    benchmark::print_result(light_result);
    
    bench.run_scalability_test();
    
    std::cout << "\n========================================" << std::endl;
    std::cout << "  Benchmark Complete" << std::endl;
    std::cout << "========================================" << std::endl;
    
    return 0;
}
