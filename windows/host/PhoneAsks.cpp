#include "PhoneAsks.h"
#include <algorithm>

namespace tv {

PhoneAsks::PhoneAsks(std::chrono::milliseconds lifetime) : lifetime_(lifetime) {
    // Starts at the time, so that a phone never mistakes a new question for one from before a restart.
    last_ = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count());
}

void PhoneAsks::expireLocked() {
    const auto now = std::chrono::steady_clock::now();
    std::erase_if(asks_, [&](const Ask& ask) { return now >= ask.until; });
}

PhoneAsks::Ask* PhoneAsks::openLocked(const std::string& phone) {
    for (auto& ask : asks_)
        if (ask.phone == phone && (ask.state == PhoneAskState::Waiting || ask.state == PhoneAskState::Seen)) return &ask;
    return nullptr;
}

uint64_t PhoneAsks::ask(const std::string& phone) {
    std::lock_guard lock(mutex_);
    expireLocked();
    std::erase_if(asks_, [&](const Ask& ask) { return ask.phone == phone; });
    if (asks_.size() >= kMaxAsks) return 0;
    asks_.push_back({++last_, phone, PhoneAskState::Waiting, std::chrono::steady_clock::now() + lifetime_});
    changed_.notify_all();
    return last_;
}

void PhoneAsks::cancel(uint64_t id) {
    std::lock_guard lock(mutex_);
    std::erase_if(asks_, [&](const Ask& ask) { return ask.id == id; });
    changed_.notify_all();
}

PhoneAskState PhoneAsks::state(uint64_t id, std::string* phone) {
    std::lock_guard lock(mutex_);
    expireLocked();
    for (const auto& ask : asks_) {
        if (ask.id != id) continue;
        if (phone) *phone = ask.phone;
        return ask.state;
    }
    return PhoneAskState::Gone;
}

bool PhoneAsks::wait(const std::string& phone, uint64_t seen, std::chrono::milliseconds limit,
                     const std::atomic<bool>* stop, uint64_t& open) {
    const auto deadline = std::chrono::steady_clock::now() + limit;
    std::unique_lock lock(mutex_);
    if (waiting_ >= kMaxWaiting) return false;
    ++waiting_;
    for (;;) {
        expireLocked();
        Ask* ask = openLocked(phone);
        open = ask ? ask->id : 0;
        // The phone names the question it got, so now it is certain that it arrived.
        if (ask && open == seen) ask->state = PhoneAskState::Seen;
        if (open != seen || std::chrono::steady_clock::now() >= deadline ||
            (stop && stop->load(std::memory_order_relaxed))) break;
        // Short steps, because the server does not wake this when it stops.
        changed_.wait_for(lock, std::chrono::milliseconds(250));
    }
    --waiting_;
    return true;
}

void PhoneAsks::decline(const std::string& phone, uint64_t id) {
    std::lock_guard lock(mutex_);
    Ask* ask = openLocked(phone);
    if (!ask || ask->id != id) return;
    ask->state = PhoneAskState::Declined;
    changed_.notify_all();
}

void PhoneAsks::sharing(const std::string& phone) {
    std::lock_guard lock(mutex_);
    if (Ask* ask = openLocked(phone)) ask->state = PhoneAskState::Sharing;
    changed_.notify_all();
}

} // namespace tv
