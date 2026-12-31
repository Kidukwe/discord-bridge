// SPDX-License-Identifier: GPL-3.0-only
#include "Transport.h"
#include <chrono>
#include <cctype>
#include <utility>
#if defined(_WIN32)
#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_ENGINE
#define MA_NO_NODE_GRAPH
#define MA_NO_RESOURCE_MANAGER
#define MA_ENABLE_ONLY_SPECIFIC_BACKENDS
#define MA_ENABLE_WASAPI
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"
#endif

namespace bridge {
using namespace std::chrono_literals;
Transport::Transport() : worker([this] { run(); }) {}
Transport::~Transport() {
    enabled.store(false); terminate.store(true);
    if (worker.joinable()) worker.join();
}
void Transport::enable(bool value) noexcept {
    if (enabled.exchange(value) != value) epoch.fetch_add(1);
}
void Transport::select(std::string id) {
    std::lock_guard<std::mutex> lock(infoMutex);
    if (id == selectedId) return;
    ready.store(false); configRevision.fetch_add(1); epoch.fetch_add(1);
    selectedId = std::move(id);
}
Snapshot Transport::snapshot() const {
    std::lock_guard<std::mutex> lock(infoMutex);
    return {endpoints, selectedId, statusText};
}
void Transport::status(std::string value) {
    std::lock_guard<std::mutex> lock(infoMutex);
    statusText = std::move(value);
}
void Transport::prepare(double rate) noexcept {
    hostActive.store(false); sourceRate.store(rate); epoch.fetch_add(1);
    realTime.store(false); hostActive.store(true);
}
void Transport::release() noexcept {
    hostActive.store(false); realTime.store(false); epoch.fetch_add(1);
}
void Transport::setRealtime(bool value, std::size_t block) noexcept {
    hostBlock.store(block, std::memory_order_relaxed);
    if (realTime.exchange(value, std::memory_order_relaxed) != value) epoch.fetch_add(1);
}
void Transport::render(float* output, std::size_t frames) noexcept {
    const auto currentEpoch = epoch.load(std::memory_order_acquire);
    if (renderedEpoch != currentEpoch) { reader.reset(ring); renderedEpoch = currentEpoch; }
    if (!sending()) {
        reader.reset(ring); std::fill_n(output, frames * 2, 0.0f); return;
    }
    reader.render(ring, output, frames, sourceRate.load(std::memory_order_relaxed),
                  hostBlock.load(std::memory_order_relaxed));
}

#if defined(_WIN32)
namespace {
std::string lower(std::string value) {
    for (auto& ch : value) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return value;
}
bool isCable(const std::string& name) {
    auto text = lower(name);
    return text.find("cable") != std::string::npos &&
        (text.find("input") != std::string::npos || text.find("vb-audio") != std::string::npos);
}
std::string stableId(const ma_device_id& id) {
    // Store all bytes of the WASAPI endpoint string, independent of friendly-name changes.
    constexpr char hex[] = "0123456789abcdef";
    std::string result;
    for (auto ch : id.wasapi) {
        if (ch == 0) break;
        const auto value = static_cast<unsigned>(ch);
        for (int shift = 12; shift >= 0; shift -= 4) result += hex[(value >> shift) & 15];
    }
    return result;
}
struct Candidate { Endpoint info; ma_device_id nativeId; };
struct Connection {
    Transport& transport;
    std::atomic<bool> lost{false};
    ma_device device{};
    bool initialized = false;
    explicit Connection(Transport& owner) : transport(owner) {}
    ~Connection() { close(); }
    void close() {
        if (initialized) { ma_device_uninit(&device); initialized = false; }
    }
    static void data(ma_device* device, void* output, const void*, ma_uint32 frames) {
        auto& self = *static_cast<Connection*>(device->pUserData);
        if (self.lost.load(std::memory_order_relaxed)) {
            std::fill_n(static_cast<float*>(output), static_cast<std::size_t>(frames) * 2, 0.0f);
            return;
        }
        self.transport.render(static_cast<float*>(output), frames);
    }
    static void notification(const ma_device_notification* notification) {
        if (notification->type == ma_device_notification_type_stopped ||
            notification->type == ma_device_notification_type_rerouted ||
            notification->type == ma_device_notification_type_interruption_began)
            static_cast<Connection*>(notification->pDevice->pUserData)->lost.store(true);
    }
    ma_result open(ma_context& context, const ma_device_id& id) {
        close(); lost.store(false);
        auto config = ma_device_config_init(ma_device_type_playback);
        config.playback.pDeviceID = &id;
        config.playback.format = ma_format_f32;
        config.playback.channels = 2;
        config.playback.shareMode = ma_share_mode_shared;
        config.sampleRate = 48000;
        config.periodSizeInMilliseconds = 10;
        config.periods = 3;
        config.noFixedSizedCallback = MA_TRUE;
        config.wasapi.noAutoStreamRouting = MA_TRUE;
        config.dataCallback = data;
        config.notificationCallback = notification;
        config.pUserData = this;
        auto result = ma_device_init(&context, &config, &device);
        if (result != MA_SUCCESS) return result;
        initialized = true;
        result = ma_device_start(&device);
        if (result != MA_SUCCESS) close();
        return result;
    }
};
}
void Transport::run() {
    ma_context context{};
    const ma_backend backend = ma_backend_wasapi;
    auto result = ma_context_init(&backend, 1, nullptr, &context);
    if (result != MA_SUCCESS) {
        status("WASAPI unavailable: " + std::string(ma_result_description(result)));
        return;
    }
    {
        Connection connection(*this);
        std::string openId;
        std::vector<Candidate> candidates;
        auto nextScan = std::chrono::steady_clock::time_point{};
        auto nextRetry = nextScan;
        while (!terminate.load()) {
            const auto now = std::chrono::steady_clock::now();
            if (now >= nextScan) {
                nextScan = now + 1s;
                ma_device_info* infos = nullptr;
                ma_uint32 playbackCount = 0;
                candidates.clear();
                if (ma_context_get_devices(&context, &infos, &playbackCount, nullptr, nullptr) == MA_SUCCESS) {
                    for (ma_uint32 i = 0; i < playbackCount; ++i) {
                        if (isCable(infos[i].name))
                            candidates.push_back({{stableId(infos[i].id), infos[i].name}, infos[i].id});
                    }
                }
                std::lock_guard<std::mutex> lock(infoMutex);
                endpoints.clear();
                for (const auto& candidate : candidates) endpoints.push_back(candidate.info);
            }
            std::string selection;
            std::uint64_t selectionRevision;
            {
                std::lock_guard<std::mutex> lock(infoMutex);
                selection = selectedId;
                selectionRevision = configRevision.load();
            }
            const Candidate* chosen = nullptr;
            if (!selection.empty()) {
                for (const auto& candidate : candidates) if (candidate.info.id == selection) chosen = &candidate;
            } else if (candidates.size() == 1) {
                chosen = &candidates.front();
            } else {
                // Only auto-select the ordinary, unnumbered VB-CABLE when it is unambiguous.
                for (const auto& candidate : candidates) {
                    if (lower(candidate.info.name).find("cable input") == 0) {
                        if (chosen != nullptr) { chosen = nullptr; break; }
                        chosen = &candidate;
                    }
                }
            }
            if (connection.initialized && (!enabled.load() || !chosen || chosen->info.id != openId ||
                                            connection.lost.load() || ma_device_get_state(&connection.device) != ma_device_state_started)) {
                ready.store(false); epoch.fetch_add(1);
                connection.close(); openId.clear(); nextRetry = now + 250ms;
            }
            if (!enabled.load()) {
                ready.store(false);
                status(chosen ? "Off | Cable found" : "Off | No cable selected/found");
            } else if (!chosen) {
                status(candidates.empty() ? "VB-CABLE not found" : "Choose the cable output");
            } else if (!connection.initialized && now >= nextRetry) {
                status("Connecting...");
                nextRetry = now + 1s;
                result = connection.open(context, chosen->nativeId);
                if (result == MA_SUCCESS && !connection.lost.load()) {
                    openId = chosen->info.id;
                    connectedRevision.store(selectionRevision); epoch.fetch_add(1); ready.store(true);
                    status("Connected | " + chosen->info.name);
                } else {
                    connection.close();
                    status(result == MA_SUCCESS ? "Cable disconnected | retrying" :
                           "Connection failed: " + std::string(ma_result_description(result)) + " (retrying)");
                }
            } else if (connection.initialized) {
                connectedRevision.store(selectionRevision); ready.store(true);
                status("Connected | " + chosen->info.name);
            }
            std::this_thread::sleep_for(25ms);
        }
        ready.store(false); connection.close();
    }
    ma_context_uninit(&context);
}
#else
void Transport::run() { status("VB-CABLE transport is available on Windows only"); }
#endif
}
