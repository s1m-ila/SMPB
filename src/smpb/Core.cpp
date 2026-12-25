// Core class
#include <smpb/Core.h>

// Class of base task
#include <smpb/BaseTask.h>

// Class of base component
#include <smpb/BaseComponent.h>

// Log
#include <smpb/Log.h>

#include <csignal>
#include <exception>
#include <string_view>

inline constexpr std::string_view corePrefix = "[CORE] "; // Core prefix

namespace {

std::atomic<int> receivedSignal{0};
static_assert(std::atomic<int>::is_always_lock_free);

void coreSignalHandler(int signal) {
    receivedSignal.store(signal);
    std::signal(signal, SIG_DFL);
}

class SignalHandlersGuard {
public:
    SignalHandlersGuard()
        : previousSigint(std::signal(SIGINT, coreSignalHandler)),
          previousSigterm(std::signal(SIGTERM, coreSignalHandler)) {}

    ~SignalHandlersGuard() {
        if (previousSigint != SIG_ERR) std::signal(SIGINT, previousSigint);
        if (previousSigterm != SIG_ERR) std::signal(SIGTERM, previousSigterm);
    }

    SignalHandlersGuard(const SignalHandlersGuard&) = delete;
    SignalHandlersGuard& operator=(const SignalHandlersGuard&) = delete;

private:
    void (*previousSigint)(int);
    void (*previousSigterm)(int);
};

template <typename Function>
int callComponent(const BaseComponent& component, const char* method, Function&& function) {
    try {
        return function();
    } catch (const std::exception& e) {
        out::log(out::fatal, corePrefix, component.getName(), "::", method, " threw exception: ", e.what());
    } catch (...) {
        out::log(out::fatal, corePrefix, component.getName(), "::", method, " threw unknown exception");
    }
    return -ENOTRECOVERABLE;
}

}

Core::Core() {
    // Constructor
}

Core::~Core() {
    // Destructor
    destroyComponents();
}

int Core::setTPS(uint32_t tps) {
    // Set base ticks per second
    baseTPS = tps;
    // If there are no active components, update currentTPS immediately;
    // otherwise recalc if any component follows baseTPS (key 0).
    if (componentsTpsCount.empty()) {
        setCurrentTPS(baseTPS);
        dirtyTpsLCM = false;
    } else if (auto it = componentsTpsCount.find(0); it != componentsTpsCount.end() && it->second > 0) {
        dirtyTpsLCM = true;
    }
    return 0;
}
int Core::setLocalTPS(std::optional<uint32_t> new_tps, std::optional<uint32_t> old_tps) {
    // Set ticks per second for one component
    if (new_tps == old_tps) return 0;
    if (old_tps.has_value()) {
        auto it = componentsTpsCount.find(*old_tps);
        if (it != componentsTpsCount.end()) {
            it->second--;
            if (it->second == 0) {
                componentsTpsCount.erase(it);
                dirtyTpsLCM = true;
            }
        }
    }
    if (new_tps.has_value()) {
        if (++componentsTpsCount[*new_tps] == 1) {
            dirtyTpsLCM = true;
        }
    }
    return 0;
}

void Core::appendComponent(std::unique_ptr<BaseComponent> component) {
    // Append Component
    if (!component) {
        out::log(out::error, corePrefix, "appendComponent error: component is nullptr");
        return;
    }
    const uint32_t effectiveTPS = component->getEffectiveTPS();
    componentsQueue.push_back(std::move(component));
    setLocalTPS(effectiveTPS, std::nullopt);
}

int Core::findComponentIdxByName(const std::string& name) const {
    // Find component index by name
    auto it = std::find_if(componentsList.begin(), componentsList.end(),
        [&name](const std::unique_ptr<BaseComponent>& component) {
            return component && component->getName() == name; // Проверка на nullptr + сравнение строк
        });

    if (it != componentsList.end()) {
        return std::distance(componentsList.begin(), it);
    }
    return -1; 
}

int Core::findComponentIdxByPtr(const BaseComponent* component) const {
    if (!component) return -1;
    for (size_t i = 0; i < componentsList.size(); i++) {
        if (componentsList[i].get() == component) return static_cast<int>(i);
    }
    return -1;
}

int Core::processTask(std::unique_ptr<BaseTask> task) {
    // Process task
    if (!task) {
        out::log(out::error, corePrefix, "processTask error: task is nullptr");
        return -EINVAL;
    }
    int creatorIdx = task->getCreatorIdx();
    int workerIdx = task->getWorkerIdx();
    uint32_t taskIdx = task->getIdx();
    const int n = static_cast<int>(componentsList.size());
    if (creatorIdx >= 0 && creatorIdx < n && workerIdx >= 0 && workerIdx < n && componentsList[creatorIdx] && componentsList[workerIdx]) {
        BaseComponent& worker = *componentsList[workerIdx];
        int errorCode = callComponent(worker, "processTask", [&] { return worker.processTask(std::move(task)); });
        if (errorCode != 0){
            out::log(out::error, corePrefix, componentsList[workerIdx]->getName(), "::processTask return error code ", errorCode, ". Task from ", componentsList[creatorIdx]->getName(), " to ", componentsList[workerIdx]->getName(), " with idx ", taskIdx);
            return errorCode;
        }
        return 0;
    }
    out::log(out::error, corePrefix, "processTask error: The creator Idx or worker Idx does not point to a component. Creator idx: ", creatorIdx, ". Worker idx: ", workerIdx);
    return -ENOENT;
}

int Core::processComponentsQueue(){
    while (!componentsQueue.empty()) {
        std::vector<std::unique_ptr<BaseComponent>> pending = std::move(componentsQueue);
        componentsQueue.clear();

        for (auto& component : pending) {
            size_t idx = placeComponent(std::move(component));
            BaseComponent* initialized = componentsList[idx].get();

            int errorCode1 = initialized->setCore(this);

            if (errorCode1 != 0) {
                out::log(out::fatal, corePrefix, "processComponentsQueue fatal: ", initialized->getName(), "::setCore return error code ", errorCode1, ", delete this component!");
                removeComponent(idx);
                continue;
            }

            int errorCode2 = callComponent(*initialized, "init", [&] { return initialized->init(); });
            if (errorCode2 != 0) {
                out::log(out::fatal, corePrefix, "processComponentsQueue fatal: ", initialized->getName(), "::init return error code ", errorCode2, ", delete this component!");
                callComponent(*initialized, "death", [&] { initialized->death(); return 0; });
                removeComponent(idx);
            }
        }
    }

    return 0;
}

size_t Core::placeComponent(std::unique_ptr<BaseComponent> component) {
    if (freeSlotsCount > 0) {
        for (size_t i = 0; i < componentsList.size(); i++) {
            if (!componentsList[i]) {
                componentsList[i] = std::move(component);
                freeSlotsCount--;
                return i;
            }
        }
    }
    componentsList.push_back(std::move(component));
    return componentsList.size() - 1;
}

void Core::removeComponent(size_t idx) {
    if (idx >= componentsList.size() || !componentsList[idx]) return;
    setLocalTPS(std::nullopt, componentsList[idx]->getEffectiveTPS());
    componentsList[idx].reset();
    freeSlotsCount++;
}

void Core::destroyComponents() {
    for (size_t i = componentsList.size(); i-- > 0; ) {
        if (!componentsList[i]) continue;
        BaseComponent& component = *componentsList[i];
        callComponent(component, "death", [&] { component.death(); return 0; });
        componentsList[i].reset();
    }
    componentsList.clear();
    freeSlotsCount = 0;

    while (!componentsQueue.empty()) {
        std::vector<std::unique_ptr<BaseComponent>> pending = std::move(componentsQueue);
        componentsQueue.clear();
    }
    dirtyTpsLCM = false;
    componentsTpsCount.clear();
}

int Core::init(){
    return processComponentsQueue();
}

int Core::tick(long long tickCounter){
    processComponentsQueue();

    for (size_t i = 0; i < componentsList.size(); i++) {
        BaseComponent* component = componentsList[i].get();
        if (!component) continue;

        if (component->needTick()) {
            int errorCode = callComponent(*component, "tick", [&] { return component->tick(tickCounter); });

            if (errorCode != 0) {
                out::log(out::fatal, corePrefix, "Core::tick fatal: ", component->getName(), "::tick return error code ", errorCode, ", delete this component!");
                callComponent(*component, "death", [&] { component->death(); return 0; });
                removeComponent(i);
            }
        }
    }

    return 0;
}

int Core::cycle(){
    // Run cycle
    long long tickCounter = 0;
    skippedTicksAccumulator = 0.0;

    receivedSignal.store(0);
    SignalHandlersGuard signalHandlersGuard;

    // Position of the next tick point in time
    std::chrono::time_point<std::chrono::steady_clock, std::chrono::duration<double, std::nano>> next_tick_time = std::chrono::steady_clock::now();

    while (!stopFlag && receivedSignal.load() == 0){
        auto start_time = std::chrono::steady_clock::now();

        // Update TPS
        if (dirtyTpsLCM) [[unlikely]] {
            uint64_t newMainTPS = 1;
            bool hasActiveRate = false;
            for (const auto& [rate, count] : componentsTpsCount) {
                if (count == 0) continue;
                uint32_t realRate = (rate == 0) ? baseTPS : rate;
                if (realRate == 0) continue;
                hasActiveRate = true;

                uint64_t g = std::gcd<uint64_t>(newMainTPS, realRate);
                uint64_t factor = realRate / g;
                if (newMainTPS > maxTPS / factor) {
                    newMainTPS = maxTPS;
                    break;
                }
                newMainTPS *= factor;
            }
            setCurrentTPS(hasActiveRate ? static_cast<uint32_t>(newMainTPS) : baseTPS);
            dirtyTpsLCM = false;
        }

        int errorCode = tick(tickCounter);

        if (errorCode != 0) {
            out::log(out::fatal, corePrefix, "Core::tick return error code ", errorCode, "!");
            return errorCode;
        }

        auto end_time = std::chrono::steady_clock::now();

        std::chrono::duration<double, std::milli> duration = end_time - start_time;

        if (debugModeEnabled) {
            float maxTps =  1000.0f / duration.count();
            out::log(out::debug, corePrefix, "Tick #", tickCounter, " end: ");
            out::log(out::debug, corePrefix, "  Base TPS: ", baseTPS);
            out::log(out::debug, corePrefix, "  Current TPS: ", currentTPS);
            out::log(out::debug, corePrefix, "  Max TPS (this tick): ", maxTps);
            out::log(out::debug, corePrefix, "  Real TPS: ", std::min(static_cast<float>(currentTPS), maxTps));
            out::log(out::debug, corePrefix, "  Tick duration: ", duration.count(), " ms (util: ", duration.count() / 1000.0f * currentTPS * 100.0, "%)\n");
        }

        tickCounter++;

        next_tick_time += target_duration;

        auto now_time = std::chrono::steady_clock::now();
        if (now_time >= next_tick_time) {
            std::chrono::duration<double, std::milli> lag = now_time - next_tick_time;
            double passTicks = lag.count() * currentTPS / 1000.0;

            next_tick_time = now_time;

            skippedTicksAccumulator += passTicks;
            if (skippedTicksAccumulator >= 1.0) {
                long long skippedTicks = static_cast<long long>(skippedTicksAccumulator);
                skippedTicksAccumulator -= skippedTicks;

                out::log(out::warning, corePrefix, skippedTicks, " ticks are being skipped. Performance issues!");
            }
        }

        std::this_thread::sleep_until(next_tick_time); // Sleep
    }

    // Stopping
    int stopSignal = receivedSignal.load();
    if (stopSignal != 0) out::log(out::info, corePrefix, "Received signal ", stopSignal, ", stopping");

    destroyComponents();
    stopFlag = false;
    out::log(out::info, corePrefix, "Stopped");
    return 0;
}