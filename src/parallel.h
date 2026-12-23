// parallelFor(n, batch, f) runs f(i) for i in [0, n) on a persistent pool of threads.
#pragma once
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

class Pool {
public:
    static Pool& get() { static Pool p; return p; }
    void run(const std::function<void()>& work) {  // every worker and the caller execute `work` once
        std::lock_guard<std::mutex> one(callers_);
        { std::lock_guard<std::mutex> l(m_); work_ = &work; pending_ = int(th_.size()); gen_++; }
        wake_.notify_all(); work();
        std::unique_lock<std::mutex> l(m_); idle_.wait(l, [&] { return pending_ == 0; }); work_ = nullptr;
    }
private:
    Pool() {
        int n = std::clamp(int(std::thread::hardware_concurrency()) / 2, 2, 16) - 1;  // physical cores: hyperthreads do not help here
        for (int i = 0; i < n; i++) th_.emplace_back([this] {
            uint64_t seen = 0;
            for (;;) {
                const std::function<void()>* w;
                { std::unique_lock<std::mutex> l(m_); wake_.wait(l, [&] { return quit_ || gen_ != seen; }); if (quit_) return; seen = gen_; w = work_; }
                (*w)();
                { std::lock_guard<std::mutex> l(m_); if (--pending_ == 0) idle_.notify_one(); }
            }
        });
    }
    ~Pool() { { std::lock_guard<std::mutex> l(m_); quit_ = true; } wake_.notify_all(); for (auto& t : th_) t.join(); }
    std::mutex callers_, m_; std::condition_variable wake_, idle_; std::vector<std::thread> th_; const std::function<void()>* work_ = nullptr; int pending_ = 0; uint64_t gen_ = 0; bool quit_ = false;
};
template <class F> void parallelFor(int n, int batch, F f) {  // not re-entrant: f must not call parallelFor
    std::atomic<int> next{0};
    Pool::get().run([&] { for (int i; (i = next.fetch_add(batch)) < n;) for (int j = i; j < std::min(n, i + batch); j++) f(j); });
}
