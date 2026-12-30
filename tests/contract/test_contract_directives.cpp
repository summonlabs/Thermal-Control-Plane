// Copyright 2026 Summon Software Labs.
// Licensed under the Apache License, Version 2.0.

#include "contract/plant.hpp"

TCPLANE_CASE(directives, a_directive_is_borne_out_below_the_threshold_that_caused_it) {
    Plant plant;
    TCPLANE_CHECK(plant.start());
    TCPLANE_CHECK(plant.commission());
    TCPLANE_CHECK(plant.observe(kHall, 90000));
    const AuthorityOutcome outcome = plant.runtime->authorize(plant.derate(3000)).value();
    TCPLANE_CHECK(outcome.verdict == AuthorityVerdict::Granted);
    const DeratingDirective directive = plant.runtime->directive_tail(1).at(0);
    TCPLANE_CHECK(directive.basis == LimitKind::Derate);
    TCPLANE_CHECK_EQ(directive.limit.milli_celsius, 85000);

    TCPLANE_PHASE("nothing changed: the hall is as hot as before");
    plant.clock->advance(10);
    TCPLANE_CHECK(plant.observe(kHall, 90000));
    TCPLANE_CHECK(plant.runtime->verify_directive(outcome.directive).value().state ==
                  VerificationState::Contradicted);
    plant.clock->advance(10);
    TCPLANE_CHECK(plant.observe(kHall, 84000));
    TCPLANE_CHECK(plant.runtime->verify_directive(outcome.directive).value().state ==
                  VerificationState::Proven);
}

TCPLANE_CASE(directives, a_directive_of_one_scope_is_judged_by_the_limits_of_that_scope) {
    Plant plant;
    TCPLANE_CHECK(plant.start());
    TCPLANE_CHECK(plant.commission({kHall, kAnnex}));
    ThermalLimitSet strict = make_limits(kAnnex, 20000, 35000, 45000, 55000, 65000);
    strict.id = LimitSetId{11};
    strict.generation = LimitGeneration{2};
    TCPLANE_STATUS_OK(plant.runtime->publish_limits(strict));
    TCPLANE_CHECK(plant.observe(kHall, 104000));
    TCPLANE_CHECK(plant.observe(kAnnex, 40000));
    AuthorityAttempt attempt = plant.derate(3000);
    attempt.facility_wide = false;
    attempt.scope = kAnnex;
    const AuthorityOutcome outcome = plant.runtime->authorize(attempt).value();
    TCPLANE_CHECK(outcome.verdict == AuthorityVerdict::Granted);
    const DeratingDirective directive = plant.runtime->directive_tail(1).at(0);
    TCPLANE_CHECK(directive.scope == kAnnex);
    TCPLANE_CHECK(directive.basis == LimitKind::Warning);
    TCPLANE_CHECK_EQ(directive.limit.milli_celsius, 35000);
    plant.clock->advance(10);
    TCPLANE_CHECK(plant.observe(kAnnex, 41000));
    TCPLANE_CHECK(plant.runtime->verify_directive(outcome.directive).value().state ==
                  VerificationState::Contradicted);
}

TCPLANE_CASE(directives, a_new_evidence_generation_can_bear_a_directive_out) {
    Plant plant;
    TCPLANE_CHECK(plant.start());
    TCPLANE_CHECK(plant.commission());
    plant.sequence = 1000;
    TCPLANE_CHECK(plant.observe(kHall, 78000));
    const AuthorityOutcome outcome = plant.runtime->authorize(plant.derate(3000)).value();
    TCPLANE_CHECK(outcome.verdict == AuthorityVerdict::Granted);
    TCPLANE_STATUS_OK(plant.runtime->advance_evidence_generation(
        EvidenceGeneration{1}, EvidenceGeneration{2}, TopologyGeneration{1}));
    plant.clock->advance(10);
    plant.sequence = 0;
    TCPLANE_CHECK(plant.observe(kHall, 50000));
    TCPLANE_CHECK(plant.runtime->verify_directive(outcome.directive).value().state ==
                  VerificationState::Proven);
}

TCPLANE_CASE(directives, a_missing_sensor_proves_nothing) {
    Plant plant;
    TCPLANE_CHECK(plant.start());
    TCPLANE_CHECK(plant.commission());
    TCPLANE_CHECK(plant.observe(kHall, 90000, 2));
    TCPLANE_CHECK(plant.observe(kHall, 50000));
    const AuthorityOutcome outcome = plant.runtime->authorize(plant.derate(3000)).value();
    TCPLANE_CHECK(outcome.verdict == AuthorityVerdict::Granted);
    plant.clock->advance(10);
    TCPLANE_PHASE("the hot sensor breaks, the cool one goes on");
    TCPLANE_CHECK(plant.fault(kHall, 2));
    TCPLANE_CHECK(plant.observe(kHall, 50000));
    TCPLANE_CHECK(plant.runtime->verify_directive(outcome.directive).value().state ==
                  VerificationState::Unproven);
}
