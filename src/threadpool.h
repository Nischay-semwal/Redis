
#pragma once

#include <vector>
#include <thread>
#include <queue>
#include <functional>
#include <mutex>
#include <condition_variable>
#include <stdexcept>
#include <utility>
#include <exception>

class ThreadPool {

private:

    std::vector<std::thread> workers;
    std::queue<std::function<void()>> tasks;

    std::mutex mtx;
    std::condition_variable cv;

    bool stopped;

public:

    ThreadPool(int numThreads) : stopped(false) {

        if (numThreads <= 0) {
            throw std::invalid_argument(
                "Thread count must be greater than zero"
            );
        }

        try {

            for (int i = 0; i < numThreads; i++) {

                workers.emplace_back([this]() {

                    while (true) {

                        std::function<void()> task;

                        {
                            std::unique_lock<std::mutex> lock(mtx);

                            cv.wait(lock, [this] {
                                return !tasks.empty() || stopped;
                            });

                            if (tasks.empty() && stopped) {
                                return;
                            }

                            task = std::move(tasks.front());
                            tasks.pop();
                        }

                        try {
                            task();
                        }
                        catch (const std::exception& e) {
                            // Prevent one failed task from
                            // terminating the worker thread.
                            // Log the exception in production.
                        }
                        catch (...) {
                            // Handle unknown exceptions.
                        }
                    }
                });
            }

        }
        catch (...) {

            {
                std::lock_guard<std::mutex> lock(mtx);
                stopped = true;
            }

            cv.notify_all();

            for (auto& worker : workers) {
                if (worker.joinable()) {
                    worker.join();
                }
            }

            throw;
        }
    }

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    ~ThreadPool() {

        {
            std::lock_guard<std::mutex> lock(mtx);
            stopped = true;
        }

        cv.notify_all();

        for (auto& worker : workers) {
            if (worker.joinable()) {
                worker.join();
            }
        }
    }

    void enqueue(std::function<void()> task) {

        {
            std::lock_guard<std::mutex> lock(mtx);

            if (stopped) {
                throw std::runtime_error(
                    "ThreadPool is stopped"
                );
            }

            tasks.push(std::move(task));
        }

        cv.notify_one();
    }
};
