#include "task_scheduler/scheduler.hpp"
#include <iostream>
#include <atomic>
#include <vector>
#include <chrono>
#include <cassert>
#include <sstream>
#include <iomanip>

namespace test {

struct TestResult {
    std::string name;
    bool passed;
    std::string message;
    double duration_ms;
};

class TestRunner {
public:
    template<typename F>
    void run_test(const std::string& name, F&& test_fn) {
        std::cout << "Running: " << name << "... " << std::flush;
        
        auto start = std::chrono::high_resolution_clock::now();
        
        TestResult result;
        result.name = name;
        
        try {
            test_fn();
            result.passed = true;
            result.message = "OK";
        } catch (const std::exception& e) {
            result.passed = false;
            result.message = e.what();
        } catch (...) {
            result.passed = false;
            result.message = "Unknown exception";
        }
        
        auto end = std::chrono::high_resolution_clock::now();
        result.duration_ms = std::chrono::duration<double, std::milli>(end - start).count();
        
        if (result.passed) {
            std::cout << "\033[32mPASSED\033[0m";
        } else {
            std::cout << "\033[31mFAILED\033[0m - " << result.message;
        }
        std::cout << " (" << std::fixed << std::setprecision(2) << result.duration_ms << " ms)" << std::endl;
        
        results_.push_back(result);
    }
    
    void print_summary() {
        std::cout << std::endl;
        std::cout << "======================================" << std::endl;
        std::cout << "           TEST SUMMARY" << std::endl;
        std::cout << "======================================" << std::endl;
        
        int passed = 0, failed = 0;
        double total_time = 0;
        
        for (const auto& r : results_) {
            if (r.passed) ++passed;
            else ++failed;
            total_time += r.duration_ms;
        }
        
        std::cout << "Total tests: " << results_.size() << std::endl;
        std::cout << "\033[32mPassed: " << passed << "\033[0m" << std::endl;
        if (failed > 0) {
            std::cout << "\033[31mFailed: " << failed << "\033[0m" << std::endl;
        }
        std::cout << "Total time: " << std::fixed << std::setprecision(2) << total_time << " ms" << std::endl;
        std::cout << "======================================" << std::endl;
    }
    
    bool all_passed() const {
        for (const auto& r : results_) {
            if (!r.passed) return false;
        }
        return true;
    }
    
private:
    std::vector<TestResult> results_;
};

#define ASSERT_TRUE(cond) \
    if (!(cond)) { throw std::runtime_error("Assertion failed: " #cond); }

#define ASSERT_EQ(a, b) \
    if ((a) != (b)) { \
        std::ostringstream oss; \
        oss << "Assertion failed: " << #a << " == " << #b << " (" << (a) << " != " << (b) << ")"; \
        throw std::runtime_error(oss.str()); \
    }

#define ASSERT_GE(a, b) \
    if ((a) < (b)) { \
        std::ostringstream oss; \
        oss << "Assertion failed: " << #a << " >= " << #b << " (" << (a) << " < " << (b) << ")"; \
        throw std::runtime_error(oss.str()); \
    }

void test_scheduler_creation() {
    task_scheduler::SchedulerConfig config;
    config.num_workers = 4;
    
    task_scheduler::Scheduler scheduler(config);
    
    ASSERT_EQ(scheduler.num_workers(), 4);
    ASSERT_TRUE(!scheduler.is_running());
}

void test_scheduler_start_stop() {
    task_scheduler::SchedulerConfig config;
    config.num_workers = 2;
    
    task_scheduler::Scheduler scheduler(config);
    
    ASSERT_TRUE(!scheduler.is_running());
    
    scheduler.start();
    ASSERT_TRUE(scheduler.is_running());
    
    scheduler.stop();
    ASSERT_TRUE(!scheduler.is_running());
}

void test_single_task_execution() {
    task_scheduler::SchedulerConfig config;
    config.num_workers = 2;
    
    task_scheduler::Scheduler scheduler(config);
    scheduler.start();
    
    std::atomic<bool> task_executed{false};
    
    scheduler.submit([&task_executed]() {
        task_executed.store(true, std::memory_order_release);
    });
    
    auto timeout = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!task_executed.load(std::memory_order_acquire)) {
        if (std::chrono::steady_clock::now() > timeout) {
            throw std::runtime_error("Task execution timeout");
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    
    scheduler.stop();
    
    ASSERT_TRUE(task_executed.load());
}

void test_multiple_task_execution() {
    task_scheduler::SchedulerConfig config;
    config.num_workers = 4;
    
    task_scheduler::Scheduler scheduler(config);
    scheduler.start();
    
    constexpr int NUM_TASKS = 100;
    std::atomic<int> counter{0};
    
    for (int i = 0; i < NUM_TASKS; ++i) {
        scheduler.submit([&counter]() {
            counter.fetch_add(1, std::memory_order_relaxed);
        });
    }
    
    auto timeout = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (counter.load(std::memory_order_acquire) < NUM_TASKS) {
        if (std::chrono::steady_clock::now() > timeout) {
            throw std::runtime_error("Tasks execution timeout");
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    
    scheduler.stop();
    
    ASSERT_EQ(counter.load(), NUM_TASKS);
}

void test_work_stealing() {
    task_scheduler::SchedulerConfig config;
    config.num_workers = 4;
    config.enable_work_stealing = true;
    
    task_scheduler::Scheduler scheduler(config);
    scheduler.start();
    
    constexpr int NUM_TASKS = 500;
    std::atomic<int> counter{0};
    
    for (int i = 0; i < NUM_TASKS; ++i) {
        scheduler.submit([&counter]() {
            volatile int sum = 0;
            for (int j = 0; j < 100; ++j) {
                sum += j;
            }
            counter.fetch_add(1, std::memory_order_relaxed);
        });
    }
    
    auto timeout = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    while (counter.load(std::memory_order_acquire) < NUM_TASKS) {
        if (std::chrono::steady_clock::now() > timeout) {
            throw std::runtime_error("Tasks execution timeout");
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    auto stats = scheduler.get_stats();
    
    scheduler.stop();
    
    ASSERT_EQ(counter.load(), NUM_TASKS);
    ASSERT_GE(stats.total_tasks_executed, static_cast<std::size_t>(NUM_TASKS));
}

void test_graceful_shutdown() {
    task_scheduler::SchedulerConfig config;
    config.num_workers = 2;
    
    task_scheduler::Scheduler scheduler(config);
    scheduler.start();
    
    constexpr int NUM_TASKS = 50;
    std::atomic<int> counter{0};
    
    for (int i = 0; i < NUM_TASKS; ++i) {
        scheduler.submit([&counter]() {
            std::this_thread::sleep_for(std::chrono::microseconds(100));
            counter.fetch_add(1, std::memory_order_relaxed);
        });
    }
    
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    
    scheduler.stop();
    
    ASSERT_GE(counter.load(), 1);
}

void test_load_balancing() {
    task_scheduler::SchedulerConfig config;
    config.num_workers = 4;
    config.enable_work_stealing = true;
    
    task_scheduler::Scheduler scheduler(config);
    scheduler.start();
    
    constexpr int NUM_TASKS = 400;
    std::atomic<int> counter{0};
    
    for (int i = 0; i < NUM_TASKS; ++i) {
        scheduler.submit([&counter]() {
            volatile int sum = 0;
            for (int j = 0; j < 50; ++j) {
                sum += j;
            }
            counter.fetch_add(1, std::memory_order_relaxed);
        });
    }
    
    auto timeout = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    while (counter.load(std::memory_order_acquire) < NUM_TASKS) {
        if (std::chrono::steady_clock::now() > timeout) {
            throw std::runtime_error("Tasks execution timeout");
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    scheduler.stop();
    
    ASSERT_EQ(counter.load(), NUM_TASKS);
}

void test_task_queue_operations() {
    task_scheduler::WorkStealingQueue queue;
    
    ASSERT_TRUE(queue.empty());
    ASSERT_EQ(queue.size(), 0);
    
    int value = 0;
    queue.push([&value]() { value = 42; });
    
    ASSERT_TRUE(!queue.empty());
    ASSERT_EQ(queue.size(), 1);
    
    auto task = queue.pop();
    ASSERT_TRUE(task.has_value());
    (*task)();
    ASSERT_EQ(value, 42);
    
    ASSERT_TRUE(queue.empty());
}

void test_task_queue_stealing() {
    task_scheduler::WorkStealingQueue queue;
    
    std::vector<int> results;
    std::mutex results_mutex;
    
    for (int i = 0; i < 5; ++i) {
        queue.push([i, &results, &results_mutex]() {
            std::lock_guard<std::mutex> lock(results_mutex);
            results.push_back(i);
        });
    }
    
    ASSERT_EQ(queue.size(), 5);
    
    auto stolen = queue.steal();
    ASSERT_TRUE(stolen.has_value());
    (*stolen)();
    
    ASSERT_EQ(queue.size(), 4);
    ASSERT_EQ(results.size(), 1);
    ASSERT_EQ(results[0], 0);
    
    auto popped = queue.pop();
    ASSERT_TRUE(popped.has_value());
    (*popped)();
    
    ASSERT_EQ(queue.size(), 3);
    ASSERT_EQ(results.size(), 2);
    ASSERT_EQ(results[1], 4);
}

}

int main() {
    std::cout << "======================================" << std::endl;
    std::cout << "  Task Scheduler Unit Tests" << std::endl;
    std::cout << "======================================" << std::endl;
    std::cout << std::endl;
    
    test::TestRunner runner;
    
    runner.run_test("Scheduler Creation", test::test_scheduler_creation);
    runner.run_test("Scheduler Start/Stop", test::test_scheduler_start_stop);
    runner.run_test("Single Task Execution", test::test_single_task_execution);
    runner.run_test("Multiple Task Execution", test::test_multiple_task_execution);
    runner.run_test("Work Stealing", test::test_work_stealing);
    runner.run_test("Graceful Shutdown", test::test_graceful_shutdown);
    runner.run_test("Load Balancing", test::test_load_balancing);
    runner.run_test("Task Queue Operations", test::test_task_queue_operations);
    runner.run_test("Task Queue Stealing", test::test_task_queue_stealing);
    
    runner.print_summary();
    
    return runner.all_passed() ? 0 : 1;
}
