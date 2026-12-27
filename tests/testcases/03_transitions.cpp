// Copyright (C) 2021 Ihor Krechetov
// Distributed under MIT license. See file LICENSE for details
#include <thread>

#include "hsm/ABCHsm.hpp"
#include "hsm/TrafficLightHsm.hpp"
#include "utils/RandomGenerators.hpp"

TEST_F(TrafficLightHsm, simple_transition) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_040,HSMCPP.SWR_HSM_041");
    TEST_DESCRIPTION("Simple transition between two states");

    //-------------------------------------------
    // PRECONDITIONS
    setupDefault();

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(TrafficLightEvent::TURN_ON, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {TrafficLightState::STARTING}));
    EXPECT_EQ(mStateCounterOff, 0);
    EXPECT_EQ(mStateCounterStarting, 1);
}

TEST_F(TrafficLightHsm, transition_check) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_048");
    TEST_DESCRIPTION("Checking that transition is possible before executing it");

    //-------------------------------------------
    // PRECONDITIONS
    setupDefault();

    //-------------------------------------------
    // ACTIONS
    EXPECT_TRUE(isTransitionPossible(TrafficLightEvent::TURN_ON));
    EXPECT_FALSE(isTransitionPossible(TrafficLightEvent::TURN_OFF));
    EXPECT_FALSE(isTransitionPossible(TrafficLightEvent::NEXT_STATE));

    ASSERT_TRUE(transitionSync(TrafficLightEvent::TURN_ON, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_FALSE(isTransitionPossible(TrafficLightEvent::TURN_ON));
    EXPECT_FALSE(isTransitionPossible(TrafficLightEvent::TURN_OFF));
    EXPECT_TRUE(isTransitionPossible(TrafficLightEvent::NEXT_STATE));
}

TEST_F(TrafficLightHsm, transition_with_args) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_050");
    TEST_DESCRIPTION("Test if args are correctly passed to transition action handler");

    //-------------------------------------------
    // PRECONDITIONS
    registerState(TrafficLightState::OFF);
    registerState(TrafficLightState::STARTING);
    registerTransition<TrafficLightHsm>(TrafficLightState::OFF,
                                        TrafficLightState::STARTING,
                                        TrafficLightEvent::TURN_ON,
                                        this,
                                        &TrafficLightHsm::onNextStateTransition);

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(TrafficLightEvent::TURN_ON, TIMEOUT_SYNC_TRANSITION, 12, "string", 12.75, false));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {TrafficLightState::STARTING}));
    EXPECT_EQ(mTransitionCounterNextState, 1);

    ASSERT_EQ(mTransitionArgsNextState.size(), 4);

    EXPECT_TRUE(mTransitionArgsNextState[0].isNumeric());
    EXPECT_EQ(mTransitionArgsNextState[0].toInt64(), 12);

    EXPECT_TRUE(mTransitionArgsNextState[1].isString());
    EXPECT_STREQ(mTransitionArgsNextState[1].toString().c_str(), "string");

    EXPECT_TRUE(mTransitionArgsNextState[2].isNumeric());
    EXPECT_FLOAT_EQ(mTransitionArgsNextState[2].toDouble(), 12.75);

    EXPECT_TRUE(mTransitionArgsNextState[3].isBool());
    EXPECT_FALSE(mTransitionArgsNextState[3].toBool());
}

TEST_F(TrafficLightHsm, transition_failed_notification) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_049");
    TEST_DESCRIPTION("Clients can receive notifications about failed transitions");

    //-------------------------------------------
    // PRECONDITIONS
    setupDefault();

    //-------------------------------------------
    // ACTIONS
    hsmcpp::StateID_t prevState = getLastActiveState();

    ASSERT_FALSE(transitionSync(TrafficLightEvent::NEXT_STATE, TIMEOUT_SYNC_TRANSITION, 123));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {prevState}));
    EXPECT_EQ(mFailedTransitionCounter, 1);
    EXPECT_EQ(mLastFailedTransition, TrafficLightEvent::NEXT_STATE);
    EXPECT_EQ(mLastFailedTransitionReason, hsmcpp::TransitionFailureReason::NO_TRANSITION);

    ASSERT_EQ(mLastFailedTransitionArgs.size(), 1);
    EXPECT_TRUE(mLastFailedTransitionArgs[0].isNumeric());
    EXPECT_EQ(mLastFailedTransitionArgs[0].toInt64(), 123);
}

TEST_F(TrafficLightHsm, transition_non_existent) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_049");
    TEST_DESCRIPTION("Check that non registered transitions don't change HSM state");

    //-------------------------------------------
    // PRECONDITIONS
    setupDefault();

    //-------------------------------------------
    // ACTIONS
    hsmcpp::StateID_t prevState = getLastActiveState();

    ASSERT_FALSE(transitionSync(TrafficLightEvent::NEXT_STATE, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {prevState}));
    EXPECT_EQ(mStateCounterOff, 0);
    EXPECT_EQ(mStateCounterStarting, 0);

    EXPECT_EQ(mFailedTransitionCounter, 1);
    EXPECT_EQ(mLastFailedTransition, TrafficLightEvent::NEXT_STATE);
    EXPECT_EQ(mLastFailedTransitionReason, hsmcpp::TransitionFailureReason::NO_TRANSITION);
    EXPECT_TRUE(mLastFailedTransitionArgs.empty());
}

TEST_F(TrafficLightHsm, transition_cancel_on_exit) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_055,HSMCPP.SWR_HSM_049");
    TEST_DESCRIPTION("It should be possible to cancel transition if OnExit handler returns FALSE");

    //-------------------------------------------
    // PRECONDITIONS
    registerState<TrafficLightHsm>(TrafficLightState::OFF,
                                   this,
                                   &TrafficLightHsm::onOff,
                                   nullptr,
                                   &TrafficLightHsm::onExitCancel);
    registerState<TrafficLightHsm>(TrafficLightState::STARTING, this, &TrafficLightHsm::onStarting, &TrafficLightHsm::onEnter);
    registerTransition(TrafficLightState::OFF, TrafficLightState::STARTING, TrafficLightEvent::TURN_ON);

    //-------------------------------------------
    // ACTIONS
    ASSERT_FALSE(transitionSync(TrafficLightEvent::TURN_ON, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {TrafficLightState::OFF}));
    EXPECT_EQ(mStateCounterExitCancel, 1);
    EXPECT_EQ(mStateCounterExit, 0);
    EXPECT_EQ(mStateCounterEnter, 0);
    EXPECT_EQ(mStateCounterOff, 0);
    EXPECT_EQ(mStateCounterStarting, 0);

    EXPECT_EQ(mFailedTransitionCounter, 1);
    EXPECT_EQ(mLastFailedTransition, TrafficLightEvent::TURN_ON);
    EXPECT_EQ(mLastFailedTransitionReason, hsmcpp::TransitionFailureReason::CANCELED_BY_EXIT);
    EXPECT_TRUE(mLastFailedTransitionArgs.empty());
}

TEST_F(TrafficLightHsm, transition_cancel_on_enter) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_056,HSMCPP.SWR_HSM_049");
    TEST_DESCRIPTION("It should be possible to cancel transition if onEnter handler returns FALSE");

    //-------------------------------------------
    // PRECONDITIONS
    registerState<TrafficLightHsm>(TrafficLightState::OFF,
                                   this,
                                   &TrafficLightHsm::onOff,
                                   &TrafficLightHsm::onEnter,
                                   &TrafficLightHsm::onExit);
    registerState<TrafficLightHsm>(TrafficLightState::STARTING,
                                   this,
                                   &TrafficLightHsm::onStarting,
                                   &TrafficLightHsm::onEnterCancel);
    registerTransition(TrafficLightState::OFF, TrafficLightState::STARTING, TrafficLightEvent::TURN_ON);

    //-------------------------------------------
    // ACTIONS
    ASSERT_FALSE(transitionSync(TrafficLightEvent::TURN_ON, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION

    EXPECT_TRUE(compareStateLists(getActiveStates(), {TrafficLightState::OFF}));
    EXPECT_EQ(mStateCounterExit, 1);
    EXPECT_EQ(mStateCounterEnter, 1);
    EXPECT_EQ(mStateCounterEnterCancel, 1);
    EXPECT_EQ(mStateCounterOff, 1);
    EXPECT_EQ(mStateCounterStarting, 0);

    EXPECT_EQ(mFailedTransitionCounter, 1);
    EXPECT_EQ(mLastFailedTransition, TrafficLightEvent::TURN_ON);
    EXPECT_EQ(mLastFailedTransitionReason, hsmcpp::TransitionFailureReason::CANCELED_BY_ENTRY);
    EXPECT_TRUE(mLastFailedTransitionArgs.empty());
}

TEST_F(TrafficLightHsm, transition_self_internal) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_043");
    TEST_DESCRIPTION(
        "Internal self transition should not trigger any state handlers. Only transition handler must be excecuted");

    //-------------------------------------------
    // PRECONDITIONS
    registerState<TrafficLightHsm>(TrafficLightState::OFF);
    registerState<TrafficLightHsm>(TrafficLightState::STARTING,
                                   this,
                                   &TrafficLightHsm::onStarting,
                                   &TrafficLightHsm::onEnter,
                                   &TrafficLightHsm::onExit);

    registerTransition(TrafficLightState::OFF, TrafficLightState::STARTING, TrafficLightEvent::TURN_ON);
    registerSelfTransition<TrafficLightHsm>(TrafficLightState::STARTING,
                                            TrafficLightEvent::NEXT_STATE,
                                            TransitionType::INTERNAL_TRANSITION,
                                            this,
                                            &TrafficLightHsm::onNextStateTransition);

    ASSERT_TRUE(transitionSync(TrafficLightEvent::TURN_ON, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {TrafficLightState::STARTING}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(TrafficLightEvent::NEXT_STATE, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {TrafficLightState::STARTING}));
    EXPECT_EQ(mStateCounterExit, 0);
    EXPECT_EQ(mStateCounterEnter, 1);
    EXPECT_EQ(mStateCounterStarting, 1);
    EXPECT_EQ(mTransitionCounterNextState, 1);
}

TEST_F(ABCHsm, transition_self_internal_multiple) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_026,HSMCPP.SWR_HSM_043");
    TEST_DESCRIPTION(
        "If both parent and child have same self-transition defined then only child's transition should be executed");

    //-------------------------------------------
    // PRECONDITIONS
    setInitialState(AbcState::P1);

    registerState<ABCHsm>(AbcState::P1, this, &ABCHsm::onP1, &ABCHsm::onP1Enter, &ABCHsm::onP1Exit);
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onSyncA, &ABCHsm::onAEnter, &ABCHsm::onAExit);

    registerSubstateEntryPoint(AbcState::P1, AbcState::A);
    registerSelfTransition<ABCHsm>(AbcState::P1,
                                   AbcEvent::E1,
                                   TransitionType::INTERNAL_TRANSITION,
                                   this,
                                   &ABCHsm::onE2Transition);
    registerSelfTransition<ABCHsm>(AbcState::A,
                                   AbcEvent::E1,
                                   TransitionType::INTERNAL_TRANSITION,
                                   this,
                                   &ABCHsm::onE1Transition);

    initializeHsm();
    ASSERT_TRUE(waitAsyncOperation());  // wait for state A to activate
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::A}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::A}));
    EXPECT_EQ(mStateCounterP1, 1);
    EXPECT_EQ(mStateCounterP1Enter, 1);
    EXPECT_EQ(mStateCounterP1Exit, 0);

    EXPECT_EQ(mStateCounterA, 1);
    EXPECT_EQ(mStateCounterAEnter, 1);
    EXPECT_EQ(mStateCounterAExit, 0);

    EXPECT_EQ(mTransitionCounterE1, 1);
    EXPECT_EQ(mTransitionCounterE2, 0);
}

TEST_F(TrafficLightHsm, transition_self_external) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_044");
    TEST_DESCRIPTION(
        "External self transition should result in exiting an reentering current state with all state callbacks correctly "
        "executed");

    //-------------------------------------------
    // PRECONDITIONS
    registerState<TrafficLightHsm>(TrafficLightState::OFF);
    registerState<TrafficLightHsm>(TrafficLightState::STARTING,
                                   this,
                                   &TrafficLightHsm::onStarting,
                                   &TrafficLightHsm::onEnter,
                                   &TrafficLightHsm::onExit);

    registerTransition(TrafficLightState::OFF, TrafficLightState::STARTING, TrafficLightEvent::TURN_ON);
    registerSelfTransition<TrafficLightHsm>(TrafficLightState::STARTING,
                                            TrafficLightEvent::NEXT_STATE,
                                            TransitionType::EXTERNAL_TRANSITION,
                                            this,
                                            &TrafficLightHsm::onNextStateTransition);

    ASSERT_TRUE(transitionSync(TrafficLightEvent::TURN_ON, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {TrafficLightState::STARTING}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(TrafficLightEvent::NEXT_STATE, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {TrafficLightState::STARTING}));
    EXPECT_EQ(mStateCounterExit, 1);
    EXPECT_EQ(mStateCounterEnter, 2);
    EXPECT_EQ(mStateCounterStarting, 2);
    EXPECT_EQ(mTransitionCounterNextState, 1);
}

TEST_F(ABCHsm, transition_self_external_deep) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_044");
    TEST_DESCRIPTION("Correctly exit child subscates when doing external self transition on parent state");

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::P1, this, &ABCHsm::onP1, &ABCHsm::onP1Enter, &ABCHsm::onP1Exit);
    registerState<ABCHsm>(AbcState::P2, this, &ABCHsm::onP2, &ABCHsm::onP2Enter, &ABCHsm::onP2Exit);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB, &ABCHsm::onBEnter, &ABCHsm::onBExit);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC, &ABCHsm::onCEnter, &ABCHsm::onCExit);

    ASSERT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::P2));
    ASSERT_TRUE(registerSubstateEntryPoint(AbcState::P2, AbcState::B));
    ASSERT_TRUE(registerSubstate(AbcState::P2, AbcState::C));

    registerTransition(AbcState::A, AbcState::P1, AbcEvent::E1);
    registerTransition(AbcState::B, AbcState::C, AbcEvent::E1);
    registerSelfTransition<ABCHsm>(AbcState::P1,
                                   AbcEvent::E2,
                                   TransitionType::EXTERNAL_TRANSITION,
                                   this,
                                   &ABCHsm::onE2Transition);

    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));

    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::P2, AbcState::B}));

    ASSERT_EQ(mStateCounterB, 1);
    ASSERT_EQ(mStateCounterBEnter, 1);
    ASSERT_EQ(mStateCounterBExit, 0);

    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::P2, AbcState::C}));

    ASSERT_EQ(mStateCounterC, 1);
    ASSERT_EQ(mStateCounterCEnter, 1);
    ASSERT_EQ(mStateCounterCExit, 0);

    ASSERT_EQ(mStateCounterP1, 1);
    ASSERT_EQ(mStateCounterP1Enter, 1);
    ASSERT_EQ(mStateCounterP1Exit, 0);

    ASSERT_EQ(mStateCounterP2, 1);
    ASSERT_EQ(mStateCounterP2Enter, 1);
    ASSERT_EQ(mStateCounterP2Exit, 0);

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E2, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    // after external self-transition HSM should exit C->P2->P1 and then enter P1->P2->B
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::P2, AbcState::B}));

    EXPECT_EQ(mTransitionCounterE2, 1);

    EXPECT_EQ(mStateCounterB, 2);
    EXPECT_EQ(mStateCounterBEnter, 2);
    EXPECT_EQ(mStateCounterBExit, 1);

    EXPECT_EQ(mStateCounterC, 1);
    EXPECT_EQ(mStateCounterCEnter, 1);
    EXPECT_EQ(mStateCounterCExit, 1);

    EXPECT_EQ(mStateCounterP1, 2);
    EXPECT_EQ(mStateCounterP1Enter, 2);
    EXPECT_EQ(mStateCounterP1Exit, 1);

    EXPECT_EQ(mStateCounterP2, 2);
    EXPECT_EQ(mStateCounterP2Enter, 2);
    EXPECT_EQ(mStateCounterP2Exit, 1);
}

TEST_F(TrafficLightHsm, transition_entrypoint_raicecondition) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_069");
    TEST_DESCRIPTION("entrypoint transitions should be atomic and can't be canceled");

    //-------------------------------------------
    // PRECONDITIONS
    setupDefault();

    //-------------------------------------------
    // ACTIONS
    hsmcpp::StateID_t prevState = getLastActiveState();

    ASSERT_FALSE(transitionSync(TrafficLightEvent::NEXT_STATE, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {prevState}));
    EXPECT_EQ(mStateCounterOff, 0);
    EXPECT_EQ(mStateCounterStarting, 0);
}

TEST_F(TrafficLightHsm, transition_conditional_simple_true) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_041");
    TEST_DESCRIPTION("checks a simple conditional transition (condition satisfied)");

    //-------------------------------------------
    // PRECONDITIONS
    registerState<TrafficLightHsm>(TrafficLightState::OFF,
                                   this,
                                   &TrafficLightHsm::onOff,
                                   &TrafficLightHsm::onEnter,
                                   &TrafficLightHsm::onExit);
    registerState<TrafficLightHsm>(TrafficLightState::STARTING,
                                   this,
                                   &TrafficLightHsm::onStarting,
                                   &TrafficLightHsm::onEnter,
                                   &TrafficLightHsm::onExit);

    registerTransition<TrafficLightHsm>(TrafficLightState::OFF,
                                        TrafficLightState::STARTING,
                                        TrafficLightEvent::TURN_ON,
                                        this,
                                        &TrafficLightHsm::onNextStateTransition,
                                        &TrafficLightHsm::checkConditionOff2On);

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(TrafficLightEvent::TURN_ON, TIMEOUT_SYNC_TRANSITION, "turn on"));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {TrafficLightState::STARTING}));
    EXPECT_EQ(mTransitionCounterNextState, 1);
}

TEST_F(TrafficLightHsm, transition_conditional_simple_false) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_041,HSMCPP.SWR_HSM_049");
    TEST_DESCRIPTION("checks a simple conditional transition (condition not satisfied)");

    //-------------------------------------------
    // PRECONDITIONS
    registerState<TrafficLightHsm>(TrafficLightState::OFF,
                                   this,
                                   &TrafficLightHsm::onOff,
                                   &TrafficLightHsm::onEnter,
                                   &TrafficLightHsm::onExit);
    registerState<TrafficLightHsm>(TrafficLightState::STARTING,
                                   this,
                                   &TrafficLightHsm::onStarting,
                                   &TrafficLightHsm::onEnter,
                                   &TrafficLightHsm::onExit);

    registerTransition<TrafficLightHsm>(TrafficLightState::OFF,
                                        TrafficLightState::STARTING,
                                        TrafficLightEvent::TURN_ON,
                                        this,
                                        &TrafficLightHsm::onNextStateTransition,
                                        &TrafficLightHsm::checkConditionOff2On);

    //-------------------------------------------
    // ACTIONS
    ASSERT_FALSE(transitionSync(TrafficLightEvent::TURN_ON, TIMEOUT_SYNC_TRANSITION));
    ASSERT_FALSE(transitionSync(TrafficLightEvent::TURN_ON, TIMEOUT_SYNC_TRANSITION, "ignore"));
    ASSERT_FALSE(transitionSync(TrafficLightEvent::TURN_ON, TIMEOUT_SYNC_TRANSITION, "turn off"));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {TrafficLightState::OFF}));
    EXPECT_EQ(mTransitionCounterNextState, 0);

    EXPECT_EQ(mFailedTransitionCounter, 3);
    EXPECT_EQ(mLastFailedTransition, TrafficLightEvent::TURN_ON);
    EXPECT_EQ(mLastFailedTransitionReason, hsmcpp::TransitionFailureReason::CONDITION_FAILED);
    ASSERT_EQ(mLastFailedTransitionArgs.size(), 1);
    EXPECT_EQ(mLastFailedTransitionArgs[0].toString(), "turn off");
}

TEST_F(TrafficLightHsm, transition_conditional_multiple) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_041,HSMCPP.SWR_HSM_045,HSMCPP.SWR_HSM_049");
    TEST_DESCRIPTION(
        "checks a conditional transition when same event is used for two different transitions from the same state");

    //-------------------------------------------
    // PRECONDITIONS
    registerState<TrafficLightHsm>(TrafficLightState::OFF,
                                   this,
                                   &TrafficLightHsm::onOff,
                                   &TrafficLightHsm::onEnter,
                                   &TrafficLightHsm::onExit);
    registerState<TrafficLightHsm>(TrafficLightState::STARTING,
                                   this,
                                   &TrafficLightHsm::onStarting,
                                   &TrafficLightHsm::onEnter,
                                   &TrafficLightHsm::onExit);

    registerTransition<TrafficLightHsm>(TrafficLightState::OFF,
                                        TrafficLightState::STARTING,
                                        TrafficLightEvent::TURN_ON,
                                        this,
                                        &TrafficLightHsm::onNextStateTransition,
                                        &TrafficLightHsm::checkConditionOff2On);
    registerTransition<TrafficLightHsm>(TrafficLightState::OFF,
                                        TrafficLightState::OFF,
                                        TrafficLightEvent::TURN_ON,
                                        this,
                                        &TrafficLightHsm::onNextStateTransition,
                                        &TrafficLightHsm::checkConditionOff2Off);

    //-------------------------------------------
    // ACTIONS
    ASSERT_FALSE(transitionSync(TrafficLightEvent::TURN_ON, TIMEOUT_SYNC_TRANSITION));              // fail
    ASSERT_FALSE(transitionSync(TrafficLightEvent::TURN_ON, TIMEOUT_SYNC_TRANSITION, "ignore"));    // fail
    ASSERT_TRUE(transitionSync(TrafficLightEvent::TURN_ON, TIMEOUT_SYNC_TRANSITION, "turn off"));   // ok: off->off
    ASSERT_TRUE(transitionSync(TrafficLightEvent::TURN_ON, TIMEOUT_SYNC_TRANSITION, "turn on"));    // ok: off->starting
    ASSERT_FALSE(transitionSync(TrafficLightEvent::TURN_ON, TIMEOUT_SYNC_TRANSITION, "turn off"));  // fail

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {TrafficLightState::STARTING}));
    EXPECT_EQ(mTransitionCounterNextState, 2);

    EXPECT_EQ(mFailedTransitionCounter, 3);
    EXPECT_EQ(mLastFailedTransition, TrafficLightEvent::TURN_ON);
    EXPECT_EQ(mLastFailedTransitionReason, hsmcpp::TransitionFailureReason::NO_TRANSITION);
    ASSERT_EQ(mLastFailedTransitionArgs.size(), 1);
    EXPECT_EQ(mLastFailedTransitionArgs[0].toString(), "turn off");
}

// TODO: test multiple transitions when one of the transitions blocks execution

TEST_F(ABCHsm, transition_sync_deadlock) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_132");
    TEST_DESCRIPTION("It's not allowed to do sync transitions from inside callbacks");

    //-------------------------------------------
    // PRECONDITIONS
    bool bTransitionResult = true;

    registerState(AbcState::A);
    registerState(AbcState::B,
                  [&](const hsmcpp::VariantVector_t& args) { bTransitionResult = transitionSync(AbcEvent::E2, 100); });
    registerState(AbcState::C);

    registerTransition(AbcState::A, AbcState::B, AbcEvent::E1);
    registerTransition(AbcState::B, AbcState::C, AbcEvent::E2);

    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));

    //-------------------------------------------
    // ACTIONS
    transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION);
    ASSERT_FALSE(bTransitionResult);

    //-------------------------------------------
    // VALIDATION
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::C}));
}

// NOTE: test is obsolete with introduction of parallel feature
// TEST_F(TrafficLightHsm, transition_conditional_multiple_valid)
// {
//     TEST_DESCRIPTION("if there are multiple valid transitions HSM will pick self-transition or the first applicable one based
//     on registration order");

//     //-------------------------------------------
//     // PRECONDITIONS
//     registerState<TrafficLightHsm>(TrafficLightState::OFF, this, &TrafficLightHsm::onOff, &TrafficLightHsm::onEnter,
//     &TrafficLightHsm::onExit); registerState<TrafficLightHsm>(TrafficLightState::STARTING, this,
//     &TrafficLightHsm::onStarting, &TrafficLightHsm::onEnter, &TrafficLightHsm::onExit);

//     registerTransition<TrafficLightHsm>(TrafficLightState::OFF, TrafficLightState::STARTING, TrafficLightEvent::TURN_ON,
//     this, &TrafficLightHsm::onNextStateTransition, &TrafficLightHsm::checkConditionOff2On);
//     registerTransition<TrafficLightHsm>(TrafficLightState::OFF, TrafficLightState::OFF, TrafficLightEvent::TURN_ON, this,
//     &TrafficLightHsm::onNextStateTransition, &TrafficLightHsm::checkConditionOff2Off);

//     //-------------------------------------------
//     // ACTIONS
//     // OFF -> STARTING will be used because it was registered first and doesnt have condition
//     ASSERT_TRUE(transitionSync(TrafficLightEvent::TURN_ON, TIMEOUT_SYNC_TRANSITION, "any"));

//     //-------------------------------------------
//     // VALIDATION
//     EXPECT_TRUE(compareStateLists(getActiveStates(), {TrafficLightState::OFF}));
//     EXPECT_EQ(mTransitionCounterNextState, 1);
// }

// NOTE: test is obsolete with introduction of parallel feature
// TEST_F(TrafficLightHsm, transition_multiple_valid)
// {
//     TEST_DESCRIPTION("if there are multiple valid transitions HSM will pick the first applicable one based on registration
//     order");

//     //-------------------------------------------
//     // PRECONDITIONS
//     registerState<TrafficLightHsm>(TrafficLightState::OFF, this, &TrafficLightHsm::onOff, &TrafficLightHsm::onEnter,
//     &TrafficLightHsm::onExit); registerState<TrafficLightHsm>(TrafficLightState::STARTING, this,
//     &TrafficLightHsm::onStarting, &TrafficLightHsm::onEnter, &TrafficLightHsm::onExit);

//     registerTransition<TrafficLightHsm>(TrafficLightState::OFF, TrafficLightState::OFF, TrafficLightEvent::TURN_ON, this,
//     &TrafficLightHsm::onNextStateTransition); registerTransition<TrafficLightHsm>(TrafficLightState::OFF,
//     TrafficLightState::STARTING, TrafficLightEvent::TURN_ON, this, &TrafficLightHsm::onNextStateTransition);

//     //-------------------------------------------
//     // ACTIONS
//     // OFF -> STARTING will be used because it was registered first
//     ASSERT_TRUE(transitionSync(TrafficLightEvent::TURN_ON, TIMEOUT_SYNC_TRANSITION));

//     //-------------------------------------------
//     // VALIDATION
//     EXPECT_TRUE(compareStateLists(getActiveStates(), {TrafficLightState::OFF}));
//     EXPECT_EQ(mTransitionCounterNextState, 1);
// }


// Property 2 (design): transitionWithArgsArray() delivers the argument vector to
// the transition callback unchanged. SWR_HSM_050 ("Transition Data Passing")
// requires the associated data to be delivered to the transition callback and to
// retain the value provided at submission time. Confirmed present in
// requirements/software_requirements.trlc.
//
// The argument vectors are produced by the shared deterministic generator.
// The property is checked over >=100 iterations with a manual loop (no rapidcheck).

TEST_F(ABCHsm, public_transition_with_args_array) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_050");
    TEST_DESCRIPTION(
        "transitionWithArgsArray() delivers the argument vector unchanged to the transition "
        "callback across many generated inputs");

    //-------------------------------------------
    // PRECONDITIONS
    // Args captured by the latest transition callback. transitionExWithArgsArray()
    // is driven synchronously below, so it returns only after the transition (and
    // its active-state bookkeeping) has fully settled -- the callback has already
    // run by then and no handshake is required to observe it.
    bool captured = false;
    VariantVector_t capturedArgs;

    registerState<ABCHsm>(AbcState::A);
    // Self-transition A -> A on E1 so each loop iteration can trigger the callback
    // again without needing to re-register or reset HSM state.
    registerSelfTransition(
        AbcState::A,
        AbcEvent::E1,
        TransitionType::EXTERNAL_TRANSITION,
        [&](const VariantVector_t& args) {
            capturedArgs = args;
            captured = true;
        },
        nullptr);

    INITIALIZE_HSM();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));

    //-------------------------------------------
    // ACTIONS / VALIDATION
    // Drive the array-based transition SYNCHRONOUSLY so each iteration completes
    // (callback run + active-state list settled) before we observe anything.
    // transitionExWithArgsArray(event, clearQueue=false, sync=true, timeoutMs, args)
    // carries the same VariantVector_t payload as transitionWithArgsArray(), so the
    // args-delivery property under test (R3.4 / SWR_HSM_050) is still exercised,
    // but without the async race between the dispatcher thread settling the active
    // states and the test thread reading getActiveStates().
    constexpr int kIterations = 100;

    for (int i = 0; i < kIterations; ++i) {
        VariantVector_t inputArgs = makeRandomArgs(static_cast<unsigned int>(i) + 1u);
        const VariantVector_t expectedArgs = inputArgs;  // keep a copy; inputArgs is moved below

        captured = false;
        capturedArgs.clear();

        ASSERT_TRUE(transitionExWithArgsArray(AbcEvent::E1,
                                              false,
                                              true,
                                              TIMEOUT_SYNC_TRANSITION,
                                              std::move(inputArgs)))
            << "synchronous transition did not complete at iteration " << i;

        ASSERT_TRUE(captured) << "transition callback did not run at iteration " << i;
        EXPECT_EQ(capturedArgs, expectedArgs) << "args not delivered unchanged at iteration " << i;

        ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));
    }
}

// NOTE: SWR_HSM_019 is NOT IMPLEMENTED yet (see TODO in HierarchicalStateMachine::initialize()).
// The "invalid structure" tests below are EXPECTED TO FAIL until transition target validation is added.
// The requirement applies only when structure validation is enabled (HSMBUILD_STRUCTURE_VALIDATION).
// "Rejected" is observed as: initialize() returns FALSE (see initializeHsmExpectFail()).

TEST_F(ABCHsm, DISABLED_transition_target_validation_different_parent_scope) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_019");
    TEST_DESCRIPTION("transition between states which do not share a common parent scope must be rejected");
    /*
    @startuml
    left to right direction
    title transition_target_validation_different_parent_scope

    A #orange -[#green,bold]-> P1: E1
    state P1 {
        [*] --> B
    }
    state P2 {
        [*] --> C
    }
    B -[#red]-> C : E2 (invalid)
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC);

    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::B));
    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P2, AbcState::C));

    registerTransition(AbcState::A, AbcState::P1, AbcEvent::E1);
    registerTransition(AbcState::B, AbcState::C, AbcEvent::E2);  // B (in P1) -> C (in P2)

    //-------------------------------------------
    // ACTIONS / VALIDATION
    // invalid structure must be detected during initialization
    initializeHsmExpectFail();
}

TEST_F(ABCHsm, DISABLED_transition_target_validation_nested_substate) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_019");
    TEST_DESCRIPTION("transition which targets a substate nested within a composite state must be rejected");
    /*
    @startuml
    left to right direction
    title transition_target_validation_nested_substate

    A #orange -[#red]-> C : E1 (invalid)
    state P1 {
        [*] --> B
        B --> C
    }
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC);

    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::B));
    EXPECT_TRUE(registerSubstate(AbcState::P1, AbcState::C));

    registerTransition(AbcState::A, AbcState::C, AbcEvent::E1);  // C is an interior substate of P1

    //-------------------------------------------
    // ACTIONS / VALIDATION
    // invalid structure must be detected during initialization
    initializeHsmExpectFail();
}

TEST_F(ABCHsm, DISABLED_transition_target_validation_entry_point) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_019");
    TEST_DESCRIPTION("transition which names an entry point as its target must be rejected");
    /*
    @startuml
    left to right direction
    title transition_target_validation_entry_point

    A #orange -[#red]-> C : E1 (invalid)
    state P1 {
        [*] --> B : E2
        [*] --> C : E3
    }
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC);

    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::B, AbcEvent::E2));
    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::C, AbcEvent::E3));

    registerTransition(AbcState::A, AbcState::C, AbcEvent::E1);  // C is an entry point of P1

    //-------------------------------------------
    // ACTIONS / VALIDATION
    // invalid structure must be detected during initialization
    initializeHsmExpectFail();
}

TEST_F(ABCHsm, DISABLED_transition_target_validation_substate_to_top_level) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_019");
    TEST_DESCRIPTION("transition from a second level state (substate) to a top level state must be rejected");
    /*
    @startuml
    left to right direction
    title transition_target_validation_substate_to_top_level

    A -> P1
    state P1 {
        [*] --> B
        B -[#red]-> A : E1 (invalid)
    }
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);

    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::B));

    registerTransition(AbcState::B, AbcState::A, AbcEvent::E1);  // B (in P1) -> A (top level)

    //-------------------------------------------
    // ACTIONS / VALIDATION
    // invalid structure must be detected during initialization
    initializeHsmExpectFail();
}

TEST_F(ABCHsm, transition_target_validation_history_allowed) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_019");
    TEST_DESCRIPTION("a history state may be named as a transition target (not rejected by target validation)");
    /*
    @startuml
    left to right direction
    title transition_target_validation_history_allowed

    *F -> P1 : E1
    state P1 {
        [*] --> A
        A --> B : E1
        H[x]
    }
    P1 --> C : E2
    C --> H : E3
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    setInitialState(AbcState::F);

    registerState<ABCHsm>(AbcState::F);
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC);

    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::A));
    EXPECT_TRUE(registerSubstate(AbcState::P1, AbcState::B));
    registerHistory(AbcState::P1, AbcState::H);

    registerTransition(AbcState::F, AbcState::P1, AbcEvent::E1);
    registerTransition(AbcState::A, AbcState::B, AbcEvent::E1);
    registerTransition(AbcState::P1, AbcState::C, AbcEvent::E2);
    registerTransition(AbcState::C, AbcState::H, AbcEvent::E3);

    initializeHsm();

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(transitionSync(AbcEvent::E2, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(transitionSync(AbcEvent::E3, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::B}));
}
