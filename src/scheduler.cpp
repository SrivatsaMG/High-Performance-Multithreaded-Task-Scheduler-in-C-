#include "task_scheduler/scheduler.hpp"

namespace task_scheduler {

Scheduler::Scheduler(SchedulerConfig config)
    : config_(std::move(config))
{
    workers_.reserve(config_.num_workers);
    for (std::size_t i = 0; i < config_.num_workers; ++i) {
        workers_.push_back(std::make_unique<Worker>(i, *this));
    }
}

Scheduler::~Scheduler() {
    stop();
}

void Scheduler::start() {
    if (running_.load(std::memory_order_acquire)) {
        return;
    }
    
    running_.store(true, std::memory_order_release);
    
    for (auto& worker : workers_) {
        worker->start();
    }
}

void Scheduler::stop() {
    if (!running_.load(std::memory_order_acquire)) {
        return;
    }
    
    running_.store(false, std::memory_order_release);
    
    notify_all_workers();
    
    for (auto& worker : workers_) {
        worker->request_stop();
    }
    
    for (auto& worker : workers_) {
        worker->join();
    }
}

void Scheduler::notify_all_workers() {
    for (auto& worker : workers_) {
        worker->notify();
    }
}

}
