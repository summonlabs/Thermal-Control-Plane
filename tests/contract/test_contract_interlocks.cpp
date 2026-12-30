// Copyright 2026 Summon Software Labs.
// Licensed under the Apache License, Version 2.0.

#include "contract/plant.hpp"

TCPLANE_CASE(interlocks, a_statement_from_the_future_is_refused) {
    Plant plant;
    TCPLANE_CHECK(plant.start());
    TCPLANE_CHECK(plant.commission());
    TCPLANE_STATUS_OK(plant.runtime->apply_interlock(plant.interlock(1, InterlockClass::Safety)));
    Interlock clear = plant.interlock(1, InterlockClass::Safety, InterlockState::Cleared);
    clear.observed_at = Tick{900000};
    TCPLANE_STATUS_ERROR_CODE(plant.runtime->apply_interlock(clear), ErrorCode::EVIDENCE_FUTURE);
    TCPLANE_STATUS_ERROR_CODE(plant.runtime->declare_interlock_baseline(
                                  plant.runtime->topology_generation(), {[&] {
                                      Interlock early = plant.interlock(2, InterlockClass::Safety);
                                      early.observed_at = Tick{900000};
                                      return early;
                                  }()}),
                              ErrorCode::EVIDENCE_FUTURE);

    TCPLANE_PHASE("a clear of now and the next assertion are accepted");
    clear.observed_at = plant.clock->peek();
    TCPLANE_STATUS_OK(plant.runtime->apply_interlock(clear));
    plant.clock->advance(5);
    TCPLANE_STATUS_OK(plant.runtime->apply_interlock(plant.interlock(1, InterlockClass::Safety)));
    TCPLANE_CHECK(plant.runtime->mode() == ThermalMode::Emergency);
}

TCPLANE_CASE(interlocks, an_assertion_after_a_reboot_is_not_older_than_the_record) {
    const Scratch scratch;
    Plant plant;
    TCPLANE_CHECK(plant.start_durable(scratch, Tick{5000000}));
    TCPLANE_CHECK(plant.commission());
    TCPLANE_STATUS_OK(plant.runtime->apply_interlock(plant.interlock(1, InterlockClass::Safety)));
    TCPLANE_STATUS_OK(plant.runtime->apply_interlock(
        plant.interlock(1, InterlockClass::Safety, InterlockState::Cleared)));
    TCPLANE_STATUS_OK(plant.runtime->close());

    TCPLANE_PHASE("the clock of the new boot begins again");
    TCPLANE_CHECK(plant.start_durable(scratch, Tick{200}));
    plant.clock->advance(10);
    TCPLANE_STATUS_OK(plant.runtime->apply_interlock(plant.interlock(1, InterlockClass::Safety)));
    TCPLANE_CHECK(plant.runtime->mode() == ThermalMode::Emergency);
}

TCPLANE_CASE(interlocks, an_unknown_class_or_state_is_refused) {
    Plant plant;
    TCPLANE_CHECK(plant.start());
    TCPLANE_CHECK(plant.commission());
    TCPLANE_STATUS_ERROR_CODE(
        plant.runtime->apply_interlock(plant.interlock(1, static_cast<InterlockClass>(9))),
        ErrorCode::INVALID_ARGUMENT);
    TCPLANE_STATUS_ERROR_CODE(plant.runtime->apply_interlock(plant.interlock(
                                  1, InterlockClass::Safety, static_cast<InterlockState>(5))),
                              ErrorCode::INVALID_ARGUMENT);
    TCPLANE_STATUS_ERROR_CODE(
        plant.runtime->declare_interlock_baseline(plant.runtime->topology_generation(),
                                                  {plant.interlock(1, static_cast<InterlockClass>(9))}),
        ErrorCode::INVALID_ARGUMENT);
}

TCPLANE_CASE(interlocks, a_mode_request_reaches_every_scope) {
    Plant plant;
    TCPLANE_CHECK(plant.start());
    TCPLANE_CHECK(plant.commission({kHall, kAnnex}));
    Interlock interlock = plant.interlock(1, InterlockClass::Safety);
    interlock.facility_wide = false;
    interlock.scope = kHall;
    interlock.scope_generation = ScopeGeneration{1};
    TCPLANE_STATUS_OK(plant.runtime->apply_interlock(interlock));
    AuthorityAttempt attempt = plant.attempt(AttemptKind::RequestMode);
    attempt.requested_mode = ThermalMode::Isolated;
    attempt.facility_wide = false;
    attempt.scope = kAnnex;
    const auto outcome = plant.runtime->authorize(attempt);
    TCPLANE_OK(outcome);
    TCPLANE_CHECK(outcome.value().code == ErrorCode::INTERLOCK_ASSERTED);
    TCPLANE_CHECK(plant.runtime->mode() == ThermalMode::Emergency);

    TCPLANE_PHASE("a derating of the other scope is not held back");
    attempt = plant.derate(3000);
    attempt.facility_wide = false;
    attempt.scope = kAnnex;
    TCPLANE_CHECK(plant.runtime->authorize(attempt).value().verdict == AuthorityVerdict::Granted);
}
