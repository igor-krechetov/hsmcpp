// Copyright (C) 2021 Ihor Krechetov
// Distributed under MIT license. See file LICENSE for details
#include <chrono>
#include <list>
#include <string>
#include <thread>
#include <vector>

#include "hsm/ABCHsm.hpp"

// Notation legend for the parallel test titles has moved to tests/README.md.

TEST_F(ABCHsm, parallel_transition_01) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_028");
    TEST_DESCRIPTION("*A -> B + C");

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC);

    registerTransition(AbcState::A, AbcState::B, AbcEvent::E1);
    registerTransition(AbcState::A, AbcState::C, AbcEvent::E1);

    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::B, AbcState::C}));
}

TEST_F(ABCHsm, parallel_transition_02) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_028");
    TEST_DESCRIPTION("*A -> B + [#C]");

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC);

    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::C));

    registerTransition(AbcState::A, AbcState::B, AbcEvent::E1);
    registerTransition(AbcState::A, AbcState::P1, AbcEvent::E1);

    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::B, AbcState::P1, AbcState::C}));
}

TEST_F(ABCHsm, DISABLED_parallel_transition_05) {
    // TODO: invalid test (see SWR_HSM_018). composite states without entry points should be considered a structure failure
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_131,HSMCPP.SWR_HSM_028");
    TEST_DESCRIPTION("*A -> B + P1[C]");

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC);

    EXPECT_TRUE(registerSubstate(AbcState::P1, AbcState::C));

    registerTransition(AbcState::A, AbcState::B, AbcEvent::E1);
    registerTransition(AbcState::A, AbcState::P1, AbcEvent::E1);

    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::B}));
}

TEST_F(ABCHsm, parallel_transition_03) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_025,HSMCPP.SWR_HSM_028");
    TEST_DESCRIPTION("*A -> B + [!#C, #D]");

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC);
    registerState<ABCHsm>(AbcState::D, this, &ABCHsm::onD);

    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::C, AbcEvent::E2));
    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::D));

    registerTransition(AbcState::A, AbcState::B, AbcEvent::E1);
    registerTransition(AbcState::A, AbcState::P1, AbcEvent::E1);

    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::B, AbcState::P1, AbcState::D}));
}

TEST_F(ABCHsm, parallel_transition_04) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_028");
    TEST_DESCRIPTION("Parallel outer transitions");
    /*
    @startuml
    title parallel_transition_04

    [*] --> P1

    state P1 {
        [*] -> A #Orange
    }

    P1 --> B #LightGreen: E1
    P1 --> C #LightGreen: E1

    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onSyncA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onSyncB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onSyncC);

    ASSERT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::A));

    registerTransition(AbcState::P1, AbcState::B, AbcEvent::E1);
    registerTransition(AbcState::P1, AbcState::C, AbcEvent::E1);

    setInitialState(AbcState::P1);
    initializeHsm();
    ASSERT_TRUE(waitAsyncOperation());  // wait for A state to activate

    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::A}));

    //-------------------------------------------
    // ACTIONS
    transition(AbcEvent::E1);
    ASSERT_TRUE(waitAsyncOperation());  // wait for B state to activate
    ASSERT_TRUE(waitAsyncOperation());  // wait for C state to activate

    //-------------------------------------------
    // VALIDATION
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::B, AbcState::C}));
}

TEST_F(ABCHsm, parallel_transition_outer) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_028");
    TEST_DESCRIPTION("It should be possible to transition out of a parent state even if it has multiple active substates");

    /*
    @startuml
    title parallel_transition_outer

    state steps {
        state "P1" as 1_P1 {
            state "A" as 1_A #orange
            state "B" as 1_B #orange

            [*] --> 1_A
            [*] --> 1_B
        }
        state "C" as 1_C #LightGreen

        1_P1 -right[#green,bold]-> 1_C: E1

        --
        state "P1" as 2_P1 {
            state "A" as 2_A
            state "B" as 2_B

            [*] --> 2_A
            [*] --> 2_B
        }
        state "C" as 2_C #orange

        2_P1 -right-> 2_C: E1
    }
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    setInitialState(AbcState::P1);

    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onSyncA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onSyncB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC);

    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::A));
    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::B));

    registerTransition(AbcState::P1, AbcState::C, AbcEvent::E1);

    initializeHsm();
    ASSERT_TRUE(waitAsyncOperation());  // wait for A to activate
    ASSERT_TRUE(waitAsyncOperation());  // wait for B to activate
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::A, AbcState::B}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::C}));
}

TEST_F(ABCHsm, parallel_transition_06) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_025");
    TEST_DESCRIPTION("*A -> B + [!#C]");

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC);

    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::C, AbcEvent::E2));

    registerTransition(AbcState::A, AbcState::B, AbcEvent::E1);
    registerTransition(AbcState::A, AbcState::P1, AbcEvent::E1);

    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::B}));
}

TEST_F(ABCHsm, DISABLED_parallel_transition_07) {
    // entering P1 whose entry point is itself a
    // composite P2, where P2 has only a plain substate C (no entry point), yields {B}.
    // The P1 branch is dropped because nested entry-point resolution fails at P2.
    // Best-guess: SWR_HSM_025 (entry-point resolution) applied recursively - when
    // entry-point resolution cannot reach a leaf state, the branch is abandoned.

    // TODO: invalid testcase (see SWR_HSM_018). should not pass structure validation
    TEST_DESCRIPTION("*A -> B + [#[C]]");

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC);

    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::P2));
    EXPECT_TRUE(registerSubstate(AbcState::P2, AbcState::C));

    registerTransition(AbcState::A, AbcState::B, AbcEvent::E1);
    registerTransition(AbcState::A, AbcState::P1, AbcEvent::E1);

    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::B}));
}

TEST_F(ABCHsm, parallel_transition_08) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_029");
    TEST_DESCRIPTION(
        "*A -> B + C -> A: check that transitions are not applied recursively. "
        "Verifies that the set of transitions for one event is resolved against "
        "the pre-event configuration. Transitions B->A and C->A "
        "registered for E1 do not fire during the *A->B+C transition triggered by the same E1.");

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC);

    registerTransition(AbcState::A, AbcState::B, AbcEvent::E1);
    registerTransition(AbcState::A, AbcState::C, AbcEvent::E1);

    // since transitions are applied one by one we want to make sure that HSM will not transition to A while doing (*A -> B + C)
    registerTransition(AbcState::B, AbcState::A, AbcEvent::E1);
    registerTransition(AbcState::C, AbcState::A, AbcEvent::E1);

    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::B, AbcState::C}));
}

TEST_F(ABCHsm, parallel_transition_09) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_028");
    TEST_DESCRIPTION("A -> [*#B + *#C]>e2  -e2-> D");

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB, &ABCHsm::onBEnter, &ABCHsm::onBExit);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC, &ABCHsm::onCEnter, &ABCHsm::onCExit);
    registerState<ABCHsm>(AbcState::D, this, &ABCHsm::onD, &ABCHsm::onDEnter, &ABCHsm::onDExit);

    ASSERT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::B));
    ASSERT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::C));

    registerTransition(AbcState::A, AbcState::P1, AbcEvent::E1);
    registerTransition<ABCHsm>(AbcState::P1, AbcState::D, AbcEvent::E2, this, &ABCHsm::onE2Transition);
    registerSelfTransition<ABCHsm>(AbcState::P1,
                                   AbcEvent::E2,
                                   TransitionType::INTERNAL_TRANSITION,
                                   this,
                                   &ABCHsm::onSelfTransition);

    initializeHsm();

    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::B, AbcState::C}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E2, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::D}));
    EXPECT_EQ(mStateCounterB, 1);
    EXPECT_EQ(mStateCounterBEnter, 1);
    EXPECT_EQ(mStateCounterBExit, 1);
    EXPECT_EQ(mStateCounterC, 1);
    EXPECT_EQ(mStateCounterCEnter, 1);
    EXPECT_EQ(mStateCounterCExit, 1);
    EXPECT_EQ(mStateCounterD, 1);
    EXPECT_EQ(mStateCounterDEnter, 1);
    EXPECT_EQ(mStateCounterDExit, 0);

    EXPECT_EQ(mTransitionCounterE2, 1);
    EXPECT_EQ(mTransitionCounterSelf, 1);
}

TEST_F(ABCHsm, parallel_transition_10_internal_priority) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_026");
    TEST_DESCRIPTION("[*A -e1-> B + C] -e1-> D: internal transitions have priority over external ones");
    /*
    @startuml
    title parallel_transition_04

    [*] --> P1

    state P1 {
        [*] --> A #Orange
        A --> B #LightGreen: E1
        A --> C #LightGreen: E1
    }

    P1 -> D: E1

    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    setInitialState(AbcState::P1);
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onSyncA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onSyncB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onSyncC);
    registerState<ABCHsm>(AbcState::D, this, &ABCHsm::onSyncD);

    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::A));
    EXPECT_TRUE(registerSubstate(AbcState::P1, AbcState::B));
    EXPECT_TRUE(registerSubstate(AbcState::P1, AbcState::C));

    registerTransition(AbcState::A, AbcState::B, AbcEvent::E1);
    registerTransition(AbcState::A, AbcState::C, AbcEvent::E1);
    registerTransition(AbcState::P1, AbcState::D, AbcEvent::E1);

    initializeHsm();
    ASSERT_TRUE(waitAsyncOperation());  // wait for A state to activate
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::A}));

    //-------------------------------------------
    // ACTIONS
    transition(AbcEvent::E1);
    ASSERT_TRUE(waitAsyncOperation());  // wait for B state to activate
    ASSERT_TRUE(waitAsyncOperation());  // wait for C state to activate

    //-------------------------------------------
    // VALIDATION
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::B, AbcState::C}));
}

TEST_F(ABCHsm, parallel_transition_canceled_01) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_057,HSMCPP.SWR_HSM_055");
    TEST_DESCRIPTION("A -> [*#B + *#C] -> D {Cx}");

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB, &ABCHsm::onBEnter, &ABCHsm::onBExitCancel);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC, &ABCHsm::onCEnter, &ABCHsm::onCExit);
    registerState<ABCHsm>(AbcState::D);

    ASSERT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::B));
    ASSERT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::C));

    registerTransition(AbcState::A, AbcState::P1, AbcEvent::E1);
    registerTransition<ABCHsm>(AbcState::P1, AbcState::D, AbcEvent::E2, this, &ABCHsm::onE2Transition);

    initializeHsm();

    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::B, AbcState::C}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_FALSE(transitionSync(AbcEvent::E2, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::B, AbcState::C}));
    EXPECT_EQ(mStateCounterB, 1);
    EXPECT_EQ(mStateCounterBEnter, 1);
    EXPECT_EQ(mStateCounterBExitCancel, 1);
    EXPECT_EQ(mStateCounterC, 2);
    EXPECT_EQ(mStateCounterCEnter, 2);
    EXPECT_EQ(mStateCounterCExit, 1);

    EXPECT_EQ(mTransitionCounterE2, 0);
}

TEST_F(ABCHsm, parallel_transition_canceled_02) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_057,HSMCPP.SWR_HSM_161");
    TEST_DESCRIPTION("A -> / *B -> D + xE / *C -> F /");

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB, &ABCHsm::onBEnter, &ABCHsm::onBExit);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC, &ABCHsm::onCEnter, &ABCHsm::onCExit);
    registerState<ABCHsm>(AbcState::D, this, &ABCHsm::onD, &ABCHsm::onDEnter, &ABCHsm::onDExit);
    registerState<ABCHsm>(AbcState::E, this, &ABCHsm::onE, &ABCHsm::onEEnterCancel, &ABCHsm::onEExit);
    registerState<ABCHsm>(AbcState::F, this, &ABCHsm::onF, &ABCHsm::onFEnter, &ABCHsm::onFExit);

    registerTransition(AbcState::A, AbcState::B, AbcEvent::E1);
    registerTransition(AbcState::A, AbcState::C, AbcEvent::E1);

    registerTransition(AbcState::B, AbcState::D, AbcEvent::E2);
    registerTransition(AbcState::B, AbcState::E, AbcEvent::E2);
    registerTransition(AbcState::C, AbcState::F, AbcEvent::E2);

    initializeHsm();

    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::B, AbcState::C}));

    //-------------------------------------------
    // ACTIONS
    // B -> E is cancelled, so the event is reported as failed even though other transitions completed
    ASSERT_FALSE(transitionSync(AbcEvent::E2, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::D, AbcState::F, AbcState::B}));
    EXPECT_EQ(mStateCounterB, 2);
    EXPECT_EQ(mStateCounterBEnter, 2);
    EXPECT_EQ(mStateCounterBExit, 1);

    EXPECT_EQ(mStateCounterC, 1);
    EXPECT_EQ(mStateCounterCEnter, 1);
    EXPECT_EQ(mStateCounterCExit, 1);

    EXPECT_EQ(mStateCounterD, 1);
    EXPECT_EQ(mStateCounterDEnter, 1);
    EXPECT_EQ(mStateCounterDExit, 0);

    EXPECT_EQ(mStateCounterE, 0);
    EXPECT_EQ(mStateCounterEEnterCancel, 1);
    EXPECT_EQ(mStateCounterEExit, 0);

    EXPECT_EQ(mStateCounterF, 1);
    EXPECT_EQ(mStateCounterFEnter, 1);
    EXPECT_EQ(mStateCounterFExit, 0);
}

TEST_F(ABCHsm, parallel_transition_mult2one_01) {
    // TEST_REQUIREMENTS("HSMCPP.SWR_HSM_030");
    TEST_DESCRIPTION("A -> *B + *C -> A");

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC);

    registerTransition(AbcState::A, AbcState::B, AbcEvent::E1);
    registerTransition(AbcState::A, AbcState::C, AbcEvent::E1);
    registerTransition(AbcState::B, AbcState::A, AbcEvent::E2);
    registerTransition(AbcState::C, AbcState::A, AbcEvent::E2);

    initializeHsm();

    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::B, AbcState::C}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E2, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));
}

TEST_F(ABCHsm, parallel_transition_mult2one_02) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_030");
    TEST_DESCRIPTION("A -> *B + [*C] -> A");

    /*
    @startuml
    left to right direction

    state parallel_transition_mult2one_02 {
        state "A" as 2_A #LightGreen
        state "B" as 2_B #orange
        state "P1" as 2_P1 {
            state "C" as 2_C #orange
        }

        2_A --> 2_B: E1
        2_A --> 2_P1: E1
        2_B -[#green,bold]-> 2_A: E2
        2_P1 -[#green,bold]-> 2_A: E2
        --
        state A #orange
        state B
        state "P1" as P1 {
            state C
        }

        A --> B: E1
        A --> P1: E1
        B --> A: E2
        P1 --> A: E2
    }
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC);
    registerState<ABCHsm>(AbcState::D, this, &ABCHsm::onC);

    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::C));

    registerTransition(AbcState::A, AbcState::B, AbcEvent::E1);
    registerTransition(AbcState::A, AbcState::P1, AbcEvent::E1);
    registerTransition(AbcState::B, AbcState::A, AbcEvent::E2);
    registerTransition(AbcState::P1, AbcState::A, AbcEvent::E2);

    initializeHsm();

    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::B, AbcState::P1, AbcState::C}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E2, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));
}

TEST_F(ABCHsm, DISABLED_parallel_transition_mult2one_idempotent_entry) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_030");
    // TODO: validate idempotent entry on convergence onto an already-active ATOMIC state.
    // Scenario: A -> *B + *C, then B->C and C stays (two branches converge on C which is
    // already active). The re-targeting branch's transition SHALL still run its guard,
    // source-state exit callback, and transition callback, but C's entry callback and
    // state-changed callback SHALL NOT run again, and C SHALL stay active.
    // Must assert callback counters (not just the final active-state list):
    //   - C enter callback executed exactly once (NOT re-run on re-target)
    //   - C state-changed callback NOT executed on re-target
    //   - re-targeting edge's guard / source-exit / transition callbacks DID execute
}

TEST_F(ABCHsm, DISABLED_parallel_transition_mult2one_preserve_substates) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_031");
    // TODO: validate preservation of active substates when re-targeting an already-active
    // COMPOSITE state. Scenario: a composite target whose inner state has already advanced
    // PAST its initial substate; an unrelated branch then re-targets the composite.
    // The composite and its entire active substate subtree SHALL remain unchanged - no
    // re-enter, re-initialize, or reset of any state in the subtree (in particular, it
    // SHALL NOT re-drill into the composite's initial substate).
    // Must assert the inner substate configuration is preserved and that inner enter/exit
    // callbacks did NOT fire on re-target (not just the top-level active-state list).
    // Note: this does NOT apply to an external self-transition (SWR_HSM_044).
}

class ParamFixtureParallel1 : public ABCHsm, public ::testing::WithParamInterface<std::vector<hsmcpp::EventID_t>> {};

INSTANTIATE_TEST_CASE_P(parallel,
                        ParamFixtureParallel1,
                        ::testing::ValuesIn(std::vector<std::vector<hsmcpp::EventID_t>>{{AbcEvent::E3, AbcEvent::E3},
                                                                                        {AbcEvent::INVALID, AbcEvent::E2}}));

TEST_P(ParamFixtureParallel1, parallel_substate_final) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_014");
    TEST_DESCRIPTION("Final HSM should wait for all parallel states to finish before exiting final state");

    /*
    @startuml

    state parallel_substate_final {
        state "P1" as 1_P1 {
            state "A" as 1_A #orange
            state "B" as 1_B #orange

            [*] -> 1_A
            [*] -up-> 1_B

            1_A -[#green,bold]-> [*] : **E1**
            1_B -> [*] : E2
            1_B -> 1_A: E3
        }

        state "C" as 1_C
        1_P1 -right-> 1_C: E3

        --
        state "P1" as 2_P1 {
            state "A" as 2_A
            state "B" as 2_B #orange

            [*] -> 2_A
            [*] -up-> 2_B

            2_A -> [*] : E1
            2_B -[#green,bold]-> [*] : **E2**
            2_B -> 2_A: E3
        }

        state "C" as 2_C
        2_P1 -right-> 2_C: E3

        --
        state "P1" as 3_P1 {
            state "A" as 3_A
            state "B" as 3_B

            [*] -> 3_A
            [*] -up-> 3_B

            3_A -> [*] : E1
            3_B -> [*] : E2
            3_B -> 3_A: E3
        }

        state "C" as 3_C #LightGreen
        3_P1 -right[#green,bold]-> 3_C: **E3**
    }
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    const hsmcpp::EventID_t eventFinalState = GetParam()[0];
    const hsmcpp::EventID_t eventTransition = GetParam()[1];

    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onSyncA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onSyncB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onSyncC);
    registerFinalState<ABCHsm>(AbcState::F1, eventFinalState, this, &ABCHsm::onSyncF1);

    setInitialState(AbcState::P1);

    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::A));
    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::B));
    registerSubstate(AbcState::P1, AbcState::F1);

    registerTransition(AbcState::A, AbcState::F1, AbcEvent::E1);
    registerTransition(AbcState::B, AbcState::F1, AbcEvent::E2);
    registerTransition(AbcState::B, AbcState::A, AbcEvent::E3);
    registerTransition<ABCHsm>(AbcState::P1, AbcState::C, eventTransition, this, &ABCHsm::onSyncE3Transition);

    initializeHsm();
    ASSERT_TRUE(waitAsyncOperation());            // wait for A to activate
    ASSERT_TRUE(waitAsyncOperation(300, false));  // wait for B to activate
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::A, AbcState::B}));
    ASSERT_EQ(mStateCounterA, 1);
    ASSERT_EQ(mStateCounterB, 1);
    unblockNextStep();

    //-------------------------------------------
    // ACTIONS
    transition(AbcEvent::E1);
    ASSERT_TRUE(waitAsyncOperation());  // wait for F1 to activate
    ASSERT_EQ(mStateCounterF1, 1);
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::B, AbcState::F1}));

    transition(AbcEvent::E2);
    ASSERT_TRUE(waitAsyncOperation());  // wait for E3 transition
    ASSERT_EQ(mTransitionCounterE3, 1);
    ASSERT_TRUE(waitAsyncOperation());  // wait for C to activate

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::C}));
    EXPECT_EQ(mStateCounterF1, 1);
    EXPECT_EQ(mStateCounterC, 1);
}

class ParamFixtureParallel2 : public ABCHsm, public ::testing::WithParamInterface<std::vector<hsmcpp::EventID_t>> {};

INSTANTIATE_TEST_CASE_P(parallel,
                        ParamFixtureParallel2,
                        ::testing::ValuesIn(std::vector<std::vector<hsmcpp::EventID_t>>{
                            {AbcEvent::E3, AbcEvent::E4, AbcEvent::E3, AbcEvent::E4},
                            {AbcEvent::E3, AbcEvent::INVALID, AbcEvent::E3, AbcEvent::E2},
                            {AbcEvent::INVALID, AbcEvent::INVALID, AbcEvent::E1, AbcEvent::E2}}));

TEST_P(ParamFixtureParallel2, parallel_substate_final_multiple) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_014");
    TEST_DESCRIPTION(
        "If there are multiple final states registered, HSM will wait for all of child states to "
        "deactivate, but will only process the last activated final state");
    /*
    @startuml
    left to right direction
    title "parallel_substate_final_multiple step 1"

    state P1 {
        state A #orange
        state B #orange
        state exitF1 <<exitPoint>> #LightGreen
        state exitF2 <<exitPoint>>

        [*] --> A
        [*] --> B

        A -[#green,bold]-> exitF1 : **E1**
        B --> exitF2 : E2
    }

    exitF1 --> C: E3
    exitF2 --> D: E4
    @enduml
    */

    /*
    @startuml
    left to right direction
    title "parallel_substate_final_multiple step 2"

    state P1 {
        state A
        state B #orange
        state exitF1 <<exitPoint>> #orange
        state exitF2 <<exitPoint>> #LightGreen

        [*] --> A
        [*] --> B

        A --> exitF1 : E1
        B -[#green,bold]-> exitF2 : **E2**
    }

    exitF1 --> C: E3
    exitF2 --> D: E4
    @enduml
    */

    /*
     @startuml
     left to right direction
     title "parallel_substate_final_multiple step 3"

     state P1 {
         state A
         state B
         state exitF1 <<exitPoint>> #orange
         state exitF2 <<exitPoint>> #orange

         [*] --> A
         [*] --> B

         A --> exitF1 : E1
         B --> exitF2 : E2
     }

     exitF1 --> C: E3
     exitF2 -[#green,bold]-> D #LightGreen: **E4**
     @enduml
     */

    //-------------------------------------------
    // PRECONDITIONS
    const hsmcpp::EventID_t eventFinalState1 = GetParam()[0];
    const hsmcpp::EventID_t eventFinalState2 = GetParam()[1];
    const hsmcpp::EventID_t eventTransition1 = GetParam()[2];
    const hsmcpp::EventID_t eventTransition2 = GetParam()[3];

    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onSyncA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onSyncB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onSyncC);
    registerState<ABCHsm>(AbcState::D, this, &ABCHsm::onSyncD);
    registerFinalState<ABCHsm>(AbcState::F1, eventFinalState1, this, &ABCHsm::onSyncF1);
    registerFinalState<ABCHsm>(AbcState::F2, eventFinalState2, this, &ABCHsm::onSyncF2);

    setInitialState(AbcState::P1);

    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::A));
    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::B));
    registerSubstate(AbcState::P1, AbcState::F1);
    registerSubstate(AbcState::P1, AbcState::F2);

    registerTransition(AbcState::A, AbcState::F1, AbcEvent::E1);
    registerTransition<ABCHsm>(AbcState::B, AbcState::F2, AbcEvent::E2, this, &ABCHsm::onSyncE2Transition);
    registerTransition<ABCHsm>(AbcState::P1, AbcState::C, eventTransition1, this, &ABCHsm::onSyncE3Transition);
    registerTransition<ABCHsm>(AbcState::P1, AbcState::D, eventTransition2, this, &ABCHsm::onSyncE4Transition);

    initializeHsm();
    ASSERT_TRUE(waitAsyncOperation());  // wait for A to activate
    ASSERT_TRUE(waitAsyncOperation());  // wait for B to activate

    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::A, AbcState::B}));
    ASSERT_EQ(mStateCounterA, 1);
    ASSERT_EQ(mStateCounterB, 1);

    //-------------------------------------------
    // ACTIONS
    transition(AbcEvent::E1);
    ASSERT_TRUE(waitAsyncOperation());  // wait for F1 to activate
    ASSERT_EQ(mStateCounterF1, 1);
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::B, AbcState::F1}));

    transition(AbcEvent::E2);
    ASSERT_TRUE(waitAsyncOperation());  // wait for E2 transition
    ASSERT_EQ(mTransitionCounterE2, 1);
    ASSERT_TRUE(waitAsyncOperation(false));  // wait for F2 to activate
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::F1, AbcState::F2}));
    unblockNextStep();

    ASSERT_TRUE(waitAsyncOperation());  // wait for E4 transition
    ASSERT_TRUE(waitAsyncOperation());  // wait for D to activate

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::D}));

    EXPECT_EQ(mTransitionCounterE3, 0);
    EXPECT_EQ(mTransitionCounterE4, 1);

    EXPECT_EQ(mStateCounterF1, 1);
    EXPECT_EQ(mStateCounterF2, 1);

    EXPECT_EQ(mStateCounterC, 0);
    EXPECT_EQ(mStateCounterD, 1);
}

TEST_F(ABCHsm, parallel_callbacks) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_028");
    TEST_DESCRIPTION("*A -> B + C -> A: check that all callbacks are correctly executed");
    /*
    @startuml
    left to right direction

    state parallel_callbacks {
        state A #orange : **onAEnter**\n**onA**\n**onAExit**
        state B #LightGreen : **onBEnter**\n**onB**\nonBExit
        state C #LightGreen : **onCEnter**\n**onC**\nonCExit

        A -[#green,bold]-> B: E1
        A -[#green,bold]-> C: E1
        B --> A: E2
        C --> A: E2
        --
        state "A" as 2_A #LightGreen : **onAEnter**\n**onA**\nonAExit
        state "B" as 2_B #orange : onBEnter\nonB\n**onBExit**
        state "C" as 2_C #orange : onCEnter\nonC\n**onCExit**

        2_A --> 2_B: E1
        2_A --> 2_C: E1
        2_B -[#green,bold]-> 2_A: E2
        2_C -[#green,bold]-> 2_A: E2
    }
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA, &ABCHsm::onAEnter, &ABCHsm::onAExit);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB, &ABCHsm::onBEnter, &ABCHsm::onBExit);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC, &ABCHsm::onCEnter, &ABCHsm::onCExit);

    registerTransition<ABCHsm>(AbcState::A, AbcState::B, AbcEvent::E1, this, &ABCHsm::onE1Transition);
    registerTransition<ABCHsm>(AbcState::A, AbcState::C, AbcEvent::E1, this, &ABCHsm::onE1Transition);
    registerTransition<ABCHsm>(AbcState::B, AbcState::A, AbcEvent::E2, this, &ABCHsm::onE2Transition);
    registerTransition<ABCHsm>(AbcState::C, AbcState::A, AbcEvent::E2, this, &ABCHsm::onE2Transition);

    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));

    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::B, AbcState::C}));
    ASSERT_EQ(mStateCounterA, 1);
    ASSERT_EQ(mStateCounterAEnter, 1);
    ASSERT_EQ(mStateCounterAExit, 1);
    ASSERT_EQ(mTransitionCounterE1, 2);

    ASSERT_TRUE(transitionSync(AbcEvent::E2, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));

    //-------------------------------------------
    // VALIDATION
    EXPECT_EQ(mStateCounterA, 2);
    EXPECT_EQ(mStateCounterAEnter, 2);
    EXPECT_EQ(mStateCounterAExit, 1);
    EXPECT_EQ(mStateCounterB, 1);
    EXPECT_EQ(mStateCounterBEnter, 1);
    EXPECT_EQ(mStateCounterBExit, 1);
    EXPECT_EQ(mStateCounterC, 1);
    EXPECT_EQ(mStateCounterCEnter, 1);
    EXPECT_EQ(mStateCounterCExit, 1);

    ASSERT_EQ(mTransitionCounterE1, 2);
    ASSERT_EQ(mTransitionCounterE2, 2);
}

TEST_F(ABCHsm, parallel_selftransition_priority_01) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_133");
    TEST_DESCRIPTION(
        "*A -> A + B: when a state has both a regular and internal self-transition, self-transition will"
        " be excecuted first before exiting a state");
    /*
    @startuml
    left to right direction
    title parallel_callbacks

    state A #orange : **onAEnter**\n**onA**\n**onAExit**
    state B #LightGreen : **onBEnter**\n**onB**\nonBExit

    A -[#green,bold]-> A: **E1**
    A -[#green,bold]-> B: **E1**
    @enduml
    */
    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA, &ABCHsm::onAEnter, &ABCHsm::onAExit);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB, &ABCHsm::onBEnter, &ABCHsm::onBExit);

    registerSelfTransition<ABCHsm>(AbcState::A,
                                   AbcEvent::E1,
                                   TransitionType::INTERNAL_TRANSITION,
                                   this,
                                   &ABCHsm::onE1Transition);
    registerTransition<ABCHsm>(AbcState::A, AbcState::B, AbcEvent::E1, this, &ABCHsm::onE1Transition);

    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::B}));

    //-------------------------------------------
    // VALIDATION
    EXPECT_EQ(mStateCounterA, 1);
    EXPECT_EQ(mStateCounterAEnter, 1);
    EXPECT_EQ(mStateCounterAExit, 1);
    EXPECT_EQ(mTransitionCounterE1, 2);
}

namespace {
// A -E1-> A (external self-transition)
// A -E1-> B
// returns sequence of callbacks executed while processing E1
std::vector<std::string> runExternalSelfAndRegularTransition(ABCHsm& hsm, const bool registerSelfFirst) {
    std::vector<std::string> log;
    auto logState = [&log](const char* entry) {
        log.emplace_back(entry);
    };

    hsm.registerState(
        AbcState::A,
        [logState](const VariantVector_t&) { logState("A.changed"); },
        [logState](const VariantVector_t&) {
            logState("A.enter");
            return true;
        },
        [logState]() {
            logState("A.exit");
            return true;
        });
    hsm.registerState(
        AbcState::B,
        [logState](const VariantVector_t&) { logState("B.changed"); },
        [logState](const VariantVector_t&) {
            logState("B.enter");
            return true;
        },
        [logState]() {
            logState("B.exit");
            return true;
        });

    const HsmTransitionCallback_t onSelf = [logState](const VariantVector_t&) {
        logState("T(A->A)");
    };
    const HsmTransitionCallback_t onRegular = [logState](const VariantVector_t&) {
        logState("T(A->B)");
    };

    if (true == registerSelfFirst) {
        hsm.registerSelfTransition(AbcState::A, AbcEvent::E1, TransitionType::EXTERNAL_TRANSITION, onSelf);
        hsm.registerTransition(AbcState::A, AbcState::B, AbcEvent::E1, onRegular);
    } else {
        hsm.registerTransition(AbcState::A, AbcState::B, AbcEvent::E1, onRegular);
        hsm.registerSelfTransition(AbcState::A, AbcEvent::E1, TransitionType::EXTERNAL_TRANSITION, onSelf);
    }

    hsm.initializeHsm();
    EXPECT_TRUE(compareStateLists(hsm.getActiveStates(), {AbcState::A}));
    log.clear();  // ignore initial entry of A

    EXPECT_TRUE(hsm.transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    return log;
}
}  // namespace

// External self-transition + regular transition on the same event behave like any other fan-out: the source is
// exited once, the self-transition is executed first (SWR_HSM_133) and re-enters the source, then the regular
// transition enters its target. Both targets stay active. Result does not depend on registration order.
TEST_F(ABCHsm, parallel_selftransition_external_and_regular_self_first) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_133,HSMCPP.SWR_HSM_044");
    TEST_DESCRIPTION(
        "*A -> A (external) + B, self-transition registered first: source is re-entered and B is entered, both stay active");
    /*
    @startuml
    left to right direction
    title parallel_selftransition_external_and_regular_self_first

    state A #LightGreen : onAEnter\nonA\nonAExit
    state B #LightGreen : onBEnter\nonB\nonBExit

    A -[#green,bold]-> A : E1 (external, registered 1st)
    A -[#green,bold]-> B : E1 (registered 2nd)
    @enduml
    */

    const std::vector<std::string> log = runExternalSelfAndRegularTransition(*this, true);

    const std::vector<std::string> expected = {"A.exit", "T(A->A)", "A.enter", "A.changed", "T(A->B)", "B.enter", "B.changed"};
    EXPECT_EQ(log, expected);
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::A, AbcState::B}));
}

TEST_F(ABCHsm, parallel_selftransition_external_and_regular_regular_first) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_133,HSMCPP.SWR_HSM_044");
    TEST_DESCRIPTION(
        "*A -> A (external) + B, regular transition registered first: source is re-entered and B is entered, both stay active");
    /*
    @startuml
    left to right direction
    title parallel_selftransition_external_and_regular_regular_first

    state A #LightGreen : onAEnter\nonA\nonAExit
    state B #LightGreen : onBEnter\nonB\nonBExit

    A -[#green,bold]-> B : E1 (registered 1st)
    A -[#green,bold]-> A : E1 (external, registered 2nd)
    @enduml
    */

    const std::vector<std::string> log = runExternalSelfAndRegularTransition(*this, false);

    // self-transition is executed first even though it was registered second
    const std::vector<std::string> expected = {"A.exit", "T(A->A)", "A.enter", "A.changed", "T(A->B)", "B.enter", "B.changed"};
    EXPECT_EQ(log, expected);
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::A, AbcState::B}));
}

TEST_F(ABCHsm, parallel_selftransition_multiple) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_028");
    TEST_DESCRIPTION("*A -> A + A: check that multiple self transitions are correctly handled");
    /*
    @startuml
    left to right direction
    title parallel_selftransition_multiple

    state A #orange : **onAEnter**\n**onA**\nonAExit
    state B : onBEnter\nonB\nonBExit

    A -[#green,bold]-> A: E1 <<onE1Transition>>
    A -[#green,bold]-> A: E1 <<onE2Transition>>
    A --> B: E3
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA, &ABCHsm::onAEnter, &ABCHsm::onAExit);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB, &ABCHsm::onBEnter, &ABCHsm::onBExit);

    registerSelfTransition<ABCHsm>(AbcState::A,
                                   AbcEvent::E1,
                                   TransitionType::INTERNAL_TRANSITION,
                                   this,
                                   &ABCHsm::onE1Transition);
    registerSelfTransition<ABCHsm>(AbcState::A,
                                   AbcEvent::E1,
                                   TransitionType::INTERNAL_TRANSITION,
                                   this,
                                   &ABCHsm::onE2Transition);
    registerTransition<ABCHsm>(AbcState::A, AbcState::B, AbcEvent::E3, this, &ABCHsm::onE3Transition);

    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));

    //-------------------------------------------
    // VALIDATION
    EXPECT_EQ(mStateCounterA, 1);
    EXPECT_EQ(mStateCounterAEnter, 1);
    EXPECT_EQ(mStateCounterAExit, 0);
    EXPECT_EQ(mTransitionCounterE1, 1);
    EXPECT_EQ(mTransitionCounterE2, 1);
    EXPECT_EQ(mTransitionCounterE3, 0);
}

namespace {
// F -E1-> P1 { *A }
// F -E1-> P2 { *B, *C }   (two entry points = two parallel regions)
// F -E1-> D
// entry callback of rejectingState cancels the transition
void registerFanOutCancelModel(ABCHsm& hsm, const hsmcpp::StateID_t rejectingState) {
    const std::list<hsmcpp::StateID_t> states = {AbcState::F, AbcState::A, AbcState::B, AbcState::C, AbcState::D};

    hsm.setInitialState(AbcState::F);

    for (const hsmcpp::StateID_t state : states) {
        const bool accept = (state != rejectingState);

        hsm.registerState(state, nullptr, [accept](const VariantVector_t&) { return accept; });
    }

    hsm.registerSubstateEntryPoint(AbcState::P1, AbcState::A);
    hsm.registerSubstateEntryPoint(AbcState::P2, AbcState::B);
    hsm.registerSubstateEntryPoint(AbcState::P2, AbcState::C);

    hsm.registerTransition(AbcState::F, AbcState::P1, AbcEvent::E1);
    hsm.registerTransition(AbcState::F, AbcState::P2, AbcEvent::E1);
    hsm.registerTransition(AbcState::F, AbcState::D, AbcEvent::E1);
}

// branches of a fan-out complete in separate dispatch steps: poll until configuration settles
bool waitForActiveStates(ABCHsm& hsm, const std::list<hsmcpp::StateID_t>& expected) {
    for (int i = 0; (i < 300) && (false == compareStateLists(hsm.getActiveStates(), expected)); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    // make sure no pending step changes the configuration afterwards
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    return compareStateLists(hsm.getActiveStates(), expected);
}
}  // namespace

TEST_F(ABCHsm, parallel_transition_canceled_composite_entrypoint) {
    // https://github.com/igor-krechetov/hsmcpp/issues/43
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_057,HSMCPP.SWR_HSM_051,HSMCPP.SWR_HSM_160");
    TEST_DESCRIPTION(
        "F -> [P1{*A} + P2{*B, *C} + D]; entry point A cancels: only F -> P1 is cancelled, F is restored, other "
        "transitions complete");
    /*
    @startuml
    left to right direction
    title parallel_transition_canceled_composite_entrypoint

    state F #LightGreen
    [*] --> F
    F -[#green,bold]-> P1 : E1
    F -[#green,bold]-> P2 : E1
    F -[#green,bold]-> D : E1
    state P1 {
        state A #red
        note right of A : onEntering() returns false
        [*] --> A
    }
    state P2 #LightGreen {
        state B #LightGreen
        [*] --> B
        --
        state C #LightGreen
        [*] --> C
    }
    state D #LightGreen
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    registerFanOutCancelModel(*this, AbcState::A);
    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::F}));

    //-------------------------------------------
    // ACTIONS
    transition(AbcEvent::E1);

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(waitForActiveStates(*this, {AbcState::F, AbcState::P2, AbcState::B, AbcState::C, AbcState::D}));
}

TEST_F(ABCHsm, parallel_transition_canceled_composite_parallel_region) {
    // https://github.com/igor-krechetov/hsmcpp/issues/43
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_057,HSMCPP.SWR_HSM_051,HSMCPP.SWR_HSM_160");
    TEST_DESCRIPTION(
        "F -> [P1{*A} + P2{*B, *C} + D]; entry point C cancels: the whole F -> P2 transition (including region B) is "
        "cancelled, F is restored, other transitions complete");
    /*
    @startuml
    left to right direction
    title parallel_transition_canceled_composite_parallel_region

    state F #LightGreen
    [*] --> F
    F -[#green,bold]-> P1 : E1
    F -[#green,bold]-> P2 : E1
    F -[#green,bold]-> D : E1
    state P1 #LightGreen {
        state A #LightGreen
        [*] --> A
    }
    state P2 {
        [*] --> B
        --
        state C #red
        note right of C : onEntering() returns false
        [*] --> C
    }
    state D #LightGreen
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    registerFanOutCancelModel(*this, AbcState::C);
    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::F}));

    //-------------------------------------------
    // ACTIONS
    transition(AbcEvent::E1);

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(waitForActiveStates(*this, {AbcState::F, AbcState::P1, AbcState::A, AbcState::D}));
}

TEST_F(ABCHsm, parallel_transition_canceled_atomic_target_with_composites) {
    // https://github.com/igor-krechetov/hsmcpp/issues/43
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_057,HSMCPP.SWR_HSM_051");
    TEST_DESCRIPTION(
        "F -> [P1{*A} + P2{*B, *C} + D]; D cancels: only F -> D is cancelled, F is restored, transitions into "
        "composites complete");
    /*
    @startuml
    left to right direction
    title parallel_transition_canceled_atomic_target_with_composites

    state F #LightGreen
    [*] --> F
    F -[#green,bold]-> P1 : E1
    F -[#green,bold]-> P2 : E1
    F -[#green,bold]-> D : E1
    state P1 #LightGreen {
        state A #LightGreen
        [*] --> A
    }
    state P2 #LightGreen {
        state B #LightGreen
        [*] --> B
        --
        state C #LightGreen
        [*] --> C
    }
    state D #red
    note right of D : onEntering() returns false
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    registerFanOutCancelModel(*this, AbcState::D);
    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::F}));

    //-------------------------------------------
    // ACTIONS
    transition(AbcEvent::E1);

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(waitForActiveStates(*this, {AbcState::F, AbcState::P1, AbcState::A, AbcState::P2, AbcState::B, AbcState::C}));
}

namespace {
// A -E1-> B (cancels on first attempt)
// A -E1-> C
void runRetryAfterCancelScenario(ABCHsm& hsm, const bool registerCancelledFirst) {
    //-------------------------------------------
    // PRECONDITIONS
    bool acceptB = false;
    int enterA = 0;
    int enterB = 0;
    int enterC = 0;
    int failedTransitions = 0;
    hsmcpp::TransitionFailureReason failureReason = hsmcpp::TransitionFailureReason::NO_TRANSITION;

    hsm.registerFailedTransitionCallback([&](const std::list<hsmcpp::StateID_t>&,
                                             const hsmcpp::EventID_t,
                                             const VariantVector_t&,
                                             const hsmcpp::TransitionFailureReason reason) {
        ++failedTransitions;
        failureReason = reason;
    });
    hsm.registerState(AbcState::A, nullptr, [&](const VariantVector_t&) {
        ++enterA;
        return true;
    });
    hsm.registerState(AbcState::B, nullptr, [&](const VariantVector_t&) {
        ++enterB;
        return acceptB;
    });
    hsm.registerState(AbcState::C, nullptr, [&](const VariantVector_t&) {
        ++enterC;
        return true;
    });

    if (true == registerCancelledFirst) {
        hsm.registerTransition(AbcState::A, AbcState::B, AbcEvent::E1);
        hsm.registerTransition(AbcState::A, AbcState::C, AbcEvent::E1);
    } else {
        hsm.registerTransition(AbcState::A, AbcState::C, AbcEvent::E1);
        hsm.registerTransition(AbcState::A, AbcState::B, AbcEvent::E1);
    }

    hsm.initializeHsm();
    ASSERT_TRUE(compareStateLists(hsm.getActiveStates(), {AbcState::A}));

    //-------------------------------------------
    // ACTIONS & VALIDATION
    // one of the transitions was cancelled: the event is reported as failed after all transitions were processed
    EXPECT_FALSE(hsm.transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    EXPECT_TRUE(compareStateLists(hsm.getActiveStates(), {AbcState::A, AbcState::C}));
    EXPECT_EQ(failedTransitions, 1);
    EXPECT_EQ(failureReason, hsmcpp::TransitionFailureReason::CANCELED_BY_ENTRY);
    EXPECT_EQ(enterA, 2);  // initial + restore
    EXPECT_EQ(enterB, 1);
    EXPECT_EQ(enterC, 1);

    // retry: cancelled transition is still pending at its source
    acceptB = true;
    EXPECT_TRUE(hsm.transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    EXPECT_TRUE(compareStateLists(hsm.getActiveStates(), {AbcState::B, AbcState::C}));
    EXPECT_EQ(failedTransitions, 1);
    EXPECT_EQ(enterA, 2);
    EXPECT_EQ(enterB, 2);
    EXPECT_EQ(enterC, 1);  // already active target is not entered again
}
}  // namespace

TEST_F(ABCHsm, parallel_transition_canceled_source_restored_regardless_of_order) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_057,HSMCPP.SWR_HSM_051,HSMCPP.SWR_HSM_030,HSMCPP.SWR_HSM_161");
    TEST_DESCRIPTION(
        "A -> [B + C]; B is registered first and cancels: A must be restored even though A -> C is processed after "
        "it. Retrying the event completes A -> B without entering C again");
    /*
    @startuml
    left to right direction
    title parallel_transition_canceled_source_restored_regardless_of_order

    state A #LightGreen
    state B #red
    note right of B : onEntering() returns false\n(on first attempt)
    state C #LightGreen
    [*] --> A
    A -[#green,bold]-> B : E1
    A -[#green,bold]-> C : E1
    @enduml
    */

    runRetryAfterCancelScenario(*this, true);
}

TEST_F(ABCHsm, parallel_transition_canceled_source_restored_regardless_of_order_reversed) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_057,HSMCPP.SWR_HSM_051,HSMCPP.SWR_HSM_030,HSMCPP.SWR_HSM_161");
    TEST_DESCRIPTION(
        "same as parallel_transition_canceled_source_restored_regardless_of_order, but A -> C is registered first");

    runRetryAfterCancelScenario(*this, false);
}

TEST_F(ABCHsm, parallel_transition_sync_waits_for_all_transitions) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_046,HSMCPP.SWR_HSM_161");
    TEST_DESCRIPTION(
        "F -> [P1{*A} + P2{*B, *C} + D]; synchronous transition must return only after entry points of all composite "
        "targets were activated");
    /*
    @startuml
    left to right direction
    title parallel_transition_sync_waits_for_all_transitions

    state F #orange
    [*] --> F
    F -[#green,bold]-> P1 : E1
    F -[#green,bold]-> P2 : E1
    F -[#green,bold]-> D : E1
    state P1 #LightGreen {
        state A #LightGreen
        [*] --> A
    }
    state P2 #LightGreen {
        state B #LightGreen
        [*] --> B
        --
        state C #LightGreen
        [*] --> C
    }
    state D #LightGreen
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    registerFanOutCancelModel(*this, INVALID_HSM_STATE_ID);
    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::F}));

    //-------------------------------------------
    // ACTIONS
    EXPECT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    // no polling: configuration must be complete when transitionSync() returns
    EXPECT_TRUE(
        compareStateLists(getActiveStates(), {AbcState::P1, AbcState::A, AbcState::P2, AbcState::B, AbcState::C, AbcState::D}));
}

TEST_F(ABCHsm, parallel_transition_sync_reports_cancelled_composite_entry) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_161,HSMCPP.SWR_HSM_160");
    TEST_DESCRIPTION(
        "F -> [P1{*A} + P2{*B, *C} + D]; entry point C cancels: synchronous transition returns false after all "
        "transitions were processed and failed transition callback is called once");
    /*
    @startuml
    left to right direction
    title parallel_transition_sync_reports_cancelled_composite_entry

    state F #LightGreen
    [*] --> F
    F -[#green,bold]-> P1 : E1
    F -[#green,bold]-> P2 : E1
    F -[#green,bold]-> D : E1
    state P1 #LightGreen {
        state A #LightGreen
        [*] --> A
    }
    state P2 {
        [*] --> B
        --
        state C #red
        note right of C : onEntering() returns false
        [*] --> C
    }
    state D #LightGreen
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    int failedTransitions = 0;
    hsmcpp::TransitionFailureReason failureReason = hsmcpp::TransitionFailureReason::NO_TRANSITION;

    registerFailedTransitionCallback([&](const std::list<hsmcpp::StateID_t>&,
                                         const hsmcpp::EventID_t,
                                         const VariantVector_t&,
                                         const hsmcpp::TransitionFailureReason reason) {
        ++failedTransitions;
        failureReason = reason;
    });
    registerFanOutCancelModel(*this, AbcState::C);
    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::F}));

    //-------------------------------------------
    // ACTIONS
    EXPECT_FALSE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::F, AbcState::P1, AbcState::A, AbcState::D}));
    EXPECT_EQ(failedTransitions, 1);
    EXPECT_EQ(failureReason, hsmcpp::TransitionFailureReason::CANCELED_BY_ENTRY);
}

namespace {
// A -E1-> B, A -E1-> C (both become active)
// B -E2-> D, C -E2-> E
void registerTwoSourcesModel(ABCHsm& hsm,
                             hsmcpp::TransitionFailureReason& outReason,
                             int& outFailedCount,
                             const bool cancelEntryD,
                             const bool cancelExitC,
                             const bool conditionBtoD,
                             const bool transitionCtoE) {
    hsm.registerFailedTransitionCallback([&outReason, &outFailedCount](const std::list<hsmcpp::StateID_t>&,
                                                                       const hsmcpp::EventID_t,
                                                                       const VariantVector_t&,
                                                                       const hsmcpp::TransitionFailureReason reason) {
        ++outFailedCount;
        outReason = reason;
    });
    hsm.registerState(AbcState::A);
    hsm.registerState(AbcState::B);
    hsm.registerState(AbcState::C, nullptr, nullptr, [cancelExitC]() { return (false == cancelExitC); });
    hsm.registerState(AbcState::D, nullptr, [cancelEntryD](const VariantVector_t&) { return (false == cancelEntryD); });
    hsm.registerState(AbcState::E);

    hsm.registerTransition(AbcState::A, AbcState::B, AbcEvent::E1);
    hsm.registerTransition(AbcState::A, AbcState::C, AbcEvent::E1);
    hsm.registerTransition(AbcState::B, AbcState::D, AbcEvent::E2, nullptr, [conditionBtoD](const VariantVector_t&) {
        return conditionBtoD;
    });

    if (true == transitionCtoE) {
        hsm.registerTransition(AbcState::C, AbcState::E, AbcEvent::E2);
    }
}
}  // namespace

TEST_F(ABCHsm, parallel_transition_failure_reason_priority_cancel) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_049,HSMCPP.SWR_HSM_161");
    TEST_DESCRIPTION(
        "[*B, *C]; E2: B -> D is cancelled by entry of D, C -> E is cancelled by exit of C. Event is reported once "
        "with the reason of the highest priority (exit callback)");
    /*
    @startuml
    left to right direction
    title parallel_transition_failure_reason_priority_cancel

    [*] --> A
    A --> B : E1
    A --> C : E1
    state B #LightGreen
    state C #LightGreen
    state D #red
    note right of D : onEntering() returns false
    note right of C : onExiting() returns false
    B -[#green,bold]-> D : E2
    C -[#green,bold]-> E : E2
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    hsmcpp::TransitionFailureReason reason = hsmcpp::TransitionFailureReason::NO_TRANSITION;
    int failedCount = 0;

    registerTwoSourcesModel(*this, reason, failedCount, true, true, true, true);
    initializeHsm();
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::B, AbcState::C}));

    //-------------------------------------------
    // ACTIONS
    EXPECT_FALSE(transitionSync(AbcEvent::E2, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::B, AbcState::C}));
    EXPECT_EQ(failedCount, 1);
    EXPECT_EQ(reason, hsmcpp::TransitionFailureReason::CANCELED_BY_EXIT);
}

TEST_F(ABCHsm, parallel_transition_failure_reason_priority_rejection) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_049,HSMCPP.SWR_HSM_161");
    TEST_DESCRIPTION(
        "[*B, *C]; E2: condition of B -> D is false, C has no transition for E2. Event is reported once as failed "
        "conditions (higher priority than missing transition)");
    /*
    @startuml
    left to right direction
    title parallel_transition_failure_reason_priority_rejection

    [*] --> A
    A --> B : E1
    A --> C : E1
    state B #LightGreen
    state C #LightGreen
    B -[#red]-> D : E2 [false]
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    hsmcpp::TransitionFailureReason reason = hsmcpp::TransitionFailureReason::NO_TRANSITION;
    int failedCount = 0;

    registerTwoSourcesModel(*this, reason, failedCount, false, false, false, false);
    initializeHsm();
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::B, AbcState::C}));

    //-------------------------------------------
    // ACTIONS
    EXPECT_FALSE(transitionSync(AbcEvent::E2, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::B, AbcState::C}));
    EXPECT_EQ(failedCount, 1);
    EXPECT_EQ(reason, hsmcpp::TransitionFailureReason::CONDITION_FAILED);
}
