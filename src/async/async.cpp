// SPDX-License-Identifier: GPL-2.0-or-later
#include "async.h"

#include <algorithm>
#include <chrono>
#include <mutex>
#include <vector>

#include "util/statics.h"

namespace Inkscape::Async::detail {
namespace {

// Todo: Replace when C++ gets an .is_ready().
bool is_ready(const std::future<void>& future) {
    return future.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}

// Holds on to asyncs and waits for them to finish at program exit.
class AsyncBin
    /*
     * Using statics.h to ensure destruction before main() exits, so that lifetimes
     * of background threads are synchronized with the destruction of ordinary statics.
     */
    : public Util::EnableSingleton<const AsyncBin> {
public:
    void add(std::future<void>&& future) const {
        auto g = std::lock_guard(mutables);
        futures.erase(
            std::remove_if(futures.begin(), futures.end(), [](const auto& future) { return is_ready(future); }),
            futures.end());
        futures.emplace_back(std::move(future));
    }

    ~AsyncBin() { drain(); }

private:
    mutable std::mutex mutables;
    mutable std::vector<std::future<void>> futures;

    auto grab() const {
        auto g = std::lock_guard(mutables);
        return std::move(futures);
    }

    void drain() const {
        while (!grab().empty()) {
        }
    }
};

} // namespace

void extend(std::future<void>&& future) {
    AsyncBin::get().add(std::move(future));
}

} // namespace Inkscape::Async::detail
