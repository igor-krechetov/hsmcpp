// Copyright (C) 2023 Ihor Krechetov
// Distributed under MIT license. See file LICENSE for details

#ifndef HSMCPP_SRC_HSMIMPLTYPES_HPP
#define HSMCPP_SRC_HSMIMPLTYPES_HPP

#include <functional>
#include <list>
#include <memory>
#include <utility>
#include <vector>

#include "hsmcpp/HsmTypes.hpp"
#include "hsmcpp/os/ConditionVariable.hpp"
#include "hsmcpp/os/Mutex.hpp"
#include "hsmcpp/variant.hpp"

namespace hsmcpp {
enum class HsmLogAction {
    IDLE,
    TRANSITION,
    TRANSITION_ENTRYPOINT,
    CALLBACK_EXIT,
    CALLBACK_ENTER,
    CALLBACK_STATE,
    ON_ENTER_ACTIONS,
    ON_EXIT_ACTIONS,
};

enum class HsmEventStatus { PENDING, DONE_OK, DONE_FAILED, CANCELED };

enum class TransitionBehavior { REGULAR, ENTRYPOINT, FORCED };

/// @no_requirement internal data structure
struct StateCallbacks {
    HsmStateChangedCallback_t onStateChanged = nullptr;
    HsmStateEnterCallback_t onEntering = nullptr;
    HsmStateExitCallback_t onExiting = nullptr;

    StateCallbacks() = default;
    ~StateCallbacks() = default;
    StateCallbacks(HsmStateChangedCallback_t&& cbStateChanged,
                   HsmStateEnterCallback_t&& cbEntering,
                   HsmStateExitCallback_t&& cbExiting);

    StateCallbacks(const StateCallbacks& src) = default;
    StateCallbacks(StateCallbacks&& src) noexcept;
    StateCallbacks& operator=(const StateCallbacks& src) = default;
    StateCallbacks& operator=(StateCallbacks&& src) noexcept;
};

/// @no_requirement internal data structure
struct StateEntryPoint {
    StateID_t state = INVALID_HSM_STATE_ID;
    EventID_t onEvent = INVALID_HSM_EVENT_ID;
    HsmTransitionConditionCallback_t checkCondition = nullptr;
    bool expectedConditionValue = true;
};

/// @no_requirement internal data structure
struct TransitionInfo {
    StateID_t fromState = INVALID_HSM_STATE_ID;
    StateID_t destinationState = INVALID_HSM_STATE_ID;
    TransitionType transitionType = TransitionType::EXTERNAL_TRANSITION;
    HsmTransitionCallback_t onTransition = nullptr;
    HsmTransitionConditionCallback_t checkCondition = nullptr;
    bool expectedConditionValue = true;

    TransitionInfo() = default;

    TransitionInfo(const StateID_t from,
                   const StateID_t to,
                   const TransitionType type,
                   HsmTransitionCallback_t cbTransition,
                   HsmTransitionConditionCallback_t cbCondition);

    TransitionInfo(const StateID_t from,
                   const StateID_t to,
                   const TransitionType type,
                   HsmTransitionCallback_t cbTransition,
                   HsmTransitionConditionCallback_t cbCondition,
                   const bool conditionValue);
};

/**
 * @details Rollback data of a single external transition. A transition into a composite or history state is executed
 * as a chain of queued entrypoint/forced events. All events of the chain share the same object so that a cancellation
 * in any of them can restore the configuration that was active before the transition started.
 *
 * @no_requirement internal data structure
 */
struct TransitionRollbackInfo {
    std::list<StateID_t> exitedStates;   // source states exited by the transition (restored on cancel)
    std::list<StateID_t> enteredStates;  // states activated so far by the transition chain (in order of activation)
    std::list<std::pair<StateID_t, std::list<StateID_t>>> historyBackup;  // history records consumed by the chain
    bool canceled = false;
};

/**
 * @details Outcome of a single event. An event can be processed in several dispatch steps (entry points, history
 * restoration). All steps share the same object, so that the outcome is reported only once, after the last step.
 *
 * @no_requirement internal data structure
 */
struct EventCompletionInfo {
    std::list<StateID_t> activeStatesSnapshot;            // active states before the event was processed
    HsmEventStatus rootStatus = HsmEventStatus::PENDING;  // result of the first dispatch step
    bool canceledByEntry = false;                         // at least one transition was cancelled by an entering callback
    bool canceledByExit = false;                          // at least one transition was cancelled by an exiting callback
    bool conditionFailed = false;                         // at least one active state had transitions with false conditions
};

/// @no_requirement internal data structure
struct PendingEventInfo {
    TransitionBehavior transitionType = TransitionBehavior::REGULAR;
    EventID_t id = INVALID_HSM_EVENT_ID;
    std::shared_ptr<VariantVector_t> args;
    std::shared_ptr<Mutex> cvLock;
    std::shared_ptr<ConditionVariable> syncProcessed;
    std::shared_ptr<HsmEventStatus> transitionStatus;
    std::shared_ptr<std::list<TransitionInfo>> forcedTransitionsInfo;
    std::shared_ptr<TransitionRollbackInfo> rollback;
    std::shared_ptr<EventCompletionInfo> completion;
    StateID_t entryPointParent = INVALID_HSM_STATE_ID;  // state whose entry points must be activated (ENTRYPOINT only)
    bool ignoreEntryPoints = false;

    PendingEventInfo() = default;
    PendingEventInfo(const PendingEventInfo& src) = default;
    PendingEventInfo(PendingEventInfo&& src) noexcept;
    ~PendingEventInfo();

    PendingEventInfo& operator=(const PendingEventInfo& src) = default;
    PendingEventInfo& operator=(PendingEventInfo&& src) noexcept;

    void initLock();
    void releaseLock();
    bool isSync() const;
    void wait(const int timeoutMs = HSM_WAIT_INDEFINITELY);
    void unlock(const HsmEventStatus status);
    const VariantVector_t& getArgs() const;
};

/// @no_requirement internal data structure
struct HistoryInfo {
    HistoryType type = HistoryType::SHALLOW;
    StateID_t defaultTarget = INVALID_HSM_STATE_ID;
    HsmTransitionCallback_t defaultTargetTransitionCallback = nullptr;
    std::list<StateID_t> previousActiveStates;

    HistoryInfo() = default;
    ~HistoryInfo() = default;
    HistoryInfo(const HistoryType newType, const StateID_t newDefaultTarget, HsmTransitionCallback_t newTransitionCallback);

    HistoryInfo(const HistoryInfo& src) = default;
    HistoryInfo(HistoryInfo&& src) noexcept;
    HistoryInfo& operator=(const HistoryInfo& src) = default;
    HistoryInfo& operator=(HistoryInfo&& src) noexcept;
};

/// @no_requirement internal data structure
struct StateActionInfo {
    StateAction action;
    VariantVector_t actionArgs;
};
}  // namespace hsmcpp

#endif  // HSMCPP_SRC_HSMIMPLTYPES_HPP
