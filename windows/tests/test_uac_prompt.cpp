#include "../host/rtc/UacPrompt.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

using namespace tv;

static int g_checks = 0;

#define CHECK(cond)                                                                      \
    do {                                                                                 \
        ++g_checks;                                                                      \
        if (!(cond)) {                                                                   \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);         \
            std::exit(1);                                                                \
        }                                                                                \
    } while (0)

namespace {

std::vector<uint8_t> message(uint8_t answer, std::string_view secret) {
    std::vector<uint8_t> out{0x09u, answer, static_cast<uint8_t>(secret.size() & 0xFFu), static_cast<uint8_t>(secret.size() >> 8)};
    out.insert(out.end(), secret.begin(), secret.end());
    return out;
}

bool parse(const std::vector<uint8_t>& bytes, UacReply& out) { return parseUacReply(bytes.data(), bytes.size(), out); }

void testPolicy() {
    const UacPolicy defaults;
    CHECK(!uacNeedsCredentials(defaults, true));
    CHECK(uacNeedsCredentials(defaults, false));
    UacPolicy strict;
    strict.admin = 1;
    CHECK(uacNeedsCredentials(strict, true));
    strict.admin = 3;
    CHECK(uacNeedsCredentials(strict, true));
    UacPolicy protection;
    protection.approvalMode = 2;
    CHECK(uacNeedsCredentials(protection, true));
    protection.protectedAdmin = 2;
    CHECK(!uacNeedsCredentials(protection, true));
}

void testParse() {
    UacReply reply;
    CHECK(parse(message(1, "p\xC3\xA4ss 1"), reply));
    CHECK(reply.answer == UacAnswer::Allow && reply.secret == L"p\u00E4ss 1");
    CHECK(parse(message(0, ""), reply));
    CHECK(reply.answer == UacAnswer::Deny && reply.secret.empty());

    CHECK(!parse(message(2, ""), reply));
    CHECK(!parse(message(1, "a\nb"), reply) && reply.secret.empty());
    CHECK(!parse(message(1, "a\tb"), reply));
    CHECK(!parse(message(1, "\xC3"), reply));
    CHECK(!parse(message(1, std::string(513, 'a')), reply));
    CHECK(parse(message(1, std::string(512, 'a')), reply));
    auto cut = message(1, "abc");
    cut.pop_back();
    CHECK(!parse(cut, reply));
    auto longer = message(1, "abc");
    longer.push_back('d');
    CHECK(!parse(longer, reply));
    CHECK(!parseUacReply(nullptr, 0, reply));
}

void testInput() {
    const auto deny = uacReplyInput({UacAnswer::Deny, L"ignored"});
    CHECK(deny.size() == 1 && deny[0].size() == 2);
    CHECK(deny[0][0].ki.wScan == 0x01 && !(deny[0][0].ki.dwFlags & KEYEVENTF_KEYUP));
    CHECK(deny[0][1].ki.dwFlags & KEYEVENTF_KEYUP);

    const auto allow = uacReplyInput({UacAnswer::Allow, L""});
    CHECK(allow.size() == 2);
    CHECK(allow[0][0].ki.wScan == 0x4B && (allow[0][0].ki.dwFlags & KEYEVENTF_EXTENDEDKEY));
    CHECK(allow[1][0].ki.wScan == 0x1C);

    const auto typed = uacReplyInput({UacAnswer::Allow, L"12"});
    CHECK(typed.size() == 2 && typed[0].size() == 4);
    CHECK(typed[0][0].ki.wScan == L'1' && (typed[0][0].ki.dwFlags & KEYEVENTF_UNICODE));
    CHECK(typed[0][2].ki.wScan == L'2' && (typed[0][3].ki.dwFlags & KEYEVENTF_KEYUP));
    CHECK(typed[1][0].ki.wScan == 0x1C);
}

} // namespace

int main() {
    testPolicy();
    testParse();
    testInput();
    // No prompt is open while tests run, so nothing may be reported and nothing typed.
    CHECK(currentUacPrompt() == UacPrompt::None);
    std::printf("PASS test_uac_prompt (%d checks)\n", g_checks);
    return 0;
}
