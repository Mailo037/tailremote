#pragma once
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace tv {

enum class PhoneAskState { Gone, Waiting, Seen, Declined, Sharing };

// Questions from the user of this PC to a phone: may I see your screen? The phone keeps a request open
// and learns about them at once. Only in memory, and each question ends by itself.
class PhoneAsks {
public:
    explicit PhoneAsks(std::chrono::milliseconds lifetime = std::chrono::minutes(2));

    // Replaces an older question to the same phone. 0 when too many are open.
    uint64_t ask(const std::string& phone);
    void cancel(uint64_t id);
    PhoneAskState state(uint64_t id, std::string* phone = nullptr);

    // For the phone. Returns at once unless `seen` is the open question (0 for none). Then it waits for a change.
    // False when too many phones wait already.
    bool wait(const std::string& phone, uint64_t seen, std::chrono::milliseconds limit, const std::atomic<bool>* stop,
              uint64_t& open);
    void decline(const std::string& phone, uint64_t id);
    void sharing(const std::string& phone);

private:
    static constexpr int kMaxWaiting = 16;
    static constexpr size_t kMaxAsks = 16;

    struct Ask {
        uint64_t id = 0;
        std::string phone;
        PhoneAskState state = PhoneAskState::Waiting;
        std::chrono::steady_clock::time_point until;
    };
    void expireLocked();
    Ask* openLocked(const std::string& phone);

    std::mutex mutex_;
    std::condition_variable changed_;
    std::chrono::milliseconds lifetime_;
    std::vector<Ask> asks_;
    uint64_t last_ = 0;
    int waiting_ = 0;
};

} // namespace tv
