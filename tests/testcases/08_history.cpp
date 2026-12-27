// Copyright (C) 2021 Ihor Krechetov
// Distributed under MIT license. See file LICENSE for details
#include "hsm/ABCHsm.hpp"
#include <chrono>
#include <thread>

#include "hsmcpp/HsmTypes.hpp"

TEST_F(ABCHsm, history_simple) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_032,HSMCPP.SWR_HSM_136,HSMCPP.SWR_HSM_033");
    TEST_DESCRIPTION("simple history test; shallow, one level");
    // *F -> P1 {*A, B, H[x]} -> C -> H

    //-------------------------------------------
    // PRECONDITIONS
    setInitialState(AbcState::F);

    registerState<ABCHsm>(AbcState::F);
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC);

    registerSubstateEntryPoint(AbcState::P1, AbcState::A);
    registerSubstate(AbcState::P1, AbcState::B);
    registerHistory(AbcState::P1, AbcState::H);

    registerTransition(AbcState::F, AbcState::P1, AbcEvent::E1);
    registerTransition(AbcState::A, AbcState::B, AbcEvent::E1);
    registerTransition(AbcState::P1, AbcState::C, AbcEvent::E2);
    registerTransition(AbcState::C, AbcState::H, AbcEvent::E3);

    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::F}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::A}));

    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::B}));

    ASSERT_TRUE(transitionSync(AbcEvent::E2, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::C}));

    ASSERT_TRUE(transitionSync(AbcEvent::E3, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::B}));
}

TEST_F(ABCHsm, history_default_shallow) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_038");
    TEST_DESCRIPTION(
        "if transitioning to SHALLOW history state before it was able to store any "
        "previous states, HSM should use history default target");
    // F -> P1 { *A, P2{ B }, H[-P2] }

    //-------------------------------------------
    // PRECONDITIONS
    setInitialState(AbcState::F);

    registerState<ABCHsm>(AbcState::F);
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);

    registerSubstateEntryPoint(AbcState::P1, AbcState::A);
    registerSubstate(AbcState::P1, AbcState::P2);
    registerSubstateEntryPoint(AbcState::P2, AbcState::B);
    registerHistory(AbcState::P1, AbcState::H, HistoryType::SHALLOW, AbcState::P2);

    registerTransition(AbcState::F, AbcState::H, AbcEvent::E1);

    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::F}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    // default history target should be used
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::P2, AbcState::B}));
}

TEST_F(ABCHsm, history_default_deep) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_038");
    TEST_DESCRIPTION(
        "if transitioning to DEEP history state before it was able to store any "
        "previous states, HSM should use history default target");
    // F -> P1 { *A, P2{ B }, H[-P2] }

    //-------------------------------------------
    // PRECONDITIONS
    setInitialState(AbcState::F);

    registerState<ABCHsm>(AbcState::F);
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);

    registerSubstateEntryPoint(AbcState::P1, AbcState::A);
    registerSubstate(AbcState::P1, AbcState::P2);
    registerSubstateEntryPoint(AbcState::P2, AbcState::B);
    registerHistory(AbcState::P1, AbcState::H, HistoryType::DEEP, AbcState::P2);

    registerTransition(AbcState::F, AbcState::H, AbcEvent::E1);

    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::F}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    // default history target should be used
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::P2, AbcState::B}));
}

TEST_F(ABCHsm, history_no_default) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_134");
    TEST_DESCRIPTION(
        "when no history is recorded and no default target is defined for the history state, "
        "the parent's entry point should be used as fallback");

    //-------------------------------------------
    // PRECONDITIONS
    setInitialState(AbcState::F);

    registerState<ABCHsm>(AbcState::F);
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);

    registerSubstateEntryPoint(AbcState::P1, AbcState::A);
    registerSubstate(AbcState::P1, AbcState::B);
    registerHistory(AbcState::P1, AbcState::H);

    registerTransition(AbcState::F, AbcState::H, AbcEvent::E1);

    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::F}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    // parent's entry point should be used
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::A}));
}

TEST_F(ABCHsm, history_deep) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_035,HSMCPP.SWR_HSM_036,HSMCPP.SWR_HSM_137");
    TEST_DESCRIPTION(
        "when deep history is used, HSM should activate "
        "exact states which were active before exiting parent");

    //-------------------------------------------
    // PRECONDITIONS
    setInitialState(AbcState::F);

    registerState<ABCHsm>(AbcState::F);
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC);
    registerState<ABCHsm>(AbcState::D, this, &ABCHsm::onD);

    registerSubstateEntryPoint(AbcState::P1, AbcState::P2);
    registerSubstateEntryPoint(AbcState::P2, AbcState::P3);
    registerSubstateEntryPoint(AbcState::P3, AbcState::A);
    registerSubstate(AbcState::P3, AbcState::B);
    registerSubstate(AbcState::P3, AbcState::D);
    registerHistory(AbcState::P1, AbcState::H, HistoryType::DEEP);

    registerTransition(AbcState::F, AbcState::P1, AbcEvent::E1);
    registerTransition(AbcState::A, AbcState::B, AbcEvent::E1);
    registerTransition(AbcState::A, AbcState::D, AbcEvent::E1);
    registerTransition(AbcState::P1, AbcState::C, AbcEvent::E2);
    registerTransition(AbcState::C, AbcState::H, AbcEvent::E3);

    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::F}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::P2, AbcState::P3, AbcState::A}));

    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::P2, AbcState::P3, AbcState::B, AbcState::D}));

    ASSERT_TRUE(transitionSync(AbcEvent::E2, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::C}));

    ASSERT_TRUE(transitionSync(AbcEvent::E3, TIMEOUT_SYNC_TRANSITION));
    // TODO: restoring multiple states is not done synchronously

    //-------------------------------------------
    // VALIDATION
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::P2, AbcState::P3, AbcState::B, AbcState::D}));
}

TEST_F(ABCHsm, history_shallow) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_032,HSMCPP.SWR_HSM_033,HSMCPP.SWR_HSM_136");
    TEST_DESCRIPTION(
        "when shallow history is used, HSM should activate "
        "only direct child of the parent which owns history state");

    //-------------------------------------------
    // PRECONDITIONS
    setInitialState(AbcState::F);

    registerState<ABCHsm>(AbcState::F);
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC);
    registerState<ABCHsm>(AbcState::D, this, &ABCHsm::onD);

    registerSubstateEntryPoint(AbcState::P1, AbcState::P2);
    registerSubstateEntryPoint(AbcState::P2, AbcState::A);
    registerSubstate(AbcState::P2, AbcState::B);
    registerSubstate(AbcState::P2, AbcState::D);
    registerHistory(AbcState::P1, AbcState::H, HistoryType::SHALLOW);

    registerTransition(AbcState::F, AbcState::P1, AbcEvent::E1);
    registerTransition(AbcState::A, AbcState::B, AbcEvent::E1);
    registerTransition(AbcState::A, AbcState::D, AbcEvent::E1);
    registerTransition(AbcState::P1, AbcState::C, AbcEvent::E2);
    registerTransition(AbcState::C, AbcState::H, AbcEvent::E3);

    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::F}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::P2, AbcState::A}));

    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::P2, AbcState::B, AbcState::D}));

    ASSERT_TRUE(transitionSync(AbcEvent::E2, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::C}));

    ASSERT_TRUE(transitionSync(AbcEvent::E3, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::P2, AbcState::A}));
}

TEST_F(ABCHsm, history_multiple) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_137,HSMCPP.SWR_HSM_136,HSMCPP.SWR_HSM_033,HSMCPP.SWR_HSM_036");
    TEST_DESCRIPTION(
        "history should be saved correctly when exiting from a top "
        "level parent which contains deep history and substate with shallow history");
    // TODO: review is this is the best way to validate this scenario
    //-------------------------------------------
    // PRECONDITIONS
    setInitialState(AbcState::F);

    registerState<ABCHsm>(AbcState::F);
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC);
    registerState<ABCHsm>(AbcState::D, this, &ABCHsm::onD);

    registerSubstateEntryPoint(AbcState::P1, AbcState::P2);
    registerSubstateEntryPoint(AbcState::P2, AbcState::P3);
    registerSubstateEntryPoint(AbcState::P3, AbcState::A);
    registerSubstate(AbcState::P3, AbcState::B);
    registerSubstate(AbcState::P3, AbcState::D);
    registerHistory(AbcState::P1, AbcState::H, HistoryType::DEEP);
    registerHistory(AbcState::P2, AbcState::H2, HistoryType::SHALLOW);

    registerTransition(AbcState::F, AbcState::P1, AbcEvent::E1);
    registerTransition(AbcState::A, AbcState::B, AbcEvent::E1);
    registerTransition(AbcState::A, AbcState::D, AbcEvent::E1);

    registerTransition(AbcState::P1, AbcState::C, AbcEvent::E2);
    registerTransition(AbcState::C, AbcState::H, AbcEvent::E2);

    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::F}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::P2, AbcState::P3, AbcState::A}));

    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::P2, AbcState::P3, AbcState::B, AbcState::D}));

    ASSERT_TRUE(transitionSync(AbcEvent::E2, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::C}));

    ASSERT_TRUE(transitionSync(AbcEvent::E2, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    // history H is activated
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::P2, AbcState::P3, AbcState::B, AbcState::D}));
}

TEST_F(ABCHsm, history_callbacks) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_039");
    TEST_DESCRIPTION("check that all callbacks are correctly called during history transition");

    //-------------------------------------------
    // PRECONDITIONS
    setInitialState(AbcState::F);

    registerState<ABCHsm>(AbcState::F);
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA, &ABCHsm::onAEnter, &ABCHsm::onAExit);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB, &ABCHsm::onBEnter, &ABCHsm::onBExit);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC, &ABCHsm::onCEnter, &ABCHsm::onCExit);
    registerState<ABCHsm>(AbcState::D, this, &ABCHsm::onD, &ABCHsm::onDEnter, &ABCHsm::onDExit);
    registerState<ABCHsm>(AbcState::P1, this, &ABCHsm::onP1, &ABCHsm::onP1Enter, &ABCHsm::onP1Exit);
    registerState<ABCHsm>(AbcState::P2, this, &ABCHsm::onP2, &ABCHsm::onP2Enter, &ABCHsm::onP2Exit);
    registerState<ABCHsm>(AbcState::P3, this, &ABCHsm::onP3, &ABCHsm::onP3Enter, &ABCHsm::onP3Exit);

    registerSubstateEntryPoint(AbcState::P1, AbcState::P2);
    registerSubstateEntryPoint(AbcState::P2, AbcState::P3);
    registerSubstateEntryPoint(AbcState::P3, AbcState::A);
    registerSubstate(AbcState::P3, AbcState::B);
    registerSubstate(AbcState::P3, AbcState::D);
    registerHistory<ABCHsm>(AbcState::P1,
                            AbcState::H,
                            HistoryType::DEEP,
                            AbcState::P2,
                            this,
                            &ABCHsm::onRestoreHistoryTransition);

    registerTransition(AbcState::F, AbcState::H, AbcEvent::E1);
    registerTransition(AbcState::A, AbcState::B, AbcEvent::E1);
    registerTransition(AbcState::A, AbcState::D, AbcEvent::E1);
    registerTransition(AbcState::P1, AbcState::C, AbcEvent::E2);
    registerTransition<ABCHsm>(AbcState::C, AbcState::H, AbcEvent::E3, this, &ABCHsm::onE3Transition);

    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::F}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::P2, AbcState::P3, AbcState::A}));
    ASSERT_EQ(mTransitionCounterRestoreHistory, 1);

    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::P2, AbcState::P3, AbcState::B, AbcState::D}));

    ASSERT_TRUE(transitionSync(AbcEvent::E2, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::C}));

    ASSERT_TRUE(transitionSync(AbcEvent::E3, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::P2, AbcState::P3, AbcState::B, AbcState::D}));
    EXPECT_EQ(mTransitionCounterRestoreHistory, 1);
    EXPECT_EQ(mTransitionCounterE3, 1);

    EXPECT_EQ(mStateCounterP1, 2);
    EXPECT_EQ(mStateCounterP1Enter, 2);
    EXPECT_EQ(mStateCounterP1Exit, 1);
    EXPECT_EQ(mStateCounterP2, 2);
    EXPECT_EQ(mStateCounterP2Enter, 2);
    EXPECT_EQ(mStateCounterP2Exit, 1);
    EXPECT_EQ(mStateCounterP3, 2);
    EXPECT_EQ(mStateCounterP3Enter, 2);
    EXPECT_EQ(mStateCounterP3Exit, 1);

    EXPECT_EQ(mStateCounterA, 1);
    EXPECT_EQ(mStateCounterAEnter, 1);
    EXPECT_EQ(mStateCounterAExit, 1);
    EXPECT_EQ(mStateCounterB, 2);
    EXPECT_EQ(mStateCounterBEnter, 2);
    EXPECT_EQ(mStateCounterBExit, 1);
    EXPECT_EQ(mStateCounterD, 2);
    EXPECT_EQ(mStateCounterDEnter, 2);
    EXPECT_EQ(mStateCounterDExit, 1);
}

TEST_F(ABCHsm, history_parallel_shallow) {
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_136");
    TEST_DESCRIPTION("verifies shallow history correctly restores a multi-state (parallel) configuration {B,C}");
    // *F -> P1 { A -> B + C, H } -> D

    //-------------------------------------------
    // PRECONDITIONS
    setInitialState(AbcState::F);

    registerState<ABCHsm>(AbcState::F);
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC);
    registerState<ABCHsm>(AbcState::D, this, &ABCHsm::onD);

    // two entry points to activate in parallel
    registerSubstateEntryPoint(AbcState::P1, AbcState::A);
    registerSubstate(AbcState::P1, AbcState::B);
    registerSubstate(AbcState::P1, AbcState::C);
    registerHistory(AbcState::P1, AbcState::H, HistoryType::SHALLOW);

    registerTransition(AbcState::F, AbcState::P1, AbcEvent::E1);
    registerTransition(AbcState::A, AbcState::B, AbcEvent::E1);
    registerTransition(AbcState::A, AbcState::C, AbcEvent::E1);
    registerTransition(AbcState::P1, AbcState::D, AbcEvent::E2);
    registerTransition(AbcState::D, AbcState::H, AbcEvent::E3);

    initializeHsm();

    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::F}));

    //-------------------------------------------
    // ACTIONS
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::A}));

    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::B, AbcState::C}));

    ASSERT_TRUE(transitionSync(AbcEvent::E2, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::D}));

    ASSERT_TRUE(transitionSync(AbcEvent::E3, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::B, AbcState::C}));
}

TEST_F(ABCHsm, history_deep_keeps_other_parallel_regions) {
    // https://github.com/igor-krechetov/hsmcpp/issues/12
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_137,HSMCPP.SWR_HSM_159");
    TEST_DESCRIPTION(
        "restoring deep history must not change active states of parallel regions "
        "which are outside of the history's parent");
    // *F -> P4 { P1 { *P3 { *A, B, H[*] }, C }  ||  P2 { *D, E } }
    // P4 has two entry points (P1, P2) which form two parallel regions

    //-------------------------------------------
    // PRECONDITIONS
    setInitialState(AbcState::F);

    registerState<ABCHsm>(AbcState::F);
    registerState<ABCHsm>(AbcState::A, this, &ABCHsm::onA);
    registerState<ABCHsm>(AbcState::B, this, &ABCHsm::onB);
    registerState<ABCHsm>(AbcState::C, this, &ABCHsm::onC);
    registerState<ABCHsm>(AbcState::D, this, &ABCHsm::onD);
    registerState<ABCHsm>(AbcState::E, this, &ABCHsm::onE);

    registerSubstateEntryPoint(AbcState::P4, AbcState::P1);
    registerSubstateEntryPoint(AbcState::P4, AbcState::P2);

    // region 1
    registerSubstateEntryPoint(AbcState::P1, AbcState::P3);
    registerSubstate(AbcState::P1, AbcState::C);
    registerSubstateEntryPoint(AbcState::P3, AbcState::A);
    registerSubstate(AbcState::P3, AbcState::B);
    registerHistory(AbcState::P3, AbcState::H, HistoryType::DEEP);

    // region 2
    registerSubstateEntryPoint(AbcState::P2, AbcState::D);
    registerSubstate(AbcState::P2, AbcState::E);

    registerTransition(AbcState::F, AbcState::P4, AbcEvent::E1);
    registerTransition(AbcState::A, AbcState::B, AbcEvent::E2);
    registerTransition(AbcState::D, AbcState::E, AbcEvent::E4);
    registerTransition(AbcState::P3, AbcState::C, AbcEvent::E3);  // "pause"
    registerTransition(AbcState::C, AbcState::H, AbcEvent::E3);   // "resume"

    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::F}));

    // transitions into/out of multiple states are not completed synchronously: poll until configuration settles
    auto waitForStates = [this](const std::list<hsmcpp::StateID_t>& expected) {
        for (int i = 0; (i < 300) && (false == compareStateLists(getActiveStates(), expected)); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        return compareStateLists(getActiveStates(), expected);
    };

    //-------------------------------------------
    // ACTIONS
    transition(AbcEvent::E1);
    ASSERT_TRUE(waitForStates({AbcState::P4, AbcState::P1, AbcState::P3, AbcState::A, AbcState::P2, AbcState::D}));

    transition(AbcEvent::E2);
    ASSERT_TRUE(waitForStates({AbcState::P4, AbcState::P1, AbcState::P3, AbcState::B, AbcState::P2, AbcState::D}));

    transition(AbcEvent::E4);
    ASSERT_TRUE(waitForStates({AbcState::P4, AbcState::P1, AbcState::P3, AbcState::B, AbcState::P2, AbcState::E}));

    // pause: leave P3 (history is stored)
    transition(AbcEvent::E3);
    ASSERT_TRUE(waitForStates({AbcState::P4, AbcState::P1, AbcState::C, AbcState::P2, AbcState::E}));

    // resume: transition to history
    transition(AbcEvent::E3);

    //-------------------------------------------
    // VALIDATION
    ASSERT_TRUE(waitForStates({AbcState::P4, AbcState::P1, AbcState::P3, AbcState::B, AbcState::P2, AbcState::E}));
}

TEST_F(ABCHsm, DISABLED_history_parallel_deep) {
    // TODO: implement
}

TEST_F(ABCHsm, history_default_target_entry_cancel_restores_source) {
    // https://github.com/igor-krechetov/hsmcpp/issues/43
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_135,HSMCPP.SWR_HSM_160");
    TEST_DESCRIPTION(
        "if the default history target cancels entry, the transition into history is cancelled and the source "
        "state is restored");
    /*
    @startuml
    left to right direction
    title history_default_target_entry_cancel_restores_source

    state F #LightGreen
    [*] --> F
    F -[#green,bold]-> P1[H] : E1
    state P1 {
        state B #red
        note right of B : onEntering() returns false
        [*] --> A
        [H] --> B : default
    }
    @enduml
    */
    // *F -> H of P1 { *A, B(cancels), H[default=B] }

    //-------------------------------------------
    // PRECONDITIONS
    setInitialState(AbcState::F);

    registerState(AbcState::F);
    registerState(AbcState::P1);
    registerState(AbcState::A);
    registerState(AbcState::B, nullptr, [](const VariantVector_t&) { return false; });

    registerSubstateEntryPoint(AbcState::P1, AbcState::A);
    registerSubstate(AbcState::P1, AbcState::B);
    registerHistory(AbcState::P1, AbcState::H, HistoryType::SHALLOW, AbcState::B);
    registerTransition(AbcState::F, AbcState::H, AbcEvent::E1);

    initializeHsm();
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::F}));

    //-------------------------------------------
    // ACTIONS
    EXPECT_FALSE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::F}));
}

TEST_F(ABCHsm, history_restore_entry_cancel_restores_source) {
    // https://github.com/igor-krechetov/hsmcpp/issues/43
    TEST_REQUIREMENTS("HSMCPP.SWR_HSM_135,HSMCPP.SWR_HSM_160");
    TEST_DESCRIPTION("if restoring a recorded history state is cancelled, the source state is restored");
    /*
    @startuml
    left to right direction
    title history_restore_entry_cancel_restores_source

    [*] --> F
    F --> P1 : E1
    state P1 {
        state B #red
        note right of B : onEntering() returns false\n(on history restore)
        [*] --> A
        A --> B : E1
    }
    state C #LightGreen
    P1 --> C : E2
    C -[#green,bold]-> P1[H] : E3
    @enduml
    */
    // F -> P1 { *A, B, H[memory=B] } -> *C -> H ; B refuses entry on restore

    //-------------------------------------------
    // PRECONDITIONS
    bool allowB = true;

    setInitialState(AbcState::F);

    registerState(AbcState::F);
    registerState(AbcState::A);
    registerState(AbcState::B, nullptr, [&](const VariantVector_t&) { return allowB; });
    registerState(AbcState::C);

    registerSubstateEntryPoint(AbcState::P1, AbcState::A);
    registerSubstate(AbcState::P1, AbcState::B);
    registerHistory(AbcState::P1, AbcState::H);
    registerTransition(AbcState::F, AbcState::P1, AbcEvent::E1);
    registerTransition(AbcState::A, AbcState::B, AbcEvent::E1);
    registerTransition(AbcState::P1, AbcState::C, AbcEvent::E2);
    registerTransition(AbcState::C, AbcState::H, AbcEvent::E3);

    initializeHsm();
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(transitionSync(AbcEvent::E1, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::B}));
    ASSERT_TRUE(transitionSync(AbcEvent::E2, TIMEOUT_SYNC_TRANSITION));
    ASSERT_TRUE(compareStateLists(getActiveStates(), {AbcState::C}));

    //-------------------------------------------
    // ACTIONS
    allowB = false;
    EXPECT_FALSE(transitionSync(AbcEvent::E3, TIMEOUT_SYNC_TRANSITION));

    //-------------------------------------------
    // VALIDATION
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::C}));

    // recorded history must survive the cancelled restoration
    allowB = true;
    EXPECT_TRUE(transitionSync(AbcEvent::E3, TIMEOUT_SYNC_TRANSITION));
    EXPECT_TRUE(compareStateLists(getActiveStates(), {AbcState::P1, AbcState::B}));
}
