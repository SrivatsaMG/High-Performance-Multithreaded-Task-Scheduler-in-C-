#include "task_scheduler/scheduler.hpp"
#include <iostream>
#include <chrono>
#include <atomic>

int main() {
    std::cout << "=== High-Performance Multithreaded Task Scheduler Demo ===" << std::endl;
    std::cout << std::endl;
    
    task_scheduler::SchedulerConfig config;
    config.num_workers = 4;
    config.enable_work_stealing = true;
    
    task_scheduler::Scheduler scheduler(config);
    
    std::cout << "Created scheduler with " << scheduler.num_workers() << " workers" << std::endl;
    std::cout << "Work stealing: " << (scheduler.work_stealing_enabled() ? "enabled" : "disabled") << std::endl;
    std::cout << std::endl;
    
    scheduler.start();
    std::cout << "Scheduler started" << std::endl;
    
    constexpr int NUM_TASKS = 1000;
    std::atomic<int> completed_tasks{0};
    
    auto start_time = std::chrono::high_resolution_clock::now();
    
    std::cout << "Submitting " << NUM_TASKS << " tasks..." << std::endl;
    
    for (int i = 0; i < NUM_TASKS; ++i) {
        scheduler.submit([&completed_tasks, i]() {
            volatile int sum = 0;
            for (int j = 0; j < 1000; ++j) {
                sum += j * i;
            }
            completed_tasks.fetch_add(1, std::memory_order_relaxed);
        });
    }
    
    while (completed_tasks.load(std::memory_order_acquire) < NUM_TASKS) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    auto end_time = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);
    
    std::cout << std::endl;
    std::cout << "=== Results ===" << std::endl;
    std::cout << "Tasks completed: " << completed_tasks.load() << "/" << NUM_TASKS << std::endl;
    std::cout << "Total time: " << duration.count() << " ms" << std::endl;
    std::cout << "Throughput: " << (NUM_TASKS * 1000.0 / duration.count()) << " tasks/second" << std::endl;
    
    auto stats = scheduler.get_stats();
    std::cout << std::endl;
    std::cout << "=== Scheduler Statistics ===" << std::endl;
    std::cout << "Total tasks executed: " << stats.total_tasks_executed << std::endl;
    std::cout << "Total tasks stolen: " << stats.total_tasks_stolen << std::endl;
    std::cout << "Steal attempts: " << stats.total_steal_attempts << std::endl;
    std::cout << "Steal success rate: " << (stats.steal_success_rate * 100) << "%" << std::endl;
    std::cout << "Idle cycles: " << stats.total_idle_cycles << std::endl;
    
    scheduler.stop();
    std::cout << std::endl;
    std::cout << "Scheduler stopped gracefully" << std::endl;
    
    return 0;
}
