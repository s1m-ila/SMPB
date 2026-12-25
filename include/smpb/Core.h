#ifndef CORE_H
#define CORE_H

// For string manipulation, console output, and other basic operations
#include <iostream>
#include <format>
#include <cstdint>
#include <string>
#include <vector>
#include <algorithm>
#include <atomic>
#include <limits>
#include <numeric>
#include <optional>
#include <unordered_map>

// For delays between processing ticks
#include <thread>
#include <chrono>

// For displaying CPU load
#include <iomanip>

// For unique_ptr
#include <memory>

// For math
#include <cmath>

// For errors macros
#include <cerrno>

// Class of base task
class BaseTask;

// Class of base component
class BaseComponent;

class Core
{
public:
    Core(); // Constructor
    ~Core(); // Destructor

    // Disable copying
    Core(const Core&) = delete;
    Core& operator=(const Core&) = delete;

    int setTPS(uint32_t tps); // Set base ticks per second
    int setLocalTPS(std::optional<uint32_t> new_tps, std::optional<uint32_t> old_tps); // Set ticks per second for one component
    int setCurrentTPS(uint32_t tps) {
        // Set ticks per second
        if (tps > 0) {
            currentTPS = tps;
        } else {
            currentTPS = baseTPS;
        }
        // Tick duration in milliseconds
        target_duration = std::chrono::duration<double, std::milli>( (currentTPS > 0) ? (1000.0 / currentTPS) : 0.0 );
        return 0;
    }
    int setDebugModeEnabled(bool n_debugModeEnabled) {
        // Set debug mode enabled
        debugModeEnabled = n_debugModeEnabled;
        return 0;
    }
    int stop() {
        // Stop work
        stopFlag = true;
        return 0;
    }
    uint32_t getTPS() const {
        // Get base ticks per second
        return baseTPS;
    }
    uint32_t getCurrentTPS() const {
        // Get ticks per second
        return currentTPS;
    }
    bool isDebugModeEnabled() const {
        // Is debug mode enabled?
        return debugModeEnabled;
    }
    void appendComponent(std::unique_ptr<BaseComponent> component); // Append component
    int findComponentIdxByName(const std::string& name) const;
    int findComponentIdxByPtr(const BaseComponent* component) const;
    int processTask(std::unique_ptr<BaseTask> task); // Process task
    int init(); // Init components
    int tick(long long tickCounter); // Tick components
    int cycle(); // Run cycle
private:
    int processComponentsQueue();
    size_t placeComponent(std::unique_ptr<BaseComponent> component);
    void removeComponent(size_t idx);
    void destroyComponents();

    const uint32_t maxTPS = std::numeric_limits<uint32_t>::max();
    uint32_t baseTPS = 5; // Use, if currentTPS isn't valid
    uint32_t currentTPS = 5; // Core TPS
    bool debugModeEnabled = false; // Debug mode for more information in console
    std::atomic<bool> stopFlag{false}; // Stop flag

    // Tick duration in milliseconds
    std::chrono::duration<double, std::milli> target_duration{200.0};

    double skippedTicksAccumulator = 0.0;

    // Components work
    bool dirtyTpsLCM = false;
    std::unordered_map<uint32_t, uint32_t> componentsTpsCount = {};
    std::vector<std::unique_ptr<BaseComponent>> componentsList = {};
    std::vector<std::unique_ptr<BaseComponent>> componentsQueue = {};
    size_t freeSlotsCount = 0;
    //std::vector<std::vector<std::unique_ptr<BaseTask>>> componentsTasksList;
};

#endif // CORE_H
