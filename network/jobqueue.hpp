#pragma once
#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <chrono>
#include <thread>
#include <stdexcept>
#include <condition_variable>
#include <queue>
#include <mutex>

struct job
{
    int id;
    long long n;
    size_t index;
};

class JobQueue
{
public:
    JobQueue() = default;

    JobQueue(const JobQueue &) = delete;
    JobQueue &operator=(const JobQueue &) = delete;

    bool push(const job &j)
    {
        {
            std::lock_guard<std::mutex> lock(m_);

            if (closed_)
                return false;

            q_.push(j);
        }

        cv_.notify_one();
        return true;
    }

    bool pop(job &out)
    {
        std::unique_lock<std::mutex> lock(m_);

        cv_.wait(lock, [&]()
                 { return !q_.empty() || closed_; });

        if (q_.empty() && closed_)
            return false;

        out = q_.front(); // Copy the job to the output parameter
        q_.pop();         // Remove the job from the queue

        return true;
    }

    void close()
    {
        {
            std::lock_guard<std::mutex> lock(m_);
            closed_ = true; // Mark the queue as closed
        }

        cv_.notify_all();
    }

private:
    bool closed_ = false;

    std::queue<job> q_;
    std::mutex m_;
    std::condition_variable cv_;
};
