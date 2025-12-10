#ifndef TASK_SCHEDULER_TASK_QUEUE_HPP
#define TASK_SCHEDULER_TASK_QUEUE_HPP

#include <atomic>
#include <deque>
#include <functional>
#include <mutex>
#include <optional>
#include <cstddef>

namespace task_scheduler {

using Task = std::function<void()>;

constexpr std::size_t CACHE_LINE_SIZE = 64;

template <typename T>
struct alignas(CACHE_LINE_SIZE) CacheLineAligned {
    T value;
    
    CacheLineAligned() = default;
    explicit CacheLineAligned(T val) : value(std::move(val)) {}
    
    T& get() { return value; }
    const T& get() const { return value; }
};

class WorkStealingQueue {
public:
    WorkStealingQueue() = default;
    
    WorkStealingQueue(const WorkStealingQueue&) = delete;
    WorkStealingQueue& operator=(const WorkStealingQueue&) = delete;
    
    WorkStealingQueue(WorkStealingQueue&&) = delete;
    WorkStealingQueue& operator=(WorkStealingQueue&&) = delete;
    
    void push(Task task) {
        std::lock_guard<std::mutex> lock(mutex_);
        tasks_.push_back(std::move(task));
        size_.fetch_add(1, std::memory_order_release);
    }
    
    std::optional<Task> pop() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (tasks_.empty()) {
            return std::nullopt;
        }
        Task task = std::move(tasks_.back());
        tasks_.pop_back();
        size_.fetch_sub(1, std::memory_order_release);
        return task;
    }
    
    std::optional<Task> steal() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (tasks_.empty()) {
            return std::nullopt;
        }
        Task task = std::move(tasks_.front());
        tasks_.pop_front();
        size_.fetch_sub(1, std::memory_order_release);
        return task;
    }
    
    [[nodiscard]] std::size_t size() const noexcept {
        return size_.load(std::memory_order_acquire);
    }
    
    [[nodiscard]] bool empty() const noexcept {
        return size() == 0;
    }
    
    void clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        tasks_.clear();
        size_.store(0, std::memory_order_release);
    }

private:
    std::deque<Task> tasks_;
    mutable std::mutex mutex_;
    alignas(CACHE_LINE_SIZE) std::atomic<std::size_t> size_{0};
    
    char padding_[CACHE_LINE_SIZE - sizeof(std::atomic<std::size_t>)];
};

}

#endif
