#include <smpb/BaseComponent.h>

// Core class
#include <smpb/Core.h>

// Class of base task
#include <smpb/BaseTask.h>

// Log
#include <smpb/Log.h>

BaseComponent::BaseComponent(std::string name) : componentName(std::move(name)) {
    // Constructor
    componentPrefix = "[" + componentName + "] ";
    out::log(out::info, componentPrefix, "My constructor executed!");
}

BaseComponent::~BaseComponent() = default; // Destructor

const std::string& BaseComponent::getName() const {
    // Get component name
    return componentName;
}

std::string BaseComponent::getPrefix() const {
    // Get component prefix
    return componentPrefix;
}

int BaseComponent::setCore(Core* t_core) {
    // Set core
    core = t_core;
    if (core) ID = core->findComponentIdxByPtr(this);
    return 0;
}

// Core api functions
int BaseComponent::Core_setTPS(uint32_t tps) {
    // Set core ticks per second
    if (!core) return -ENOSYS;
    return(core->setTPS(tps)); 
} 
int BaseComponent::Core_setDebugModeEnabled(bool n_debugModeEnabled) {
    // Set core debug mode enabled
    if (!core) return -ENOSYS;
    return(core->setDebugModeEnabled(n_debugModeEnabled));
} 
void BaseComponent::Core_stop() {
    // Stop core
    if (!core) return;
    core->stop();
}
uint32_t BaseComponent::Core_getTPS() const {
    // Get core ticks per second
    if (!core) return 0;
    return(core->getTPS());
} 
bool BaseComponent::Core_isDebugModeEnabled() const {
    // Is debug mode enabled in core?
    if (!core) return false;
    return(core->isDebugModeEnabled()); 
}
void BaseComponent::Core_appendComponent(std::unique_ptr<BaseComponent> component) {
    // Append Component to core
    if (!core) return;
    core->appendComponent(std::move(component));
}
int BaseComponent::Core_getComponentIdxByName(const std::string& workerName){
    // Get component idx from name
    if (!core) return -1;
    return core->findComponentIdxByName(workerName);
}
int BaseComponent::sendTask(std::unique_ptr<BaseTask> task, const std::string& workerName) {
    // Send task into core
    if (!core) return -ENOSYS;
    if (!task) return -EINVAL;
    task->setCreatorIdx(ID);
    task->setWorkerIdx(core->findComponentIdxByName(workerName));
    return core->processTask(std::move(task));
}
int BaseComponent::sendTask(std::unique_ptr<BaseTask> task, int workerIdx) {
    // Send task into core
    if (!core) return -ENOSYS;
    if (!task) return -EINVAL;
    task->setCreatorIdx(ID);
    task->setWorkerIdx(workerIdx);
    return core->processTask(std::move(task));
}
int BaseComponent::processTask(std::unique_ptr<BaseTask> task) {
    // Process task function
    out::log(out::error, componentPrefix, "Function processTask has not been initialized.");
    return -ENOSYS;
}

int BaseComponent::init() {
    // Init function
    if (Core_isDebugModeEnabled()) out::log(out::trace, componentPrefix, "I\'m init!");
    return 0;
}

int BaseComponent::tick(long long tickCounter) {
    // Tick function
    if (Core_isDebugModeEnabled()) out::log(out::trace, componentPrefix, "I\'m tick!");
    return 0;
}

void BaseComponent::death() {
    // Death function
    if (Core_isDebugModeEnabled()) out::log(out::trace, componentPrefix, "I\'m death!");
}