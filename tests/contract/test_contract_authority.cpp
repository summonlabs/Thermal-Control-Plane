// Copyright 2026 Summon Software Labs.
// Licensed under the Apache License, Version 2.0.

#include "contract/plant.hpp"

TCPLANE_CASE(authority, evidence_that_went_stale_escalates_although_the_attempt_is_refused) {
    Plant plant;
    TCPLANE_CHECK(plant.start());
    TCPLANE_CHECK(plant.commission());
    TCPLANE_CHECK(plant.runtime->mode() == ThermalMode::Normal);
    plant.clock->advance(6000);
    const auto outcome = plant.runtime->authorize(plant.derate(3000));
    TCPLANE_OK(outcome);
    TCPLANE_CHECK(outcome.value().code == ErrorCode::EVIDENCE_STALE);
    TCPLANE_CHECK(outcome.value().mode == ThermalMode::Degraded);
    TCPLANE_CHECK(plant.runtime->mode() == ThermalMode::Degraded);
    TCPLANE_CHECK_EQ(plant.runtime->directive_tail(8).size(), std::size_t{0});
}

TCPLANE_CASE(authority, an_outcome_names_the_revision_it_started_from) {
    Plant plant;
    TCPLANE_CHECK(plant.start());
    TCPLANE_CHECK(plant.commission());
    const StateRevision before = plant.runtime->revision();
    const AuthorityOutcome granted = plant.runtime->authorize(plant.derate(1000)).value();
    TCPLANE_CHECK(granted.verdict == AuthorityVerdict::Granted);
    TCPLANE_CHECK(granted.revision_before == before);
    TCPLANE_CHECK(granted.revision_after == plant.runtime->revision());
    TCPLANE_CHECK(granted.revision_after > granted.revision_before);
}

TCPLANE_CASE(authority, values_outside_of_the_enumerations_are_no_request) {
    const Scratch scratch;
    Plant plant;
    TCPLANE_CHECK(plant.start_durable(scratch));
    TCPLANE_CHECK(plant.commission());
    AuthorityAttempt attempt = plant.attempt(AttemptKind::RequestMode);
    attempt.requested_mode = static_cast<ThermalMode>(99);
    TCPLANE_ERROR_CODE(plant.runtime->authorize(attempt), ErrorCode::INVALID_ARGUMENT);
    TCPLANE_ERROR_CODE(plant.runtime->authorize(plant.attempt(static_cast<AttemptKind>(77))),
                       ErrorCode::INVALID_ARGUMENT);
    attempt = plant.attempt(AttemptKind::RequestCoordination);
    attempt.coordination_kind = static_cast<CoordinationKind>(200);
    TCPLANE_ERROR_CODE(plant.runtime->authorize(attempt), ErrorCode::INVALID_ARGUMENT);
    attempt = plant.derate(1000);
    attempt.authority = static_cast<AuthorityClass>(3);
    TCPLANE_ERROR_CODE(plant.runtime->authorize(attempt), ErrorCode::INVALID_ARGUMENT);
    TCPLANE_CHECK(plant.runtime->mode() == ThermalMode::Normal);
    TCPLANE_STATUS_OK(plant.runtime->close());
    TCPLANE_PHASE("the store opens again");
    TCPLANE_CHECK(plant.start_durable(scratch));
}

TCPLANE_CASE(authority, an_assessment_that_changed_the_mode_is_replayed) {
    Plant plant;
    TCPLANE_CHECK(plant.start());
    TCPLANE_CHECK(plant.commission());
    plant.clock->advance(6000);
    AuthorityAttempt attempt = plant.attempt(AttemptKind::AssessFacility);
    const AuthorityOutcome first = plant.runtime->authorize(attempt).value();
    TCPLANE_CHECK(first.verdict == AuthorityVerdict::Granted);
    TCPLANE_CHECK(first.mode == ThermalMode::Degraded);
    const StateRevision revision = plant.runtime->revision();
    TCPLANE_PHASE("the answer was lost and the caller asks again");
    attempt.attempt = AttemptId{attempt.attempt.value + 100};
    const AuthorityOutcome again = plant.runtime->authorize(attempt).value();
    TCPLANE_CHECK(again.verdict == AuthorityVerdict::Replayed);
    TCPLANE_CHECK(again.mode == ThermalMode::Degraded);
    TCPLANE_CHECK(again.revision_before == first.revision_before);
    TCPLANE_CHECK(plant.runtime->revision() == revision);
}

TCPLANE_CASE(authority, a_mode_reached_by_the_evaluation_is_durable_before_it_is_confirmed) {
    const Scratch scratch;
    ThermalPolicy policy = ThermalPolicy::baseline(PolicyId{1}, PolicyGeneration{1});
    policy.recovery_dwell = Duration::from_millis_unchecked(1000);
    policy.recovery_min_observations = 1;
    Plant plant;
    TCPLANE_CHECK(plant.start_durable(scratch));
    TCPLANE_CHECK(plant.commission({kHall}, policy));
    TCPLANE_CHECK(plant.observe(kHall, 78000));
    TCPLANE_CHECK(plant.runtime->mode() == ThermalMode::Constrained);
    TCPLANE_CHECK(plant.observe(kHall, 30000));
    plant.clock->advance(1000);
    TCPLANE_PHASE("the gate completes while the attempt is judged");
    AuthorityAttempt attempt = plant.attempt(AttemptKind::RequestMode);
    attempt.requested_mode = ThermalMode::Recovery;
    const AuthorityOutcome outcome = plant.runtime->authorize(attempt).value();
    TCPLANE_CHECK(outcome.verdict == AuthorityVerdict::Granted);
    TCPLANE_CHECK(plant.runtime->mode() == ThermalMode::Recovery);
    TCPLANE_PHASE("the process ends without closing the runtime");
    plant.runtime.reset();
    TCPLANE_CHECK(plant.start_durable(scratch));
    TCPLANE_CHECK(plant.runtime->mode() == ThermalMode::Recovery);
}

TCPLANE_CASE(authority, a_facility_wide_derating_stays_below_the_ceiling_of_its_scope) {
    Plant plant;
    TCPLANE_CHECK(plant.start());
    TCPLANE_CHECK(plant.commission());
    ThermalLimitSet limits = usual_limits(kHall, 1000);
    limits.generation = LimitGeneration{2};
    TCPLANE_STATUS_OK(plant.runtime->publish_limits(limits));
    const AuthorityOutcome outcome = plant.runtime->authorize(plant.derate(3000)).value();
    TCPLANE_CHECK(outcome.code == ErrorCode::DERATE_OUT_OF_BOUNDS);
    const AuthorityOutcome granted = plant.runtime->authorize(plant.derate(1000)).value();
    TCPLANE_CHECK(granted.verdict == AuthorityVerdict::Granted);
    TCPLANE_CHECK(granted.granted_derate <= granted.envelope.max_derate);
}

TCPLANE_CASE(authority, a_requested_mode_is_attributed_to_the_request) {
    const Scratch scratch;
    Plant plant;
    TCPLANE_CHECK(plant.start_durable(scratch));
    TCPLANE_CHECK(plant.commission());
    AuthorityAttempt attempt = plant.attempt(AttemptKind::RequestMode);
    attempt.requested_mode = ThermalMode::Maintenance;
    const AuthorityOutcome outcome = plant.runtime->authorize(attempt).value();
    TCPLANE_CHECK(outcome.verdict == AuthorityVerdict::Granted);
    TCPLANE_CHECK(outcome.cause == EscalationCause::MaintenanceWindow);
}
