#ifndef TASK_SCHEDULER_WORKER_HPP
#define TASK_SCHEDULER_WORKER_HPP

#include "task_queue.hpp"
#include <thread>
#include <atomic>
#include <random>
#include <vector>
#include <condition_variable>
#include <memory>
#include <stop_token>

namespace task_scheduler {

class Scheduler;

struct alignas(CACHE_LINE_SIZE) WorkerStats {
    std::atomic<std::size_t> tasks_executed{0};
    std::atomic<std::size_t> tasks_stolen{0};
    std::atomic<std::size_t> steal_attempts{0};
    std::atomic<std::size_t> steal_failures{0};
    std::atomic<std::size_t> idle_cycles{0};
    
    char padding_[CACHE_LINE_SIZE - 5 * sizeof(std::atomic<std::size_t>)];
    
    void reset() {
        tasks_executed.store(0, std::memory_order_relaxed);
        tasks_stolen.store(0, std::memory_order_relaxed);
        steal_attempts.store(0, std::memory_order_relaxed);
        steal_failures.store(0, std::memory_order_relaxed);
        idle_cycles.store(0, std::memory_order_relaxed);
    }
};

class Worker {
public:
    Worker(std::size_t id, Scheduler& scheduler);
    
    ~Worker();
    
    Worker(const Worker&) = delete;
    Worker& operator=(const Worker&) = delete;
    Worker(Worker&&) = delete;
    Worker& operator=(Worker&&) = delete;
    
    void start();
    
    void request_stop();
    
    void submit(Task task);
    
    [[nodiscard]] std::size_t id() const noexcept { return id_; }
    
    [[nodiscard]] WorkStealingQueue& queue() noexcept { return queue_; }
    
    [[nodiscard]] const WorkerStats& stats() const noexcept { return stats_; }
    
    void notify();
    
    [[nodiscard]] bool is_running() const noexcept { 
        return running_.load(std::memory_order_acquire); 
    }

private:
    void run(std::stop_token stop_token);
    
    bool try_execute_local();
    
    bool try_steal_task();
    
    void wait_for_work(std::stop_token& stop_token);
    
    std::size_t id_;
    Scheduler& scheduler_;
    WorkStealingQueue queue_;
    WorkerStats stats_;
    
    std::jthread thread_;
    std::atomic<bool> running_{false};
    
    std::mutex wait_mutex_;
    std::condition_variable_any cv_;
    
    std::mt19937 rng_;
};

}

#endif
