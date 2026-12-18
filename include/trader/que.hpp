#pragma once

#include <condition_variable>
#include <cstdint>
#include <future>
#include <mutex>
#include <queue>
#include <string>
#include <utility>

struct CommandResult {
    bool ok = false;
    std::string output;
};

struct Command {
    uint64_t job_id = 0;
    char module = '\0';
    std::string payload;
    std::promise<CommandResult> reply; // Filled by the module handling this command
};

class CommandQueue {
public:
    // Pushes a command and returns a future the caller can wait on for the result
    std::future<CommandResult> push(Command cmd) {
        std::future<CommandResult> fut = cmd.reply.get_future();
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (closed_) {
                std::promise<CommandResult> closed_promise;
                closed_promise.set_value(CommandResult{false, "Queue closed"});
                return closed_promise.get_future();
            }
            queue_.push(std::move(cmd));
        }
        cv_.notify_one();
        return fut;
    }

    bool pop(Command& out) {
        std::unique_lock<std::mutex> lock(mutex_);
        cv_.wait(lock, [this] {
            return closed_ || !queue_.empty();
        });

        if (queue_.empty()) {
            return false;
        }

        out = std::move(queue_.front());
        queue_.pop();
        return true;
    }

    void close() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            closed_ = true;
        }
        cv_.notify_all();
    }

private:
    std::mutex mutex_;
    std::condition_variable cv_;
    std::queue<Command> queue_;
    bool closed_ = false;
};