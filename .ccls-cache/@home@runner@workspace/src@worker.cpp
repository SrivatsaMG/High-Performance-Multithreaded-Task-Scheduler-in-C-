#include "task_scheduler/worker.hpp"
#include "task_scheduler/scheduler.hpp"
#include <chrono>

namespace task_scheduler {

Worker::Worker(std::size_t id, Scheduler& scheduler)
    : id_(id)
    , scheduler_(scheduler)
    , rng_(static_cast<unsigned int>(id + 
           std::chrono::steady_clock::now().time_since_epoch().count()))
{
}

Worker::~Worker() {
    request_stop();
}

void Worker::start() {
    if (running_.load(std::memory_order_acquire)) {
        return;
    }
    
    running_.store(true, std::memory_order_release);
    thread_ = std::jthread([this](std::stop_token stop_token) {
        run(stop_token);
    });
}

void Worker::request_stop() {
    if (thread_.joinable()) {
        thread_.request_stop();
        notify();
    }
    running_.store(false, std::memory_order_release);
}

void Worker::submit(Task task) {
    queue_.push(std::move(task));
}

void Worker::notify() {
    cv_.notify_one();
}

void Worker::run(std::stop_token stop_token) {
    while (!stop_token.stop_requested()) {
        bool did_work = false;
        
        did_work = try_execute_local();
        
        if (!did_work && scheduler_.work_stealing_enabled()) {
            did_work = try_steal_task();
        }
        
        if (!did_work) {
            wait_for_work(stop_token);
        }
    }
    
    while (auto task = queue_.pop()) {
        (*task)();
        scheduler_.task_completed();
        stats_.tasks_executed.fetch_add(1, std::memory_order_relaxed);
    }
    
    running_.store(false, std::memory_order_release);
}

bool Worker::try_execute_local() {
    auto task = queue_.pop();
    if (task) {
        (*task)();
        scheduler_.task_completed();
        stats_.tasks_executed.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    return false;
}

bool Worker::try_steal_task() {
    const auto& workers = scheduler_.workers();
    std::size_t num_workers = workers.size();
    
    if (num_workers <= 1) {
        return false;
    }
    
    std::uniform_int_distribution<std::size_t> dist(0, num_workers - 1);
    std::size_t start_idx = dist(rng_);
    
    for (std::size_t i = 0; i < num_workers; ++i) {
        std::size_t victim_idx = (start_idx + i) % num_workers;
        
        if (victim_idx == id_) {
            continue;
        }
        
        stats_.steal_attempts.fetch_add(1, std::memory_order_relaxed);
        
        auto task = workers[victim_idx]->queue().steal();
        if (task) {
            (*task)();
            scheduler_.task_completed();
            stats_.tasks_executed.fetch_add(1, std::memory_order_relaxed);
            stats_.tasks_stolen.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
        
        stats_.steal_failures.fetch_add(1, std::memory_order_relaxed);
    }
    
    return false;
}

void Worker::wait_for_work(std::stop_token& stop_token) {
    stats_.idle_cycles.fetch_add(1, std::memory_order_relaxed);
    
    std::unique_lock<std::mutex> lock(wait_mutex_);
    cv_.wait_for(lock, stop_token, std::chrono::milliseconds(1), [this, &stop_token]() {
        return !queue_.empty() || stop_token.stop_requested();
    });
}

}
