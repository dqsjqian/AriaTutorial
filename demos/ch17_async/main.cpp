// ch17: 协程、并发与取消
//
// 一个关键区分:
//   同步任务体 (没有真正切线程) -> 可以直接 blocking_get()
//   真异步任务体 (schedule_on 切了线程) -> 必须 start_detached() + 自己等
// blocking_get 的注释里写得很明白: "only safe if the task body is
// synchronous (no real async)"。混用会直接崩。
#include "aria/aria.hpp"
#include "aria/async/cancellation.hpp"
#include "aria/async/executor.hpp"
#include "aria/async/task.hpp"
#include "aria/async/when_all.hpp"

#include <future>
#include <stdexcept>
#include <chrono>
#include <iostream>
#include <thread>

using namespace aria;
using namespace aria::async;

/// 同步任务体: 不切线程, 直接就能取出结果。
Task<int> square(int x) {
    co_return x * x;
}

/// 真异步: 先切到线程池再干活。
Task<int> square_on_pool(ThreadPoolExecutor& pool, int x, int delay_ms) {
    co_await schedule_on(pool);
    std::this_thread::sleep_for(std::chrono::milliseconds{delay_ms});
    co_return x * x;
}

/// 以值传递结果通道。异常与成功都能唤醒等待者，不借用 main 的栈变量。
Task<void> deliver(Task<int> task, std::promise<int> result) {
    try { result.set_value(co_await std::move(task)); }
    catch (...) { result.set_exception(std::current_exception()); }
}

static int wait_for(Task<int> task) {
    std::promise<int> result;
    auto done = result.get_future();
    deliver(std::move(task), std::move(result)).start_detached();
    if (done.wait_for(std::chrono::seconds(10)) != std::future_status::ready)
        throw std::runtime_error("task timed out");
    return done.get();
}

int main() try {
    std::cout << "== 1. 同步任务体: blocking_get 直接取结果 ==\n";
    std::cout << "   square(7) = " << square(7).blocking_get() << '\n';

    std::cout << "\n== 2. 真异步: start_detached + 自己等 ==\n";
    ThreadPoolExecutor pool{4};

    const int single = wait_for(square_on_pool(pool, 9, 10));
    std::cout << "   square_on_pool(9) = " << single << '\n';

    std::cout << "\n== 3. when_all: 三个子任务一起等 ==\n";
    const auto started = std::chrono::steady_clock::now();
    // 不依赖临时协程 lambda 的捕获；执行器由 main 持有。
    auto parallel = [](ThreadPoolExecutor& executor) -> Task<int> {
        auto [a, b, c] = co_await when_all(
            square_on_pool(executor, 1, 60),
            square_on_pool(executor, 2, 60),
            square_on_pool(executor, 3, 60));
        co_return a + b + c;
    };
    const int total = wait_for(parallel(pool));
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - started).count();

    std::cout << "   1^2 + 2^2 + 3^2 = " << total << '\n';
    std::cout << "   三个各睡 60ms 的任务, 实测总耗时 " << elapsed
              << "ms (并发执行; 串行的话约 180ms)\n";

    std::cout << "\n== 4. 取消令牌 ==\n";
    CancellationSource source;
    auto token = source.token();

    std::cout << "   初始   is_cancelled = "
              << (token.is_cancelled() ? "true" : "false") << '\n';

    source.cancel();
    std::cout << "   取消后 is_cancelled = "
              << (token.is_cancelled() ? "true" : "false") << '\n';

    try {
        token.throw_if_cancelled();
        std::cout << "   throw_if_cancelled 没有抛异常\n";
    } catch (const OperationCancelled&) {
        std::cout << "   throw_if_cancelled 抛出 OperationCancelled\n";
    }

    std::cout << "\n== 5. 两个独立令牌互不影响 ==\n";
    CancellationSource parent;
    CancellationSource child;

    child.cancel();
    std::cout << "   子令牌已取消 = " << (child.token().is_cancelled() ? "true" : "false") << '\n';
    std::cout << "   父令牌已取消 = " << (parent.token().is_cancelled() ? "true" : "false")
              << " (父没被波及)\n";

    parent.cancel();
    std::cout << "   父令牌取消后 = " << (parent.token().is_cancelled() ? "true" : "false") << '\n';

    return (single == 81 && total == 14) ? 0 : 1;
} catch (const std::exception& e) {
    std::cerr << "异步任务失败: " << e.what() << '\n';
    return 1;
}