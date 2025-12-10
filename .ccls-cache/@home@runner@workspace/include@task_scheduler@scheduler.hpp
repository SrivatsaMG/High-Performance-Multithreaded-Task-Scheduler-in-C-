#ifndef TASK_SCHEDULER_SCHEDULER_HPP
#define TASK_SCHEDULER_SCHEDULER_HPP

#include "worker.hpp"
#include <vector>
#include <memory>
#include <atomic>
#include <thread>

namespace task_scheduler {

struct SchedulerConfig {
    std::size_t num_workers = 0;
    bool enable_work_stealing = true;
    
    static SchedulerConfig defaults() {
        SchedulerConfig config;
        config.num_workers = std::thread::hardware_concurrency();
        if (config.num_workers == 0) {
            config.num_workers = 4;
        }
        return config;
    }
};

struct SchedulerStats {
    std::size_t total_tasks_executed = 0;
    std::size_t total_tasks_stolen = 0;
    std::size_t total_steal_attempts = 0;
    std::size_t total_steal_failures = 0;
    std::size_t total_idle_cycles = 0;
    double steal_success_rate = 0.0;
    
    static SchedulerStats aggregate(const std::vector<std::unique_ptr<Worker>>& workers) {
        SchedulerStats stats;
        for (const auto& worker : workers) {
            const auto& ws = worker->stats();
            stats.total_tasks_executed += ws.tasks_executed.load(std::memory_order_relaxed);
            stats.total_tasks_stolen += ws.tasks_stolen.load(std::memory_order_relaxed);
            stats.total_steal_attempts += ws.steal_attempts.load(std::memory_order_relaxed);
            stats.total_steal_failures += ws.steal_failures.load(std::memory_order_relaxed);
            stats.total_idle_cycles += ws.idle_cycles.load(std::memory_order_relaxed);
        }
        if (stats.total_steal_attempts > 0) {
            stats.steal_success_rate = static_cast<double>(stats.total_tasks_stolen) / 
                                       static_cast<double>(stats.total_steal_attempts);
        }
        return stats;
    }
};

class Scheduler {
public:
    explicit Scheduler(SchedulerConfig config = SchedulerConfig::defaults());
    
    ~Scheduler();
    
    Scheduler(const Scheduler&) = delete;
    Scheduler& operator=(const Scheduler&) = delete;
    Scheduler(Scheduler&&) = delete;
    Scheduler& operator=(Scheduler&&) = delete;
    
    void start();
    
    void stop();
    
    template <typename F>
    void submit(F&& task) {
        if (!running_.load(std::memory_order_acquire)) {
            return;
        }
        
        std::size_t worker_id = next_worker_.fetch_add(1, std::memory_order_relaxed) % workers_.size();
        workers_[worker_id]->submit(std::forward<F>(task));
        workers_[worker_id]->notify();
        
        pending_tasks_.fetch_add(1, std::memory_order_release);
    }
    
    [[nodiscard]] std::size_t num_workers() const noexcept { 
        return workers_.size(); 
    }
    
    [[nodiscard]] bool is_running() const noexcept { 
        return running_.load(std::memory_order_acquire); 
    }
    
    [[nodiscard]] std::size_t pending_tasks() const noexcept {
        return pending_tasks_.load(std::memory_order_acquire);
    }
    
    [[nodiscard]] SchedulerStats get_stats() const {
        return SchedulerStats::aggregate(workers_);
    }
    
    [[nodiscard]] bool work_stealing_enabled() const noexcept {
        return config_.enable_work_stealing;
    }
    
    [[nodiscard]] const std::vector<std::unique_ptr<Worker>>& workers() const noexcept {
        return workers_;
    }
    
    void task_completed() {
        pending_tasks_.fetch_sub(1, std::memory_order_release);
    }
    
    void notify_all_workers();

private:
    SchedulerConfig config_;
    std::vector<std::unique_ptr<Worker>> workers_;
    
    alignas(CACHE_LINE_SIZE) std::atomic<bool> running_{false};
    alignas(CACHE_LINE_SIZE) std::atomic<std::size_t> next_worker_{0};
    alignas(CACHE_LINE_SIZE) std::atomic<std::size_t> pending_tasks_{0};
};

}

#endif
