#include "UacWatch.h"
#include <utility>

namespace tv {
namespace {
// Longer than the pause a device makes between two requests.
constexpr uint64_t kWatchedMs = 45000;
// Windows needs a moment to check a password.
constexpr uint64_t kReplyMs = 2500;
}

UacWatch::UacWatch() {
    FILETIME now{};
    GetSystemTimeAsFileTime(&now);
    ask_.revision = (static_cast<uint64_t>(now.dwHighDateTime) << 32 | now.dwLowDateTime) / 10000;
}

bool UacWatch::watched() const {
    const uint64_t asked = lastAskedMs_.load(std::memory_order_relaxed);
    return asked && GetTickCount64() - asked < kWatchedMs;
}

void UacWatch::update(UacPrompt prompt, DWORD pid, std::string (*capture)(DWORD pid)) {
    std::unique_lock lock(mutex_);
    if (prompt == UacPrompt::None) pid = 0;
    const bool rejected = answeredAtMs_ && GetTickCount64() - answeredAtMs_ >= kReplyMs;
    if (ask_.prompt == prompt && ask_.pid == pid && !(rejected && pid)) {
        settlingPid_ = 0;
        return;
    }
    // The prompt fades in, so announce it one call later, when the picture shows all of it.
    if (prompt != UacPrompt::None && ask_.pid != pid && settlingPid_ != pid) {
        settlingPid_ = pid;
        if (ask_.prompt == UacPrompt::None) return;
        prompt = UacPrompt::None;
        pid = 0;
    } else {
        settlingPid_ = 0;
    }
    std::string image;
    if (prompt != UacPrompt::None && prompt != UacPrompt::Unreachable && capture) {
        lock.unlock();
        image = capture(pid);
        lock.lock();
    }
    ask_.revision += 1;
    if (rejected || ask_.pid != pid) answeredAtMs_ = 0;
    if (ask_.pid != pid) ask_.id = pid ? ask_.revision : 0;
    ask_.pid = pid;
    ask_.prompt = prompt;
    ask_.image = std::move(image);
    changed_.notify_all();
}

bool UacWatch::wait(uint64_t seen, std::chrono::milliseconds limit, const std::atomic<bool>* stop, UacAsk& out) {
    lastAskedMs_.store(GetTickCount64(), std::memory_order_relaxed);
    const auto deadline = std::chrono::steady_clock::now() + limit;
    std::unique_lock lock(mutex_);
    if (waiting_ >= kMaxWaiting) return false;
    ++waiting_;
    while (ask_.revision == seen && std::chrono::steady_clock::now() < deadline &&
           !(stop && stop->load(std::memory_order_relaxed))) {
        // Short steps, because the server does not wake this when it stops.
        changed_.wait_for(lock, std::chrono::milliseconds(250));
        lastAskedMs_.store(GetTickCount64(), std::memory_order_relaxed);
    }
    --waiting_;
    out = ask_;
    lock.unlock();
    lastAskedMs_.store(GetTickCount64(), std::memory_order_relaxed);
    return true;
}

void UacWatch::answered() {
    std::lock_guard lock(mutex_);
    answeredAtMs_ = GetTickCount64();
}

UacAsk UacWatch::current() const {
    std::lock_guard lock(mutex_);
    return ask_;
}

} // namespace tv
