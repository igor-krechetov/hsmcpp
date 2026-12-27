// Copyright (C) 2021 Ihor Krechetov
// Distributed under MIT license. See file LICENSE for details
#include <chrono>
#include <list>
#include <thread>

#include "hsm/ABCHsm.hpp"
#include "hsm/TrafficLightHsm.hpp"

TEST_F(ABCHsm, substate_entrypoint) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_020");
    TEST_DESCRIPTION("transition into a parent state activates the designated unconditional entry-point substate");
    /*
    @startuml
    left to right direction
    title substate_entrypoint

    A #orange -[#green,bold]-> P1: E1
    state P1 {
        [*] --> B #LightGreen
        B --> C : E1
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

    registerTransition(AbcState::A, AbcState::P1, AbcEvent::E1);
    registerTransition(AbcState::B, AbcState::C, AbcEvent::E1);

    initializeHsm();

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::B}));
}

TEST_F(ABCHsm, substate_entrypoints_multiple_behavioral) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_022");
    TEST_DESCRIPTION("hsm must support multiple exclusive conditional entry points");
    /*
    @startuml
    left to right direction
    title substate_entrypoints_multiple_behavioral

    A #orange -[#green,bold]-> P1: E1
    A --> P1: E2
    state P1 {
        [*] --> B #LightGreen: E1
        [*] --> C: E2
    }
    P1 --> A: E3
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC);

    ASSERT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::B, AbcEvent::E1));
    ASSERT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::C, AbcEvent::E2));

    registerTransition(AbcState::A, AbcState::P1, AbcEvent::E1);
    registerTransition(AbcState::A, AbcState::P1, AbcEvent::E2);
    registerTransition(AbcState::P1, AbcState::A, AbcEvent::E3);

    initializeHsm();

    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::B}));

    ASSERT_TRUE(transitionSync(AbcEvent::E3, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));

    ASSERT_TRUE(transitionSync(AbcEvent::E2, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::C}));

    //-------------------------------------------
    // VALIDATION
}

TEST_F(ABCHsm, substate_entrypoints_multiple_various) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_025");
    TEST_DESCRIPTION("if state contains both conditional and non-conditional entry points then all of them will be processed");
    /*
    @startuml
    left to right direction

    state substate_entrypoints_multiple_various {
        state "A" as 1_A #orange

        1_A --> 1_P1: E1
        1_A -[#green,bold]-> 1_P1: **E2**
        state "P1" as 1_P1 {
            state "B" as 1_B
            state "C" as 1_C
            [*] --> 1_B #LightGreen
            [*] --> 1_C #LightGreen: E2
        }
        1_P1 --> 1_A: E3
        --
        state "A" as 2_A #orange

        2_A -[#green,bold]-> 2_P1: **E1**
        2_A --> 2_P1: E2
        state "P1" as 2_P1 {
            state "B" as 2_B
            state "C" as 2_C
            [*] --> 2_B #LightGreen
            [*] --> 2_C: E2
        }
        2_P1 --> 2_A: E3
    }
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC);

    ASSERT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::B));
    ASSERT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::C, AbcEvent::E2));

    registerTransition(AbcState::A, AbcState::P1, AbcEvent::E1);
    registerTransition(AbcState::A, AbcState::P1, AbcEvent::E2);
    registerTransition(AbcState::P1, AbcState::A, AbcEvent::E3);

    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E2, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::B, AbcState::C}));

    ASSERT_TRUE(transitionSync(AbcEvent::E3, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));

    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::B}));

    //-------------------------------------------
    // VALIDATION
}

TEST_F(ABCHsm, DISABLED_substate_entrypoints_registration_order) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_025");
    // TODO: validate that eligible entry points are activated in REGISTRATION ORDER.
    // Register multiple entry points on a parent that are all eligible for the same event,
    // then assert the entry callbacks fire in the order the entry points were registered
    // (e.g. record a call-order sequence and compare it against registration order).
    // None of the existing SWR_HSM_025 tests assert ordering - they only check the final
    // active-state set, which is order-independent.
}

TEST_F(ABCHsm, DISABLED_substate_entrypoints_all_unfiltered) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_025");
    // TODO: validate resolution case (3): when NO entry point defines an event filter or a
    // condition, ALL entry points SHALL be activated. Register several entry points that are
    // all unconditional (no event filter, no condition) and assert every one activates
    // (in registration order). This case is distinct from case (2) - here there are no
    // filtered entry points at all, so the "fall back to unconditional" branch is not what
    // is exercised.
}

TEST_F(ABCHsm, substate_entrypoints_behavioral_with_conditions) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_023");
    TEST_DESCRIPTION("entry point transitions can have both event filter and condition defined");
    /*
    @startuml
    left to right direction
    title substate_entrypoints_behavioral_with_conditions

    A #orange -[#green,bold]-> P1: **E1**
    state P1 {
        [*] --> B : <<cond==FALSE>>\nE1
        [*] --> C #LightGreen : <<cond==TRUE>>\nE1
    }
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC);

    ASSERT_TRUE(registerSubstateEntryPoint(
        AbcState::P1,
        AbcState::B,
        AbcEvent::E1,
        [](const hsmcpp::VariantVector_t&) { return true; },
        false));
    ASSERT_TRUE(registerSubstateEntryPoint(
        AbcState::P1,
        AbcState::C,
        AbcEvent::E1,
        [](const hsmcpp::VariantVector_t&) { return false; },
        false));

    registerTransition(AbcState::A, AbcState::P1, AbcEvent::E1);

    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::C}));
}

TEST_F(ABCHsm, substate_entrypoints_conditional) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_021");
    TEST_DESCRIPTION("entry point transitions can have conditions callbacks defined without event filters");
    /*
    @startuml
    left to right direction
    title substate_entrypoints_conditional

    A #orange -[#green,bold]-> P1: **E1**
    state P1 {
        [*] --> B : <<cond==FALSE>>
        [*] --> C #LightGreen : <<cond==TRUE>>
    }
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC);

    ASSERT_TRUE(registerSubstateEntryPoint(
        AbcState::P1,
        AbcState::B,
        AbcEvent::INVALID,
        [](const hsmcpp::VariantVector_t&) { return true; },
        false));
    ASSERT_TRUE(registerSubstateEntryPoint(
        AbcState::P1,
        AbcState::C,
        AbcEvent::INVALID,
        [](const hsmcpp::VariantVector_t&) { return false; },
        false));

    registerTransition(AbcState::A, AbcState::P1, AbcEvent::E1);

    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::C}));
}

TEST_F(ABCHsm, substate_entrypoints_block_conditional_transition) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_131");
    TEST_DESCRIPTION("if state doesnt have matching entry points for ongoing transition, then transition will be canceled");
    /*
    @startuml
    left to right direction

    state substate_entrypoints_block_conditional_transition {
        state A #orange
        A --> P1: E1
        A -[#green,bold]-> P1: **E2**
        state P1 {
            [*] -[#green,bold]-> P2: E2
            [*] --> P3: E1
            state P2 {
                [*] -[#red,bold]-> B : E1
            }
            state P3 {
                [*] --> C : E1
            }
        }
        --
        state "A" as 2_A #orange
        2_A -[#green,bold]-> 2_P1: **E1**
        2_A --> 2_P1: E2
        state "P1" as 2_P1 {
            [*] --> 2_P2: E2
            [*] -[#green,bold]-> 2_P3: E1
            state "P2" as 2_P2 {
                state "B" as 2_B
                [*] --> 2_B : E1
            }
            state "P3" as 2_P3 {
                state "C" as 2_C #LightGreen
                [*] -[#green,bold]-> 2_C : E1
            }
        }
    }
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC);

    ASSERT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::P2, AbcEvent::E2));
    ASSERT_TRUE(registerSubstateEntryPoint(AbcState::P2, AbcState::B, AbcEvent::E1));

    ASSERT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::P3, AbcEvent::E1));
    ASSERT_TRUE(registerSubstateEntryPoint(AbcState::P3, AbcState::C, AbcEvent::E1));

    registerTransition(AbcState::A, AbcState::P1, AbcEvent::E1);
    registerTransition(AbcState::A, AbcState::P1, AbcEvent::E2);

    initializeHsm();

    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));

    //-------------------------------------------
    // ACTIONS
    // NOTE: transition should be blocked because P2's entry point is defined with E1 event
    ASSERT_FALSE(transitionSync(AbcEvent::E2, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));

    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::P3, AbcState::C}));

    //-------------------------------------------
    // VALIDATION
}

TEST_F(ABCHsm, substate_entrypoints_substate) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_020");
    TEST_DESCRIPTION("entry point of a substate could be another state with substates");
    /*
    @startuml
    left to right direction
    title substate_entrypoints_substate

    A #Orange -[#green,bold]-> P1: **E1**
    state P1 {
        [*] --> P2
        state P2 {
            [*] --> P3
            state P3 {
                [*] --> B #LightGreen
                B --> C : E1
            }
        }
    }
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC);

    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::P2));
    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P2, AbcState::P3));
    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P3, AbcState::B));
    EXPECT_TRUE(registerSubstate(AbcState::P3, AbcState::C));

    initializeHsm();

    registerTransition(AbcState::A, AbcState::P1, AbcEvent::E1);
    registerTransition(AbcState::B, AbcState::C, AbcEvent::E1);

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::P2, AbcState::P3, AbcState::B}));
    EXPECT_EQ(mStateCounterA, 1);
    EXPECT_EQ(mStateCounterB, 1);
    EXPECT_EQ(mStateCounterC, 0);
}

TEST_F(ABCHsm, substate_exit_single) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_016");
    TEST_DESCRIPTION("exit state throug external parent transition");
    /*
    @startuml
    left to right direction
    title substate_exit_single

    state A #LightGreen
    A  --> P1: E1
    state P1 {
        state C #orange
        [*] --> B
        B --> C : E2
    }
    P1 -[#green,bold]-> A : E3
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA, &ABCHsm::onAEnter);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC, nullptr, &ABCHsm::onCExit);

    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::B));
    EXPECT_TRUE(registerSubstate(AbcState::P1, AbcState::C));

    registerTransition(AbcState::A, AbcState::P1, AbcEvent::E1);
    registerTransition(AbcState::B, AbcState::C, AbcEvent::E2);
    registerTransition<ABCHsm>(AbcState::P1, AbcState::A, AbcEvent::E3, this, &ABCHsm::onE3Transition);

    initializeHsm();

    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(transitionSync(AbcEvent::E2, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::C}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E3, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));
    EXPECT_EQ(mStateCounterA, 2);
    EXPECT_EQ(mStateCounterAEnter, 2);
    EXPECT_EQ(mStateCounterC, 1);
    EXPECT_EQ(mStateCounterCExit, 1);
    EXPECT_EQ(mTransitionCounterE3, 1);
}

TEST_F(ABCHsm, substate_exit_multiple_layers) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_016");
    TEST_DESCRIPTION("Validate that exiting from multiple depth states on a top level transition is correctly handled");
    /*
    @startuml
    left to right direction

    state substate_exit_multiple_layers {
        A #Orange -[#blue,bold]-> P1: **E1**
        P1 --> A : E1
        state P1 {
            [*] -[#blue,bold]-> B #LightBlue
            B -[#magenta,bold]-> P2 : E1
            state P2 {
                [*] -[#magenta,bold]-> C #Magenta
                C -[#green,bold]-> P3 : E1
                state P3 {
                    [*] -[#green,bold]-> D #LightGreen
                }
            }
        }
        --
        state "A" as 2_A
        2_A --> 2_P1: E1
        2_P1 -[#green,bold]-> 2_A #LightGreen : E1
        state "P1" as 2_P1 {
            state "B" as 2_B
            [*] --> 2_B
            2_B --> 2_P2 : E1
            state "P2" as 2_P2 {
                state "C" as 2_C
                [*] --> 2_C
                2_C --> 2_P3 : E1
                state "P3" as 2_P3 {
                    state "D" as 2_D
                    [*] --> 2_D #Orange
                }
            }
        }
    }
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC);
    registerState<ABCHsm>(AbcState::D, this, &ABCHsm::onD);

    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::B));
    EXPECT_TRUE(registerSubstate(AbcState::P1, AbcState::P2));
    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P2, AbcState::C));
    EXPECT_TRUE(registerSubstate(AbcState::P2, AbcState::P3));
    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P3, AbcState::D));

    registerTransition(AbcState::A, AbcState::P1, AbcEvent::E1);
    registerTransition(AbcState::B, AbcState::P2, AbcEvent::E1);
    registerTransition(AbcState::C, AbcState::P3, AbcEvent::E1);
    registerTransition(AbcState::P1, AbcState::A, AbcEvent::E2);

    initializeHsm();

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::B}));

    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::P2, AbcState::C}));

    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::P2, AbcState::P3, AbcState::D}));

    ASSERT_TRUE(transitionSync(AbcEvent::E2, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));
    EXPECT_EQ(mStateCounterA, 2);
    EXPECT_EQ(mStateCounterB, 1);
    EXPECT_EQ(mStateCounterC, 1);
    EXPECT_EQ(mStateCounterD, 1);
}

TEST_F(ABCHsm, substate_safe_registration) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_017");
    TEST_DESCRIPTION(
        "If HSM is compiled with safety check then it should prevent cyclic and multiple inclusions of substates. "
        "This test is skipped if HSM_ENABLE_SAFE_STRUCTURE is not defined");

#ifndef HSM_ENABLE_SAFE_STRUCTURE
    GTEST_SKIP() << "HSM_ENABLE_SAFE_STRUCTURE is not defined (HSMBUILD_STRUCTURE_VALIDATION=OFF)";
#endif

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC);

    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::A));

    //-------------------------------------------
    // ACTIONS

    // each state can be a part of only one substate
    EXPECT_FALSE(registerSubstateEntryPoint(AbcState::P2, AbcState::A));  // A is already part of P1

    // prevent recursion
    EXPECT_TRUE(registerSubstate(AbcState::P1, AbcState::B));
    EXPECT_TRUE(registerSubstate(AbcState::P1, AbcState::P2));
    EXPECT_FALSE(registerSubstateEntryPoint(AbcState::P2, AbcState::P1));  // P1 -> B2 -X P1

    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P4, AbcState::C));
    EXPECT_TRUE(registerSubstate(AbcState::P4, AbcState::P3));
    EXPECT_FALSE(registerSubstateEntryPoint(AbcState::P3, AbcState::P4));  // P3 -X P4 -> P3

    EXPECT_TRUE(registerSubstateEntryPoint(AbcState::P3, AbcState::P1));
    EXPECT_FALSE(registerSubstateEntryPoint(AbcState::P2, AbcState::P4));  // prevent recursion: (P4) -> P3 -> P1 -> P2 -X (P4)

    initializeHsm();

    //-------------------------------------------
    // VALIDATION
}

TEST_F(ABCHsm, DISABLED_substate_error_no_entrypoint) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_018");
    TEST_DESCRIPTION("transition to a state should fail if no entry point was defined");
    // TODO: rewrite test to match with requirement
    /*
    @startuml
    left to right direction
    title substate_error_no_entrypoint

    A -[#red,bold]-> P1: E1
    state P1 {
        state B
    }
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);

    EXPECT_TRUE(registerSubstate(AbcState::P1, AbcState::B));

    registerTransition(AbcState::A, AbcState::P1, AbcEvent::E1);

    initializeHsm();

    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_FALSE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));
}

TEST_F(ABCHsm, substate_parent_as_initial) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_020,HSMCPP.SWR_HSM_013");
    TEST_DESCRIPTION(
        "When a composite parent is set as the initial state, "
        "initialization drills down through nested entry points to "
        "reach a leaf substate. The initial state becoming active "
        "triggers entry-point resolution recursively.");
    /*
    @startuml
    left to right direction
    title substate_parent_as_initial

    [*] --> P1
    state P1 {
        [*] --> P2
        state P2 {
            [*] --> B #LightGreen
        }
    }
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    setInitialState(AbcState::P1);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onSyncB);
    ASSERT_TRUE(registerSubstateEntryPoint(AbcState::P1, AbcState::P2));
    ASSERT_TRUE(registerSubstateEntryPoint(AbcState::P2, AbcState::B));

    //-------------------------------------------
    // ACTIONS
    initializeHsm();
    ASSERT_TRUE(waitAsyncOperation());

    //-------------------------------------------
    // VALIDATION
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::P2, AbcState::B}));
}

TEST_F(ABCHsm, substate_entrypoint_entry_cancel_restores_source) {
    // https://github.com/igor-krechetov/hsmcpp/issues/43
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_056,HSMCPP.SWR_HSM_160");
    TEST_DESCRIPTION(
        "if the entry callback of the entry-point substate cancels the transition, the whole transition is cancelled "
        "and the source state is restored (parent must not stay active without a leaf)");
    /*
    @startuml
    left to right direction
    title substate_entrypoint_entry_cancel_restores_source

    state F #LightGreen
    [*] --> F
    F -[#green,bold]-> P1 : E1
    state P1 {
        state A #red
        note right of A : onEntering() returns false
        [*] --> A
        state B
    }
    @enduml
    */
    // *F -> P1 { *A(cancels), B }

    //-------------------------------------------
    // PRECONDITIONS
    int enterF = 0;
    int enterA = 0;

    setInitialState(AbcState::F);

    registerState(AbcState::F, nullptr, [&](const VariantVector_t&) {
        ++enterF;
        return true;
    });
    registerState(AbcState::P1);
    registerState(AbcState::A, nullptr, [&](const VariantVector_t&) {
        ++enterA;
        return false;
    });
    registerState(AbcState::B);

    registerSubstateEntryPoint(AbcState::P1, AbcState::A);
    registerSubstate(AbcState::P1, AbcState::B);
    registerTransition(AbcState::F, AbcState::P1, AbcEvent::E1);

    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::F}));
    ASSERT_EQ(enterF, 1);

    //-------------------------------------------
    // ACTIONS
    EXPECT_FALSE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::F}));
    EXPECT_EQ(enterA, 1);
    EXPECT_EQ(enterF, 2);  // source is restored by re-entering it
}

TEST_F(ABCHsm, substate_nested_entrypoint_entry_cancel_restores_source) {
    // https://github.com/igor-krechetov/hsmcpp/issues/43
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_056,HSMCPP.SWR_HSM_160");
    TEST_DESCRIPTION("cancellation by a leaf of a multi-level composite must unwind every entered ancestor");
    /*
    @startuml
    left to right direction
    title substate_nested_entrypoint_entry_cancel_restores_source

    state F #LightGreen
    [*] --> F
    F -[#green,bold]-> P1 : E1
    state P1 {
        [*] --> P3
        state P3 {
            state A #red
            note right of A : onEntering() returns false
            [*] --> A
            state B
        }
        state C
    }
    @enduml
    */
    // *F -> P1 { *P3 { *A(cancels), B }, C }

    //-------------------------------------------
    // PRECONDITIONS
    setInitialState(AbcState::F);

    registerState(AbcState::F);
    registerState(AbcState::P1);
    registerState(AbcState::P3);
    registerState(AbcState::A, nullptr, [](const VariantVector_t&) { return false; });
    registerState(AbcState::B);
    registerState(AbcState::C);

    registerSubstateEntryPoint(AbcState::P1, AbcState::P3);
    registerSubstate(AbcState::P1, AbcState::C);
    registerSubstateEntryPoint(AbcState::P3, AbcState::A);
    registerSubstate(AbcState::P3, AbcState::B);
    registerTransition(AbcState::F, AbcState::P1, AbcEvent::E1);

    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::F}));

    //-------------------------------------------
    // ACTIONS
    EXPECT_FALSE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::F}));
}

TEST_F(ABCHsm, substate_parallel_entrypoints_entry_cancel_restores_source) {
    // https://github.com/igor-krechetov/hsmcpp/issues/43
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_056,HSMCPP.SWR_HSM_160");
    TEST_DESCRIPTION("if one of several parallel entry points cancels, the other regions must be rolled back too");
    /*
    @startuml
    left to right direction
    title substate_parallel_entrypoints_entry_cancel_restores_source

    state F #LightGreen
    [*] --> F
    F -[#green,bold]-> P4 : E1
    state P4 {
        state P1 {
            [*] --> A
        }
        --
        state P2 {
            state D #red
            note right of D : onEntering() returns false
            [*] --> D
        }
    }
    @enduml
    */
    // *F -> P4 { *P1 { *A }  ||  *P2 { *D(cancels) } }

    //-------------------------------------------
    // PRECONDITIONS
    setInitialState(AbcState::F);

    registerState(AbcState::F);
    registerState(AbcState::A);
    registerState(AbcState::D, nullptr, [](const VariantVector_t&) { return false; });

    registerSubstateEntryPoint(AbcState::P4, AbcState::P1);
    registerSubstateEntryPoint(AbcState::P4, AbcState::P2);
    registerSubstateEntryPoint(AbcState::P1, AbcState::A);
    registerSubstateEntryPoint(AbcState::P2, AbcState::D);
    registerTransition(AbcState::F, AbcState::P4, AbcEvent::E1);

    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::F}));

    //-------------------------------------------
    // ACTIONS
    EXPECT_FALSE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::F}));
}

namespace {
struct MultilevelCancelCounters {
    int enterA = 0;
    int exitA = 0;
    int enterB = 0;
    int enterC = 0;
    int exitC = 0;
    int exitP1 = 0;
    int exitP2 = 0;
};

// A -E1-> P1 { *P2 { *B(cancels) }  ||  *C }
void registerMultilevelCancelModel(ABCHsm& hsm, MultilevelCancelCounters& cnt, const bool regionP2First) {
    hsm.setInitialState(AbcState::A);

    hsm.registerState(
        AbcState::A,
        nullptr,
        [&cnt](const VariantVector_t&) {
            ++cnt.enterA;
            return true;
        },
        [&cnt]() {
            ++cnt.exitA;
            return true;
        });
    hsm.registerState(AbcState::P1, nullptr, nullptr, [&cnt]() {
        ++cnt.exitP1;
        return true;
    });
    hsm.registerState(AbcState::P2, nullptr, nullptr, [&cnt]() {
        ++cnt.exitP2;
        return true;
    });
    hsm.registerState(AbcState::B, nullptr, [&cnt](const VariantVector_t&) {
        ++cnt.enterB;
        return false;
    });
    hsm.registerState(
        AbcState::C,
        nullptr,
        [&cnt](const VariantVector_t&) {
            ++cnt.enterC;
            return true;
        },
        [&cnt]() {
            ++cnt.exitC;
            return true;
        });

    if (true == regionP2First) {
        hsm.registerSubstateEntryPoint(AbcState::P1, AbcState::P2);
        hsm.registerSubstateEntryPoint(AbcState::P1, AbcState::C);
    } else {
        hsm.registerSubstateEntryPoint(AbcState::P1, AbcState::C);
        hsm.registerSubstateEntryPoint(AbcState::P1, AbcState::P2);
    }

    hsm.registerSubstateEntryPoint(AbcState::P2, AbcState::B);
    hsm.registerTransition(AbcState::A, AbcState::P1, AbcEvent::E1);
}

// substates are activated in separate dispatch steps: poll until configuration settles
bool waitForSettledStates(ABCHsm& hsm, const std::list<hsmcpp::StateID_t>& expected) {
    for (int i = 0; (i < 300) && (false == compareStateLists(hsm.getActiveStates(), expected)); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    // make sure no pending step changes the configuration afterwards
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    return compareStateLists(hsm.getActiveStates(), expected);
}

void validateMultilevelCancel(ABCHsm& hsm, const MultilevelCancelCounters& cnt) {
    EXPECT_TRUE(waitForSettledStates(hsm, {AbcState::A}));
    EXPECT_EQ(cnt.enterA, 2);  // initial + restore
    EXPECT_EQ(cnt.exitA, 1);
    EXPECT_EQ(cnt.enterB, 1);
    EXPECT_EQ(cnt.enterC, 1);
    // every state activated by the cancelled transition is exited again
    EXPECT_EQ(cnt.exitC, 1);
    EXPECT_EQ(cnt.exitP2, 1);
    EXPECT_EQ(cnt.exitP1, 1);
}
}  // namespace

TEST_F(ABCHsm, substate_multilevel_parallel_entrypoint_entry_cancel_restores_source) {
    // https://github.com/igor-krechetov/hsmcpp/issues/43
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_056,HSMCPP.SWR_HSM_160");
    TEST_DESCRIPTION(
        "A -> P1 { *P2 { *B } || *C }; B cancels entry: the whole transition is cancelled, C, P2 and P1 are exited "
        "and A is restored");
    /*
    @startuml
    left to right direction
    title substate_multilevel_parallel_entrypoint_entry_cancel_restores_source

    state A #LightGreen
    [*] --> A
    A -[#green,bold]-> P1 : E1
    state P1 {
        [*] --> P2
        state P2 {
            state B #red
            note right of B : onEntering() returns false
            [*] --> B
        }
        --
        [*] --> C
    }
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    MultilevelCancelCounters cnt;

    registerMultilevelCancelModel(*this, cnt, true);
    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));

    //-------------------------------------------
    // ACTIONS
    transition(AbcEvent::E1);

    //-------------------------------------------
    // VALIDATION
    validateMultilevelCancel(*this, cnt);
}

TEST_F(ABCHsm, substate_multilevel_parallel_entrypoint_entry_cancel_restores_source_reversed) {
    // https://github.com/igor-krechetov/hsmcpp/issues/43
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_056,HSMCPP.SWR_HSM_160");
    TEST_DESCRIPTION(
        "same as substate_multilevel_parallel_entrypoint_entry_cancel_restores_source, but entry points of P1 are "
        "registered in reverse order (C before P2). Result must not depend on registration order");
    /*
    @startuml
    left to right direction
    title substate_multilevel_parallel_entrypoint_entry_cancel_restores_source_reversed

    state A #LightGreen
    [*] --> A
    A -[#green,bold]-> P1 : E1
    state P1 {
        [*] --> C
        --
        [*] --> P2
        state P2 {
            state B #red
            note right of B : onEntering() returns false
            [*] --> B
        }
    }
    @enduml
    */

    //-------------------------------------------
    // PRECONDITIONS
    MultilevelCancelCounters cnt;

    registerMultilevelCancelModel(*this, cnt, false);
    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::A}));

    //-------------------------------------------
    // ACTIONS
    transition(AbcEvent::E1);

    //-------------------------------------------
    // VALIDATION
    validateMultilevelCancel(*this, cnt);
}
