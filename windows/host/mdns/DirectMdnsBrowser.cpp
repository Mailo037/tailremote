#include <winsock2.h>
#include <windows.h>
#include <windns.h>
#include "mdns/DirectMdnsBrowser.h"
#include "I18n.h"
#include <algorithm>
#include <memory>
#include <mutex>

namespace tv {
namespace {
constexpr wchar_t kService[] = L"_tailremote._tcp.local";
constexpr size_t kMaxHosts = 32;
constexpr DWORD kResolveWaitMs = 1500;

using FnBrowse = DNS_STATUS(WINAPI*)(PDNS_SERVICE_BROWSE_REQUEST, PDNS_SERVICE_CANCEL);
using FnBrowseCancel = DNS_STATUS(WINAPI*)(PDNS_SERVICE_CANCEL);
using FnResolve = DNS_STATUS(WINAPI*)(PDNS_SERVICE_RESOLVE_REQUEST, PDNS_SERVICE_CANCEL);
using FnResolveCancel = DNS_STATUS(WINAPI*)(PDNS_SERVICE_CANCEL);
using FnFreeInstance = VOID(WINAPI*)(PDNS_SERVICE_INSTANCE);

struct Functions {
    FnBrowse browse = nullptr;
    FnBrowseCancel browseCancel = nullptr;
    FnResolve resolve = nullptr;
    FnResolveCancel resolveCancel = nullptr;
    FnFreeInstance freeInstance = nullptr;
    bool ok() const { return browse && browseCancel && resolve && resolveCancel && freeInstance; }
};

const Functions& functions() {
    static const Functions loaded = [] {
        Functions f;
        if (HMODULE mod = LoadLibraryW(L"dnsapi.dll")) {
            f.browse = reinterpret_cast<FnBrowse>(GetProcAddress(mod, "DnsServiceBrowse"));
            f.browseCancel = reinterpret_cast<FnBrowseCancel>(GetProcAddress(mod, "DnsServiceBrowseCancel"));
            f.resolve = reinterpret_cast<FnResolve>(GetProcAddress(mod, "DnsServiceResolve"));
            f.resolveCancel = reinterpret_cast<FnResolveCancel>(GetProcAddress(mod, "DnsServiceResolveCancel"));
            f.freeInstance = reinterpret_cast<FnFreeInstance>(GetProcAddress(mod, "DnsServiceFreeInstance"));
        }
        return f;
    }();
    return loaded;
}

// Windows may call back after a question was given up, so these are never freed before they had an answer.
struct Browse {
    std::mutex mutex;
    std::vector<std::wstring> names;
};
struct Resolve {
    HANDLE done = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    MdnsHost host;
};

VOID WINAPI onBrowse(DWORD, PVOID context, PDNS_RECORD records) {
    auto* browse = static_cast<Browse*>(context);
    {
        std::lock_guard lock(browse->mutex);
        for (auto* record = records; record; record = record->pNext) {
            if (record->wType != DNS_TYPE_PTR || !record->Data.PTR.pNameHost) continue;
            std::wstring name(reinterpret_cast<const wchar_t*>(record->Data.PTR.pNameHost));
            if (browse->names.size() < kMaxHosts &&
                std::find(browse->names.begin(), browse->names.end(), name) == browse->names.end())
                browse->names.push_back(std::move(name));
        }
    }
    if (records) DnsFree(records, DnsFreeRecordList);
}

VOID WINAPI onResolve(DWORD status, PVOID context, PDNS_SERVICE_INSTANCE instance) {
    auto* resolve = static_cast<Resolve*>(context);
    if (status == ERROR_SUCCESS && instance) {
        for (DWORD i = 0; i < instance->dwPropertyCount && i < 16; ++i) {
            if (!instance->keys[i] || !instance->values[i]) continue;
            resolve->host.properties.emplace_back(i18n::toUtf8(instance->keys[i]), i18n::toUtf8(instance->values[i]));
        }
    }
    if (instance) functions().freeInstance(instance);
    SetEvent(resolve->done);
}
} // namespace

std::string MdnsHost::property(const std::string& key) const {
    for (const auto& [name, value] : properties)
        if (name == key) return value;
    return {};
}

std::vector<MdnsHost> browseDirectMdns(std::chrono::milliseconds duration) {
    const auto& api = functions();
    if (!api.ok()) return {};
    static Browse browse;
    static std::mutex one;
    std::lock_guard lock(one);
    {
        std::lock_guard names(browse.mutex);
        browse.names.clear();
    }
    DNS_SERVICE_BROWSE_REQUEST request{};
    request.Version = DNS_QUERY_REQUEST_VERSION1;
    request.QueryName = kService;
    request.pBrowseCallback = onBrowse;
    request.pQueryContext = &browse;
    DNS_SERVICE_CANCEL cancel{};
    if (api.browse(&request, &cancel) != DNS_REQUEST_PENDING) return {};
    Sleep(static_cast<DWORD>(duration.count()));
    api.browseCancel(&cancel);
    std::vector<std::wstring> names;
    {
        std::lock_guard guard(browse.mutex);
        names = browse.names;
    }

    struct Question {
        std::wstring name;
        Resolve* answer = nullptr;
        DNS_SERVICE_CANCEL cancel{};
    };
    std::vector<std::unique_ptr<Question>> questions;
    for (auto& name : names) {
        auto question = std::make_unique<Question>();
        question->name = std::move(name);
        question->answer = new Resolve;
        question->answer->host.instance = i18n::toUtf8(question->name);
        DNS_SERVICE_RESOLVE_REQUEST ask{};
        ask.Version = DNS_QUERY_REQUEST_VERSION1;
        ask.QueryName = question->name.data();
        ask.pResolveCompletionCallback = onResolve;
        ask.pQueryContext = question->answer;
        if (!question->answer->done || api.resolve(&ask, &question->cancel) != DNS_REQUEST_PENDING) {
            if (question->answer->done) CloseHandle(question->answer->done);
            delete question->answer;
            continue;
        }
        questions.push_back(std::move(question));
    }
    std::vector<MdnsHost> hosts;
    const ULONGLONG deadline = GetTickCount64() + kResolveWaitMs;
    for (auto& question : questions) {
        const ULONGLONG now = GetTickCount64();
        bool answered = WaitForSingleObject(question->answer->done, now < deadline ? static_cast<DWORD>(deadline - now) : 0) == WAIT_OBJECT_0;
        if (answered && !question->answer->host.properties.empty()) hosts.push_back(question->answer->host);
        if (!answered) {
            api.resolveCancel(&question->cancel);
            answered = WaitForSingleObject(question->answer->done, 500) == WAIT_OBJECT_0;
        }
        if (!answered) continue; // rather lost than freed too early
        CloseHandle(question->answer->done);
        delete question->answer;
    }
    return hosts;
}
} // namespace tv
